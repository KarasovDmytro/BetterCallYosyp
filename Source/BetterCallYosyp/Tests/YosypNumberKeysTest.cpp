// Автотест цифрових клавіш: слоти торби й торг. Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypCharacter.h"
#include "UObject/UnrealType.h"
#include "World/YosypTimeSubsystem.h"

namespace
{
	UWorld* FindNumberKeysTestWorld()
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypNumberKeysTest, "BetterCallYosyp.Input.NumberKeys",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypNumberKeysTest::RunTest(const FString& Parameters)
{
	UWorld* World = FindNumberKeysTestWorld();
	if (!TestNotNull(TEXT("Game world (run the test in game or PIE)"), World))
	{
		return false;
	}

	const FVector Base(-52000.f, 52000.f, 0.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypCharacter* Character = World->SpawnActor<AYosypCharacter>(Base + FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Character"), Character))
	{
		return false;
	}
	UYosypInventoryComponent& Inventory = *Character->GetInventory();
	const int32 NumSlots = Inventory.GetNumSlots();
	TestTrue(TEXT("At least three slots"), NumSlots >= 3);

	// --- Звичайна гра: цифра вибирає слот із тим самим номером ---
	Character->PressNumberKey(3);
	TestEqual(TEXT("Key 3 selects slot 3"), Inventory.GetSelectedIndex(), 2);
	Character->PressNumberKey(1);
	TestEqual(TEXT("Key 1 selects slot 1"), Inventory.GetSelectedIndex(), 0);
	Character->PressNumberKey(NumSlots);
	TestEqual(TEXT("Last key selects the last slot"), Inventory.GetSelectedIndex(), NumSlots - 1);
	if (NumSlots < 9)
	{
		Character->PressNumberKey(NumSlots + 1);
		TestEqual(TEXT("Key past the last slot changes nothing"), Inventory.GetSelectedIndex(), NumSlots - 1);
	}

	// --- Торг: 1–3 — ціна, слот у руці не міняється ---
	UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(World);
	UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(World);
	UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(World);
	UYosypBargainComponent* Bargain = Character->GetBargain();
	if (!TestNotNull(TEXT("Time"), Time) || !TestNotNull(TEXT("Orders"), Orders) || !TestNotNull(TEXT("Reputation"), Reputation)
		|| !TestNotNull(TEXT("Bargain"), Bargain))
	{
		Character->Destroy();
		return false;
	}
	const float StartHour = Time->GetHour();
	const int32 StartReputation = Reputation->GetReputation();
	Time->SetHour(8.f); // ранок: дід Михайло на місці
	Orders->GenerateForDay();
	Orders->ExpireAll(); // продаж «з рук», без замовлення
	Reputation->SetReputation(0);

	const FTransform ClientTransform(Base + FVector(0.f, 200.f, 0.f));
	AYosypClient* Client = World->SpawnActorDeferred<AYosypClient>(AYosypClient::StaticClass(), ClientTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (FNameProperty* Property = FindFProperty<FNameProperty>(AYosypClient::StaticClass(), TEXT("ClientId")))
	{
		Property->SetPropertyValue_InContainer(Client, TEXT("Mykhailo"));
	}
	Client->FinishSpawning(ClientTransform);

	Inventory.AddItem(TEXT("Pertsivka"), 1);
	int32 BottleSlot = INDEX_NONE;
	for (int32 Index = 0; Index < Inventory.GetSlots().Num(); ++Index)
	{
		if (Inventory.GetSlots()[Index].ItemId == TEXT("Pertsivka"))
		{
			BottleSlot = Index;
		}
	}
	TestTrue(TEXT("Bottle is in the bag"), BottleSlot != INDEX_NONE);
	Character->PressNumberKey(BottleSlot + 1);
	TestEqual(TEXT("Key picks the bottle slot"), Inventory.GetSelectedIndex(), BottleSlot);

	IYosypInteractable::Execute_Interact(Client, Character);
	TestTrue(TEXT("Bargain opened"), Bargain->IsOpen());
	Character->PressNumberKey(2);
	TestFalse(TEXT("Key 2 chose the fair price"), Bargain->IsOpen());
	TestEqual(TEXT("Bottle sold"), Inventory.CountItem(TEXT("Pertsivka")), 0);
	TestEqual(TEXT("Bargain key did not switch the slot"), Inventory.GetSelectedIndex(), BottleSlot);

	Time->SetHour(StartHour);
	Reputation->SetReputation(StartReputation);
	Client->Destroy();
	Character->Destroy();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
