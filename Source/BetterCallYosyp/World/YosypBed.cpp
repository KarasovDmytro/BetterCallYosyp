#include "World/YosypBed.h"

#include "World/YosypProperty.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Core/YosypArtSettings.h"
#include "UObject/ConstructorHelpers.h"
#include "World/YosypTimeSubsystem.h"
#include "World/YosypPrologueSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypBed"

AYosypBed::AYosypBed()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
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
	// Заглушка 200 x 90 x 45 см.
	Mesh->SetRelativeScale3D(FVector(2.f, 0.9f, 0.45f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 22.5f));
}

void AYosypBed::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	bool bTint = true;
	UYosypArtSettings::Apply(Mesh, {TEXT("Bed")}, bTint);
}

FTransform AYosypBed::GetWakeTransform() const
{
	const FVector Location = GetActorTransform().TransformPosition(WakeOffset);
	// Обличчям до ліжка.
	const FRotator Facing = (GetActorLocation() - Location).GetSafeNormal2D().Rotation();
	return FTransform(Facing, Location);
}

bool AYosypBed::IsUsable() const
{
	if (UYosypPrologueSubsystem::IsRunning(this))
	{
		return false; // у пролозі спати рано (F-08)
	}
	const AYosypProperty* Property = AYosypProperty::FindAt(GetWorld(), GetActorLocation());
	return !Property || Property->IsOwned();
}

FText AYosypBed::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	if (UYosypPrologueSubsystem::IsRunning(this))
	{
		return LOCTEXT("PrologueBed", "Ліжко: спати ще рано — спершу перший бізнес");
	}
	if (!IsUsable())
	{
		return LOCTEXT("NotYours", "Ліжко: це не твоє місце");
	}
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (Time && !Time->CanSleepNow())
	{
		return FText::Format(LOCTEXT("TooEarly", "Ліжко: ще рано спати (з {0}:00)"),
			FMath::FloorToInt(Time->GetSleepAllowedHour()));
	}
	return LOCTEXT("Sleep", "Лягти спати (завершити день)");
}

void AYosypBed::Interact_Implementation(APawn* Interactor)
{
	UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (Time && Time->CanSleepNow() && IsUsable())
	{
		Time->EndDay(EYosypDayEndReason::Slept);
	}
}

#undef LOCTEXT_NAMESPACE
