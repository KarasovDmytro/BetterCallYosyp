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

const FYosypRecipeRow* UYosypDataLibrary::FindRecipeForBatch(const TMap<FName, int32>& Contents, FName* OutRecipeId, bool* bOutGenerous)
{
	if (bOutGenerous)
	{
		*bOutGenerous = false;
	}
	if (const FYosypRecipeRow* Exact = FindRecipeByIngredients(Contents, OutRecipeId))
	{
		return Exact;
	}
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->RecipesTable, TEXT("Recipes"));
	if (!Table || Contents.IsEmpty())
	{
		return nullptr;
	}
	for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
	{
		const FYosypRecipeRow* Row = reinterpret_cast<const FYosypRecipeRow*>(Pair.Value);
		FName Base;
		int32 BaseCount = 0;
		for (const TPair<FName, int32>& Ingredient : Row->Ingredients)
		{
			if (Ingredient.Value > BaseCount)
			{
				Base = Ingredient.Key;
				BaseCount = Ingredient.Value;
			}
		}
		TMap<FName, int32> Generous = Row->Ingredients;
		if (Base.IsNone())
		{
			continue;
		}
		Generous[Base] += 1;
		if (Generous.OrderIndependentCompareEqual(Contents))
		{
			if (OutRecipeId)
			{
				*OutRecipeId = Pair.Key;
			}
			if (bOutGenerous)
			{
				*bOutGenerous = true;
			}
			return Row;
		}
	}
	return nullptr;
}

const FYosypRecipeRow* UYosypDataLibrary::FindRecipeForProduct(FName ProductId, FName* OutRecipeId)
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->RecipesTable, TEXT("Recipes"));
	if (!Table || ProductId.IsNone())
	{
		return nullptr;
	}
	for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
	{
		const FYosypRecipeRow* Row = reinterpret_cast<const FYosypRecipeRow*>(Pair.Value);
		if (Row->Product == ProductId)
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

TArray<FName> UYosypDataLibrary::GetAllRecipeIds()
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->RecipesTable, TEXT("Recipes"));
	return Table ? Table->GetRowNames() : TArray<FName>();
}

int32 UYosypDataLibrary::GetEffectiveQuality(int32 Quality)
{
	const int32 Max = FMath::Max(1, FMath::RoundToInt(GetBalanceValue(TEXT("QualityMax"), 5.f)));
	const int32 Base = FMath::Clamp(FMath::RoundToInt(GetBalanceValue(TEXT("QualityBase"), 3.f)), 1, Max);
	return Quality <= 0 ? Base : FMath::Clamp(Quality, 1, Max);
}

float UYosypDataLibrary::GetQualityPriceMultiplier(int32 Quality)
{
	const float Base = GetBalanceValue(TEXT("QualityBase"), 3.f);
	return FMath::Max(0.1f, 1.f + (GetEffectiveQuality(Quality) - Base) * GetBalanceValue(TEXT("QualityPriceStep"), 0.15f));
}

float UYosypDataLibrary::GetDrinkAggressionChance(int32 Quality)
{
	const float Base = GetBalanceValue(TEXT("QualityBase"), 3.f);
	const float Factor = 1.f + (Base - GetEffectiveQuality(Quality)) * GetBalanceValue(TEXT("ClientAggressionLowQualityStep"), 0.5f);
	return FMath::Clamp(GetBalanceValue(TEXT("ClientAggressionChance"), 0.25f) * Factor, 0.f, 1.f);
}

FText UYosypDataLibrary::FormatQuality(int32 Quality)
{
	return FText::Format(NSLOCTEXT("YosypData", "Quality", "якість {0}/{1}"),
		GetEffectiveQuality(Quality), FMath::RoundToInt(GetBalanceValue(TEXT("QualityMax"), 5.f)));
}

FText UYosypDataLibrary::GetStackDisplayName(FName ItemId, int32 Quality)
{
	const FYosypItemRow* Row = FindItemRow(ItemId);
	if (!Row || Row->Category != EYosypItemCategory::Product)
	{
		return GetItemDisplayName(ItemId);
	}
	return FText::Format(NSLOCTEXT("YosypData", "ProductWithQuality", "{0} ({1})"), Row->DisplayName, FormatQuality(Quality));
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

const FYosypEquipmentRow* UYosypDataLibrary::FindEquipment(FName EquipmentId)
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->EquipmentTable, TEXT("Equipment"));
	return Table && !EquipmentId.IsNone() ? Table->FindRow<FYosypEquipmentRow>(EquipmentId, TEXT("FindEquipment"), false) : nullptr;
}

const FYosypPropertyRow* UYosypDataLibrary::FindProperty(FName PropertyId)
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->PropertiesTable, TEXT("Properties"));
	return Table && !PropertyId.IsNone() ? Table->FindRow<FYosypPropertyRow>(PropertyId, TEXT("FindProperty"), false) : nullptr;
}

TArray<FName> UYosypDataLibrary::GetAllEquipmentIds()
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->EquipmentTable, TEXT("Equipment"));
	return Table ? Table->GetRowNames() : TArray<FName>();
}

TArray<FName> UYosypDataLibrary::GetAllPropertyIds()
{
	const UDataTable* Table = LoadTable(GetDefault<UYosypGameSettings>()->PropertiesTable, TEXT("Properties"));
	return Table ? Table->GetRowNames() : TArray<FName>();
}
