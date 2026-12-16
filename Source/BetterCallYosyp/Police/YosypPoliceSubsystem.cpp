#include "Police/YosypPoliceSubsystem.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Police/YosypPolice.h"
#include "Police/YosypYard.h"
#include "World/YosypPrologueSubsystem.h"

UYosypPoliceSubsystem* UYosypPoliceSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypPoliceSubsystem>() : nullptr;
}

bool UYosypPoliceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UYosypPoliceSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UYosypPoliceSubsystem, STATGROUP_Tickables);
}

float UYosypPoliceSubsystem::GetMaxAttention() const
{
	return FMath::Max(1.f, UYosypDataLibrary::GetBalanceValue(TEXT("PoliceAttentionMax"), 100.f));
}

bool UYosypPoliceSubsystem::IsSeenByAnyPolice(const APawn* Player) const
{
	for (TActorIterator<AYosypPolice> It(GetWorld()); It; ++It)
	{
		if (It->CanSee(Player))
		{
			return true;
		}
	}
	return false;
}

void UYosypPoliceSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!GetWorld()->HasBegunPlay())
	{
		return;
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	if (UYosypPrologueSubsystem::IsRunning(this))
	{
		Attention = 0.f; // у пролозі поліції немає (F-08)
		return;
	}

	TArray<AYosypPolice*> Seeing;
	for (TActorIterator<AYosypPolice> It(GetWorld()); It; ++It)
	{
		if (It->CanSee(Player))
		{
			Seeing.Add(*It);
		}
	}

	const float Max = GetMaxAttention();
	if (bChase)
	{
		if (Seeing.Num() > 0)
		{
			Attention = Max;
			for (AYosypPolice* Police : Seeing)
			{
				Police->StartChase(Player); // хто бачить — приєднується
			}
		}
		else if (AYosypYard::IsInAnyYard(Player))
		{
			Escape();
		}
		else
		{
			Attention -= UYosypDataLibrary::GetBalanceValue(TEXT("PoliceChaseDecayPerSecond"), 12.f) * DeltaTime;
			if (Attention <= 0.f)
			{
				Escape();
			}
		}
		return;
	}

	// Без погоні — лише підозра: пляшка в руці на очах у патруля.
	const UYosypInventoryComponent* Inventory = Player->FindComponentByClass<UYosypInventoryComponent>();
	const FYosypItemStack Held = Inventory ? Inventory->GetSelectedStack() : FYosypItemStack();
	const FYosypItemRow* HeldRow = Held.IsEmpty() ? nullptr : UYosypDataLibrary::FindItemRow(Held.ItemId);
	const bool bSuspicious = HeldRow && HeldRow->Category == EYosypItemCategory::Product;
	if (Seeing.Num() > 0 && bSuspicious)
	{
		const float Cap = FMath::Min(Max, UYosypDataLibrary::GetBalanceValue(TEXT("PoliceSuspicionCap"), 60.f));
		Attention = FMath::Min(Cap, Attention + UYosypDataLibrary::GetBalanceValue(TEXT("PoliceSuspicionPerSecond"), 10.f) * DeltaTime);
	}
	else
	{
		Attention = FMath::Max(0.f, Attention - UYosypDataLibrary::GetBalanceValue(TEXT("PoliceSuspicionDecayPerSecond"), 5.f) * DeltaTime);
	}
}

bool UYosypPoliceSubsystem::ReportSale(APawn* Seller)
{
	if (UYosypPrologueSubsystem::IsRunning(this))
	{
		return false;
	}
	TArray<AYosypPolice*> Witnesses;
	for (TActorIterator<AYosypPolice> It(GetWorld()); It; ++It)
	{
		if (It->CanSee(Seller))
		{
			Witnesses.Add(*It);
		}
	}
	if (Witnesses.Num() == 0)
	{
		return false; // F-05: продаж поза зором патруля — безпечний
	}
	UE_LOG(LogYosyp, Log, TEXT("Sale witnessed by %d police"), Witnesses.Num());
	BeginChase(Seller, Witnesses);
	return true;
}

void UYosypPoliceSubsystem::ReportAssault(AYosypPolice* Victim, APawn* Attacker)
{
	if (UYosypPrologueSubsystem::IsRunning(this))
	{
		return;
	}
	if (!Victim || !Attacker)
	{
		return;
	}
	TArray<AYosypPolice*> Witnesses{ Victim };
	for (TActorIterator<AYosypPolice> It(GetWorld()); It; ++It)
	{
		if (*It != Victim && It->CanSee(Attacker))
		{
			Witnesses.Add(*It);
		}
	}
	BeginChase(Attacker, Witnesses);
}

void UYosypPoliceSubsystem::BeginChase(APawn* Player, const TArray<AYosypPolice*>& Witnesses)
{
	const bool bWasChasing = bChase;
	bChase = true;
	Attention = GetMaxAttention();
	for (AYosypPolice* Police : Witnesses)
	{
		Police->StartChase(Player);
	}
	if (!bWasChasing)
	{
		OnChaseStarted.Broadcast();
	}
}

void UYosypPoliceSubsystem::Escape()
{
	if (!bChase)
	{
		return;
	}
	bChase = false;
	Attention = 0.f;
	LastEscapeTime = GetWorld()->GetTimeSeconds();
	for (TActorIterator<AYosypPolice> It(GetWorld()); It; ++It)
	{
		It->ReturnToPatrol();
	}
	UE_LOG(LogYosyp, Log, TEXT("Escaped from the police"));
	OnEscaped.Broadcast();
}

void UYosypPoliceSubsystem::ResetForNewDay()
{
	bChase = false;
	Attention = 0.f;
	for (TActorIterator<AYosypPolice> It(GetWorld()); It; ++It)
	{
		It->ResetForNewDay();
	}
}
