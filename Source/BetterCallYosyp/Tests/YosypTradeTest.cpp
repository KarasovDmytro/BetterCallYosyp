// Автотест закупівлі й продажу. Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/YosypWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Orders/YosypClient.h"
#include "Player/YosypCharacter.h"
#include "UObject/UnrealType.h"
#include "World/YosypShopItem.h"
#include "World/YosypTimeSubsystem.h"

namespace
{
	UWorld* FindTradeTestWorld()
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

	/** Задати FName-властивість, як це робить дизайнер у Details (поля захищені). */
	void SetNameProperty(UObject* Object, const TCHAR* PropertyName, FName Value)
	{
		if (FNameProperty* Property = FindFProperty<FNameProperty>(Object->GetClass(), PropertyName))
		{
			Property->SetPropertyValue_InContainer(Object, Value);
		}
	}

	/** Спавн із властивостями, заданими до BeginPlay. */
	template <typename T>
	T* SpawnWithId(UWorld* World, const FVector& Location, const TCHAR* PropertyName, FName Id)
	{
		const FTransform Transform(Location);
		T* Actor = World->SpawnActorDeferred<T>(T::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		SetNameProperty(Actor, PropertyName, Id);
		Actor->FinishSpawning(Transform);
		return Actor;
	}

	void SelectItem(UYosypInventoryComponent& Inventory, FName ItemId)
	{
		const TArray<FYosypItemStack>& Slots = Inventory.GetSlots();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			if (!Slots[Index].IsEmpty() && Slots[Index].ItemId == ItemId)
			{
				Inventory.SelectSlot(Index);
				return;
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypTradeTest, "BetterCallYosyp.Economy.BuyAndSell",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypTradeTest::RunTest(const FString& Parameters)
{
	UWorld* World = FindTradeTestWorld();
	if (!TestNotNull(TEXT("Game world (run the test in game or PIE)"), World))
	{
		return false;
	}

	const FVector Base(-50000.f, 50000.f, 0.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypCharacter* Character = World->SpawnActor<AYosypCharacter>(Base + FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AYosypShopItem* SugarShop = SpawnWithId<AYosypShopItem>(World, Base + FVector(100.f, 0.f, 0.f), TEXT("ItemId"), TEXT("Sugar"));
	AYosypClient* Poor = SpawnWithId<AYosypClient>(World, Base + FVector(0.f, 200.f, 0.f), TEXT("ClientId"), TEXT("Mykhailo"));
	AYosypClient* Rich = SpawnWithId<AYosypClient>(World, Base + FVector(0.f, 400.f, 0.f), TEXT("ClientId"), TEXT("Arkadiy"));
	if (!TestNotNull(TEXT("Character"), Character) || !TestNotNull(TEXT("Shop"), SugarShop) || !TestNotNull(TEXT("Clients"), Poor))
	{
		return false;
	}
	UYosypInventoryComponent& Inventory = *Character->GetInventory();
	UYosypWalletComponent& Wallet = *Character->GetWallet();
	UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(World);
	if (!TestNotNull(TEXT("Time subsystem"), Time))
	{
		return false;
	}
	const float StartHour = Time->GetHour();
	Time->SetHour(8.f); // ранок: дід Михайло на місці

	// --- Закупівля ---
	const int32 SugarPrice = SugarShop->GetPrice();
	TestTrue(TEXT("Sugar has a price"), SugarPrice > 0);
	IYosypInteractable::Execute_Interact(SugarShop, Character);
	TestEqual(TEXT("Cannot buy without money"), Inventory.CountItem(TEXT("Sugar")), 0);

	Wallet.AddMoney(SugarPrice * 2);
	IYosypInteractable::Execute_Interact(SugarShop, Character);
	IYosypInteractable::Execute_Interact(SugarShop, Character);
	IYosypInteractable::Execute_Interact(SugarShop, Character);
	TestEqual(TEXT("Bought exactly two"), Inventory.CountItem(TEXT("Sugar")), 2);
	TestEqual(TEXT("Money spent"), Wallet.GetMoney(), 0);

	// --- Продаж: платять базову ціну, але не більше бюджету ---
	Inventory.AddItem(TEXT("Pertsivka"), 3);
	SelectItem(Inventory, TEXT("Sugar"));
	IYosypInteractable::Execute_Interact(Poor, Character);
	TestEqual(TEXT("Ingredient is not sold"), Wallet.GetMoney(), 0);

	SelectItem(Inventory, TEXT("Pertsivka"));
	const int32 PoorOffer = Poor->GetOfferFor(TEXT("Pertsivka"));
	const int32 RichOffer = Rich->GetOfferFor(TEXT("Pertsivka"));
	TestTrue(TEXT("Low budget pays less than high budget"), PoorOffer > 0 && PoorOffer < RichOffer);

	IYosypInteractable::Execute_Interact(Poor, Character);
	TestEqual(TEXT("Poor client paid"), Wallet.GetMoney(), PoorOffer);
	TestFalse(TEXT("Poor client on cooldown"), Poor->IsReadyToBuy());

	IYosypInteractable::Execute_Interact(Poor, Character);
	TestEqual(TEXT("No second sale during cooldown"), Inventory.CountItem(TEXT("Pertsivka")), 2);

	// Аркадій буває лише вночі.
	IYosypInteractable::Execute_Interact(Rich, Character);
	TestEqual(TEXT("Night client absent in the morning"), Wallet.GetMoney(), PoorOffer);
	Time->SetHour(23.f);
	TestTrue(TEXT("Night client present at 23:00"), Rich->IsPresent());
	TestFalse(TEXT("Morning client gone at 23:00"), Poor->IsPresent());
	IYosypInteractable::Execute_Interact(Rich, Character);
	TestEqual(TEXT("Rich client paid"), Wallet.GetMoney(), PoorOffer + RichOffer);
	Time->SetHour(StartHour);
	TestEqual(TEXT("Bottles left"), Inventory.CountItem(TEXT("Pertsivka")), 1);

	Character->Destroy();
	SugarShop->Destroy();
	Poor->Destroy();
	Rich->Destroy();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
