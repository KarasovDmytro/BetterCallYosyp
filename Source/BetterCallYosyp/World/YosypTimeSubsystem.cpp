#include "World/YosypTimeSubsystem.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypHealthComponent.h"
#include "Police/YosypPoliceSubsystem.h"
#include "Save/YosypSaveSubsystem.h"
#include "Production/YosypEquipmentBase.h"
#include "World/YosypBed.h"
#include "World/YosypPrologueSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypTime"

UYosypTimeSubsystem* UYosypTimeSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypTimeSubsystem>() : nullptr;
}

bool UYosypTimeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UYosypTimeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UYosypTimeSubsystem, STATGROUP_Tickables);
}

void UYosypTimeSubsystem::LoadBalance()
{
	DayStart = UYosypDataLibrary::GetBalanceValue(TEXT("DayStartHour"), 6.f);
	DayEnd = FMath::Max(DayStart + 1.f, UYosypDataLibrary::GetBalanceValue(TEXT("DayEndHour"), 26.f));
	const float RealSeconds = FMath::Max(1.f, UYosypDataLibrary::GetBalanceValue(TEXT("DayRealSeconds"), 600.f));
	HoursPerSecond = (DayEnd - DayStart) / RealSeconds;
	DayPeriodStart = UYosypDataLibrary::GetBalanceValue(TEXT("DayPeriodStart"), 11.f);
	EveningStart = UYosypDataLibrary::GetBalanceValue(TEXT("EveningPeriodStart"), 17.f);
	NightStart = UYosypDataLibrary::GetBalanceValue(TEXT("NightPeriodStart"), 22.f);
}

void UYosypTimeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	LoadBalance();
	Hour = DayStart;
	LastPeriod = GetPeriod();
	OnDayStarted.Broadcast(Day);
	OnPeriodChanged.Broadcast(LastPeriod);
}

void UYosypTimeSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bShowingSummary || !GetWorld()->HasBegunPlay() || UYosypPrologueSubsystem::IsRunning(this))
	{
		return; // у пролозі годинник стоїть (F-08)
	}
	ApplyHour(Hour + DeltaTime * HoursPerSecond);
	if (Hour >= DayEnd)
	{
		EndDay(EYosypDayEndReason::PassedOut);
	}
}

EYosypDayPeriod UYosypTimeSubsystem::PeriodForHour(float InHour) const
{
	if (InHour >= NightStart || InHour < DayStart)
	{
		return EYosypDayPeriod::Night;
	}
	if (InHour >= EveningStart)
	{
		return EYosypDayPeriod::Evening;
	}
	return InHour >= DayPeriodStart ? EYosypDayPeriod::Day : EYosypDayPeriod::Morning;
}

void UYosypTimeSubsystem::ApplyHour(float NewHour)
{
	Hour = NewHour;
	const EYosypDayPeriod Period = GetPeriod();
	if (Period != LastPeriod)
	{
		LastPeriod = Period;
		OnPeriodChanged.Broadcast(Period);
	}
}

void UYosypTimeSubsystem::SetHour(float NewHour)
{
	// 1:30 ночі — це ще поточний день (25.5).
	ApplyHour(NewHour < DayStart ? NewHour + 24.f : NewHour);
}

void UYosypTimeSubsystem::RestoreState(int32 InDay, float InHour)
{
	Day = FMath::Max(1, InDay);
	ApplyHour(FMath::Clamp(InHour, DayStart, DayEnd - 0.01f));
}

FText UYosypTimeSubsystem::GetClockText() const
{
	const int32 TotalMinutes = FMath::FloorToInt(Hour * 60.f);
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), (TotalMinutes / 60) % 24, TotalMinutes % 60));
}

FText UYosypTimeSubsystem::GetPeriodName(EYosypDayPeriod Period)
{
	switch (Period)
	{
	case EYosypDayPeriod::Morning: return LOCTEXT("Morning", "ранок");
	case EYosypDayPeriod::Day:     return LOCTEXT("Day", "день");
	case EYosypDayPeriod::Evening: return LOCTEXT("Evening", "вечір");
	default:                       return LOCTEXT("Night", "ніч");
	}
}

bool UYosypTimeSubsystem::CanSleepNow() const
{
	return !bShowingSummary && Hour >= EveningStart;
}

