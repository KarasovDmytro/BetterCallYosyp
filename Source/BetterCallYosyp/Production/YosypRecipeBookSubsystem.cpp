#include "Production/YosypRecipeBookSubsystem.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/World.h"

UYosypRecipeBookSubsystem* UYosypRecipeBookSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypRecipeBookSubsystem>() : nullptr;
}

bool UYosypRecipeBookSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UYosypRecipeBookSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	ResetToDefaults();
}

void UYosypRecipeBookSubsystem::ResetToDefaults()
{
	Known.Reset();
	const TArray<FName> All = UYosypDataLibrary::GetAllRecipeIds();
	for (const FName Id : All)
	{
		const FYosypRecipeRow* Row = UYosypDataLibrary::FindRecipe(Id);
		if (Row && Row->KnownAtStart)
		{
			Known.Add(Id);
		}
	}
	if (Known.IsEmpty())
	{
		// Таблиця без KnownAtStart (не переімпортована): не блокувати гру — усе відомо.
		UE_LOG(LogYosyp, Warning, TEXT("No recipe has KnownAtStart; all recipes are known"));
		Known.Append(All);
	}
	LastDiscovered = NAME_None;
	LastDiscoveredTime = -1000.f;
}

bool UYosypRecipeBookSubsystem::IsProductKnown(FName ProductId) const
{
	for (const FName Id : Known)
	{
		const FYosypRecipeRow* Row = UYosypDataLibrary::FindRecipe(Id);
		if (Row && Row->Product == ProductId)
		{
			return true;
		}
	}
	return false;
}

bool UYosypRecipeBookSubsystem::Discover(FName RecipeId)
{
	if (RecipeId.IsNone() || Known.Contains(RecipeId) || !UYosypDataLibrary::FindRecipe(RecipeId))
	{
		return false;
	}
	Known.Add(RecipeId);
	LastDiscovered = RecipeId;
	LastDiscoveredTime = GetWorld()->GetTimeSeconds();
	UE_LOG(LogYosyp, Log, TEXT("New recipe discovered: %s"), *RecipeId.ToString());
	OnRecipeDiscovered.Broadcast(RecipeId);
	return true;
}

TArray<FName> UYosypRecipeBookSubsystem::GetKnownRecipes() const
{
	TArray<FName> Result;
	for (const FName Id : UYosypDataLibrary::GetAllRecipeIds())
	{
		if (Known.Contains(Id))
		{
			Result.Add(Id);
		}
	}
	return Result;
}

void UYosypRecipeBookSubsystem::RestoreState(const TArray<FName>& InKnown)
{
	if (InKnown.IsEmpty())
	{
		return;
	}
	Known.Reset();
	for (const FName Id : InKnown)
	{
		if (UYosypDataLibrary::FindRecipe(Id))
		{
			Known.Add(Id);
		}
	}
}
