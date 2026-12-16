// Автотест пролога-навчання (F-08). Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Economy/YosypWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Player/YosypCharacter.h"
#include "Player/YosypPlacementComponent.h"
#include "Production/YosypEquipmentBase.h"
#include "Production/YosypFermenter.h"
#include "Production/YosypStill.h"
#include "Save/YosypSaveSubsystem.h"
#include "World/YosypBed.h"
#include "World/YosypItemPickup.h"
#include "World/YosypMoldPatch.h"
#include "World/YosypPrologueSubsystem.h"
#include "World/YosypPropertySubsystem.h"
#include "World/YosypShopItem.h"
#include "World/YosypTimeSubsystem.h"

namespace YosypPrologueTest
{
	UWorld* GetPrologueWorld()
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

	/** Взяти предмет у руку (NAME_None — порожні руки) і натиснути E по цілі. */
	void PressE(AYosypCharacter& Character, AActor* Target, FName ItemId, int32 Times = 1)
	{
		UYosypInventoryComponent& Inventory = *Character.GetInventory();
		for (int32 Time = 0; Time < Times && Target; ++Time)
		{
			const TArray<FYosypItemStack>& Slots = Inventory.GetSlots();
			for (int32 Index = 0; Index < Slots.Num(); ++Index)
			{
				if (ItemId.IsNone() ? Slots[Index].IsEmpty() : (!Slots[Index].IsEmpty() && Slots[Index].ItemId == ItemId))
				{
					Inventory.SelectSlot(Index);
					break;
				}
			}
			IYosypInteractable::Execute_Interact(Target, &Character);
		}
	}

