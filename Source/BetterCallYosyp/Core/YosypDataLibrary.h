#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Inventory/YosypItemTypes.h"
#include "Orders/YosypClientTypes.h"
#include "Production/YosypEquipmentTypes.h"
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

	/**
	 * Рецепт для партії в чані (F-01.5): точний склад або «щедра порція» —
	 * на одну одиницю основи (інгредієнта з найбільшою кількістю: цукор, мед) більше.
	 */
	static const FYosypRecipeRow* FindRecipeForBatch(const TMap<FName, int32>& Contents, FName* OutRecipeId = nullptr, bool* bOutGenerous = nullptr);

	/** Рецепт, що дає цей напій (перший знайдений). */
	static const FYosypRecipeRow* FindRecipeForProduct(FName ProductId, FName* OutRecipeId = nullptr);

	/** Усі ID рецептів у порядку таблиці. */
	static TArray<FName> GetAllRecipeIds();

	/** Якість 1..QualityMax; 0 (стара/невизначена) вважається QualityBase. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Data")
	static int32 GetEffectiveQuality(int32 Quality);

	/** Множник ціни напою від якості: 1 + (якість − база) × QualityPriceStep. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Data")
	static float GetQualityPriceMultiplier(int32 Quality);

	/** Шанс, що запальний клієнт полізе битися після напою такої якості (F-02: росте, коли якість низька). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Data")
	static float GetDrinkAggressionChance(int32 Quality);

	/** «якість 4/5» для підказок. */
	static FText FormatQuality(int32 Quality);

	/** Назва напою з якістю: «Перцівка (якість 4/5)»; для інших предметів — просто назва. */
	static FText GetStackDisplayName(FName ItemId, int32 Quality);

	static const FYosypRecipeRow* FindRecipe(FName RecipeId);

	static const FYosypClientRow* FindClient(FName ClientId);

	/** Обладнання (F-07) за ID; nullptr, якщо такого немає. */
	static const FYosypEquipmentRow* FindEquipment(FName EquipmentId);

	/** Місце проживання (F-07) за ID. */
	static const FYosypPropertyRow* FindProperty(FName PropertyId);

	UFUNCTION()
	static TArray<FName> GetAllEquipmentIds();

	UFUNCTION()
	static TArray<FName> GetAllPropertyIds();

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
