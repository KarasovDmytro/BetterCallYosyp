#include "World/YosypGrassField.h"

#include "BetterCallYosyp.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	/** Плити доріг — сховані плоскі актори на рівні землі, по них ходять, але їх не видно (землю малює матеріал). */
	constexpr float RoadMaxHalfHeight = 5.f;
	constexpr float RoadMinHalfWidth = 150.f;
	constexpr float RoadMaxBottomZ = 10.f;

	bool UsesMaterial(const UStaticMeshComponent* InComp, FName InBaseName)
	{
		for (int32 Index = 0; Index < InComp->GetNumMaterials(); ++Index)
		{
			UMaterialInterface* Material = InComp->GetMaterial(Index);
			const UMaterial* Base = Material ? Material->GetBaseMaterial() : nullptr;
			if (Base && Base->GetFName() == InBaseName)
			{
				return true;
			}
		}
		return false;
	}

	/** Те, що висить вище над землею (крони, маркізи, верх тину), траві не заважає. */
	constexpr double OverheadClearance = 100.0;
	constexpr int32 MaxPassThrough = 8;
	/** З якої частки CullDistance пучки починають танути. */
	constexpr float FadeStartFraction = 0.6f;

	float DistanceToBox2D(const FVector2D& InPoint, const FBox& InBox)
	{
		const double DX = FMath::Max3(InBox.Min.X - InPoint.X, 0.0, InPoint.X - InBox.Max.X);
		const double DY = FMath::Max3(InBox.Min.Y - InPoint.Y, 0.0, InPoint.Y - InBox.Max.Y);
		return FMath::Sqrt(DX * DX + DY * DY);
	}
}

FYosypGrassGroundProbe::FYosypGrassGroundProbe(UWorld* InWorld, FName InGroundMaterial)
	: World(InWorld)
{
	if (!World)
	{
		return;
	}
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		UStaticMeshComponent* Comp = It->GetStaticMeshComponent();
		if (!Comp || !Comp->GetStaticMesh())
		{
			continue;
		}
		const FBox Box = Comp->Bounds.GetBox();
		const bool bVisible = Comp->IsVisible() && !It->IsHidden();
		if (bVisible && UsesMaterial(Comp, InGroundMaterial))
		{
			Ground.Add(Comp);
			GroundBounds += Box;
		}
		else if (!bVisible && Comp->IsCollisionEnabled()
			&& Box.GetExtent().Z <= RoadMaxHalfHeight && Box.Min.Z <= RoadMaxBottomZ
			&& FMath::Min(Box.GetExtent().X, Box.GetExtent().Y) >= RoadMinHalfWidth * 0.25f
			&& FMath::Max(Box.GetExtent().X, Box.GetExtent().Y) >= RoadMinHalfWidth)
		{
			Roads.Add(Box);
		}
	}
	if (Ground.IsEmpty())
	{
		return;
	}

	// Видимі моделі без колізії, що стоять на землі: двори, халупа, ятки, дерева. Їхня колізія в моделі є
	// (complex as simple), вимкнена лише на карті — на час пошуку вмикаємо запити й нічого не блокуємо.
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		UStaticMeshComponent* Comp = It->GetStaticMeshComponent();
		if (!Comp || !Comp->GetStaticMesh() || Ground.Contains(Comp) || !Comp->IsVisible() || It->IsHidden()
			|| Comp->IsCollisionEnabled() || Comp->Bounds.GetBox().Min.Z > GroundBounds.Max.Z + OverheadClearance)
		{
			continue;
		}
		FSavedCollision& Entry = Saved.AddDefaulted_GetRef();
		Entry.Component = Comp;
		Entry.Enabled = Comp->BodyInstance.GetCollisionEnabled(false); // без урахування актора
		Entry.ObjectType = Comp->GetCollisionObjectType();
		Entry.Responses = Comp->GetCollisionResponseToChannels();
		Entry.bCanEverAffectNavigation = Comp->CanEverAffectNavigation();
		Entry.bActorEnableCollision = It->GetActorEnableCollision();
		Comp->SetCanEverAffectNavigation(false);
		It->SetActorEnableCollision(true);
		Comp->SetCollisionObjectType(ECC_WorldStatic);
		Comp->SetCollisionResponseToAllChannels(ECR_Ignore);
		Comp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Decor.Emplace(Comp, Comp->Bounds.GetBox());
	}
}

