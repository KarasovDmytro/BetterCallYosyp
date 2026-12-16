// Автотест виробничого ланцюга F-01. Запуск у грі чи PIE: консоль → Automation RunTests BetterCallYosyp
// Без вікна: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Player/YosypCharacter.h"
#include "Production/YosypFermenter.h"
#include "Production/YosypStill.h"
#include "World/YosypTimeSubsystem.h"

namespace
{
	/** Ігровий світ (гра або PIE), у якому запущено тест. */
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

	int32 FindSlot(const UYosypInventoryComponent& Inventory, FName ItemId)
	{
		const TArray<FYosypItemStack>& Slots = Inventory.GetSlots();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			if (!Slots[Index].IsEmpty() && Slots[Index].ItemId == ItemId)
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** Взяти предмет у руку й натиснути E по обладнанню. */
	void UseHeld(AYosypCharacter& Character, AActor& Target, FName ItemId, int32 Times = 1)
	{
		UYosypInventoryComponent& Inventory = *Character.GetInventory();
		for (int32 Index = 0; Index < Times; ++Index)
		{
			Inventory.SelectSlot(FindSlot(Inventory, ItemId));
			IYosypInteractable::Execute_Interact(&Target, &Character);
		}
	}

	/** Вибрати порожній слот (руки вільні) і натиснути E. */
	void UseEmptyHanded(AYosypCharacter& Character, AActor& Target)
	{
		UYosypInventoryComponent& Inventory = *Character.GetInventory();
		const TArray<FYosypItemStack>& Slots = Inventory.GetSlots();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			if (Slots[Index].IsEmpty())
			{
				Inventory.SelectSlot(Index);
				break;
			}
		}
		IYosypInteractable::Execute_Interact(&Target, &Character);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypProductionChainTest, "BetterCallYosyp.Production.FullChain",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypProductionChainTest::RunTest(const FString& Parameters)
{
	UWorld* World = FindGameWorld();
	if (!TestNotNull(TEXT("Game world (run the test in game or PIE)"), World))
	{
		return false;
	}

	// Окремий куточок далеко від карти, щоб чан під'єднався саме до тестового апарата.
	const FVector Base(50000.f, 50000.f, 0.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypStill* Still = World->SpawnActor<AYosypStill>(Base, FRotator::ZeroRotator, Params);
	AYosypFermenter* Fermenter = World->SpawnActor<AYosypFermenter>(Base + FVector(150.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
	AYosypCharacter* Character = World->SpawnActor<AYosypCharacter>(Base + FVector(0.f, 300.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Still"), Still) || !TestNotNull(TEXT("Fermenter"), Fermenter) || !TestNotNull(TEXT("Character"), Character))
	{
		return false;
	}
	UYosypInventoryComponent& Inventory = *Character->GetInventory();

	// --- Невідома суміш: запуск неможливий, інгредієнти повертаються ---
	Inventory.AddItem(TEXT("Pepper"), 1);
	UseHeld(*Character, *Fermenter, TEXT("Pepper"));
	TestEqual(TEXT("Pepper loaded"), Fermenter->GetState(), EYosypFermenterState::Loaded);
	UseEmptyHanded(*Character, *Fermenter);
	TestEqual(TEXT("Unknown mix taken back"), Fermenter->GetState(), EYosypFermenterState::Empty);
	TestEqual(TEXT("Pepper returned"), Inventory.CountItem(TEXT("Pepper")), 1);

	// --- Перцівка: Sugar 2 + Yeast 1 + Pepper 1 ---
	Inventory.AddItem(TEXT("Sugar"), 2);
	Inventory.AddItem(TEXT("Yeast"), 1);
	Inventory.AddItem(TEXT("EmptyBottle"), 6);
	UseHeld(*Character, *Fermenter, TEXT("Sugar"), 2);
	UseHeld(*Character, *Fermenter, TEXT("Yeast"));
	UseHeld(*Character, *Fermenter, TEXT("Pepper"));
	TestEqual(TEXT("Ingredients consumed"), Inventory.CountItem(TEXT("Sugar")) + Inventory.CountItem(TEXT("Yeast")) + Inventory.CountItem(TEXT("Pepper")), 0);

	// Пляшка в руці не є інгредієнтом, тож E запускає бродіння.
	UseHeld(*Character, *Fermenter, TEXT("EmptyBottle"));
	TestEqual(TEXT("Fermenting"), Fermenter->GetState(), EYosypFermenterState::Fermenting);

	Fermenter->FinishTimerNow();
	TestEqual(TEXT("Fermenter empty after transfer"), Fermenter->GetState(), EYosypFermenterState::Empty);
	TestEqual(TEXT("Still distilling"), Still->GetState(), EYosypStillState::Distilling);

	Still->FinishTimerNow();
	TestEqual(TEXT("Still ready"), Still->GetState(), EYosypStillState::ReadyToBottle);

	UseEmptyHanded(*Character, *Still);
	TestEqual(TEXT("Bottled Pertsivka"), Inventory.CountItem(TEXT("Pertsivka")), 5);
	TestEqual(TEXT("Empty bottles left"), Inventory.CountItem(TEXT("EmptyBottle")), 1);
	TestEqual(TEXT("Still idle"), Still->GetState(), EYosypStillState::Idle);

	// --- За ніч усе доходить: поставили самогон бродити й лягли спати ---
	UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(World);
	if (TestNotNull(TEXT("Time subsystem"), Time))
	{
		Inventory.AddItem(TEXT("Sugar"), 2);
		Inventory.AddItem(TEXT("Yeast"), 1);
		UseHeld(*Character, *Fermenter, TEXT("Sugar"), 2);
		UseHeld(*Character, *Fermenter, TEXT("Yeast"));
		UseEmptyHanded(*Character, *Fermenter);
		TestEqual(TEXT("Samohon fermenting"), Fermenter->GetState(), EYosypFermenterState::Fermenting);

		Time->EndDay(EYosypDayEndReason::Slept);
		Time->StartNextDay();
		TestEqual(TEXT("Overnight: fermenter done"), Fermenter->GetState(), EYosypFermenterState::Empty);
		TestEqual(TEXT("Overnight: distilled, ready to bottle"), Still->GetState(), EYosypStillState::ReadyToBottle);
	}

	Character->Destroy();
	Fermenter->Destroy();
	Still->Destroy();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
