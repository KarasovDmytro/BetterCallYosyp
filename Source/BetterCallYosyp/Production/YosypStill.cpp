#include "Production/YosypStill.h"

#include "BetterCallYosyp.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Inventory/YosypInventoryComponent.h"
#include "TimerManager.h"
#include "World/YosypTimeSubsystem.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "YosypStill"

namespace
{
	/** Деталь, якою лагодять іржавий апарат (пролог). */
	const FName RepairPartId(TEXT("Coil"));
}

namespace
{
	const FName EmptyBottleId(TEXT("EmptyBottle"));
}

AYosypStill::AYosypStill()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	// Заглушка 60 x 60 x 120 см, що стоїть на підлозі.
	Mesh->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.2f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 60.f));

	DisplayName = LOCTEXT("DefaultName", "Апарат");
	EquipmentId = TEXT("StillRusty");
}

void AYosypStill::BeginPlay()
{
	Super::BeginPlay();
	SetState(State);
}

void AYosypStill::SetState(EYosypStillState NewState)
{
	State = NewState;
	FLinearColor Color(0.3f, 0.3f, 0.32f);
	switch (State)
	{
	case EYosypStillState::Distilling:    Color = FLinearColor(0.7f, 0.15f, 0.05f); break;
	case EYosypStillState::ReadyToBottle: Color = FLinearColor(0.1f, 0.6f, 0.15f); break;
	default: break;
	}
	NotifyStateChanged(Color);
	WorkAudio = UYosypAudioSettings::SyncLoop(this, WorkAudio, TEXT("StillLoop"), State == EYosypStillState::Distilling);
}

bool AYosypStill::StartDistillation(FName RecipeId, int32 InQuality)
{
	const FYosypRecipeRow* Recipe = UYosypDataLibrary::FindRecipe(RecipeId);
	if (!CanAcceptBatch() || !Recipe)
	{
		return false;
	}
	Product = Recipe->Product;
	BottlesLeft = Recipe->Bottles;
	Quality = UYosypDataLibrary::GetEffectiveQuality(UYosypDataLibrary::GetEffectiveQuality(InQuality) + GetQualityBonus());

	const float Duration = UYosypDataLibrary::GetBalanceValue(TEXT("DistillationSeconds"), 30.f) / GetSpeedMultiplier();
	GetWorldTimerManager().SetTimer(DistillTimer, this, &AYosypStill::FinishDistillation, FMath::Max(0.1f, Duration));
	SetState(EYosypStillState::Distilling);
	UE_LOG(LogYosyp, Log, TEXT("%s: distilling %s (%d bottles)"), *GetName(), *Product.ToString(), BottlesLeft);
	return true;
}

void AYosypStill::FinishDistillation()
{
	GetWorldTimerManager().ClearTimer(DistillTimer);
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	ReadyAtHours = Time ? Time->GetTotalHours() : 0.f;
	SetState(EYosypStillState::ReadyToBottle);
	UE_LOG(LogYosyp, Log, TEXT("%s: %s ready to bottle"), *GetName(), *Product.ToString());
}

void AYosypStill::FinishTimerNow()
{
	if (State == EYosypStillState::Distilling)
	{
		FinishDistillation();
	}
}

FText AYosypStill::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	const FText ProductName = UYosypDataLibrary::GetItemDisplayName(Product);
	if (bBroken)
	{
		const UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
		const FYosypItemStack Held = Inventory ? Inventory->GetSelectedStack() : FYosypItemStack();
		return !Held.IsEmpty() && Held.ItemId == RepairPartId
			? FText::Format(LOCTEXT("Repair", "[E] Поставити змійовик - {0}"), DisplayName)
			: FText::Format(LOCTEXT("Broken", "{0}: зламаний, бракує змійовика"), DisplayName);
	}
	switch (State)
	{
	case EYosypStillState::Distilling:
		return FText::Format(LOCTEXT("Distilling", "{0}: жене {1}, ще {2}"),
			DisplayName, ProductName, FormatSeconds(GetTimerRemaining(DistillTimer)));

	case EYosypStillState::ReadyToBottle:
	{
		const UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
		const int32 Empty = Inventory ? Inventory->CountItem(EmptyBottleId) : 0;
		if (Empty == 0)
		{
			return FText::Format(LOCTEXT("NeedBottles", "{0}: {1} готова ({2} пл.) - потрібні порожні пляшки"),
				DisplayName, ProductName, BottlesLeft);
		}
		if (Inventory->GetRoomFor(Product, GetBottlingQuality()) == 0)
		{
			return FText::Format(LOCTEXT("NoRoom", "{0}: {1} готова - немає місця в інвентарі"), DisplayName, ProductName);
		}
		return FText::Format(LOCTEXT("Bottle", "Розлити {0}: {1} пл. (порожніх: {2})"),
			UYosypDataLibrary::GetStackDisplayName(Product, GetBottlingQuality()), FMath::Min(BottlesLeft, Empty), Empty);
	}

	default:
		return FText::Format(LOCTEXT("Idle", "{0}: порожній, чекає на брагу з чана   [R] забрати"), DisplayName);
	}
}

