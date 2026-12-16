// Автотест часу доби: періоди, сон, підсумок і новий день. Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/YosypWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "World/YosypTimeSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypTimeTest, "BetterCallYosyp.World.DayCycle",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypTimeTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && Context.World())
		{
			World = Context.World();
		}
	}
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Time subsystem (run the test in game or PIE)"), Time))
	{
		return false;
	}

	// Періоди за межами з Data/Balance.csv.
	TestEqual(TEXT("08:00 morning"), Time->PeriodForHour(8.f), EYosypDayPeriod::Morning);
	TestEqual(TEXT("13:00 day"), Time->PeriodForHour(13.f), EYosypDayPeriod::Day);
	TestEqual(TEXT("19:00 evening"), Time->PeriodForHour(19.f), EYosypDayPeriod::Evening);
	TestEqual(TEXT("23:00 night"), Time->PeriodForHour(23.f), EYosypDayPeriod::Night);
	TestEqual(TEXT("01:00 night"), Time->PeriodForHour(25.f), EYosypDayPeriod::Night);

	Time->SetHour(1.f);
	TestEqual(TEXT("1:00 belongs to the current day"), Time->GetHour(), 25.f);
	TestEqual(TEXT("Clock wraps after midnight"), Time->GetClockText().ToString(), FString(TEXT("01:00")));

	Time->SetHour(9.f);
	TestFalse(TEXT("Cannot sleep in the morning"), Time->CanSleepNow());
	Time->SetHour(21.f);
	TestTrue(TEXT("Can sleep in the evening"), Time->CanSleepNow());

	// Підсумок рахує гроші за день.
	APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	UYosypWalletComponent* Wallet = Player ? Player->FindComponentByClass<UYosypWalletComponent>() : nullptr;
	if (!TestNotNull(TEXT("Player wallet"), Wallet))
	{
		return false;
	}
	Wallet->ResetDailyStats();
	Wallet->AddMoney(100);
	Wallet->TrySpend(30);

	const int32 DayBefore = Time->GetDay();
	Time->EndDay(EYosypDayEndReason::Slept);
	TestTrue(TEXT("Summary shown"), Time->IsShowingSummary());
	TestTrue(TEXT("Game paused on summary"), World->IsPaused());
	TestEqual(TEXT("Summary earned"), Time->GetLastSummary().Earned, 100);
	TestEqual(TEXT("Summary spent"), Time->GetLastSummary().Spent, 30);

	Time->StartNextDay();
	TestFalse(TEXT("Summary closed"), Time->IsShowingSummary());
	TestFalse(TEXT("Game unpaused"), World->IsPaused());
	TestEqual(TEXT("Next day"), Time->GetDay(), DayBefore + 1);
	TestEqual(TEXT("Morning again"), Time->GetPeriod(), EYosypDayPeriod::Morning);
	TestEqual(TEXT("Daily stats reset"), Wallet->GetEarnedToday(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