	template <typename T, typename P>
	T* FindActor(UWorld* World, P Predicate)
	{
		for (TActorIterator<T> It(World); It; ++It)
		{
			if (IsValid(*It) && Predicate(**It))
			{
				return *It;
			}
		}
		return nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypPrologueTest, "BetterCallYosyp.Prologue.WalkthroughAndSkip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypPrologueTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypPrologueTest::GetPrologueWorld();
	UYosypPrologueSubsystem* Prologue = World ? UYosypPrologueSubsystem::Get(World) : nullptr;
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	UYosypOrderSubsystem* Orders = World ? UYosypOrderSubsystem::Get(World) : nullptr;
	UYosypSaveSubsystem* Save = World ? UYosypSaveSubsystem::Get(World) : nullptr;
	AYosypCharacter* Player = World ? Cast<AYosypCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	if (!TestNotNull(TEXT("Prologue (run in game or PIE)"), Prologue) || !TestNotNull(TEXT("Time"), Time)
		|| !TestNotNull(TEXT("Orders"), Orders) || !TestNotNull(TEXT("Save"), Save) || !TestNotNull(TEXT("Player"), Player))
	{
		return false;
	}
	TestEqual(TEXT("Tests start without the prologue (-NoYosypPrologue)"), Prologue->GetStep(), EYosypPrologueStep::None);

	UYosypInventoryComponent& Inventory = *Player->GetInventory();
	UYosypWalletComponent& Wallet = *Player->GetWallet();
	AYosypStill* Still = YosypPrologueTest::FindActor<AYosypStill>(World, [](const AYosypStill& S) { return !S.IsPlacedByPlayer(); });
	AYosypFermenter* Fermenter = YosypPrologueTest::FindActor<AYosypFermenter>(World, [](const AYosypFermenter& F) { return !F.IsPlacedByPlayer(); });
	AYosypClient* Mykhailo = YosypPrologueTest::FindActor<AYosypClient>(World, [](const AYosypClient& C) { return C.GetClientId() == TEXT("Mykhailo"); });
	AYosypShopItem* Stall = YosypPrologueTest::FindActor<AYosypShopItem>(World, [](const AYosypShopItem& S) { return S.IsMarketStall(); });
	AYosypShopItem* Bottles = YosypPrologueTest::FindActor<AYosypShopItem>(World, [](const AYosypShopItem& S) { return S.GetItemId() == TEXT("EmptyBottle"); });
	AYosypBed* Bed = YosypPrologueTest::FindActor<AYosypBed>(World, [](const AYosypBed&) { return true; });
	// Чан з карти може бути відсутній: коли на карті є зона халупи, пролог видає його коробкою (крок 4).
	if (!TestNotNull(TEXT("Shack still"), Still) || !TestNotNull(TEXT("Mykhailo"), Mykhailo)
		|| !TestNotNull(TEXT("Paraska's stall"), Stall) || !TestNotNull(TEXT("Bottle shop"), Bottles))
	{
		return false;
	}
	Time->SetHour(7.f);
	Orders->ExpireAll();
	Mykhailo->ResetCooldown();
	const FVector PlayerStart = Player->GetActorLocation();

	// --- 1. Виселення: стартовий набір, картки ---
	Prologue->Begin();
	TestEqual(TEXT("Intro"), Prologue->GetStep(), EYosypPrologueStep::Intro);
	TestTrue(TEXT("Restrictions on"), UYosypPrologueSubsystem::IsRunning(World));
	TestEqual(TEXT("Parents gave 2 sacks of sugar"), Inventory.CountItem(TEXT("Sugar")), 2);
	TestEqual(TEXT("And a pillow"), Inventory.CountItem(TEXT("Pillow")), 1);
	TestEqual(TEXT("No money"), Wallet.GetMoney(), 0);
	TestTrue(TEXT("Rusty still is broken"), Still->IsBroken());
	for (int32 Card = 0; Card < Prologue->GetIntroCardCount(); ++Card)
	{
		Prologue->AdvanceIntro();
	}
	TestEqual(TEXT("Cards done"), Prologue->GetStep(), EYosypPrologueStep::GoToShack);

	// Обмеження: годинник стоїть, спати не можна, Параска поки нічого не продає, Михайло ще не торгує.
	const float Hour = Time->GetHour();
	Time->Tick(5.f);
	TestEqual(TEXT("Clock frozen"), Time->GetHour(), Hour);
	if (Bed)
	{
		TestFalse(TEXT("No sleeping in the prologue"), Bed->IsUsable());
	}
	TestFalse(TEXT("Only bottles are for sale"), Prologue->IsPurchaseAllowed(TEXT("Sugar")));
	TestTrue(TEXT("Bottles are for sale"), Prologue->IsPurchaseAllowed(TEXT("EmptyBottle")));
	TestFalse(TEXT("No trading before the order"), Prologue->IsTradeAllowed(TEXT("Mykhailo")));

	// --- 2–3. Халупа, змійовик і дріжджі, ремонт ---
	Player->SetActorLocation(Still->GetActorLocation() + FVector(-200.f, 0.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	Prologue->Evaluate();
	TestEqual(TEXT("Arrived: find supplies"), Prologue->GetStep(), EYosypPrologueStep::FindSupplies);
	int32 Pickups = 0;
	for (TActorIterator<AYosypItemPickup> It(World); It; ++It)
	{
		if (It->GetItemId() == UYosypPrologueSubsystem::CoilId)
		{
			++Pickups;
			IYosypInteractable::Execute_Interact(*It, Player);
		}
	}
	TestEqual(TEXT("Coil lies in the shack"), Pickups, 1);
	AYosypMoldPatch* Mold = Prologue->GetMoldPatch();
	if (TestNotNull(TEXT("Mold grows on the wall"), Mold))
	{
		IYosypInteractable::Execute_Interact(Mold, Player);
		TestTrue(TEXT("Scraped"), Mold->IsScraped());
		TestFalse(TEXT("Scraped only once"), IYosypInteractable::Execute_CanInteract(Mold, Player));
	}
	TestEqual(TEXT("Yeast from the wall"), Inventory.CountItem(TEXT("Yeast")), 1);
	TestFalse(TEXT("A joke on screen"), Prologue->GetMessage().IsEmpty());
	Prologue->Evaluate();
	TestEqual(TEXT("Found: repair"), Prologue->GetStep(), EYosypPrologueStep::RepairStill);
	TestFalse(TEXT("Broken still takes no batch"), Still->CanAcceptBatch());
	YosypPrologueTest::PressE(*Player, Still, UYosypPrologueSubsystem::CoilId);
	TestFalse(TEXT("Repaired"), Still->IsBroken());
	TestEqual(TEXT("Coil used"), Inventory.CountItem(UYosypPrologueSubsystem::CoilId), 0);

	// --- 4–5. Чан (поставити за сіткою в халупі, якщо на карті є зона Shack) і бродіння ---
	Prologue->Evaluate();
	AYosypFermenter* PlacedFermenter = nullptr;
	if (Prologue->GetStep() == EYosypPrologueStep::PlaceFermenter)
	{
		TestEqual(TEXT("Starter fermenter kit in inventory"), Inventory.CountItem(TEXT("FermenterWood")), 1);
		const TArray<FYosypItemStack>& Slots = Inventory.GetSlots();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			if (!Slots[Index].IsEmpty() && Slots[Index].ItemId == TEXT("FermenterWood"))
			{
				Inventory.SelectSlot(Index);
				break;
			}
		}
		UYosypPlacementComponent* Placement = Player->GetPlacement();
		if (TestNotNull(TEXT("Placement component"), Placement))
		{
			Placement->EvaluateAt(Still->GetActorLocation() + FVector(0.f, 250.f, 0.f));
			PlacedFermenter = Cast<AYosypFermenter>(Placement->TryPlace());
		}
		if (!TestNotNull(TEXT("Placed starter fermenter"), PlacedFermenter))
		{
			return false;
		}
		Fermenter = PlacedFermenter;
		Prologue->Evaluate();
	}
	TestEqual(TEXT("Load the fermenter"), Prologue->GetStep(), EYosypPrologueStep::LoadFermenter);
	if (!TestNotNull(TEXT("Fermenter to load"), Fermenter))
	{
		return false;
	}
	YosypPrologueTest::PressE(*Player, Fermenter, TEXT("Sugar"), 2);
	YosypPrologueTest::PressE(*Player, Fermenter, TEXT("Yeast"));
	YosypPrologueTest::PressE(*Player, Fermenter, NAME_None);
	TestEqual(TEXT("Fermenting"), Fermenter->GetState(), EYosypFermenterState::Fermenting);
	Prologue->Evaluate();
	TestEqual(TEXT("Sell the pillow"), Prologue->GetStep(), EYosypPrologueStep::SellPillow);

	// --- 6. Подушка бабі Парасці, пляшки ---
	YosypPrologueTest::PressE(*Player, Stall, NAME_None);
	TestEqual(TEXT("Paraska sells nothing yet"), Wallet.GetMoney(), 0);
	YosypPrologueTest::PressE(*Player, Stall, TEXT("Pillow"));
	TestEqual(TEXT("Pillow sold"), Wallet.GetMoney(), UYosypPrologueSubsystem::GetPillowPrice());
	Prologue->Evaluate();
	TestEqual(TEXT("Buy bottles"), Prologue->GetStep(), EYosypPrologueStep::BuyBottles);
	YosypPrologueTest::PressE(*Player, Bottles, NAME_None, 5);
	TestEqual(TEXT("Bought 5 bottles"), Inventory.CountItem(TEXT("EmptyBottle")), 5);

	// Збереження посеред прологу: крок відновлюється.
	TestTrue(TEXT("Saved mid-prologue"), Save->SaveGame());
	Prologue->RestoreState(EYosypPrologueStep::Done);
	TestTrue(TEXT("Loaded"), Save->LoadGame());
	TestEqual(TEXT("Step restored"), Prologue->GetStep(), EYosypPrologueStep::BuyBottles);
	if (PlacedFermenter)
	{
		PlacedFermenter = YosypPrologueTest::FindActor<AYosypFermenter>(World, [](const AYosypFermenter& F)
		{
			return F.IsPlacedByPlayer();
		});
		if (!TestNotNull(TEXT("Placed fermenter respawned after load"), PlacedFermenter))
		{
			return false;
		}
		Fermenter = PlacedFermenter;
	}
	Save->DeleteSave();

	// --- 7. Перегін і розлив ---
	Prologue->Evaluate();
	TestEqual(TEXT("Wait and bottle"), Prologue->GetStep(), EYosypPrologueStep::Bottle);
	Fermenter->FinishTimerNow();
	Still->FinishTimerNow();
	YosypPrologueTest::PressE(*Player, Still, NAME_None);
	TestEqual(TEXT("Bottled the samohon"), Inventory.CountItem(TEXT("Samohon")), 5);

	// --- 8–9. Замовлення діда Михайла й торг (навіть якщо чит переставив годинник за межі ранку) ---
	Time->SetHour(12.f);
	Prologue->Evaluate();
	Prologue->Evaluate();
	int32 MykhailoOrders = 0;
	for (const FYosypOrder& Any : Orders->GetVisibleOrders())
	{
		MykhailoOrders += Any.IsActive() && Any.ClientId == TEXT("Mykhailo") && Any.Product == TEXT("Samohon") ? 1 : 0;
	}
	TestEqual(TEXT("Exactly one prologue order"), MykhailoOrders, 1);
	TestEqual(TEXT("Deliver"), Prologue->GetStep(), EYosypPrologueStep::Deliver);
	const FYosypOrder* Order = Orders->FindActiveOrder(TEXT("Mykhailo"));
	TestTrue(TEXT("Mykhailo ordered samohon"), Order && Order->Product == TEXT("Samohon"));
	TestTrue(TEXT("Trading with Mykhailo allowed"), Prologue->IsTradeAllowed(TEXT("Mykhailo")));
	TestFalse(TEXT("Others still wait"), Prologue->IsTradeAllowed(TEXT("Arkadiy")));
	YosypPrologueTest::PressE(*Player, Mykhailo, TEXT("Samohon"));
	UYosypBargainComponent& Bargain = *Player->GetBargain();
	TestTrue(TEXT("Bargain opened"), Bargain.IsOpen() && Bargain.IsForOrder());
	TestTrue(TEXT("Scripted order is on time at noon"), Order && Orders->IsOnTime(*Order));
	TestEqual(TEXT("Deal"), Bargain.Choose(EYosypBargainOption::Neighborly), EYosypBargainResult::Accepted);
	Prologue->Evaluate();
	TestEqual(TEXT("Finale"), Prologue->GetStep(), EYosypPrologueStep::Finale);

	// --- 10. Кінець навчання ---
	Prologue->FinishFinaleNow();
	Prologue->Evaluate();
	TestEqual(TEXT("Done"), Prologue->GetStep(), EYosypPrologueStep::Done);
	TestFalse(TEXT("Restrictions off"), UYosypPrologueSubsystem::IsRunning(World));
	Time->Tick(1.f);
	TestTrue(TEXT("Clock runs again"), Time->GetHour() > Hour);

	// --- Пропуск ---
	Prologue->Begin();
	TestTrue(TEXT("Broken again"), Still->IsBroken());
	Prologue->Skip();
	TestEqual(TEXT("Skipped"), Prologue->GetStep(), EYosypPrologueStep::Done);
	TestFalse(TEXT("Skip repairs the still"), Still->IsBroken());
	TestEqual(TEXT("Skip sells the pillow"), Wallet.GetMoney(), UYosypPrologueSubsystem::GetPillowPrice());
	TestEqual(TEXT("Skip gives yeast"), Inventory.CountItem(TEXT("Yeast")), 1);
	int32 Leftovers = 0;
	for (TActorIterator<AYosypItemPickup> It(World); It; ++It)
	{
		Leftovers += IsValid(*It) && It->GetItemId() == UYosypPrologueSubsystem::CoilId ? 1 : 0;
	}
	TestEqual(TEXT("Spawned pickups removed"), Leftovers, 0);

	// Прибрати за собою.
	Prologue->RestoreState(EYosypPrologueStep::None);
	for (TActorIterator<AYosypEquipmentBase> It(World); It; ++It)
	{
		if (IsValid(*It) && It->IsPlacedByPlayer())
		{
			It->Destroy();
		}
	}
	if (UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(World))
	{
		Properties->ResetToDefaults();
	}
	Inventory.Clear();
	Orders->ExpireAll();
	Player->SetActorLocation(PlayerStart, false, nullptr, ETeleportType::TeleportPhysics);
	return true;
}

// Годинник стоїть і тоді, коли світ тікає сам (рушій, а не тест викликає Tick).
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FYosypCheckClockFrozen, FAutomationTestBase*, Test, float, HourBefore);
bool FYosypCheckClockFrozen::Update()
{
	UWorld* World = YosypPrologueTest::GetPrologueWorld();
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	UYosypPrologueSubsystem* Prologue = World ? UYosypPrologueSubsystem::Get(World) : nullptr;
	if (Time && Prologue)
	{
		Test->TestEqual(TEXT("Clock frozen while the engine ticks"), Time->GetHour(), HourBefore);
		Prologue->Skip();
		Prologue->RestoreState(EYosypPrologueStep::None);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypPrologueClockTest, "BetterCallYosyp.Prologue.ClockFrozenInGame",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypPrologueClockTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypPrologueTest::GetPrologueWorld();
	UYosypPrologueSubsystem* Prologue = World ? UYosypPrologueSubsystem::Get(World) : nullptr;
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Prologue"), Prologue) || !TestNotNull(TEXT("Time"), Time))
	{
		return false;
	}
	Time->SetHour(7.f);
	Prologue->Begin();
	Prologue->AdvanceIntro();
	Prologue->AdvanceIntro();
	Prologue->AdvanceIntro();
	Prologue->AdvanceIntro();
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
	ADD_LATENT_AUTOMATION_COMMAND(FYosypCheckClockFrozen(this, Time->GetHour()));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
