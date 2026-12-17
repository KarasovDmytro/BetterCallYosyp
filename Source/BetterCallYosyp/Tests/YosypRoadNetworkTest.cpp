// Автотест землі з дорогами (M_YosypTerrain): матеріал знає, де дороги, з MPC_YosypRoads, а ті значення пише
// scripts/make_terrain_material.py з плит District_Road_* карти. Тест падає, якщо плити посунули чи додали, а скрипт
// не перезапустили, — тоді асфальт малювався б не там, де ходять. Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"

namespace YosypRoadNetworkTest
{
	const TCHAR* CollectionPath = TEXT("/Game/Materials/Ground/MPC_YosypRoads.MPC_YosypRoads");
	const TCHAR* TerrainPath = TEXT("/Game/Materials/Ground/MI_YosypTerrain_Asphalt.MI_YosypTerrain_Asphalt");
	constexpr int32 MaxRoads = 8;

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

	/** Дорога з плити так само, як у make_terrain_material.py: центр, половина довжини й ширини, напрямок уздовж. */
	bool RoadFromSlab(const UStaticMeshComponent& Comp, FVector4& OutRoad, FVector2D& OutDir)
	{
		const UStaticMesh* Mesh = Comp.GetStaticMesh();
		if (!Mesh)
		{
			return false;
		}
		const FVector Extent = Mesh->GetBounds().BoxExtent * Comp.GetComponentScale().GetAbs();
		const float Yaw = FMath::DegreesToRadians(Comp.GetComponentRotation().Yaw);
		const FVector Origin = Comp.Bounds.Origin;
		if (Extent.X >= Extent.Y)
		{
			OutRoad = FVector4(Origin.X, Origin.Y, Extent.X, Extent.Y);
			OutDir = FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw));
		}
		else
		{
			OutRoad = FVector4(Origin.X, Origin.Y, Extent.Y, Extent.X);
			OutDir = FVector2D(-FMath::Sin(Yaw), FMath::Cos(Yaw));
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypRoadNetworkTest, "BetterCallYosyp.Art.RoadNetwork",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypRoadNetworkTest::RunTest(const FString& Parameters)
{
	using namespace YosypRoadNetworkTest;
	UWorld* World = GetGameWorld();
	const UMaterialParameterCollection* Collection = LoadObject<UMaterialParameterCollection>(nullptr, CollectionPath);
	const UMaterialInterface* Terrain = LoadObject<UMaterialInterface>(nullptr, TerrainPath);
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("MPC_YosypRoads"), Collection)
		|| !TestNotNull(TEXT("MI_YosypTerrain_Asphalt"), Terrain))
	{
		return false;
	}

	// Дороги, які знає матеріал.
	TArray<TPair<FVector4, FVector2D>> Known;
	for (int32 Index = 0; Index < MaxRoads; ++Index)
	{
		const FCollectionVectorParameter* Road = Collection->GetVectorParameterByName(*FString::Printf(TEXT("Road%d"), Index));
		const FCollectionVectorParameter* Dir = Collection->GetVectorParameterByName(*FString::Printf(TEXT("RoadDir%d"), Index));
		if (!TestNotNull(*FString::Printf(TEXT("Road%d / RoadDir%d in the collection"), Index, Index), Road) || !Dir)
		{
			return false;
		}
		if (Road->DefaultValue.A > 0.f)
		{
			const FLinearColor& R = Road->DefaultValue;
			Known.Emplace(FVector4(R.R, R.G, R.B, R.A), FVector2D(Dir->DefaultValue.R, Dir->DefaultValue.G));
		}
	}

	int32 Roads = 0;
	int32 Grounds = 0;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const FString Label = It->GetActorNameOrLabel();
		const UStaticMeshComponent* Comp = It->GetStaticMeshComponent();
		if (Label.StartsWith(TEXT("District_Road_")))
		{
			++Roads;
			FVector4 Road;
			FVector2D Dir;
			if (!RoadFromSlab(*Comp, Road, Dir))
			{
				AddError(FString::Printf(TEXT("%s has no mesh"), *Label));
				continue;
			}
			const bool bKnown = Known.ContainsByPredicate([&](const TPair<FVector4, FVector2D>& K)
			{
				return FVector4(K.Key - Road).Size() < 2.f && FMath::Abs(FMath::Abs(K.Value | Dir) - 1.f) < 0.01f;
			});
			TestTrue(FString::Printf(TEXT("%s is in MPC_YosypRoads (rerun scripts/make_terrain_material.py after moving roads)"), *Label), bKnown);
			// Дорогу малює земля під нею; плита лише для колізії.
			TestFalse(FString::Printf(TEXT("%s slab is hidden"), *Label), Comp->IsVisible());
			TestTrue(FString::Printf(TEXT("%s keeps its collision"), *Label), Comp->IsCollisionEnabled());
		}
		else if (Label == TEXT("Ground") || Label.StartsWith(TEXT("District_Ground_")))
		{
			++Grounds;
			TestTrue(FString::Printf(TEXT("%s uses the terrain material"), *Label), Comp->GetMaterial(0) == Terrain);
		}
	}
	TestTrue(TEXT("Map has road slabs"), Roads > 0);
	TestEqual(TEXT("Every road the material knows is on the map"), Known.Num(), Roads);
	TestTrue(TEXT("Map has ground slabs"), Grounds > 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
