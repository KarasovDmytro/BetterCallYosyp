#include "Production/YosypFermenter.h"

#include "BetterCallYosyp.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Production/YosypRecipeBookSubsystem.h"
#include "Production/YosypStill.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "YosypFermenter"

AYosypFermenter::AYosypFermenter()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	// Заглушка: діжка діаметром 80 см і висотою 100 см.
	Mesh->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 50.f));

	DisplayName = LOCTEXT("DefaultName", "Чан");
	EquipmentId = TEXT("FermenterWood");
}

void AYosypFermenter::BeginPlay()
{
	Super::BeginPlay();

	if (!Still)
	{
		Still = FindNearbyStill();
	}
	SetState(State);
}

AYosypStill* AYosypFermenter::FindNearbyStill() const
{
	// F-07: брага йде в апарат поруч (у тому ж приміщенні); вільний апарат — у пріоритеті.
	const float Range = UYosypDataLibrary::GetBalanceValue(TEXT("EquipmentLinkRange"), 600.f);
	AYosypStill* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<AYosypStill> It(GetWorld()); It; ++It)
	{
		const float Dist = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (Dist > Range || !IsValid(*It))
		{
			continue;
		}
		const float Score = Dist + (It->CanAcceptBatch() ? 0.f : Range * 2.f);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = *It;
		}
	}
	return Best;
}

void AYosypFermenter::SetState(EYosypFermenterState NewState)
{
	State = NewState;
	FLinearColor Color(0.3f, 0.3f, 0.32f);
	switch (State)
	{
	case EYosypFermenterState::Loaded:          Color = FLinearColor(0.1f, 0.25f, 0.6f); break;
	case EYosypFermenterState::Fermenting:      Color = FLinearColor(0.75f, 0.55f, 0.05f); break;
	case EYosypFermenterState::WaitingForStill: Color = FLinearColor(0.8f, 0.3f, 0.05f); break;
	default: break;
	}
	NotifyStateChanged(Color);
	WorkAudio = UYosypAudioSettings::SyncLoop(this, WorkAudio, TEXT("FermenterLoop"), State == EYosypFermenterState::Fermenting);
}

AYosypFermenter::EAction AYosypFermenter::GetAction(const APawn* Interactor, FName& OutIngredient) const
{
	if (State != EYosypFermenterState::Empty && State != EYosypFermenterState::Loaded)
	{
		return EAction::None;
	}

	const UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	if (Inventory)
	{
		const FYosypItemStack Held = Inventory->GetSelectedStack();
		const FYosypItemRow* Row = Held.IsEmpty() ? nullptr : UYosypDataLibrary::FindItemRow(Held.ItemId);
		if (Row && Row->Category == EYosypItemCategory::Ingredient)
		{
			OutIngredient = Held.ItemId;
			return EAction::AddIngredient;
		}
	}

	if (State == EYosypFermenterState::Loaded)
	{
		return UYosypDataLibrary::FindRecipeForBatch(Contents) ? EAction::StartFermentation : EAction::TakeBack;
	}
	return EAction::None;
}

FText AYosypFermenter::DescribeContents() const
{
	TArray<FString> Parts;
	for (const TPair<FName, int32>& Pair : Contents)
	{
		Parts.Add(FString::Printf(TEXT("%s %d"), *UYosypDataLibrary::GetItemDisplayName(Pair.Key).ToString(), Pair.Value));
	}
	return FText::FromString(FString::Join(Parts, TEXT(", ")));
}

FText AYosypFermenter::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	switch (State)
	{
	case EYosypFermenterState::Fermenting:
		return FText::Format(LOCTEXT("Fermenting", "{0}: брага бродить, ще {1}"),
			DisplayName, FormatSeconds(GetTimerRemaining(FermentTimer)));
	case EYosypFermenterState::WaitingForStill:
		return IsValid(Still)
			? FText::Format(LOCTEXT("Waiting", "{0}: брага готова, чекає на вільний апарат"), DisplayName)
			: FText::Format(LOCTEXT("NoStill", "{0}: брага готова, але поруч немає апарата"), DisplayName);
	default:
		break;
	}

	FName Ingredient;
	const EAction Action = GetAction(Interactor, Ingredient);
	if (Action == EAction::AddIngredient)
	{
		const FText Add = FText::Format(LOCTEXT("Add", "Засипати в чан: {0}"), UYosypDataLibrary::GetItemDisplayName(Ingredient));
		return Contents.IsEmpty() ? Add : FText::Format(LOCTEXT("AddWithContents", "{0}  (у чані: {1})"), Add, DescribeContents());
	}
	if (Action == EAction::StartFermentation)
	{
		FName RecipeId;
		bool bGenerous = false;
		UYosypDataLibrary::FindRecipeForBatch(Contents, &RecipeId, &bGenerous);
		const FYosypRecipeRow* Recipe = UYosypDataLibrary::FindRecipe(RecipeId);
		const UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this);
		// Невідомий рецепт не називаємо: гравець дізнається, що зварив, лише після запуску (F-02).
		const FText Drink = Book && !Book->IsKnown(RecipeId)
			? LOCTEXT("UnknownDrink", "щось новеньке?..")
			: UYosypDataLibrary::GetItemDisplayName(Recipe->Product);
		return FText::Format(bGenerous
				? LOCTEXT("StartGenerous", "Запустити бродіння: {0}, щедра порція  (у чані: {1})")
				: LOCTEXT("Start", "Запустити бродіння: {0}  (у чані: {1})"),
			Drink, DescribeContents());
	}
	if (Action == EAction::TakeBack)
	{
		return FText::Format(LOCTEXT("TakeBack", "Невідома суміш, забрати назад  (у чані: {0})"), DescribeContents());
	}
	return FText::Format(LOCTEXT("Empty", "{0}: порожній - візьми інгредієнт у руку   [R] забрати"), DisplayName);
}

