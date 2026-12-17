#include "World/YosypCellarMoldSubsystem.h"

#include "BetterCallYosyp.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "World/YosypMoldPatch.h"
#include "World/YosypPrologueSubsystem.h"
#include "World/YosypProperty.h"
#include "World/YosypPropertySubsystem.h"
#include "World/YosypTimeSubsystem.h"

namespace
{
	struct FCellarWallCandidate
	{
		float StartScaleX;
		float StartScaleY;
		FVector LocalDir;
		float FallbackScaleX;
		float FallbackScaleY;
		FVector LocalNormal;
	};

	const TArray<FCellarWallCandidate>& GetWallCandidates()
	{
		static const TArray<FCellarWallCandidate> Candidates = {
			// Південна стіна (захід і схід — без меблів).
			{ -0.49f, -0.55f, FVector(0.f, -1.f, 0.f), -0.49f, -1.f, FVector(0.f, 1.f, 0.f) },
			{  0.28f, -0.55f, FVector(0.f, -1.f, 0.f),  0.28f, -1.f, FVector(0.f, 1.f, 0.f) },
			// Північна стіна (схід від полиці й середина-захід від ящиків).
			{  0.60f,  0.55f, FVector(0.f,  1.f, 0.f),  0.60f,  1.f, FVector(0.f, -1.f, 0.f) },
			{ -0.56f,  0.55f, FVector(0.f,  1.f, 0.f), -0.56f,  1.f, FVector(0.f, -1.f, 0.f) },
			// Західна стіна на південь від входу.
			{ -0.55f, -0.68f, FVector(-1.f, 0.f, 0.f), -1.f, -0.68f, FVector(1.f, 0.f, 0.f) },
		};
		return Candidates;
	}
}

UYosypCellarMoldSubsystem* UYosypCellarMoldSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypCellarMoldSubsystem>() : nullptr;
}

bool UYosypCellarMoldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UYosypCellarMoldSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(&InWorld))
	{
		Time->OnDayStarted.AddDynamic(this, &UYosypCellarMoldSubsystem::HandleDayStarted);
	}
	if (UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(&InWorld))
	{
		Properties->OnPropertyBought.AddDynamic(this, &UYosypCellarMoldSubsystem::HandlePropertyBought);
	}

	if (!UYosypPrologueSubsystem::IsRunning(&InWorld) && FindBasementProperty())
	{
		SpawnOnePatch();
	}
}

void UYosypCellarMoldSubsystem::HandleDayStarted(int32 Day)
{
	if (Day <= LastRefreshedDay)
	{
		return;
	}
	LastRefreshedDay = Day;
	RefreshForNewDay(Day);
}

void UYosypCellarMoldSubsystem::HandlePropertyBought(FName PropertyId)
{
	if (PropertyId == TEXT("Basement") && GetActivePatchCount() == 0)
	{
		SpawnOnePatch();
	}
}

void UYosypCellarMoldSubsystem::PrunePatches()
{
	for (int32 Index = TrackedPatches.Num() - 1; Index >= 0; --Index)
	{
		AYosypMoldPatch* Patch = TrackedPatches[Index];
		if (!IsValid(Patch))
		{
			TrackedPatches.RemoveAtSwap(Index);
			continue;
		}
		if (Patch->IsScraped())
		{
			Patch->Destroy();
			TrackedPatches.RemoveAtSwap(Index);
		}
	}
}

int32 UYosypCellarMoldSubsystem::GetActivePatchCount() const
{
	int32 Count = 0;
	for (AYosypMoldPatch* Patch : TrackedPatches)
	{
		if (IsValid(Patch) && !Patch->IsScraped())
		{
			++Count;
		}
	}
	return Count;
}

void UYosypCellarMoldSubsystem::ClearAllPatches()
{
	for (AYosypMoldPatch* Patch : TrackedPatches)
	{
		if (IsValid(Patch))
		{
			Patch->Destroy();
		}
	}
	TrackedPatches.Reset();
}

void UYosypCellarMoldSubsystem::RefreshForNewDay(int32 Day)
{
	PrunePatches();
	if (GetActivePatchCount() >= MaxActivePatches || !FindBasementProperty())
	{
		return;
	}

	if (FMath::FRand() < 0.65f)
	{
		if (SpawnOnePatch() && GetActivePatchCount() < MaxActivePatches && FMath::FRand() < 0.25f)
		{
			SpawnOnePatch();
		}
	}
}

