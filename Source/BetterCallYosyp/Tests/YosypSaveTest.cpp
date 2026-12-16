// Автотест збереження (F-09). Запуск: ./scripts/run-tests.sh
// run-tests.sh пише в окремий слот (-YosypSaveSlot=AutomationTests), тож збереження гравця тест не чіпає.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/YosypWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypCharacter.h"
#include "Player/YosypHealthComponent.h"
#include "Production/YosypFermenter.h"
#include "Production/YosypStill.h"
#include "Save/YosypSaveSubsystem.h"
#include "World/YosypTimeSubsystem.h"

namespace YosypSaveTest
{
	UWorld* FindGameWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	/** Взяти предмет у руку (або звільнити руки для NAME_None) і натиснути E по цілі. */
	void UseWith(AYosypCharacter& Character, AActor& Target, FName ItemId)
	{
		UYosypInventoryComponent& Inventory = *Character.GetInventory();
		const TArray<FYosypItemStack>& Slots = Inventory.GetSlots();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			if (ItemId.IsNone() ? Slots[Index].IsEmpty() : (!Slots[Index].IsEmpty() && Slots[Index].ItemId == ItemId))
			{
				Inventory.SelectSlot(Index);
				break;
			}
		}
		IYosypInteractable::Execute_Interact(&Target, &Character);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypSaveTest, "BetterCallYosyp.Save.SaveAndLoad",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypSaveTest::RunTest(const FString& Parameters)
{


	UWorld* World = YosypSaveTest::FindGameWorld();
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	UYosypSaveSubsystem* Save = World ? UYosypSaveSubsystem::Get(World) : nullptr;
	UYosypOrderSubsystem* Orders = World ? UYosypOrderSubsystem::Get(World) : nullptr;
	UYosypReputationSubsystem* Reputation = World ? UYosypReputationSubsystem::Get(World) : nullptr;
	AYosypCharacter* Player = World ? Cast<AYosypCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	if (!TestNotNull(TEXT("Time (run in game or PIE)"), Time) || !TestNotNull(TEXT("Save subsystem"), Save)
		|| !TestNotNull(TEXT("Orders"), Orders) || !TestNotNull(TEXT("Reputation"), Reputation) || !TestNotNull(TEXT("Player"), Player))
	{
		return false;
	}
	const FString PlayerSlot = Save->GetSlotName();
	Save->SetSlotName(TEXT("AutomationTests")); // на випадок запуску без run-tests.sh
	Save->DeleteSave();
	TestFalse(TEXT("No save at start"), Save->HasSave());

	UYosypInventoryComponent& Inventory = *Player->GetInventory();
	UYosypWalletComponent& Wallet = *Player->GetWallet();
	UYosypHealthComponent& Health = *Player->GetHealth();
	const FTransform PlayerStart = Player->GetActorTransform();
	const float StartHour = Time->GetHour();
	const int32 StartReputation = Reputation->GetReputation();

	// --- Стан, який треба зберегти ---
	const FVector Base(60000.f, 60000.f, 100.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypStill* Still = World->SpawnActor<AYosypStill>(Base, FRotator::ZeroRotator, Params);
	AYosypFermenter* Fermenter = World->SpawnActor<AYosypFermenter>(Base + FVector(150.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Still"), Still) || !TestNotNull(TEXT("Fermenter"), Fermenter))
	{
		return false;
	}
	Inventory.Clear();
	Inventory.AddItem(TEXT("Sugar"), 2);
	Inventory.AddItem(TEXT("Yeast"), 1);
	YosypSaveTest::UseWith(*Player, *Fermenter, TEXT("Sugar"));
	YosypSaveTest::UseWith(*Player, *Fermenter, TEXT("Sugar"));
	YosypSaveTest::UseWith(*Player, *Fermenter, TEXT("Yeast"));
	YosypSaveTest::UseWith(*Player, *Fermenter, NAME_None);
	TestEqual(TEXT("Fermenting before save"), Fermenter->GetState(), EYosypFermenterState::Fermenting);

	Time->SetHour(9.5f);
	const int32 SavedDay = Time->GetDay();
	Player->SetActorLocation(Base + FVector(0.f, 400.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	const FVector SavedLocation = Player->GetActorLocation();
	Inventory.AddItem(TEXT("Samohon"), 4);
	Inventory.AddItem(TEXT("EmptyBottle"), 3);
	Wallet.RestoreState(321, 0, 0);
	Health.ApplyDamage(40, EYosypDamageSource::Client);
	const int32 SavedHealth = Health.GetHealth();
	Reputation->SetReputation(37);
	Orders->GenerateForDay();
	Orders->ExpireAll();
	const int32 OrderId = Orders->AddOrder(TEXT("Mykhailo"), TEXT("Samohon"), 9.f);
	const int32 SavedOrders = Orders->GetOrders().Num();
	const EYosypOrderState SavedOrderState = Orders->FindOrder(OrderId) ? Orders->FindOrder(OrderId)->State : EYosypOrderState::Failed;
	TestNotEqual(TEXT("Order alive before save"), SavedOrderState, EYosypOrderState::Failed);

	// --- Меню паузи: пауза, «Зберегти», продовжити ---
	Player->TogglePauseMenu();
	TestTrue(TEXT("Pause menu open"), Player->IsPauseMenuOpen());
	TestTrue(TEXT("Game paused"), World->IsPaused());
	Player->ChoosePauseOption(1);
	TestTrue(TEXT("Saved from pause menu"), Save->HasSave());
	Player->TogglePauseMenu();
	TestFalse(TEXT("Pause menu closed"), Player->IsPauseMenuOpen());
	TestFalse(TEXT("Game unpaused"), World->IsPaused());

	// --- Усе змінити ---
	Fermenter->FinishTimerNow();
	TestEqual(TEXT("Still took the batch"), Still->GetState(), EYosypStillState::Distilling);
	Time->SetHour(20.f);
	Player->SetActorLocation(Base + FVector(2000.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Inventory.Clear();
	Wallet.RestoreState(5, 0, 0);
	Health.RestoreFull();
	Reputation->SetReputation(90);
	Orders->ExpireAll();

	// --- Завантажити й перевірити ---
	TestTrue(TEXT("Load succeeded"), Save->LoadGame());
	TestEqual(TEXT("Day restored"), Time->GetDay(), SavedDay);
	TestTrue(TEXT("Hour restored"), FMath::IsNearlyEqual(Time->GetHour(), 9.5f, 0.01f));
	TestTrue(TEXT("Position restored"), Player->GetActorLocation().Equals(SavedLocation, 1.f));
	TestEqual(TEXT("Money restored"), Wallet.GetMoney(), 321);
	TestEqual(TEXT("Health restored"), Health.GetHealth(), SavedHealth);
	TestEqual(TEXT("Bottles restored"), Inventory.CountItem(TEXT("Samohon")), 4);
	TestEqual(TEXT("Empty bottles restored"), Inventory.CountItem(TEXT("EmptyBottle")), 3);
	TestEqual(TEXT("Reputation restored"), Reputation->GetReputation(), 37);
	TestEqual(TEXT("Orders restored"), Orders->GetOrders().Num(), SavedOrders);
	const FYosypOrder* Order = Orders->FindOrder(OrderId);
	TestTrue(TEXT("Order state restored (expired before load)"), Order && Order->State == SavedOrderState);
	TestEqual(TEXT("Fermenter fermenting again"), Fermenter->GetState(), EYosypFermenterState::Fermenting);
	TestEqual(TEXT("Still idle again"), Still->GetState(), EYosypStillState::Idle);
	Fermenter->FinishTimerNow();
	TestEqual(TEXT("Restored batch reaches the still"), Still->GetState(), EYosypStillState::Distilling);

	// --- Автозбереження на початку нового дня ---
	Save->DeleteSave();
	Time->EndDay(EYosypDayEndReason::Slept);
	TestFalse(TEXT("No save while the summary is shown"), Save->SaveGame());
	Time->StartNextDay();
	TestTrue(TEXT("Autosaved in the morning"), Save->HasSave());

	// Прибрати за собою.
	Save->DeleteSave();
	Save->SetSlotName(PlayerSlot);
	Fermenter->Destroy();
	Still->Destroy();
	Inventory.Clear();
	Reputation->SetReputation(StartReputation);
	Time->SetHour(StartHour);
	Player->SetActorTransform(PlayerStart, false, nullptr, ETeleportType::TeleportPhysics);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
