#include "World/YosypProperty.h"

#include "BetterCallYosyp.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Production/YosypEquipmentBase.h"
#include "UObject/ConstructorHelpers.h"
#include "World/YosypPropertySubsystem.h"

#define LOCTEXT_NAMESPACE "YosypProperty"

AYosypProperty::AYosypProperty()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	RootComponent = Area;
	Area->SetBoxExtent(FVector(300.f, 250.f, 150.f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->ShapeColor = FColor(240, 180, 40);

	Sign = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Area);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Sign->SetStaticMesh(CubeMesh.Object);
	}
	// Табличка-заглушка 60 x 40 см за західною стіною (там, де в халупі двері). Посунь у редакторі до входу.
	Sign->SetRelativeScale3D(FVector(0.05f, 0.6f, 0.4f));
	Sign->SetRelativeLocation(FVector(-330.f, 0.f, 0.f));
}

const FYosypPropertyRow* AYosypProperty::GetRow() const
{
	return UYosypDataLibrary::FindProperty(PropertyId);
}

FText AYosypProperty::GetDisplayName() const
{
	const FYosypPropertyRow* Row = GetRow();
	return Row ? Row->DisplayName : FText::FromName(PropertyId);
}

bool AYosypProperty::IsOwned() const
{
	const UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(this);
	return Properties && Properties->IsOwned(PropertyId);
}

FText AYosypProperty::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	if (IsOwned())
	{
		return FText::Format(LOCTEXT("Owned", "{0} - твоє. Місце під обладнання: вільно {1} з {2} клітинок"),
			GetDisplayName(), GetCapacityCells() - GetUsedCells(), GetCapacityCells());
	}
	const FYosypPropertyRow* Row = GetRow();
	const int32 Price = Row ? Row->Price : 0;
	const UYosypWalletComponent* Wallet = Interactor ? Interactor->FindComponentByClass<UYosypWalletComponent>() : nullptr;
	if (Wallet && !Wallet->CanAfford(Price))
	{
		return FText::Format(LOCTEXT("NoMoney", "Продається: {0} - {1} грн, {2} клітинок під обладнання (не вистачає грошей)"),
			GetDisplayName(), Price, GetCapacityCells());
	}
	return FText::Format(LOCTEXT("Buy", "Купити {0} за {1} грн ({2} клітинок під обладнання)"), GetDisplayName(), Price, GetCapacityCells());
}

void AYosypProperty::Interact_Implementation(APawn* Interactor)
{
	UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(this);
	UYosypWalletComponent* Wallet = Interactor ? Interactor->FindComponentByClass<UYosypWalletComponent>() : nullptr;
	const FYosypPropertyRow* Row = GetRow();
	if (!Properties || !Wallet || !Row || IsOwned() || !Wallet->TrySpend(Row->Price))
	{
		return;
	}
	Properties->SetOwned(PropertyId, true);
	UE_LOG(LogYosyp, Log, TEXT("Bought property %s for %d"), *PropertyId.ToString(), Row->Price);
}

bool AYosypProperty::ContainsPoint(const FVector& Point) const
{
	const FTransform Frame(Area->GetComponentQuat(), Area->GetComponentLocation());
	const FVector Local = Frame.InverseTransformPosition(Point);
	const FVector Extent = Area->GetScaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z + 20.f;
}

AYosypProperty* AYosypProperty::FindAt(const UWorld* World, const FVector& Point)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AYosypProperty> It(World); It; ++It)
	{
		if (It->ContainsPoint(Point))
		{
			return *It;
		}
	}
	return nullptr;
}

float AYosypProperty::GetCellSize()
{
	return FMath::Max(10.f, UYosypDataLibrary::GetBalanceValue(TEXT("EquipmentGridCell"), 50.f));
}

int32 AYosypProperty::GetCapacityCells() const
{
	const FVector Extent = Area->GetScaledBoxExtent();
	const float Cell = GetCellSize();
	return FMath::FloorToInt(2.f * Extent.X / Cell) * FMath::FloorToInt(2.f * Extent.Y / Cell);
}

