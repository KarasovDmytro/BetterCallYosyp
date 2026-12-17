#include "Player/YosypPlacementComponent.h"

#include "BetterCallYosyp.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Player/YosypCharacter.h"
#include "Production/YosypFermenter.h"
#include "Production/YosypStill.h"
#include "World/YosypProperty.h"
#include "World/YosypPropertySubsystem.h"

#define LOCTEXT_NAMESPACE "YosypPlacement"

UYosypPlacementComponent::UYosypPlacementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UYosypPlacementComponent::BeginPlay()
{
	Super::BeginPlay();

	// Примарка: плоска плита під розмір обладнання, без колізії, у світових координатах.
	Ghost = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("PlacementGhost"));
	Ghost->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ghost->SetCastShadow(false);
	Ghost->SetUsingAbsoluteLocation(true);
	Ghost->SetUsingAbsoluteRotation(true);
	Ghost->SetUsingAbsoluteScale(true);
	Ghost->SetupAttachment(GetOwner()->GetRootComponent());
	Ghost->RegisterComponent();
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		Ghost->SetMaterial(0, Material);
		GhostMaterial = Ghost->CreateAndSetMaterialInstanceDynamic(0);
	}
	Ghost->SetVisibility(false);
}

void UYosypPlacementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Ghost)
	{
		Ghost->DestroyComponent();
		Ghost = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

FName UYosypPlacementComponent::FindHeldEquipment() const
{
	const UYosypInventoryComponent* Inventory = GetOwner()->FindComponentByClass<UYosypInventoryComponent>();
	if (!Inventory)
	{
		return NAME_None;
	}
	const FYosypItemStack Held = Inventory->GetSelectedStack();
	const FYosypItemRow* Row = Held.IsEmpty() ? nullptr : UYosypDataLibrary::FindItemRow(Held.ItemId);
	return Row && Row->Category == EYosypItemCategory::Equipment && UYosypDataLibrary::FindEquipment(Held.ItemId) ? Held.ItemId : NAME_None;
}

void UYosypPlacementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	HeldEquipment = FindHeldEquipment();
	if (!IsPlacing())
	{
		bValid = false;
		bHasPoint = false;
		UpdateGhost();
		return;
	}

	const AYosypCharacter* Character = Cast<AYosypCharacter>(GetOwner());
	const UCameraComponent* Camera = Character ? Character->GetFirstPersonCamera() : nullptr;
	if (!Camera)
	{
		return;
	}
	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + Camera->GetForwardVector() * UYosypDataLibrary::GetBalanceValue(TEXT("PlacementReach"), 400.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypPlacement), false, GetOwner());
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Hit.ImpactNormal.Z > 0.7f)
	{
		EvaluateAt(Hit.ImpactPoint);
	}
	else
	{
		bHasPoint = false;
		bValid = false;
		Blocker = LOCTEXT("LookAtFloor", "Подивись на підлогу, куди поставити");
		UpdateGhost();
	}
}

void UYosypPlacementComponent::EvaluateAt(const FVector& FloorPoint)
{
	HeldEquipment = FindHeldEquipment();
	bHasPoint = IsPlacing();
	bValid = false;
	if (!IsPlacing())
	{
		UpdateGhost();
		return;
	}
	const AYosypProperty* Property = AYosypProperty::FindAt(GetWorld(), FloorPoint);
	PlacementTransform = FTransform(FRotator(0.f, RotationSteps * 90.f, 0.f), FloorPoint);
	if (!Property)
	{
		Blocker = LOCTEXT("NotProperty", "Обладнання ставлять у своєму приміщенні");
	}
	else if (!Property->IsOwned())
	{
		Blocker = FText::Format(LOCTEXT("NotOwned", "{0} — не твоє місце"), Property->GetDisplayName());
	}
	else if (!Property->ComputePlacement(HeldEquipment, FloorPoint, RotationSteps, PlacementTransform))
	{
		Blocker = LOCTEXT("NoRoom", "Тут немає місця");
	}
	else
	{
		bValid = true;
		Blocker = FText::GetEmpty();
	}
	UpdateGhost();
}

void UYosypPlacementComponent::UpdateGhost()
{
	if (!Ghost)
	{
		return;
	}
	const FYosypEquipmentRow* Row = UYosypDataLibrary::FindEquipment(HeldEquipment);
	if (!IsPlacing() || !bHasPoint || !Row)
	{
		Ghost->SetVisibility(false);
		return;
	}
	int32 SizeX = Row->SizeX;
	int32 SizeY = Row->SizeY;
	if (FMath::Abs(RotationSteps) % 2 == 1)
	{
		Swap(SizeX, SizeY);
	}
	const float Cell = AYosypProperty::GetCellSize();
	// Обертання плити вже враховано через обмін SizeX/SizeY — сама плита повертається лише разом з приміщенням.
	const float BaseYaw = PlacementTransform.Rotator().Yaw - RotationSteps * 90.f;
	Ghost->SetWorldLocationAndRotation(PlacementTransform.GetLocation() + FVector(0.f, 0.f, 3.f), FRotator(0.f, BaseYaw, 0.f));
	Ghost->SetWorldScale3D(FVector(SizeX * Cell / 100.f, SizeY * Cell / 100.f, 0.04f));
	if (GhostMaterial)
	{
		GhostMaterial->SetVectorParameterValue(TEXT("Color"), bValid ? FLinearColor(0.1f, 0.8f, 0.2f) : FLinearColor(0.9f, 0.1f, 0.05f));
	}
	Ghost->SetVisibility(true);
}

