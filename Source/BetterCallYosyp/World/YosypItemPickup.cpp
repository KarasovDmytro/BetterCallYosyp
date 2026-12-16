#include "World/YosypItemPickup.h"

#include "Components/StaticMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Materials/MaterialInterface.h"
#include "Core/YosypArtSettings.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "YosypItemPickup"

AYosypItemPickup::AYosypItemPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	// Сіра коробка-заглушка, поки немає моделей.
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
	Mesh->SetRelativeScale3D(FVector(0.3f));
}

void AYosypItemPickup::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AYosypItemPickup::ApplyArt()
{
	bool bTint = true;
	UYosypArtSettings::Apply(Mesh, {UYosypArtSettings::Key(TEXT("Item"), ItemId)}, bTint);
}

bool AYosypItemPickup::CanInteract_Implementation(APawn* Interactor) const
{
	return !ItemId.IsNone() && Count > 0;
}

FText AYosypItemPickup::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	const FText Name = UYosypDataLibrary::GetItemDisplayName(ItemId);
	const UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	if (Inventory && Inventory->GetRoomFor(ItemId, Quality) == 0)
	{
		return FText::Format(LOCTEXT("NoRoom", "{0} ×{1} (немає місця)"), Name, Count);
	}
	return FText::Format(LOCTEXT("Take", "Взяти: {0} ×{1}"), Name, Count);
}

void AYosypItemPickup::Interact_Implementation(APawn* Interactor)
{
	UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return;
	}
	Count -= Inventory->AddItem(ItemId, Count, Quality);
	if (Count <= 0)
	{
		Destroy();
	}
}

#undef LOCTEXT_NAMESPACE
