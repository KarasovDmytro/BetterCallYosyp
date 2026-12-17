// Автотест замовлень, доставки й репутації (F-03, F-04). Запуск: ./scripts/run-tests.sh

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
#include "World/YosypTimeSubsystem.h"
#include "Core/YosypDataLibrary.h"

namespace YosypOrderTest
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

	AYosypClient* SpawnClient(UWorld* World, const FVector& Location, FName ClientId)
	{
		const FTransform Transform(Location);
		AYosypClient* Client = World->SpawnActorDeferred<AYosypClient>(AYosypClient::StaticClass(), Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (FNameProperty* Property = FindFProperty<FNameProperty>(AYosypClient::StaticClass(), TEXT("ClientId")))
		{
			Property->SetPropertyValue_InContainer(Client, ClientId);
		}
		Client->FinishSpawning(Transform);
		return Client;
	}

	/** Дати одну пляшку й узяти її в руку. */
	void HoldOne(UYosypInventoryComponent& Inventory, FName ItemId)
	{
		Inventory.AddItem(ItemId, 1);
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

	int32 Rep(FName Key)
	{
		return FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(Key, 0.f));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypOrderTest, "BetterCallYosyp.Orders.DeliveryAndReputation",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypOrderTest::RunTest(const FString& Parameters)
{
	using namespace YosypOrderTest;

	UWorld* World = FindGameWorld();
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	UYosypOrderSubsystem* Orders = World ? UYosypOrderSubsystem::Get(World) : nullptr;
	UYosypReputationSubsystem* Reputation = World ? UYosypReputationSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Time (run the test in game or PIE)"), Time) || !TestNotNull(TEXT("Orders"), Orders)
		|| !TestNotNull(TEXT("Reputation"), Reputation))
	{
		return false;
	}

	const FVector Base(-60000.f, 60000.f, 0.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypCharacter* Character = World->SpawnActor<AYosypCharacter>(Base + FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Params);
	AYosypClient* Mykhailo = SpawnClient(World, Base + FVector(150.f, 0.f, 0.f), TEXT("Mykhailo")); // ранок, бюджет низький
	AYosypClient* Halyna = SpawnClient(World, Base + FVector(-150.f, 0.f, 0.f), TEXT("Halyna"));    // день, бюджет середній
	if (!TestNotNull(TEXT("Character"), Character) || !TestNotNull(TEXT("Clients"), Halyna))
	{
		return false;
	}
	UYosypInventoryComponent& Inventory = *Character->GetInventory();
	UYosypWalletComponent& Wallet = *Character->GetWallet();
	UYosypBargainComponent& Bargain = *Character->GetBargain();

	const float StartHour = Time->GetHour();
	const int32 StartReputation = Reputation->GetReputation();
	Orders->GenerateForDay();
	Orders->ExpireAll(); // прибрати замовлення, що згенерувалися на старті рівня
	const int32 CompletedBefore = Orders->GetCompletedToday();
	const int32 FailedBefore = Orders->GetFailedToday();
	auto StateOf = [Orders](int32 Id)
	{
		const FYosypOrder* Order = Orders->FindOrder(Id);
		return Order ? Order->State : EYosypOrderState::Waiting;
	};
	int32 Expected = 20;
	Reputation->SetReputation(Expected);

	// 1. Вчасно, улюблений напій, ціна по-сусідськи.
	Time->SetHour(6.5f);
	const int32 FirstId = Orders->AddOrder(TEXT("Mykhailo"), TEXT("VodkaWithSalo"));
	TestTrue(TEXT("Order created"), FirstId != INDEX_NONE);
	TestNotNull(TEXT("Order arrived on the phone"), Orders->FindActiveOrder(TEXT("Mykhailo")));
	TestEqual(TEXT("Second order for the same client rejected"), Orders->AddOrder(TEXT("Mykhailo")), static_cast<int32>(INDEX_NONE));

	Time->SetHour(7.f);
	HoldOne(Inventory, TEXT("VodkaWithSalo"));
	IYosypInteractable::Execute_Interact(Mykhailo, Character);
	TestTrue(TEXT("Delivery opens the bargain"), Bargain.IsOpen() && Bargain.IsForOrder() && !Bargain.IsWrongDrink());
	const int32 Neighborly = Bargain.GetOffer().NeighborlyPrice;
	const int32 MoneyBefore = Wallet.GetMoney();
	TestEqual(TEXT("Delivered"), Bargain.Choose(EYosypBargainOption::Neighborly), EYosypBargainResult::Accepted);
	Expected += Rep(TEXT("RepOrderOnTime")) + Rep(TEXT("RepFavoriteBonus")) + Rep(TEXT("RepNeighborly"));
	TestEqual(TEXT("On time + favorite + neighborly"), Reputation->GetReputation(), Expected);
	TestEqual(TEXT("Paid the neighborly price"), Wallet.GetMoney(), MoneyBefore + Neighborly);
	TestEqual(TEXT("Order completed"), StateOf(FirstId), EYosypOrderState::Completed);
	TestTrue(TEXT("Delivery does not put the client on cooldown"), Mykhailo->IsReadyToBuy());

	// 2. Не той напій — репутація падає сильніше.
	Orders->AddOrder(TEXT("Mykhailo"), TEXT("Samohon"));
	HoldOne(Inventory, TEXT("Pertsivka"));
	IYosypInteractable::Execute_Interact(Mykhailo, Character);
	TestTrue(TEXT("Wrong drink detected"), Bargain.IsWrongDrink());
	TestEqual(TEXT("Greedy unavailable within a low budget"), Bargain.Choose(EYosypBargainOption::Greedy, 0.f), EYosypBargainResult::None);
	TestEqual(TEXT("Wrong drink still sold"), Bargain.Choose(EYosypBargainOption::Fair), EYosypBargainResult::Accepted);
	Expected += Rep(TEXT("RepWrongDrink"));
	TestEqual(TEXT("Wrong drink penalty"), Reputation->GetReputation(), Expected);
	Mykhailo->StopFireSequence(); // анімований Михайло від перцівки тікає палаючи — тут перевіряємо лише замовлення

	// 3. Запізнення: доставлено, але репутація трохи падає.
	Time->SetHour(6.5f);
	const int32 LateId = Orders->AddOrder(TEXT("Mykhailo"), TEXT("Samohon"));
	Time->SetHour(10.f);
	const FYosypOrder* LateOrder = Orders->FindOrder(LateId);
	TestTrue(TEXT("Late at 10:00"), LateOrder && !Orders->IsOnTime(*LateOrder));
	HoldOne(Inventory, TEXT("Samohon"));
	IYosypInteractable::Execute_Interact(Mykhailo, Character);
	TestEqual(TEXT("Late delivery accepted"), Bargain.Choose(EYosypBargainOption::Fair), EYosypBargainResult::Accepted);
	Expected += Rep(TEXT("RepOrderLate"));
	TestEqual(TEXT("Late penalty"), Reputation->GetReputation(), Expected);

	// 4. Завищена ціна, відмова — замовлення зірвано.
	Time->SetHour(12.f);
	const int32 GreedyId = Orders->AddOrder(TEXT("Halyna"), TEXT("Samohon"));
	HoldOne(Inventory, TEXT("Samohon"));
	IYosypInteractable::Execute_Interact(Halyna, Character);
	TestTrue(TEXT("Bargain with Halyna opened"), Bargain.IsOpen());
	TestTrue(TEXT("Medium budget allows a greedy price"), Bargain.GetOffer().CanBeGreedy());
	TestEqual(TEXT("Greedy refused"), Bargain.Choose(EYosypBargainOption::Greedy, 0.99f), EYosypBargainResult::Refused);
	Expected += Rep(TEXT("RepGreedyFail"));
	TestEqual(TEXT("Greedy refusal penalty"), Reputation->GetReputation(), Expected);
	TestEqual(TEXT("Refused order failed"), StateOf(GreedyId), EYosypOrderState::Failed);
	TestEqual(TEXT("Bottle kept after refusal"), Inventory.CountItem(TEXT("Samohon")), 1);

	// 5. Клієнт пішов додому, не дочекавшись.
	const int32 MissedId = Orders->AddOrder(TEXT("Halyna"), TEXT("Samohon"));
	Time->SetHour(17.5f);
	Orders->Tick(0.f);
	Expected += Rep(TEXT("RepOrderMissed"));
	TestEqual(TEXT("Missed order failed"), StateOf(MissedId), EYosypOrderState::Failed);
	TestEqual(TEXT("Missed order penalty"), Reputation->GetReputation(), Expected);
	TestEqual(TEXT("Counted completed"), Orders->GetCompletedToday() - CompletedBefore, 3);
	TestEqual(TEXT("Counted failed"), Orders->GetFailedToday() - FailedBefore, 2);

	// 6. Репутація відкриває клієнтів.
	AYosypClient* Arkadiy = SpawnClient(World, Base + FVector(0.f, 150.f, 0.f), TEXT("Arkadiy"));
	Reputation->SetReputation(0);
	TestFalse(TEXT("Arkadiy locked at 0"), Arkadiy->IsUnlocked());
	Reputation->SetReputation(Arkadiy->GetMinReputation());
	TestTrue(TEXT("Arkadiy unlocked"), Arkadiy->IsUnlocked());
	Reputation->SetReputation(Reputation->GetMaxReputation() + 50);
	TestEqual(TEXT("Reputation capped"), Reputation->GetReputation(), Reputation->GetMaxReputation());

	Time->SetHour(StartHour);
	Reputation->SetReputation(StartReputation);
	Character->Destroy();
	Mykhailo->Destroy();
	Halyna->Destroy();
	Arkadiy->Destroy();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
