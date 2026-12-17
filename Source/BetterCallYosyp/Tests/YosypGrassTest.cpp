// Автотест об'ємної трави (World/YosypGrassField): на карті є пучки з налаштувань, вони намальовані матеріалом
// M_YosypFoliage (без нього інстанси сірі) і стоять лише на видимій землі — не на дорогах, не в будинках.
// Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/YosypGrassField.h"

namespace YosypGrassTest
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

	bool IsGround(const UPrimitiveComponent* InComp, FName InMaterial)
	{
		if (!InComp || !InComp->IsVisible())
		{
			return false;
		}
		for (int32 Index = 0; Index < InComp->GetNumMaterials(); ++Index)
		{
			UMaterialInterface* Material = InComp->GetMaterial(Index);
			if (Material && Material->GetBaseMaterial() && Material->GetBaseMaterial()->GetFName() == InMaterial)
			{
				return true;
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypGrassTest, "BetterCallYosyp.Art.Grass",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypGrassTest::RunTest(const FString& Parameters)
{
	using namespace YosypGrassTest;
	UWorld* World = GetGameWorld();
	if (!TestNotNull(TEXT("Game world"), World))
	{
		return false;
	}
	const UYosypGrassSettings* Settings = GetDefault<UYosypGrassSettings>();
	TestTrue(TEXT("Grass layers are configured"), !Settings->Layers.IsEmpty());
	const UYosypGrassSubsystem* Subsystem = World->GetSubsystem<UYosypGrassSubsystem>();
	const AYosypGrassField* Field = Subsystem ? Subsystem->GetField() : nullptr;
	if (!TestNotNull(TEXT("Grass field spawned at begin play"), Field))
	{
		return false;
	}
	TestTrue(TEXT("Grass has thousands of tufts"), Field->GetInstanceCount() > 5000);

	const UMaterialInterface* Foliage = Settings->FoliageMaterial.LoadSynchronous();
	const FCollisionObjectQueryParams ObjectParams(ECC_WorldStatic);
	int32 Checked = 0;
	int32 OffGround = 0;
	for (const UHierarchicalInstancedStaticMeshComponent* Comp : Field->GetLayerComponents())
	{
		TestFalse(TEXT("Tufts have no collision"), Comp->IsCollisionEnabled());
		for (int32 Slot = 0; Slot < Comp->GetNumMaterials(); ++Slot)
		{
			const UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Comp->GetMaterial(Slot));
			TestTrue(TEXT("Tufts use M_YosypFoliage (instanced usage)"), Material && Material->Parent == Foliage);
		}
		for (int32 Index = 0; Index < Comp->GetInstanceCount(); Index += 53)
		{
			FTransform Transform;
			Comp->GetInstanceTransform(Index, Transform, true);
			const FVector Point = Transform.GetLocation();
			// Видиме, що нависає вище 1 м (крони дерев, маркізи), траві не заважає — пропускаємо його й дивимось нижче.
			FHitResult Hit;
			FCollisionQueryParams QueryParams;
			for (int32 Try = 0; Try < 4; ++Try)
			{
				World->LineTraceSingleByObjectType(Hit, Point + FVector(0, 0, 3000), Point - FVector(0, 0, 100), ObjectParams, QueryParams);
				const UPrimitiveComponent* Above = Hit.GetComponent();
				if (!Above || !Above->IsVisible() || Above->Bounds.GetBox().Min.Z < Point.Z + 100.0)
				{
					break;
				}
				QueryParams.AddIgnoredComponent(Above);
			}
			++Checked;
			if (!IsGround(Hit.GetComponent(), Settings->GroundMaterialName) || FMath::Abs(Hit.ImpactPoint.Z - Point.Z) > 2.0)
			{
				++OffGround;
				AddInfo(FString::Printf(TEXT("Off-ground tuft at %s: hit %s (%s) z=%.1f"), *Point.ToString(),
					Hit.GetActor() ? *Hit.GetActor()->GetActorLabel() : TEXT("nothing"), Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("-"), Hit.ImpactPoint.Z));
			}
		}
	}
	TestTrue(TEXT("Sampled enough tufts"), Checked > 50);
	TestEqual(TEXT("Tufts stand on open ground only (not roads, houses or hidden colliders)"), OffGround, 0);
	return true;
}

#endif
