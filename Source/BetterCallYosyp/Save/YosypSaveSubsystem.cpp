#include "Save/YosypSaveSubsystem.h"

#include "BetterCallYosyp.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypHealthComponent.h"
#include "Police/YosypPoliceSubsystem.h"
#include "Production/YosypEquipmentBase.h"
#include "Production/YosypRecipeBookSubsystem.h"
#include "Player/YosypPlacementComponent.h"
#include "World/YosypPropertySubsystem.h"
#include "Save/YosypSaveGame.h"
#include "World/YosypTimeSubsystem.h"
#include "World/YosypPrologueSubsystem.h"
#include "World/YosypGoalsSubsystem.h"

UYosypSaveSubsystem* UYosypSaveSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypSaveSubsystem>() : nullptr;
}

bool UYosypSaveSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UYosypSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FParse::Value(FCommandLine::Get(), TEXT("YosypSaveSlot="), SlotName);
}

TStatId UYosypSaveSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UYosypSaveSubsystem, STATGROUP_Tickables);
}

void UYosypSaveSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bAutoLoadChecked || !GetWorld()->HasBegunPlay() || !UGameplayStatics::GetPlayerPawn(this, 0))
	{
		return;
	}
	bAutoLoadChecked = true;
	if (!FParse::Param(FCommandLine::Get(), TEXT("NoYosypAutoLoad")) && HasSave())
	{
		LoadGame();
	}
}

bool UYosypSaveSubsystem::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, 0);
}

void UYosypSaveSubsystem::DeleteSave()
{
	if (HasSave())
	{
		UGameplayStatics::DeleteGameInSlot(SlotName, 0);
		UE_LOG(LogYosyp, Log, TEXT("Save '%s' deleted"), *SlotName);
	}
}

void UYosypSaveSubsystem::StartNewGame()
{
	DeleteSave();
	UGameplayStatics::SetGamePaused(this, false);
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

bool UYosypSaveSubsystem::SaveGame()
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (!Player || !Time || Time->IsShowingSummary())
	{
		return false; // підсумок дня: стан між днями, зберігає лише автозбереження після нього
	}

	UYosypSaveGame* Save = Cast<UYosypSaveGame>(UGameplayStatics::CreateSaveGameObject(UYosypSaveGame::StaticClass()));
	Save->SavedAt = FDateTime::Now();
	Save->Day = Time->GetDay();
	Save->Hour = Time->GetHour();
	Save->PlayerTransform = Player->GetActorTransform();
	Save->ControlRotation = Player->GetControlRotation();

	if (const UYosypHealthComponent* Health = Player->FindComponentByClass<UYosypHealthComponent>())
	{
		Save->Health = Health->GetHealth();
	}
	if (const UYosypWalletComponent* Wallet = Player->FindComponentByClass<UYosypWalletComponent>())
	{
		Save->Money = Wallet->GetMoney();
		Save->EarnedToday = Wallet->GetEarnedToday();
		Save->SpentToday = Wallet->GetSpentToday();
	}
	if (const UYosypInventoryComponent* Inventory = Player->FindComponentByClass<UYosypInventoryComponent>())
	{
		Save->Slots = Inventory->GetSlots();
		Save->SelectedSlot = Inventory->GetSelectedIndex();
	}
	if (const UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		Save->Reputation = Reputation->GetReputation();
		Save->ReputationDeltaToday = Reputation->GetDeltaToday();
	}
	if (const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this))
	{
		Save->Orders = Orders->GetOrders();
		Save->NextOrderId = Orders->GetNextId();
		Save->OrdersCompleted = Orders->GetCompletedToday();
		Save->OrdersFailed = Orders->GetFailedToday();
	}
	if (const UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this))
	{
		Save->KnownRecipes = Book->GetKnownRecipes();
	}
	if (const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this))
	{
		Save->PrologueStep = static_cast<uint8>(Prologue->GetStep());
	}
	if (const UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this))
	{
		Save->CompletedGoals = Goals->GetCompleted();
	}
	if (const UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(this))
	{
		Save->OwnedProperties = Properties->GetOwned();
		Save->RemovedLevelEquipment = Properties->GetRemovedLevelEquipment();
	}
	for (TActorIterator<AYosypEquipmentBase> It(GetWorld()); It; ++It)
	{
		FYosypEquipmentSave& Entry = Save->Equipment.AddDefaulted_GetRef();
		Entry.ActorName = It->GetFName();
		Entry.bPlacedByPlayer = It->IsPlacedByPlayer();
		Entry.EquipmentId = It->GetEquipmentId();
		Entry.Transform = It->GetActorTransform();
		It->WriteSave(Entry);
	}

	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
	UE_LOG(LogYosyp, Log, TEXT("Save '%s' (day %d, %.2f h): %s"), *SlotName, Save->Day, Save->Hour, bSaved ? TEXT("ok") : TEXT("FAILED"));
	return bSaved;
}

