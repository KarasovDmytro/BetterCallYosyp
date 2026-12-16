#include "World/YosypPropertySubsystem.h"

#include "Core/YosypDataLibrary.h"
#include "Engine/World.h"

UYosypPropertySubsystem* UYosypPropertySubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypPropertySubsystem>() : nullptr;
}

bool UYosypPropertySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UYosypPropertySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	ResetToDefaults();
}

void UYosypPropertySubsystem::ResetToDefaults()
{
	Owned.Reset();
	RemovedLevelEquipment.Reset();
	for (const FName Id : UYosypDataLibrary::GetAllPropertyIds())
	{
		const FYosypPropertyRow* Row = UYosypDataLibrary::FindProperty(Id);
		if (Row && Row->OwnedAtStart)
		{
			Owned.Add(Id);
		}
	}
}

void UYosypPropertySubsystem::SetOwned(FName PropertyId, bool bOwned)
{
	if (bOwned && !Owned.Contains(PropertyId))
	{
		Owned.Add(PropertyId);
		OnPropertyBought.Broadcast(PropertyId);
	}
	else if (!bOwned)
	{
		Owned.Remove(PropertyId);
	}
}

void UYosypPropertySubsystem::RestoreState(const TArray<FName>& InOwned, const TArray<FName>& InRemovedLevelEquipment)
{
	if (!InOwned.IsEmpty())
	{
		Owned = TSet<FName>(InOwned);
	}
	RemovedLevelEquipment = TSet<FName>(InRemovedLevelEquipment);
}