AYosypProperty* UYosypCellarMoldSubsystem::FindBasementProperty() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	AYosypProperty* Best = nullptr;
	float BestDistSq = MAX_FLT;
	for (TActorIterator<AYosypProperty> It(World); It; ++It)
	{
		if (IsValid(*It) && It->GetPropertyId() == TEXT("Basement"))
		{
			const float DistSq = It->GetActorLocation().SizeSquared();
			if (!Best || DistSq < BestDistSq)
			{
				Best = *It;
				BestDistSq = DistSq;
			}
		}
	}
	return Best;
}

AYosypMoldPatch* UYosypCellarMoldSubsystem::SpawnOnePatch()
{
	UWorld* World = GetWorld();
	PrunePatches();
	if (!World || GetActivePatchCount() >= MaxActivePatches)
	{
		return nullptr;
	}
	const AYosypProperty* Basement = FindBasementProperty();
	const UBoxComponent* Box = Basement ? Basement->GetAreaBox() : nullptr;
	if (!Box)
	{
		return nullptr;
	}

	const FTransform Frame(Box->GetComponentQuat(), Box->GetComponentLocation());
	const FVector Extent = Box->GetScaledBoxExtent();
	const float LocalZ = -Extent.Z + FMath::Min(115.f, Extent.Z * 1.1f);
	const float TraceLength = Extent.GetMax() + 120.f;

	const TArray<FCellarWallCandidate>& Candidates = GetWallCandidates();
	TArray<int32> Order;
	Order.Reserve(Candidates.Num());
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		Order.Add(Index);
	}
	for (int32 Index = Order.Num() - 1; Index > 0; --Index)
	{
		Order.Swap(Index, FMath::RandRange(0, Index));
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypCellarMold), false);
	for (AYosypMoldPatch* Existing : TrackedPatches)
	{
		if (IsValid(Existing))
		{
			Params.AddIgnoredActor(Existing);
		}
	}

	for (const int32 CandidateIndex : Order)
	{
		const FCellarWallCandidate& Candidate = Candidates[CandidateIndex];
		const FVector WorldStart = Frame.TransformPosition(FVector(Candidate.StartScaleX * Extent.X, Candidate.StartScaleY * Extent.Y, LocalZ));
		const FVector WorldDir = Frame.TransformVectorNoScale(Candidate.LocalDir).GetSafeNormal();

		FVector SpawnLocation;
		FRotator SpawnRotation;
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, WorldStart, WorldStart + WorldDir * TraceLength, ECC_Visibility, Params)
			&& FMath::Abs(Hit.ImpactNormal.Z) < 0.3f)
		{
			SpawnLocation = Hit.ImpactPoint + Hit.ImpactNormal * 1.f;
			SpawnRotation = Hit.ImpactNormal.Rotation();
		}
		else
		{
			const FVector WorldNormal = Frame.TransformVectorNoScale(Candidate.LocalNormal).GetSafeNormal();
			const FVector FallbackWall = Frame.TransformPosition(FVector(Candidate.FallbackScaleX * Extent.X, Candidate.FallbackScaleY * Extent.Y, LocalZ));
			SpawnLocation = FallbackWall + WorldNormal * 1.f;
			SpawnRotation = WorldNormal.Rotation();
		}

		bool bTooClose = false;
		for (const AYosypMoldPatch* Existing : TrackedPatches)
		{
			if (IsValid(Existing) && FVector::DistSquared(Existing->GetActorLocation(), SpawnLocation) < FMath::Square(80.f))
			{
				bTooClose = true;
				break;
			}
		}
		if (bTooClose)
		{
			continue;
		}

		if (AYosypMoldPatch* Patch = AYosypMoldPatch::SpawnAt(World, SpawnLocation, SpawnRotation))
		{
			TrackedPatches.Add(Patch);
			UE_LOG(LogYosyp, Log, TEXT("Spawned cellar mold at (%.0f, %.0f, %.0f)"), SpawnLocation.X, SpawnLocation.Y, SpawnLocation.Z);
			return Patch;
		}
	}

	return nullptr;
}