bool UYosypSaveSubsystem::LoadGame()
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (!Player || !Time || !HasSave())
	{
		return false;
	}
	const UYosypSaveGame* Save = Cast<UYosypSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Save || Save->Version != UYosypSaveGame::CurrentVersion)
	{
		UE_LOG(LogYosyp, Warning, TEXT("Save '%s' is missing or has an old format (version %d, need %d); ignored"),
			*SlotName, Save ? Save->Version : -1, UYosypSaveGame::CurrentVersion);
		return false;
	}

	Time->RestoreState(Save->Day, Save->Hour);

	if (UYosypBargainComponent* Bargain = Player->FindComponentByClass<UYosypBargainComponent>())
	{
		Bargain->Cancel();
	}
	Player->TeleportTo(Save->PlayerTransform.GetLocation(), Save->PlayerTransform.Rotator());
	if (AController* Controller = Player->GetController())
	{
		Controller->SetControlRotation(Save->ControlRotation);
	}
	if (UYosypHealthComponent* Health = Player->FindComponentByClass<UYosypHealthComponent>())
	{
		Health->RestoreState(Save->Health);
	}
	if (UYosypWalletComponent* Wallet = Player->FindComponentByClass<UYosypWalletComponent>())
	{
		Wallet->RestoreState(Save->Money, Save->EarnedToday, Save->SpentToday);
	}
	if (UYosypInventoryComponent* Inventory = Player->FindComponentByClass<UYosypInventoryComponent>())
	{
		Inventory->RestoreState(Save->Slots, Save->SelectedSlot);
	}
	if (UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		Reputation->RestoreState(Save->Reputation, Save->ReputationDeltaToday);
	}
	if (UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this))
	{
		Orders->RestoreState(Save->Orders, Save->NextOrderId, Save->OrdersCompleted, Save->OrdersFailed);
	}
	if (UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this))
	{
		Book->RestoreState(Save->KnownRecipes);
	}
	if (UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this))
	{
		Prologue->RestoreState(static_cast<EYosypPrologueStep>(FMath::Min<uint8>(Save->PrologueStep, static_cast<uint8>(EYosypPrologueStep::Done))));
	}
	if (UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this))
	{
		Goals->RestoreState(Save->CompletedGoals);
	}
	// F-07: власність; обладнання з карти, яке забрали, прибираємо; поставлене гравцем створюємо заново.
	TArray<FName> Removed;
	if (UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(this))
	{
		Properties->RestoreState(Save->OwnedProperties, Save->RemovedLevelEquipment);
		Removed = Properties->GetRemovedLevelEquipment();
	}
	for (TActorIterator<AYosypEquipmentBase> It(GetWorld()); It; ++It)
	{
		if (It->IsPlacedByPlayer() || Removed.Contains(It->GetFName()))
		{
			It->Destroy();
		}
	}
	for (const FYosypEquipmentSave& Entry : Save->Equipment)
	{
		if (Entry.bPlacedByPlayer)
		{
			if (AYosypEquipmentBase* Spawned = UYosypPlacementComponent::SpawnEquipment(GetWorld(), Entry.EquipmentId, Entry.Transform))
			{
				Spawned->ReadSave(Entry);
			}
		}
	}
	for (TActorIterator<AYosypEquipmentBase> It(GetWorld()); It; ++It)
	{
		const FName Name = It->GetFName();
		if (It->IsPlacedByPlayer() || !IsValid(*It))
		{
			continue;
		}
		if (const FYosypEquipmentSave* Entry = Save->Equipment.FindByPredicate([Name](const FYosypEquipmentSave& E) { return !E.bPlacedByPlayer && E.ActorName == Name; }))
		{
			It->ReadSave(*Entry);
		}
	}
	if (UYosypPoliceSubsystem* Police = UYosypPoliceSubsystem::Get(this))
	{
		Police->ResetForNewDay();
	}

	UE_LOG(LogYosyp, Log, TEXT("Loaded '%s': day %d, %.2f h, %d UAH"), *SlotName, Save->Day, Save->Hour, Save->Money);
	return true;
}