void AYosypStill::Interact_Implementation(APawn* Interactor)
{
	UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	if (bBroken && Inventory)
	{
		const FYosypItemStack Held = Inventory->GetSelectedStack();
		if (!Held.IsEmpty() && Held.ItemId == RepairPartId && Inventory->RemoveFromSlot(Inventory->GetSelectedIndex(), 1) == 1)
		{
			bBroken = false;
			UYosypAudioSettings::PlayAtLocation(this, TEXT("Repair"), GetActorLocation());
			UE_LOG(LogYosyp, Log, TEXT("%s repaired"), *GetName());
		}
		return;
	}
	if (State != EYosypStillState::ReadyToBottle || !Inventory)
	{
		return;
	}

	// Пляшка за пляшкою: порожню забираємо, повну кладемо. Якщо повна не влізла — повертаємо порожню.
	const int32 BottleQuality = GetBottlingQuality();
	int32 Filled = 0;
	while (BottlesLeft > 0 && Inventory->RemoveItem(EmptyBottleId, 1))
	{
		if (Inventory->AddItem(Product, 1, BottleQuality) == 0)
		{
			Inventory->AddItem(EmptyBottleId, 1);
			break;
		}
		--BottlesLeft;
		++Filled;
	}
	if (Filled > 0)
	{
		UYosypAudioSettings::PlayAtLocation(this, TEXT("BottleFill"), GetActorLocation());
	}
	UE_LOG(LogYosyp, Log, TEXT("%s: bottled %d %s, %d left"), *GetName(), Filled, *Product.ToString(), BottlesLeft);

	if (BottlesLeft == 0)
	{
		Product = NAME_None;
		Quality = 0;
		SetState(EYosypStillState::Idle);
	}
}

int32 AYosypStill::GetBottlingQuality() const
{
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	const bool bStale = State == EYosypStillState::ReadyToBottle && Time
		&& Time->GetTotalHours() - ReadyAtHours > UYosypDataLibrary::GetBalanceValue(TEXT("QualityStaleHours"), 12.f);
	const int32 Penalty = bStale ? FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("QualityStalePenalty"), 1.f)) : 0;
	return UYosypDataLibrary::GetEffectiveQuality(FMath::Max(1, UYosypDataLibrary::GetEffectiveQuality(Quality) - Penalty));
}

void AYosypStill::WriteSave(FYosypEquipmentSave& Out) const
{
	Out.State = static_cast<uint8>(State);
	Out.Batch = Product;
	Out.Bottles = BottlesLeft;
	Out.Quality = Quality;
	Out.ReadyAtHours = ReadyAtHours;
	Out.TimerRemaining = GetTimerRemaining(DistillTimer);
	Out.bBroken = bBroken;
}

void AYosypStill::ReadSave(const FYosypEquipmentSave& In)
{
	GetWorldTimerManager().ClearTimer(DistillTimer);
	Product = In.Batch;
	BottlesLeft = In.Bottles;
	Quality = In.Quality;
	ReadyAtHours = In.ReadyAtHours;
	bBroken = In.bBroken;
	const EYosypStillState Saved = static_cast<EYosypStillState>(FMath::Min<uint8>(In.State, static_cast<uint8>(EYosypStillState::ReadyToBottle)));
	SetState(Saved);
	if (Saved == EYosypStillState::Distilling)
	{
		GetWorldTimerManager().SetTimer(DistillTimer, this, &AYosypStill::FinishDistillation, FMath::Max(0.1f, In.TimerRemaining));
	}
}

#undef LOCTEXT_NAMESPACE
