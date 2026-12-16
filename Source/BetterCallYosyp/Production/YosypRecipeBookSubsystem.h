#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypRecipeBookSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYosypRecipeDiscoveredSignature, FName, RecipeId);

/**
 * Записник рецептів (F-02): які рецепти Йосип уже знає.
 * На старті відомі рецепти з KnownAtStart у Data/Recipes.csv; решта відкривається першою вдалою варкою.
 * Клієнти замовляють лише відомі напої. Записник видно на телефоні (Q).
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypRecipeBookSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypRecipeBookSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Recipes")
	bool IsKnown(FName RecipeId) const { return Known.Contains(RecipeId); }

	/** Чи знає Йосип хоч один рецепт цього напою. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Recipes")
	bool IsProductKnown(FName ProductId) const;

	/** Відкрити рецепт. Повертає true, якщо він новий. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Recipes")
	bool Discover(FName RecipeId);

	/** Скинути до стартового набору (нова гра, тести). */
	void ResetToDefaults();

	/** Відомі рецепти в порядку таблиці. */
	TArray<FName> GetKnownRecipes() const;

	/** Відновити зі збереження (F-09). Порожній список — старе збереження: лишити стартовий набір. */
	void RestoreState(const TArray<FName>& InKnown);

	/** Останній відкритий рецепт і час (для повідомлення на HUD). */
	FName GetLastDiscovered() const { return LastDiscovered; }
	float GetLastDiscoveredTime() const { return LastDiscoveredTime; }

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Recipes")
	FYosypRecipeDiscoveredSignature OnRecipeDiscovered;

private:
	TSet<FName> Known;
	FName LastDiscovered;
	float LastDiscoveredTime = -1000.f;
};