bool AYosypProperty::GetFootprint(const AYosypEquipmentBase& Equipment, FVector2D& OutCenter, FVector2D& OutHalfSize) const
{
	const FYosypEquipmentRow* Row = Equipment.GetEquipmentRow();
	int32 SizeX = Row ? Row->SizeX : 2;
	int32 SizeY = Row ? Row->SizeY : 2;
	const float RelativeYaw = FRotator::NormalizeAxis(Equipment.GetActorRotation().Yaw - Area->GetComponentRotation().Yaw);
	if (FMath::RoundToInt(FMath::Abs(RelativeYaw) / 90.f) % 2 == 1)
	{
		Swap(SizeX, SizeY);
	}
	const FTransform Frame(Area->GetComponentQuat(), Area->GetComponentLocation());
	const FVector Local = Frame.InverseTransformPosition(Equipment.GetActorLocation());
	const float Cell = GetCellSize();
	OutCenter = FVector2D(Local.X, Local.Y);
	OutHalfSize = FVector2D(SizeX * Cell * 0.5f, SizeY * Cell * 0.5f);
	return true;
}

int32 AYosypProperty::GetUsedCells() const
{
	int32 Used = 0;
	for (TActorIterator<AYosypEquipmentBase> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && ContainsPoint(It->GetActorLocation()))
		{
			const FYosypEquipmentRow* Row = It->GetEquipmentRow();
			Used += Row ? Row->SizeX * Row->SizeY : 4;
		}
	}
	return Used;
}

bool AYosypProperty::ComputePlacement(FName EquipmentId, const FVector& Point, int32 RotationSteps, FTransform& OutTransform, const AActor* Ignore) const
{
	const FYosypEquipmentRow* Row = UYosypDataLibrary::FindEquipment(EquipmentId);
	if (!Row)
	{
		return false;
	}
	const int32 Steps = ((RotationSteps % 4) + 4) % 4;
	int32 SizeX = Row->SizeX;
	int32 SizeY = Row->SizeY;
	if (Steps % 2 == 1)
	{
		Swap(SizeX, SizeY);
	}

	const FTransform Frame(Area->GetComponentQuat(), Area->GetComponentLocation());
	const FVector Extent = Area->GetScaledBoxExtent();
	const float Cell = GetCellSize();
	const int32 CellsX = FMath::FloorToInt(2.f * Extent.X / Cell);
	const int32 CellsY = FMath::FloorToInt(2.f * Extent.Y / Cell);

	// Прилипання до сітки: перша клітинка обладнання так, щоб центр був якнайближче до точки погляду.
	const FVector Local = Frame.InverseTransformPosition(Point);
	const int32 MaxX = FMath::Max(0, CellsX - SizeX);
	const int32 MaxY = FMath::Max(0, CellsY - SizeY);
	const int32 CellX = FMath::Clamp(FMath::RoundToInt((Local.X + Extent.X) / Cell - SizeX * 0.5f), 0, MaxX);
	const int32 CellY = FMath::Clamp(FMath::RoundToInt((Local.Y + Extent.Y) / Cell - SizeY * 0.5f), 0, MaxY);
	const FVector2D Center(-Extent.X + (CellX + SizeX * 0.5f) * Cell, -Extent.Y + (CellY + SizeY * 0.5f) * Cell);

	// Ставимо на підлогу — низ коробки, — навіть якщо гравець дивиться на верх іншого обладнання.
	const FVector World = Frame.TransformPosition(FVector(Center.X, Center.Y, -Extent.Z));
	OutTransform = FTransform(FRotator(0.f, Area->GetComponentRotation().Yaw + Steps * 90.f, 0.f), World);

	if (SizeX > CellsX || SizeY > CellsY)
	{
		return false; // не влазить у приміщення взагалі
	}
	const FVector2D HalfSize(SizeX * Cell * 0.5f, SizeY * Cell * 0.5f);
	for (TActorIterator<AYosypEquipmentBase> It(GetWorld()); It; ++It)
	{
		if (*It == Ignore || !IsValid(*It) || !ContainsPoint(It->GetActorLocation()))
		{
			continue;
		}
		FVector2D OtherCenter;
		FVector2D OtherHalf;
		GetFootprint(**It, OtherCenter, OtherHalf);
		const FVector2D Gap = (OtherCenter - Center).GetAbs() - (OtherHalf + HalfSize);
		if (Gap.X < -1.f && Gap.Y < -1.f)
		{
			return false; // налазить на інше обладнання
		}
	}
	return true;
}

void AYosypProperty::Setup(FName InPropertyId, const FVector& HalfExtent)
{
	PropertyId = InPropertyId;
	Area->SetBoxExtent(HalfExtent);
	Sign->SetRelativeLocation(FVector(-HalfExtent.X - 30.f, 0.f, 0.f));
}

#undef LOCTEXT_NAMESPACE
