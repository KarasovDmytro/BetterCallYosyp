// Автотест об'ємної трави (World/YosypGrassField): на карті є пучки з налаштувань, вони намальовані матеріалом
// M_YosypFoliage (без нього інстанси сірі) і стоять лише на відкритій землі — не на дорогах, не в будинках, не на
// доріжках дворів (моделі без колізії).
// Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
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
	// Пробник бачить і моделі без колізії (двори з доріжками, халупу): пучок не має стояти на їхніх доріжках.
	TOptional<FYosypGrassGroundProbe> ProbeHolder;
	ProbeHolder.Emplace(World, Settings->GroundMaterialName);
	const FYosypGrassGroundProbe& Probe = ProbeHolder.GetValue();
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
			FVector OnGround;
			const bool bOpen = Probe.FindOpenGround(FVector2D(Point), OnGround);
			++Checked;
			if (!bOpen || FMath::Abs(OnGround.Z - Point.Z) > 2.0)
			{
				++OffGround;
				AddInfo(FString::Printf(TEXT("Tuft not on open ground at %s"), *Point.ToString()));
			}
		}
	}
	TestTrue(TEXT("Sampled enough tufts"), Checked > 50);

	// Доріжка в центральному дворі (модель YardPO2 без колізії, вимкненої на всьому акторі): трави там немає.
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
		if (Mesh && Mesh->GetName() == TEXT("SM_YardPO2") && FVector::Dist2D(It->GetActorLocation(), FVector(-200.0, -2700.0, 0.0)) < 300.0)
		{
			FVector OnGround;
			TestFalse(TEXT("No grass on the concrete path of the centre yard"), Probe.FindOpenGround(FVector2D(It->GetStaticMeshComponent()->Bounds.Origin.X, -2500.0), OnGround));
		}
	}

	ProbeHolder.Reset();

	// Після пошуку землі моделі без колізії лишаються без колізії (крізь крону дерева не врізаєшся).
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
		if (Mesh && (Mesh->GetName().StartsWith(TEXT("SM_Yard")) || Mesh->GetName() == TEXT("SM_Shack")))
		{
			TestFalse(FString::Printf(TEXT("%s keeps no collision after grass"), *It->GetActorLabel()), It->GetStaticMeshComponent()->IsCollisionEnabled());
		}
	}
	TestEqual(TEXT("Tufts stand on open ground only (not roads, houses or hidden colliders)"), OffGround, 0);
	return true;
}

#endif
