#include "World/YosypMoldPatch.h"

#include "BetterCallYosyp.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypArtSettings.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "World/YosypPrologueSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypMoldPatch"

AYosypMoldPatch::AYosypMoldPatch()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}
	// Тонка пляма 90 x 70 см на стіні (X — від стіни).
	Mesh->SetRelativeScale3D(FVector(0.02f, 0.9f, 0.7f));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void AYosypMoldPatch::BeginPlay()
{
	Super::BeginPlay();
	ApplyArt();
}

void AYosypMoldPatch::ApplyArt()
{
	if (bArtApplied)
	{
		return;
	}
	bArtApplied = true;
	bool bTint = false;
	bUsingArt = UYosypArtSettings::Apply(Mesh, { TEXT("MoldPatch") }, bTint);
	if (!bUsingArt)
	{
		if (UMaterialInstanceDynamic* Material = Mesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.18f, 0.32f, 0.12f));
		}
	}
}

FText AYosypMoldPatch::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	return LOCTEXT("Scrape", "Запліснявіла стіна: [E] нашкребти");
}

bool AYosypMoldPatch::CanInteract_Implementation(APawn* Interactor) const
{
	return !bScraped;
}

void AYosypMoldPatch::Interact_Implementation(APawn* Interactor)
{
	UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	if (bScraped || !Inventory || Inventory->AddItem(TEXT("Yeast"), 1) != 1)
	{
		return;
	}
	bScraped = true;
	UE_LOG(LogYosyp, Log, TEXT("Scraped yeast off the wall"));
	if (UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this))
	{
		Prologue->ShowMessage(LOCTEXT("Scraped", "Йосип нашкріб зі стіни щось живе. Хай буде дріжджами."));
	}
	// Пляма повністю зникає зі стіни після зішкрібання (актор прибирається підсистемою наступного дня).
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	Mesh->SetVisibility(false, true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

AYosypMoldPatch* AYosypMoldPatch::SpawnAt(UWorld* World, const FVector& Location, const FRotator& Rotation)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypMoldPatch* Patch = World->SpawnActor<AYosypMoldPatch>(Location, Rotation, SpawnParams);
	if (Patch)
	{
		Patch->ApplyArt();
	}
	return Patch;
}

AYosypMoldPatch* AYosypMoldPatch::SpawnOnWallNear(UWorld* World, const FVector& Origin, const AActor* Ignore)
{
	if (!World)
	{
		return nullptr;
	}
	const FVector Start = Origin + FVector(0.f, 0.f, 120.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypMold), false, Ignore);
	FHitResult Best;
	bool bFound = false;
	for (const FVector& Direction : { FVector::ForwardVector, -FVector::ForwardVector, FVector::RightVector, -FVector::RightVector })
	{
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Start, Start + Direction * 500.f, ECC_Visibility, Params)
			&& FMath::Abs(Hit.ImpactNormal.Z) < 0.3f && (!bFound || Hit.Distance < Best.Distance))
		{
			Best = Hit;
			bFound = true;
		}
	}
	// Немає стіни поруч — пляма просто стоїть поруч з апаратом.
	const FVector Location = bFound ? Best.ImpactPoint + Best.ImpactNormal * 1.f : Start + FVector(-150.f, 0.f, 0.f);
	const FRotator Rotation = bFound ? Best.ImpactNormal.Rotation() : FRotator::ZeroRotator;
	return SpawnAt(World, Location, Rotation);
}

#undef LOCTEXT_NAMESPACE
