#include "Production/YosypEquipmentBase.h"

#include "Components/StaticMeshComponent.h"
#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"
#include "EngineUtils.h"
#include "World/YosypPrologueSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "Core/YosypArtSettings.h"
#include "Production/YosypFermenter.h"
#include "Production/YosypStill.h"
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

bool AYosypEquipmentBase::ApplyArt()
{
	const FName Kind = IsA<AYosypFermenter>() ? FName(TEXT("Fermenter")) : IsA<AYosypStill>() ? FName(TEXT("Still")) : NAME_None;
	bool bTint = true;
	UYosypArtSettings::Apply(Mesh, {UYosypArtSettings::Key(TEXT("Equipment"), EquipmentId), Kind}, bTint);
	return bTint;
}

void AYosypEquipmentBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
}

void AYosypEquipmentBase::BeginPlay()
{
	Super::BeginPlay();
	DynamicMaterial = ApplyArt() ? Mesh->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
	if (EquipmentId.IsNone() || !GetEquipmentRow())
	{
		UE_LOG(LogYosyp, Warning, TEXT("%s: unknown EquipmentId '%s' (not in Data/Equipment.csv), using tier-1 stats"), *GetName(), *EquipmentId.ToString());
	}
	else if (const FYosypItemRow* Item = UYosypDataLibrary::FindItemRow(EquipmentId))
	{
		DisplayName = Item->DisplayName;
	}
}

const FYosypEquipmentRow* AYosypEquipmentBase::GetEquipmentRow() const
{
	return UYosypDataLibrary::FindEquipment(EquipmentId);
}

float AYosypEquipmentBase::GetSpeedMultiplier() const
{
	const FYosypEquipmentRow* Row = GetEquipmentRow();
	const float Speed = Row ? FMath::Max(0.1f, Row->SpeedMultiplier) : 1.f;
	// У навчанні гравцеві нема куди піти, поки бродить брага, — там виробництво швидше (плейтест 16.12.2026).
	return UYosypPrologueSubsystem::IsRunning(this)
		? Speed * FMath::Max(1.f, UYosypDataLibrary::GetBalanceValue(TEXT("PrologueProductionSpeed"), 6.f))
		: Speed;
}

int32 AYosypEquipmentBase::GetQualityBonus() const
{
	const FYosypEquipmentRow* Row = GetEquipmentRow();
	return Row ? Row->QualityBonus : 0;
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
