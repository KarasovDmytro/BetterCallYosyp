// Автотест місць проживання й обладнання (F-07). Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Player/YosypCharacter.h"
#include "Player/YosypPlacementComponent.h"
#include "Production/YosypFermenter.h"
#include "Production/YosypStill.h"
#include "Save/YosypSaveSubsystem.h"
#include "World/YosypCellarMoldSubsystem.h"
#include "World/YosypMoldPatch.h"
#include "World/YosypProperty.h"
#include "World/YosypPropertySubsystem.h"

namespace YosypPropertyTest
{
	UWorld* GetGameWorld()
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

	/** Взяти предмет у руку (NAME_None — порожні руки). */
	void HoldItem(UYosypInventoryComponent& Inventory, FName ItemId)
	{
		const TArray<FYosypItemStack>& Slots = Inventory.GetSlots();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			if (ItemId.IsNone() ? Slots[Index].IsEmpty() : (!Slots[Index].IsEmpty() && Slots[Index].ItemId == ItemId))
			{
				Inventory.SelectSlot(Index);
				return;
			}
		}
	}

	/** Поставити обладнання з інвентаря в точку на підлозі. */
	AYosypEquipmentBase* PlaceAt(AYosypCharacter& Player, FName EquipmentId, const FVector& Point)
	{
		HoldItem(*Player.GetInventory(), EquipmentId);
		Player.GetPlacement()->EvaluateAt(Point);
		return Player.GetPlacement()->TryPlace();
	}

	int32 CountPlaced(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AYosypEquipmentBase> It(World); It; ++It)
		{
			Count += IsValid(*It) && It->IsPlacedByPlayer() ? 1 : 0;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypPropertyTest, "BetterCallYosyp.Property.BuyPlaceAndUpgrade",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypPropertyTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypPropertyTest::GetGameWorld();
	UYosypPropertySubsystem* Properties = World ? UYosypPropertySubsystem::Get(World) : nullptr;
	UYosypSaveSubsystem* Save = World ? UYosypSaveSubsystem::Get(World) : nullptr;
	AYosypCharacter* Player = World ? Cast<AYosypCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	if (!TestNotNull(TEXT("Properties (run in game or PIE)"), Properties) || !TestNotNull(TEXT("Save"), Save)
		|| !TestNotNull(TEXT("Player"), Player))
	{
		return false;
	}
	UYosypInventoryComponent& Inventory = *Player->GetInventory();
	UYosypWalletComponent& Wallet = *Player->GetWallet();
	UYosypPlacementComponent& Placement = *Player->GetPlacement();
	const FString PlayerSlot = Save->GetSlotName();
	Save->SetSlotName(TEXT("AutomationTests"));
	Properties->ResetToDefaults();
	TestTrue(TEXT("Shack owned at start"), Properties->IsOwned(TEXT("Shack")));
	TestFalse(TEXT("Basement not owned at start"), Properties->IsOwned(TEXT("Basement")));

	// --- Підвал 6 x 4 м далеко від карти: 12 x 8 = 96 клітинок по 50 см ---
	const FVector Floor(70000.f, -70000.f, 0.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypProperty* Basement = World->SpawnActor<AYosypProperty>(Floor + FVector(0.f, 0.f, 150.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Basement spawned"), Basement))
	{
		return false;
	}
	Basement->Setup(TEXT("Basement"), FVector(300.f, 200.f, 150.f));
	TestEqual(TEXT("Capacity from area"), Basement->GetCapacityCells(), 96);
	TestTrue(TEXT("Point inside"), Basement->ContainsPoint(Floor + FVector(100.f, 50.f, 0.f)));
	TestFalse(TEXT("Point outside"), Basement->ContainsPoint(Floor + FVector(400.f, 0.f, 0.f)));

	// --- Не своє місце: поставити не можна; купівля — за гроші ---
	Inventory.Clear();
	Inventory.AddItem(TEXT("FermenterPlastic"), 1);
	Inventory.AddItem(TEXT("StillCopper"), 1);
	Inventory.AddItem(TEXT("StillColumn"), 1);
	YosypPropertyTest::HoldItem(Inventory, TEXT("FermenterPlastic"));
	Placement.EvaluateAt(Floor + FVector(-200.f, 0.f, 0.f));
	TestTrue(TEXT("Kit in hand: placement mode"), Placement.IsPlacing());
	TestFalse(TEXT("Cannot place in a foreign property"), Placement.IsPlacementValid());
	Placement.EvaluateAt(Floor + FVector(1000.f, 0.f, 0.f));
	TestFalse(TEXT("Cannot place outside any property"), Placement.IsPlacementValid());

	const int32 Price = UYosypDataLibrary::FindProperty(TEXT("Basement")) ? UYosypDataLibrary::FindProperty(TEXT("Basement"))->Price : 0;
	Wallet.RestoreState(Price - 1, 0, 0);
	IYosypInteractable::Execute_Interact(Basement, Player);
	TestFalse(TEXT("Not enough money: not bought"), Basement->IsOwned());
	Wallet.RestoreState(Price + 100, 0, 0);
	IYosypInteractable::Execute_Interact(Basement, Player);
	TestTrue(TEXT("Bought"), Basement->IsOwned());
	TestEqual(TEXT("Paid the price"), Wallet.GetMoney(), 100);

	// --- Розстановка за сіткою ---
	AYosypEquipmentBase* Fermenter = YosypPropertyTest::PlaceAt(*Player, TEXT("FermenterPlastic"), Floor + FVector(-180.f, 10.f, 0.f));
	if (!TestNotNull(TEXT("Fermenter placed"), Fermenter))
	{
		return false;
	}
	const float Cell = AYosypProperty::GetCellSize();
	const FVector Local = Fermenter->GetActorLocation() - Floor;
	TestTrue(TEXT("Snapped to grid"), FMath::IsNearlyZero(FMath::Fmod(Local.X + 300.f, Cell), 0.5f) && FMath::IsNearlyZero(FMath::Fmod(Local.Y + 200.f, Cell), 0.5f));
	TestTrue(TEXT("Stands on the floor"), FMath::IsNearlyEqual(Fermenter->GetActorLocation().Z, Floor.Z, 1.f));
	TestEqual(TEXT("Kit left the inventory"), Inventory.CountItem(TEXT("FermenterPlastic")), 0);
	TestEqual(TEXT("Used cells"), Basement->GetUsedCells(), 4);

	YosypPropertyTest::HoldItem(Inventory, TEXT("StillCopper"));
	Placement.EvaluateAt(Fermenter->GetActorLocation());
	TestFalse(TEXT("Cannot overlap other equipment"), Placement.IsPlacementValid());
	AYosypEquipmentBase* Still = YosypPropertyTest::PlaceAt(*Player, TEXT("StillCopper"), Floor + FVector(-180.f, -120.f, 0.f));
	TestNotNull(TEXT("Still placed next to it"), Still);

	// Колонний апарат 2 x 3: поворот міняє сторони.
	YosypPropertyTest::HoldItem(Inventory, TEXT("StillColumn"));
	Placement.EvaluateAt(Floor + FVector(200.f, 0.f, 0.f));
	const FRotator Before = Placement.GetPlacementTransform().Rotator();
	Placement.Rotate();
	Placement.EvaluateAt(Floor + FVector(200.f, 0.f, 0.f));
	TestTrue(TEXT("Rotation turns by 90"), FMath::IsNearlyEqual(FRotator::NormalizeAxis(Placement.GetPlacementTransform().Rotator().Yaw - Before.Yaw), 90.f, 0.5f));
	TestTrue(TEXT("Rotated column fits"), Placement.IsPlacementValid());
	Placement.Rotate();
	Placement.Rotate();
	Placement.Rotate();

	// --- Краще обладнання: швидше й якісніше; чан сам знаходить апарат поруч ---
	AYosypFermenter* PlasticFermenter = Cast<AYosypFermenter>(Fermenter);
	AYosypStill* CopperStill = Cast<AYosypStill>(Still);
	if (!TestNotNull(TEXT("Fermenter class"), PlasticFermenter) || !TestNotNull(TEXT("Still class"), CopperStill))
	{
		return false;
	}
	TestTrue(TEXT("Plastic barrel is faster"), PlasticFermenter->GetSpeedMultiplier() > 1.f);
	Inventory.AddItem(TEXT("Sugar"), 2);
	Inventory.AddItem(TEXT("Yeast"), 1);
	for (const FName Ingredient : { FName(TEXT("Sugar")), FName(TEXT("Sugar")), FName(TEXT("Yeast")) })
	{
		YosypPropertyTest::HoldItem(Inventory, Ingredient);
		IYosypInteractable::Execute_Interact(PlasticFermenter, Player);
	}
	YosypPropertyTest::HoldItem(Inventory, NAME_None);
	IYosypInteractable::Execute_Interact(PlasticFermenter, Player);
	TestEqual(TEXT("Fermenting"), PlasticFermenter->GetState(), EYosypFermenterState::Fermenting);
	TestFalse(TEXT("Busy equipment cannot be picked up"), Placement.TryPickUp(PlasticFermenter));
	PlasticFermenter->FinishTimerNow();
	TestEqual(TEXT("Linked to the placed still"), CopperStill->GetState(), EYosypStillState::Distilling);
	CopperStill->FinishTimerNow();
	TestEqual(TEXT("Plastic + copper: quality 5"), CopperStill->GetBottlingQuality(), 5);

	// --- Збереження: поставлене обладнання й власність переживають завантаження ---
	Save->DeleteSave();
	TestTrue(TEXT("Saved"), Save->SaveGame());
	const FVector FermenterAt = PlasticFermenter->GetActorLocation();
	Properties->SetOwned(TEXT("Basement"), false);
	PlasticFermenter->Destroy();
	CopperStill->Destroy();
	TestTrue(TEXT("Loaded"), Save->LoadGame());
	TestTrue(TEXT("Basement owned again"), Basement->IsOwned());
	TestEqual(TEXT("Both placed pieces respawned"), YosypPropertyTest::CountPlaced(World), 2);
	AYosypStill* LoadedStill = nullptr;
	AYosypFermenter* LoadedFermenter = nullptr;
	for (TActorIterator<AYosypEquipmentBase> It(World); It; ++It)
	{
		if (IsValid(*It) && It->IsPlacedByPlayer())
		{
			LoadedStill = LoadedStill ? LoadedStill : Cast<AYosypStill>(*It);
			LoadedFermenter = LoadedFermenter ? LoadedFermenter : Cast<AYosypFermenter>(*It);
		}
	}
	TestTrue(TEXT("Fermenter back in place"), LoadedFermenter && LoadedFermenter->GetActorLocation().Equals(FermenterAt, 1.f)
		&& LoadedFermenter->GetEquipmentId() == TEXT("FermenterPlastic"));
	TestTrue(TEXT("Still keeps its drink"), LoadedStill && LoadedStill->GetState() == EYosypStillState::ReadyToBottle);

	// --- Забрати назад: після розливу апарат порожній ---
	Inventory.AddItem(TEXT("EmptyBottle"), 10);
	YosypPropertyTest::HoldItem(Inventory, NAME_None);
	if (LoadedStill)
	{
		IYosypInteractable::Execute_Interact(LoadedStill, Player);
		TestTrue(TEXT("Picked up the empty still"), Placement.TryPickUp(LoadedStill));
		TestEqual(TEXT("Kit back in the inventory"), Inventory.CountItem(TEXT("StillCopper")), 1);
	}

	// Прибрати за собою.
	for (TActorIterator<AYosypEquipmentBase> It(World); It; ++It)
	{
		if (It->IsPlacedByPlayer())
		{
			It->Destroy();
		}
	}
	Basement->Destroy();
	Save->DeleteSave();
	Save->SetSlotName(PlayerSlot);
	Properties->ResetToDefaults();
	Inventory.Clear();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypCellarMoldTest, "BetterCallYosyp.World.CellarMold",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypCellarMoldTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypPropertyTest::GetGameWorld();
	UYosypCellarMoldSubsystem* CellarMold = World ? UYosypCellarMoldSubsystem::Get(World) : nullptr;
	AYosypCharacter* Player = World ? Cast<AYosypCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	if (!TestNotNull(TEXT("CellarMold subsystem (run in game or PIE)"), CellarMold) || !TestNotNull(TEXT("Player"), Player))
	{
		return false;
	}

	AYosypProperty* MapBasement = nullptr;
	for (TActorIterator<AYosypProperty> It(World); It; ++It)
	{
		if (IsValid(*It) && It->GetPropertyId() == TEXT("Basement"))
		{
			MapBasement = *It;
			break;
		}
	}
	if (!TestNotNull(TEXT("Basement property on L_Prototype"), MapBasement))
	{
		return false;
	}

	UYosypInventoryComponent& Inventory = *Player->GetInventory();
	Inventory.Clear();
	CellarMold->ClearAllPatches();
	TestEqual(TEXT("Cleared active patches"), CellarMold->GetActivePatchCount(), 0);

	AYosypMoldPatch* Patch = CellarMold->SpawnOnePatch();
	if (!TestNotNull(TEXT("Spawned cellar mold patch"), Patch))
	{
		return false;
	}
	TestTrue(TEXT("MoldPatch uses MoldPatch Sculta art"), Patch->IsUsingArt());
	TestEqual(TEXT("Active patch count is 1"), CellarMold->GetActivePatchCount(), 1);
	TestTrue(TEXT("Cellar mold is inside or flush against Basement wall"),
		MapBasement->ContainsPoint(Patch->GetActorLocation() + Patch->GetActorForwardVector() * 10.f));

	const int32 YeastBefore = Inventory.CountItem(TEXT("Yeast"));
	IYosypInteractable::Execute_Interact(Patch, Player);
	TestEqual(TEXT("Scraping cellar mold grants 1x Yeast"), Inventory.CountItem(TEXT("Yeast")), YeastBefore + 1);
	TestTrue(TEXT("Patch is marked scraped"), Patch->IsScraped());
	TestTrue(TEXT("Scraped patch disappears from the wall"), Patch->IsHidden());
	TestFalse(TEXT("Scraped patch disables collision"), Patch->GetActorEnableCollision());
	TestFalse(TEXT("Scraped patch cannot be interacted with again"), IYosypInteractable::Execute_CanInteract(Patch, Player));
	TestEqual(TEXT("Scraped patch no longer counts as active"), CellarMold->GetActivePatchCount(), 0);

	bool bSpawnedDuringMonth = false;
	for (int32 Day = 2; Day <= 20; ++Day)
	{
		CellarMold->RefreshForNewDay(Day);
		if (Day == 2)
		{
			TestFalse(TEXT("Scraped patch destroyed on new day"), IsValid(Patch));
		}
		const int32 Active = CellarMold->GetActivePatchCount();
		TestTrue(TEXT("Never exceeds MaxActivePatches"), Active <= UYosypCellarMoldSubsystem::MaxActivePatches);
		if (Active > 0)
		{
			bSpawnedDuringMonth = true;
		}
	}
	TestTrue(TEXT("Periodic cellar mold spawned across days"), bSpawnedDuringMonth);

	CellarMold->ClearAllPatches();
	Inventory.Clear();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
