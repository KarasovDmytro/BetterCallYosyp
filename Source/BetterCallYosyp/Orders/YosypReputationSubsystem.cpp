#include "Orders/YosypReputationSubsystem.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/World.h"

UYosypReputationSubsystem* UYosypReputationSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypReputationSubsystem>() : nullptr;
}

bool UYosypReputationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UYosypReputationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	MaxReputation = FMath::Max(1, FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("ReputationMax"), 100.f)));
	// Збережене значення підставляє UYosypSaveSubsystem після старту.
	Reputation = FMath::Clamp(FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("ReputationStart"), 10.f)), 0, MaxReputation);
	DeltaToday = 0;
}

void UYosypReputationSubsystem::AddReputation(int32 Delta, const FString& Reason)
{
	const int32 Old = Reputation;
	Reputation = FMath::Clamp(Reputation + Delta, 0, MaxReputation);
	const int32 Applied = Reputation - Old;
	DeltaToday += Applied;
	UE_LOG(LogYosyp, Log, TEXT("Reputation %+d (%s): %d"), Delta, *Reason, Reputation);
	if (Applied != 0)
	{
		OnReputationChanged.Broadcast(Reputation, Applied);
	}
}

void UYosypReputationSubsystem::AddFromBalance(FName BalanceKey, const FString& Reason)
{
	AddReputation(FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(BalanceKey, 0.f)), Reason);
}

void UYosypReputationSubsystem::SetReputation(int32 NewReputation)
{
	AddReputation(NewReputation - Reputation, TEXT("set"));
}

void UYosypReputationSubsystem::RestoreState(int32 InReputation, int32 InDeltaToday)
{
	const int32 Old = Reputation;
	Reputation = FMath::Clamp(InReputation, 0, MaxReputation);
	DeltaToday = InDeltaToday;
	OnReputationChanged.Broadcast(Reputation, Reputation - Old);
}