FYosypGrassGroundProbe::~FYosypGrassGroundProbe()
{
	for (const FSavedCollision& Entry : Saved)
	{
		if (UPrimitiveComponent* Comp = Entry.Component.Get())
		{
			Comp->SetCollisionEnabled(Entry.Enabled);
			Comp->SetCollisionObjectType(Entry.ObjectType);
			Comp->SetCollisionResponseToChannels(Entry.Responses);
			Comp->SetCanEverAffectNavigation(Entry.bCanEverAffectNavigation);
			if (AActor* Owner = Comp->GetOwner())
			{
				Owner->SetActorEnableCollision(Entry.bActorEnableCollision);
			}
		}
	}
}

bool FYosypGrassGroundProbe::FindOpenGround(const FVector2D& InPoint, FVector& OutPoint) const
{
	if (!World || Ground.IsEmpty())
	{
		return false;
	}
	static const FCollisionObjectQueryParams ObjectParams(ECC_WorldStatic);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(YosypGrass), true);
	for (const TPair<UPrimitiveComponent*, FBox>& Entry : Decor)
	{
		QueryParams.AddIgnoredComponent(Entry.Key);
	}
	const double Bottom = GroundBounds.Min.Z - 100.0;
	const double Top = GroundBounds.Max.Z + 3000.0;
	FHitResult Hit;
	if (!World->LineTraceSingleByObjectType(Hit, FVector(InPoint, Top), FVector(InPoint, Bottom), ObjectParams, QueryParams)
		|| !Ground.Contains(Hit.GetComponent()))
	{
		return false;
	}
	const FVector OnGround = Hit.ImpactPoint;

	// Моделі без колізії: доріжка, підлога чи поріг над землею (нижче OverheadClearance) — тут трави немає.
	// Те, що висить вище (крона, маркіза, верх тину), пропускаємо й дивимось далі під ним.
	const double Low = OnGround.Z + OverheadClearance;
	const FCollisionQueryParams ComponentParams(SCENE_QUERY_STAT(YosypGrassDecor), true);
	for (const TPair<UPrimitiveComponent*, FBox>& Entry : Decor)
	{
		const FBox& Box = Entry.Value;
		if (InPoint.X < Box.Min.X || InPoint.X > Box.Max.X || InPoint.Y < Box.Min.Y || InPoint.Y > Box.Max.Y)
		{
			continue;
		}
		double From = Box.Max.Z + 10.0;
		for (int32 Pass = 0; Pass <= MaxPassThrough && From > OnGround.Z - 1.0; ++Pass)
		{
			FHitResult DecorHit;
			if (!Entry.Key->LineTraceComponent(DecorHit, FVector(InPoint, From), FVector(InPoint, OnGround.Z - 1.0), ComponentParams))
			{
				break;
			}
			if (DecorHit.ImpactPoint.Z < Low)
			{
				return false;
			}
			From = DecorHit.ImpactPoint.Z - 1.0;
		}
	}
	OutPoint = OnGround;
	return true;
}

AYosypGrassField::AYosypGrassField()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

int32 AYosypGrassField::GetInstanceCount() const
{
	int32 Count = 0;
	for (const UHierarchicalInstancedStaticMeshComponent* Comp : LayerComponents)
	{
		Count += Comp ? Comp->GetInstanceCount() : 0;
	}
	return Count;
}

