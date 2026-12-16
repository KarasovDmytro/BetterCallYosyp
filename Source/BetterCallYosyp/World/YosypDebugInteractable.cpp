#include "World/YosypDebugInteractable.h"

#include "BetterCallYosyp.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "YosypDebugInteractable"

AYosypDebugInteractable::AYosypDebugInteractable()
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
	Mesh->SetRelativeScale3D(FVector(0.5f));

	DisplayName = LOCTEXT("DefaultName", "Тестовий куб");
}

void AYosypDebugInteractable::BeginPlay()
{
	Super::BeginPlay();

	DynamicMaterial = Mesh->CreateAndSetMaterialInstanceDynamic(0);
	ApplyColor();
}

FText AYosypDebugInteractable::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	const FText Verb = bIsOn ? LOCTEXT("TurnOff", "вимкнути") : LOCTEXT("TurnOn", "увімкнути");
	return FText::Format(LOCTEXT("Prompt", "{0}: {1}"), DisplayName, Verb);
}

void AYosypDebugInteractable::Interact_Implementation(APawn* Interactor)
{
	bIsOn = !bIsOn;
	ApplyColor();
	UE_LOG(LogYosyp, Log, TEXT("%s toggled %s by %s"), *GetName(), bIsOn ? TEXT("on") : TEXT("off"), *GetNameSafe(Interactor));
}

void AYosypDebugInteractable::ApplyColor()
{
	if (DynamicMaterial)
	{
		// У BasicShapeMaterial колір задається параметром "Color".
		DynamicMaterial->SetVectorParameterValue(TEXT("Color"), bIsOn ? OnColor : OffColor);
	}
}

#undef LOCTEXT_NAMESPACE
