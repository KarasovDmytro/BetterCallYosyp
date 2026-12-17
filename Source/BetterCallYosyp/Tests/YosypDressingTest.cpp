// Автотест моделей ринку, зупинки, лавки й магазину пляшок на карті (scripts/place_dressing.py): моделі стоять, кубики під ними сховані,
// але з колізією (по ній ходять і по ній дід Михайло знаходить лавку), а дід після самогону лягає на лавку-колоду.
// Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Orders/YosypClient.h"
#include "World/YosypTimeSubsystem.h"

namespace YosypDressingTest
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

	AStaticMeshActor* FindByLabel(UWorld* World, const FString& Label)
	{
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			if (It->GetActorLabel() == Label)
			{
				return *It;
			}
		}
		return nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypDressingTest, "BetterCallYosyp.Art.Dressing",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypDressingTest::RunTest(const FString& Parameters)
{
	using namespace YosypDressingTest;
	UWorld* World = GetGameWorld();
	if (!TestNotNull(TEXT("Game world"), World))
	{
		return false;
	}

	// Моделі на своїх місцях (мітка → модель).
	const TPair<const TCHAR*, const TCHAR*> Models[] = {
		{TEXT("Dressing_Market_StallParaska"), TEXT("SM_MarketStallParaska")},
		{TEXT("Dressing_Market_StallWest"), TEXT("SM_MarketStall")},
		{TEXT("Dressing_Market_FenceNorth_1"), TEXT("SM_MarketFence")},
		{TEXT("Dressing_Market_Cart"), TEXT("SM_MarketCart")},
		{TEXT("Dressing_BusStop"), TEXT("SM_BusStop")},
		{TEXT("Dressing_BusStop_Sign"), TEXT("SM_BusStopSign")},
		{TEXT("Dressing_BusStop_Bench"), TEXT("SM_StopBench")},
		{TEXT("Dressing_Shop_Bottles"), TEXT("SM_ShopBottles")},
	};
	for (const TPair<const TCHAR*, const TCHAR*>& Model : Models)
	{
		const AStaticMeshActor* Actor = FindByLabel(World, Model.Key);
		const UStaticMesh* Mesh = Actor ? Actor->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
		TestTrue(FString::Printf(TEXT("%s shows %s"), Model.Key, Model.Value), Mesh && Mesh->GetName() == Model.Value);
	}

	// Кубики сховані, але колізія лишилась.
	for (const TCHAR* Label : {TEXT("Market_Counter"), TEXT("District_Market_FenceNorth"), TEXT("District_BusStop_Back"), TEXT("Bench"),
		TEXT("Shop_Consumables_Counter"), TEXT("District_ShopConsumables_Building")})
	{
		const AStaticMeshActor* Actor = FindByLabel(World, Label);
		const UStaticMeshComponent* Comp = Actor ? Actor->GetStaticMeshComponent() : nullptr;
		TestTrue(FString::Printf(TEXT("%s is hidden"), Label), Comp && !Comp->IsVisible());
		TestTrue(FString::Printf(TEXT("%s still blocks"), Label), Comp && Comp->IsCollisionEnabled());
	}

	// Сидіння лавки-моделі — на висоті кубика «Bench» (45 см), на ньому дід лягає.
	const AStaticMeshActor* BenchBox = FindByLabel(World, TEXT("Bench"));
	const AStaticMeshActor* BenchModel = FindByLabel(World, TEXT("Dressing_BusStop_Bench"));
	if (BenchBox && BenchModel)
	{
		TestTrue(TEXT("Bench model stands on the bench box"), FVector::Dist2D(BenchBox->GetActorLocation(), BenchModel->GetActorLocation()) < 1.f);
		TestTrue(TEXT("Bench box top is the 45 cm seat"), FMath::Abs(BenchBox->GetComponentsBoundingBox().Max.Z - 45.f) < 2.f);
	}

	AYosypClient* Mykhailo = nullptr;
	for (TActorIterator<AYosypClient> It(World); It; ++It)
	{
		if (It->GetClientId() == TEXT("Mykhailo"))
		{
			Mykhailo = *It;
		}
	}
	UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(World);
	if (!Mykhailo || !Mykhailo->HasCharacter() || !Time || !BenchBox)
	{
		AddWarning(TEXT("Mykhailo with a character is not on the map: bench check skipped"));
		return true;
	}
	const float SavedHour = Time->GetHour();
	Time->SetHour(8.f); // ранок — період Михайла
	Mykhailo->Tick(0.1f);
	if (TestTrue(TEXT("Mykhailo is present"), Mykhailo->IsPresent()) && TestTrue(TEXT("Mykhailo gets drunk"), Mykhailo->StartDrunkSequence()))
	{
		const FBox Seat = BenchBox->GetComponentsBoundingBox();
		const FVector Sit = Mykhailo->GetBenchSitPoint();
		TestTrue(TEXT("Mykhailo finds the bench"), Mykhailo->HasBench());
		TestTrue(TEXT("Mykhailo sits over the log"), Sit.X > Seat.Min.X && Sit.X < Seat.Max.X && Sit.Y > Seat.Min.Y && Sit.Y < Seat.Max.Y);
		Mykhailo->StopDrunkSequence();
	}
	Time->SetHour(SavedHour);
	return true;
}

#endif
