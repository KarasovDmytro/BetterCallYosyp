#include "Core/YosypDataLibrary.h"

#include "BetterCallYosyp.h"
#include "Core/YosypGameSettings.h"
#include "Engine/DataTable.h"

namespace
{
	UDataTable* LoadTable(const TSoftObjectPtr<UDataTable>& Ref, const TCHAR* What)
	{
		UDataTable* Table = Ref.LoadSynchronous();
		if (!Table)
		{
			static TSet<FString> Reported;
			if (!Reported.Contains(What))
			{
				Reported.Add(What);
				UE_LOG(LogYosyp, Error, TEXT("%s table is not set or missing (%s). Run ./scripts/import-data.sh"),
					What, *Ref.ToString());
			}
		}
		return Table;
	}
}

const FYosypItemRow* UYosypDataLibrary::FindItemRow(FName ItemId)
{
	if (ItemId.IsNone())
	{
		return nullptr;
	}
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->ItemsTable, TEXT("Items"));
	return Table ? Table->FindRow<FYosypItemRow>(ItemId, TEXT("FindItemRow"), /*bWarnIfRowMissing*/ false) : nullptr;
}

bool UYosypDataLibrary::GetItemInfo(FName ItemId, FYosypItemRow& OutRow)
{
	if (const FYosypItemRow* Row = FindItemRow(ItemId))
	{
		OutRow = *Row;
		return true;
	}
	return false;
}

FText UYosypDataLibrary::GetItemDisplayName(FName ItemId)
{
	const FYosypItemRow* Row = FindItemRow(ItemId);
	return Row ? Row->DisplayName : FText::FromName(ItemId);
}

float UYosypDataLibrary::GetBalanceValue(FName Key, float Fallback)
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->BalanceTable, TEXT("Balance"));
	const FYosypBalanceRow* Row = Table ? Table->FindRow<FYosypBalanceRow>(Key, TEXT("GetBalanceValue"), false) : nullptr;
	if (!Row)
	{
		UE_LOG(LogYosyp, Warning, TEXT("Balance key '%s' not found, using fallback %g. Add it to Data/Balance.csv"),
			*Key.ToString(), Fallback);
		return Fallback;
	}
	return Row->Value;
}

const FYosypRecipeRow* UYosypDataLibrary::FindRecipeByIngredients(const TMap<FName, int32>& Contents, FName* OutRecipeId)
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->RecipesTable, TEXT("Recipes"));
	if (!Table || Contents.IsEmpty())
	{
		return nullptr;
	}
	for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
	{
		const FYosypRecipeRow* Row = reinterpret_cast<const FYosypRecipeRow*>(Pair.Value);
		if (Row->Ingredients.OrderIndependentCompareEqual(Contents))
		{
			if (OutRecipeId)
			{
				*OutRecipeId = Pair.Key;
			}
			return Row;
		}
	}
	return nullptr;
}

const FYosypRecipeRow* UYosypDataLibrary::FindRecipe(FName RecipeId)
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->RecipesTable, TEXT("Recipes"));
	return Table ? Table->FindRow<FYosypRecipeRow>(RecipeId, TEXT("FindRecipe"), false) : nullptr;
}

const FYosypClientRow* UYosypDataLibrary::FindClient(FName ClientId)
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->ClientsTable, TEXT("Clients"));
	return Table ? Table->FindRow<FYosypClientRow>(ClientId, TEXT("FindClient"), false) : nullptr;
}

int32 UYosypDataLibrary::GetBudgetAmount(EYosypBudget Budget)
{
	const TCHAR* Key = Budget == EYosypBudget::High ? TEXT("BudgetHigh") : Budget == EYosypBudget::Medium ? TEXT("BudgetMedium") : TEXT("BudgetLow");
	return FMath::Max(0, FMath::RoundToInt(GetBalanceValue(Key, 0.f)));
}

TArray<FName> UYosypDataLibrary::GetAllClientIds()
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->ClientsTable, TEXT("Clients"));
	return Table ? Table->GetRowNames() : TArray<FName>();
}

TArray<FName> UYosypDataLibrary::GetAllItemIds()
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->ItemsTable, TEXT("Items"));
	return Table ? Table->GetRowNames() : TArray<FName>();
}