void AYosypFermenter::Interact_Implementation(APawn* Interactor)
{
	UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	FName Ingredient;
	switch (GetAction(Interactor, Ingredient))
	{
	case EAction::AddIngredient:
		if (Inventory && Inventory->RemoveFromSlot(Inventory->GetSelectedIndex(), 1) == 1)
		{
			Contents.FindOrAdd(Ingredient) += 1;
			SetState(EYosypFermenterState::Loaded);
			UYosypAudioSettings::PlayAtLocation(this, TEXT("FermentStart"), GetActorLocation(), 0.5f);
		}
		break;

	case EAction::StartFermentation:
	{
		// F-01.5: якість = база + чан (F-07) + «щедра порція»; апарат додасть свій бонус. F-02: перша вдала варка відкриває рецепт.
		bool bGenerous = false;
		UYosypDataLibrary::FindRecipeForBatch(Contents, &BatchRecipe, &bGenerous);
		BatchQuality = UYosypDataLibrary::GetEffectiveQuality(UYosypDataLibrary::GetEffectiveQuality(0) + GetQualityBonus()
			+ (bGenerous ? FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("QualityGenerousBonus"), 1.f)) : 0));
		if (UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this))
		{
			Book->Discover(BatchRecipe);
		}
		Contents.Reset();
		const float Duration = UYosypDataLibrary::GetBalanceValue(TEXT("FermentationSeconds"), 120.f) / GetSpeedMultiplier();
		GetWorldTimerManager().SetTimer(FermentTimer, this, &AYosypFermenter::FinishFermentation, FMath::Max(0.1f, Duration));
		SetState(EYosypFermenterState::Fermenting);
		UYosypAudioSettings::PlayAtLocation(this, TEXT("FermentStart"), GetActorLocation(), 1.f);
		UE_LOG(LogYosyp, Log, TEXT("%s: fermenting %s for %.0f s"), *GetName(), *BatchRecipe.ToString(), Duration);
		break;
	}

	case EAction::TakeBack:
		if (Inventory)
		{
			// Що не влізло в інвентар, лишається в чані.
			for (auto It = Contents.CreateIterator(); It; ++It)
			{
				It.Value() -= Inventory->AddItem(It.Key(), It.Value());
				if (It.Value() <= 0)
				{
					It.RemoveCurrent();
				}
			}
			SetState(Contents.IsEmpty() ? EYosypFermenterState::Empty : EYosypFermenterState::Loaded);
		}
		break;

	default:
		break;
	}
}

void AYosypFermenter::FinishFermentation()
{
	GetWorldTimerManager().ClearTimer(FermentTimer);
	SetState(EYosypFermenterState::WaitingForStill);
	TryTransferToStill();
}

void AYosypFermenter::TryTransferToStill()
{
	if (State != EYosypFermenterState::WaitingForStill)
	{
		return;
	}
	// Апарат могли забрати чи поставити новий (F-07): шукаємо, якщо з'єднаного немає або він зайнятий.
	if (!IsValid(Still) || !Still->CanAcceptBatch())
	{
		if (AYosypStill* Nearby = FindNearbyStill())
		{
			Still = Nearby;
		}
	}
	if (IsValid(Still) && Still->StartDistillation(BatchRecipe, BatchQuality))
	{
		BatchRecipe = NAME_None;
		BatchQuality = 0;
		GetWorldTimerManager().ClearTimer(RetryTransferTimer);
		SetState(EYosypFermenterState::Empty);
		return;
	}
	// Апарат зайнятий: перевіряємо щосекунди, поки не звільниться.
	if (!GetWorldTimerManager().IsTimerActive(RetryTransferTimer))
	{
		GetWorldTimerManager().SetTimer(RetryTransferTimer, this, &AYosypFermenter::TryTransferToStill, 1.f, /*bLoop*/ true);
	}
}

void AYosypFermenter::FinishTimerNow()
{
	if (State == EYosypFermenterState::Fermenting)
	{
		FinishFermentation();
	}
}

void AYosypFermenter::WriteSave(FYosypEquipmentSave& Out) const
{
	Out.State = static_cast<uint8>(State);
	Out.Contents = Contents;
	Out.Batch = BatchRecipe;
	Out.Quality = BatchQuality;
	Out.TimerRemaining = GetTimerRemaining(FermentTimer);
}

void AYosypFermenter::ReadSave(const FYosypEquipmentSave& In)
{
	GetWorldTimerManager().ClearTimer(FermentTimer);
	GetWorldTimerManager().ClearTimer(RetryTransferTimer);
	Contents = In.Contents;
	BatchRecipe = In.Batch;
	BatchQuality = In.Quality;
	const EYosypFermenterState Saved = static_cast<EYosypFermenterState>(FMath::Min<uint8>(In.State, static_cast<uint8>(EYosypFermenterState::WaitingForStill)));
	SetState(Saved);
	if (Saved == EYosypFermenterState::Fermenting)
	{
		GetWorldTimerManager().SetTimer(FermentTimer, this, &AYosypFermenter::FinishFermentation, FMath::Max(0.1f, In.TimerRemaining));
	}
	else if (Saved == EYosypFermenterState::WaitingForStill)
	{
		TryTransferToStill();
	}
}

#undef LOCTEXT_NAMESPACE