void UYosypTimeSubsystem::EndDay(EYosypDayEndReason Reason, int32 MoneyLost, int32 GoodsConfiscated)
{
	if (bShowingSummary)
	{
		return;
	}

	// Недоставлене до кінця дня — провалено (знімає репутацію ще до підсумку).
	UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	if (Orders)
	{
		Orders->ExpireAll();
	}

	LastSummary = FYosypDaySummary();
	LastSummary.Day = Day;
	if (Orders)
	{
		LastSummary.OrdersCompleted = Orders->GetCompletedToday();
		LastSummary.OrdersFailed = Orders->GetFailedToday();
	}
	if (const UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		LastSummary.Reputation = Reputation->GetReputation();
		LastSummary.ReputationDelta = Reputation->GetDeltaToday();
	}
	LastSummary.Reason = Reason;
	LastSummary.MoneyLost = MoneyLost;
	LastSummary.GoodsConfiscated = GoodsConfiscated;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (const UYosypWalletComponent* Wallet = Player ? Player->FindComponentByClass<UYosypWalletComponent>() : nullptr)
	{
		LastSummary.Earned = Wallet->GetEarnedToday();
		LastSummary.Spent = Wallet->GetSpentToday();
		LastSummary.Money = Wallet->GetMoney();
	}

	bShowingSummary = true;
	UGameplayStatics::SetGamePaused(this, true);
	UE_LOG(LogYosyp, Log, TEXT("Day %d ended (%s): earned %d, spent %d, lost %d, confiscated %d"), Day,
		*UEnum::GetValueAsString(Reason), LastSummary.Earned, LastSummary.Spent, MoneyLost, GoodsConfiscated);
	OnDayEnded.Broadcast(LastSummary);
}

void UYosypTimeSubsystem::StartNextDay()
{
	if (!bShowingSummary)
	{
		return;
	}
	bShowingSummary = false;
	++Day;
	ApplyHour(DayStart);

	// За ніч усе доходить: брага добродила й перегналась, клієнти забули вчорашнє.
	AYosypEquipmentBase::FinishAllInWorld(GetWorld());
	for (TActorIterator<AYosypClient> It(GetWorld()); It; ++It)
	{
		It->ResetCooldown();
	}

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (UYosypWalletComponent* Wallet = Player ? Player->FindComponentByClass<UYosypWalletComponent>() : nullptr)
	{
		Wallet->ResetDailyStats();
	}
	if (UYosypHealthComponent* Health = Player ? Player->FindComponentByClass<UYosypHealthComponent>() : nullptr)
	{
		Health->RestoreFull(); // за ніч усе загоїлось
	}
	if (UYosypPoliceSubsystem* Police = UYosypPoliceSubsystem::Get(this))
	{
		Police->ResetForNewDay();
	}
	if (UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		Reputation->ResetDailyStats();
	}
	if (UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this))
	{
		Orders->GenerateForDay(); // нові дзвінки: хто й що замовить сьогодні
	}
	MovePlayerToBed();
	if (UYosypSaveSubsystem* Save = UYosypSaveSubsystem::Get(this))
	{
		Save->SaveGame(); // F-09: автозбереження на початку нового дня
	}

	UGameplayStatics::SetGamePaused(this, false);
	UE_LOG(LogYosyp, Log, TEXT("Day %d started"), Day);
	OnDayStarted.Broadcast(Day);
}

void UYosypTimeSubsystem::MovePlayerToBed() const
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}

	// Прокидається в ліжку на своїй власності (F-07); якщо такого немає — у першому-ліпшому.
	const AYosypBed* WakeBed = nullptr;
	for (TActorIterator<AYosypBed> Bed(GetWorld()); Bed; ++Bed)
	{
		if (!WakeBed || (Bed->IsUsable() && !WakeBed->IsUsable()))
		{
			WakeBed = *Bed;
		}
	}
	FTransform WakeTransform;
	if (WakeBed)
	{
		WakeTransform = WakeBed->GetWakeTransform();
	}
	else if (TActorIterator<APlayerStart> Start(GetWorld()); Start)
	{
		WakeTransform = Start->GetActorTransform();
	}
	else
	{
		return;
	}

	Player->TeleportTo(WakeTransform.GetLocation(), WakeTransform.Rotator());
	if (AController* Controller = Player->GetController())
	{
		Controller->SetControlRotation(WakeTransform.Rotator());
	}
}

#undef LOCTEXT_NAMESPACE