void UYosypPlacementComponent::Rotate()
{
	RotationSteps = (RotationSteps + 1) % 4;
}

FText UYosypPlacementComponent::GetPrompt() const
{
	const FText Name = UYosypDataLibrary::GetItemDisplayName(HeldEquipment);
	if (bValid)
	{
		return FText::Format(LOCTEXT("Place", "[E] Поставити: {0}   [R] повернути"), Name);
	}
	return FText::Format(LOCTEXT("Blocked", "{0}: {1}   [R] повернути"), Name, Blocker);
}

AYosypEquipmentBase* UYosypPlacementComponent::SpawnEquipment(UWorld* World, FName EquipmentId, const FTransform& Transform)
{
	const FYosypEquipmentRow* Row = UYosypDataLibrary::FindEquipment(EquipmentId);
	if (!World || !Row)
	{
		return nullptr;
	}
	const TSubclassOf<AYosypEquipmentBase> Class = Row->Kind == EYosypEquipmentKind::Still
		? TSubclassOf<AYosypEquipmentBase>(AYosypStill::StaticClass())
		: TSubclassOf<AYosypEquipmentBase>(AYosypFermenter::StaticClass());
	AYosypEquipmentBase* Equipment = World->SpawnActorDeferred<AYosypEquipmentBase>(Class, Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Equipment)
	{
		return nullptr;
	}
	Equipment->SetEquipmentId(EquipmentId);
	Equipment->MarkPlacedByPlayer();
	Equipment->FinishSpawning(Transform);
	return Equipment;
}

AYosypEquipmentBase* UYosypPlacementComponent::TryPlace()
{
	UYosypInventoryComponent* Inventory = GetOwner()->FindComponentByClass<UYosypInventoryComponent>();
	if (!IsPlacing() || !bValid || !Inventory)
	{
		return nullptr;
	}
	const FName EquipmentId = HeldEquipment;
	if (Inventory->RemoveFromSlot(Inventory->GetSelectedIndex(), 1) != 1)
	{
		return nullptr;
	}
	AYosypEquipmentBase* Equipment = SpawnEquipment(GetWorld(), EquipmentId, PlacementTransform);
	if (Equipment)
	{
		UYosypAudioSettings::PlayAtLocation(this, TEXT("EquipmentPlace"), PlacementTransform.GetLocation());
	}
	UE_LOG(LogYosyp, Log, TEXT("Placed %s at %s"), *EquipmentId.ToString(), *PlacementTransform.GetLocation().ToString());
	HeldEquipment = FindHeldEquipment();
	bValid = false;
	bHasPoint = false;
	UpdateGhost();
	return Equipment;
}

FText UYosypPlacementComponent::GetPickUpBlocker(const AActor* Interactor, const AYosypEquipmentBase& Target)
{
	if (const AYosypStill* Still = Cast<AYosypStill>(&Target); Still && Still->IsBroken())
	{
		return LOCTEXT("Broken", "спершу полагодь");
	}
	if (!Target.IsIdle())
	{
		return LOCTEXT("Busy", "спершу доведи партію до кінця");
	}
	const AYosypProperty* Property = AYosypProperty::FindAt(Target.GetWorld(), Target.GetActorLocation());
	if (Property && !Property->IsOwned())
	{
		return LOCTEXT("Foreign", "це не твоє місце");
	}
	const UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	if (!Inventory || Inventory->GetRoomFor(Target.GetEquipmentId()) == 0)
	{
		return LOCTEXT("NoInventoryRoom", "немає місця в інвентарі");
	}
	return FText::GetEmpty();
}

bool UYosypPlacementComponent::TryPickUp(AActor* Target)
{
	AYosypEquipmentBase* Equipment = Cast<AYosypEquipmentBase>(Target);
	UYosypInventoryComponent* Inventory = GetOwner()->FindComponentByClass<UYosypInventoryComponent>();
	if (!Equipment || !Inventory || !UYosypDataLibrary::FindEquipment(Equipment->GetEquipmentId())
		|| !GetPickUpBlocker(GetOwner(), *Equipment).IsEmpty())
	{
		return false;
	}
	if (Inventory->AddItem(Equipment->GetEquipmentId(), 1) != 1)
	{
		return false;
	}
	if (!Equipment->IsPlacedByPlayer())
	{
		if (UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(this))
		{
			Properties->NoteRemovedLevelEquipment(Equipment->GetFName());
		}
	}
	UYosypAudioSettings::PlayAtLocation(this, TEXT("EquipmentPlace"), Equipment->GetActorLocation());
	UE_LOG(LogYosyp, Log, TEXT("Picked up %s"), *Equipment->GetEquipmentId().ToString());
	Equipment->Destroy();
	return true;
}

#undef LOCTEXT_NAMESPACE
