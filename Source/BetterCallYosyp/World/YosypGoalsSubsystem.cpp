#include "World/YosypGoalsSubsystem.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"
#include "Core/YosypGameSettings.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Production/YosypEquipmentBase.h"
#include "Production/YosypRecipeBookSubsystem.h"
#include "World/YosypPrologueSubsystem.h"
#include "World/YosypPropertySubsystem.h"

namespace
{
	const UDataTable* GoalsTable()
	{
		return GetDefault<UYosypGameSettings>()->GoalsTable.LoadSynchronous();
	}
}

UYosypGoalsSubsystem* UYosypGoalsSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypGoalsSubsystem>() : nullptr;
}

bool UYosypGoalsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UYosypGoalsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UYosypGoalsSubsystem, STATGROUP_Tickables);
}

const FYosypGoalRow* UYosypGoalsSubsystem::FindGoal(FName GoalId)
{
	const UDataTable* Table = GoalsTable();
	return Table && !GoalId.IsNone() ? Table->FindRow<FYosypGoalRow>(GoalId, TEXT("FindGoal"), false) : nullptr;
}

TArray<FName> UYosypGoalsSubsystem::GetGoalIds() const
{
	const UDataTable* Table = GoalsTable();
	TArray<FName> Ids = Table ? Table->GetRowNames() : TArray<FName>();
	Ids.StableSort([](const FName& A, const FName& B)
	{
		const FYosypGoalRow* RowA = FindGoal(A);
		const FYosypGoalRow* RowB = FindGoal(B);
		return (RowA ? RowA->Order : 0) < (RowB ? RowB->Order : 0);
	});
	return Ids;
}

FName UYosypGoalsSubsystem::GetCurrentGoal() const
{
	for (const FName Id : GetGoalIds())
	{
		if (!Completed.Contains(Id))
		{
			return Id;
		}
	}
	return NAME_None;
}

int32 UYosypGoalsSubsystem::GetProgress(FName GoalId) const
{
	const FYosypGoalRow* Row = FindGoal(GoalId);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Row)
	{
		return 0;
	}
	switch (Row->Type)
	{
	case EYosypGoalType::KnownRecipes:
	{
		const UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this);
		return Book ? Book->GetKnownRecipes().Num() : 0;
	}
	case EYosypGoalType::Money:
	{
		const UYosypWalletComponent* Wallet = Player ? Player->FindComponentByClass<UYosypWalletComponent>() : nullptr;
		return Wallet ? Wallet->GetMoney() : 0;
	}
	case EYosypGoalType::Reputation:
	{
		const UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this);
		return Reputation ? Reputation->GetReputation() : 0;
	}
	case EYosypGoalType::Equipment:
	{
		int32 Count = 0;
		for (TActorIterator<AYosypEquipmentBase> It(GetWorld()); It; ++It)
		{
			Count += IsValid(*It) && It->GetEquipmentId() == Row->Param ? 1 : 0;
		}
		const UYosypInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
		return Count + (Inventory ? Inventory->CountItem(Row->Param) : 0);
	}
	case EYosypGoalType::Property:
	{
		const UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(this);
		return Properties && Properties->IsOwned(Row->Param) ? 1 : 0;
	}
	default:
		return 0;
	}
}

bool UYosypGoalsSubsystem::IsSatisfied(FName GoalId) const
{
	const FYosypGoalRow* Row = FindGoal(GoalId);
	return Row && GetProgress(GoalId) >= FMath::Max(1, Row->Target);
}

void UYosypGoalsSubsystem::Evaluate()
{
	if (UYosypPrologueSubsystem::IsRunning(this))
	{
		return; // у навчанні — своє завдання
	}
	// По черзі: виконана поточна відкриває наступну (одна за раз, щоб кожен жарт встигли прочитати).
	const FName Current = GetCurrentGoal();
	if (!Current.IsNone() && IsSatisfied(Current))
	{
		Completed.Add(Current);
		LastCompleted = Current;
		LastCompletedTime = GetWorld()->GetTimeSeconds();
		UE_LOG(LogYosyp, Log, TEXT("Goal completed: %s (%d done)"), *Current.ToString(), Completed.Num());
	}
}

void UYosypGoalsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	CheckTimer -= DeltaTime;
	if (CheckTimer > 0.f || !GetWorld()->HasBegunPlay())
	{
		return;
	}
	CheckTimer = 0.5f;
	// Наступна ціль — не раніше, ніж зникне жарт попередньої.
	if (GetWorld()->GetTimeSeconds() - LastCompletedTime >= UYosypDataLibrary::GetBalanceValue(TEXT("GoalJokeSeconds"), 6.f))
	{
		Evaluate();
	}
}

void UYosypGoalsSubsystem::RestoreState(const TArray<FName>& InCompleted)
{
	Completed = InCompleted;
	LastCompleted = NAME_None;
	LastCompletedTime = -100.f;
}