int32 AYosypGrassField::Build(const TArray<FYosypGrassLayer>& InLayers, FName InGroundMaterial, UMaterialInterface* InFoliageMaterial)
{
	for (UHierarchicalInstancedStaticMeshComponent* Comp : LayerComponents)
	{
		if (Comp)
		{
			Comp->DestroyComponent();
		}
	}
	LayerComponents.Reset();

	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}

	const FYosypGrassGroundProbe Probe(World, InGroundMaterial);
	if (!Probe.HasGround())
	{
		UE_LOG(LogYosyp, Log, TEXT("Grass: no ground with material %s, no grass"), *InGroundMaterial.ToString());
		return 0;
	}
	const FBox& GroundBounds = Probe.GetGroundBounds();
	const TArray<FBox>& Roads = Probe.GetRoads();
	const double AreaM2 = (GroundBounds.Max.X - GroundBounds.Min.X) * (GroundBounds.Max.Y - GroundBounds.Min.Y) / 10000.0;

	for (int32 LayerIndex = 0; LayerIndex < InLayers.Num(); ++LayerIndex)
	{
		const FYosypGrassLayer& Layer = InLayers[LayerIndex];
		UStaticMesh* Mesh = Layer.Mesh.LoadSynchronous();
		if (!Mesh || Layer.Density <= 0.f)
		{
			continue;
		}
		FRandomStream Random(Seed + 7919 * LayerIndex);
		const FVector2D NoiseOffset(Random.FRandRange(0.0, 1000.0), Random.FRandRange(0.0, 1000.0));
		const int32 Candidates = FMath::Min(FMath::CeilToInt(AreaM2 * Layer.Density), 400000);
		TArray<FTransform> Transforms;
		Transforms.Reserve(Candidates / 2);
		for (int32 Index = 0; Index < Candidates; ++Index)
		{
			const FVector2D Point(Random.FRandRange(GroundBounds.Min.X, GroundBounds.Max.X), Random.FRandRange(GroundBounds.Min.Y, GroundBounds.Max.Y));
			const float Roll = Random.FRand();
			const float Yaw = Random.FRandRange(0.f, 360.f);
			const float Scale = Random.FRandRange(Layer.ScaleMin, FMath::Max(Layer.ScaleMin, Layer.ScaleMax));
			if (Layer.Patchiness > 0.f)
			{
				const float Noise = 0.5f * (FMath::PerlinNoise2D(Point / Layer.PatchSize + NoiseOffset) + 1.f);
				// М'який край латки: на межі пучки рідшають, а не обриваються лінією.
				if (Roll > FMath::SmoothStep(Layer.Patchiness - 0.08f, Layer.Patchiness + 0.08f, Noise))
				{
					continue;
				}
			}
			bool bNearRoad = false;
			for (const FBox& Road : Roads)
			{
				if (DistanceToBox2D(Point, Road) < Layer.RoadClearance)
				{
					bNearRoad = true;
					break;
				}
			}
			if (bNearRoad)
			{
				continue;
			}
			FVector OnGround;
			if (!Probe.FindOpenGround(Point, OnGround))
			{
				continue;
			}
			Transforms.Emplace(FRotator(0.f, Yaw, 0.f), OnGround, FVector(Scale));
		}
		if (Transforms.IsEmpty())
		{
			continue;
		}

		UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Comp->SetStaticMesh(Mesh);
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetCastShadow(false);
		Comp->bAffectDistanceFieldLighting = false;
		// Між 60 % і 100 % дистанції пучки тануть (M_YosypFoliage, PerInstanceFadeAmount), а не зникають різко.
			Comp->SetCullDistances(FMath::RoundToInt(Layer.CullDistance * FadeStartFraction), FMath::RoundToInt(Layer.CullDistance));
		if (InFoliageMaterial)
		{
			for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
			{
				UMaterialInterface* Source = Mesh->GetMaterial(Slot);
				FLinearColor Color(0.2f, 0.4f, 0.1f);
				float Roughness = 0.85f;
				if (Source)
				{
					Source->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), Color);
					Source->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Roughness")), Roughness);
				}
				UMaterialInstanceDynamic* Recolored = UMaterialInstanceDynamic::Create(InFoliageMaterial, Comp);
				Recolored->SetVectorParameterValue(TEXT("Color"), Color);
				Recolored->SetScalarParameterValue(TEXT("Roughness"), Roughness);
				Comp->SetMaterial(Slot, Recolored);
			}
		}
		Comp->SetupAttachment(RootComponent);
		Comp->RegisterComponent();
		Comp->AddInstances(Transforms, false, true, false);
		LayerComponents.Add(Comp);
	}
	const int32 Count = GetInstanceCount();
	UE_LOG(LogYosyp, Log, TEXT("Grass: %d tufts in %d layers over %.0f m2"), Count, LayerComponents.Num(), AreaM2);
	return Count;
}

bool UYosypGrassSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UYosypGrassSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (TActorIterator<AYosypGrassField> It(&InWorld); It)
	{
		Field = *It;
		return;
	}
	const UYosypGrassSettings* Settings = GetDefault<UYosypGrassSettings>();
	if (Settings->Layers.IsEmpty())
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypGrassField* Spawned = InWorld.SpawnActor<AYosypGrassField>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Spawned)
	{
		Field = Spawned;
		// Наступним кадром: актори в BeginPlay ще міняють моделі й колізію (дерева, обладнання), а трава має їх бачити.
		TWeakObjectPtr<AYosypGrassField> WeakField = Spawned;
		InWorld.GetTimerManager().SetTimerForNextTick([WeakField]()
		{
			if (AYosypGrassField* Grass = WeakField.Get())
			{
				const UYosypGrassSettings* GrassSettings = GetDefault<UYosypGrassSettings>();
				Grass->Build(GrassSettings->Layers, GrassSettings->GroundMaterialName, GrassSettings->FoliageMaterial.LoadSynchronous());
			}
		});
	}
}
