// Автотест закупівлі й продажу. Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/YosypWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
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
	AYosypClient* Rich = SpawnWithId<AYosypClient>(World, Base + FVector(0.f, -200.f, 0.f), TEXT("ClientId"), TEXT("Arkadiy"));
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

	// --- Продаж «з рук» через торг: ціни обмежені бюджетом, без замовлення ---
	UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(World);
	UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(World);
	UYosypBargainComponent* Bargain = Character->GetBargain();
	if (!TestNotNull(TEXT("Reputation"), Reputation) || !TestNotNull(TEXT("Orders"), Orders) || !TestNotNull(TEXT("Bargain"), Bargain))
	{
		return false;
	}
	const int32 StartReputation = Reputation->GetReputation();
	Orders->GenerateForDay();
	Orders->ExpireAll(); // жодних замовлень: перевіряємо продаж «з рук»
	Reputation->SetReputation(0);

	Inventory.AddItem(TEXT("Pertsivka"), 3);
	SelectItem(Inventory, TEXT("Sugar"));
	IYosypInteractable::Execute_Interact(Poor, Character);
	TestFalse(TEXT("Ingredient cannot be offered"), Bargain->IsOpen());

	SelectItem(Inventory, TEXT("Pertsivka"));
	const FYosypBargainOffer PoorOffer = UYosypBargainComponent::MakeOffer(TEXT("Mykhailo"), TEXT("Pertsivka"), 0);
	const FYosypBargainOffer RichOffer = UYosypBargainComponent::MakeOffer(TEXT("Arkadiy"), TEXT("Pertsivka"), 0);
	TestTrue(TEXT("Low budget pays less than high budget"), PoorOffer.FairPrice > 0 && PoorOffer.FairPrice < RichOffer.FairPrice);
	TestFalse(TEXT("Poor client cannot pay a greedy price"), PoorOffer.CanBeGreedy());
	TestTrue(TEXT("Rich client can pay a greedy price"), RichOffer.CanBeGreedy());
	TestTrue(TEXT("Neighborly <= fair < greedy"), RichOffer.NeighborlyPrice <= RichOffer.FairPrice && RichOffer.FairPrice < RichOffer.GreedyPrice);
	TestTrue(TEXT("Reputation raises the greedy chance"),
		UYosypBargainComponent::MakeOffer(TEXT("Arkadiy"), TEXT("Pertsivka"), 80).GreedyChance > RichOffer.GreedyChance);

	IYosypInteractable::Execute_Interact(Poor, Character);
	TestTrue(TEXT("Bargain opened"), Bargain->IsOpen());
	TestFalse(TEXT("Direct sale is not an order"), Bargain->IsForOrder());
	TestEqual(TEXT("Greedy unavailable for poor client"), Bargain->Choose(EYosypBargainOption::Greedy, 0.f), EYosypBargainResult::None);
	TestEqual(TEXT("Fair price accepted"), Bargain->Choose(EYosypBargainOption::Fair), EYosypBargainResult::Accepted);
	TestEqual(TEXT("Poor client paid"), Wallet.GetMoney(), PoorOffer.FairPrice);
	TestFalse(TEXT("Poor client on cooldown"), Poor->IsReadyToBuy());
	TestEqual(TEXT("Direct sale does not change reputation"), Reputation->GetReputation(), 0);

	IYosypInteractable::Execute_Interact(Poor, Character);
	TestFalse(TEXT("No second sale during cooldown"), Bargain->IsOpen());

	// Аркадій буває лише вночі і знає лише Йосипа з репутацією.
	Time->SetHour(23.f);
	TestTrue(TEXT("Night client present at 23:00"), Rich->IsPresent());
	TestFalse(TEXT("Morning client gone at 23:00"), Poor->IsPresent());
	IYosypInteractable::Execute_Interact(Rich, Character);
	TestFalse(TEXT("Locked client does not trade"), Bargain->IsOpen());
	Reputation->SetReputation(Rich->GetMinReputation());
	TestTrue(TEXT("Client unlocked by reputation"), Rich->IsUnlocked());

	const int32 BeforeGreedy = Wallet.GetMoney();
	IYosypInteractable::Execute_Interact(Rich, Character);
	TestEqual(TEXT("Greedy refused on a bad roll"), Bargain->Choose(EYosypBargainOption::Greedy, 0.99f), EYosypBargainResult::Refused);
	TestEqual(TEXT("Refusal pays nothing"), Wallet.GetMoney(), BeforeGreedy);
	TestEqual(TEXT("Refusal keeps the bottle"), Inventory.CountItem(TEXT("Pertsivka")), 2);
	TestFalse(TEXT("Refused client on cooldown"), Rich->IsReadyToBuy());

	Rich->ResetCooldown();
	IYosypInteractable::Execute_Interact(Rich, Character);
	const int32 GreedyPrice = Bargain->GetOffer().GreedyPrice;
	TestEqual(TEXT("Greedy accepted on a good roll"), Bargain->Choose(EYosypBargainOption::Greedy, 0.f), EYosypBargainResult::Accepted);
	TestEqual(TEXT("Rich client paid the greedy price"), Wallet.GetMoney(), BeforeGreedy + GreedyPrice);
	Time->SetHour(StartHour);
	TestEqual(TEXT("Bottles left"), Inventory.CountItem(TEXT("Pertsivka")), 1);
	Reputation->SetReputation(StartReputation);

	Character->Destroy();
	SugarShop->Destroy();
	Poor->Destroy();
	Rich->Destroy();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
