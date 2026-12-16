#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Inventory/YosypItemTypes.h"
#include "Orders/YosypClientTypes.h"
#include "YosypDataLibrary.generated.h"

/** Доступ до таблиць даних гри (предмети, баланс) з C++ і Blueprint. */
UCLASS()
class BETTERCALLYOSYP_API UYosypDataLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Рядок предмета або nullptr, якщо такого ID немає. */
	static const FYosypItemRow* FindItemRow(FName ItemId);

	UFUNCTION(BlueprintPure, Category = "Yosyp|Data")
	static bool GetItemInfo(FName ItemId, FYosypItemRow& OutRow);

	/** Назва предмета для гравця; якщо предмета немає в таблиці — його ID. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Data")
	static FText GetItemDisplayName(FName ItemId);

	/** Значення з таблиці балансу; якщо ключа немає — Fallback і попередження в лог. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Data")
	static float GetBalanceValue(FName Key, float Fallback);

	/** Рецепт, склад якого точно збігається з Contents. Повертає nullptr, якщо такого немає. */
	static const FYosypRecipeRow* FindRecipeByIngredients(const TMap<FName, int32>& Contents, FName* OutRecipeId = nullptr);

	static const FYosypRecipeRow* FindRecipe(FName RecipeId);

	static const FYosypClientRow* FindClient(FName ClientId);

	/** Максимальна сума за пляшку для рівня бюджету (BudgetLow/Medium/High у Data/Balance.csv). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Data")
	static int32 GetBudgetAmount(EYosypBudget Budget);

	/** Усі ID архетипів клієнтів; випадний список у полях ClientId. */
	UFUNCTION()
	static TArray<FName> GetAllClientIds();

	/** Усі ID предметів; використовується як випадний список у полях ItemId. */
	UFUNCTION()
	static TArray<FName> GetAllItemIds();
};
