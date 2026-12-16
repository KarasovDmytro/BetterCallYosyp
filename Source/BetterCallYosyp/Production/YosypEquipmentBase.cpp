#include "Production/YosypEquipmentBase.h"

#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AYosypEquipmentBase::AYosypEquipmentBase()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}
}

void AYosypEquipmentBase::BeginPlay()
{
	Super::BeginPlay();
	DynamicMaterial = Mesh->CreateAndSetMaterialInstanceDynamic(0);
}

void AYosypEquipmentBase::NotifyStateChanged(const FLinearColor& StateColor)
{
	if (DynamicMaterial)
	{
		// У BasicShapeMaterial колір задається параметром "Color".
		DynamicMaterial->SetVectorParameterValue(TEXT("Color"), StateColor);
	}
	OnEquipmentStateChanged();
}

float AYosypEquipmentBase::GetTimerRemaining(const FTimerHandle& Handle) const
{
	const float Remaining = GetWorldTimerManager().GetTimerRemaining(Handle);
	return FMath::Max(0.f, Remaining);
}

FText AYosypEquipmentBase::FormatSeconds(float Seconds)
{
	const int32 Total = FMath::CeilToInt(Seconds);
	return FText::FromString(FString::Printf(TEXT("%d:%02d"), Total / 60, Total % 60));
}

void AYosypEquipmentBase::FinishAllInWorld(UWorld* World)
{
	if (!World)
	{
		return;
	}
	// Двічі: спершу чан передає брагу в апарат, потім завершується перегін.
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (TActorIterator<AYosypEquipmentBase> It(World); It; ++It)
		{
			It->FinishTimerNow();
		}
	}
}
