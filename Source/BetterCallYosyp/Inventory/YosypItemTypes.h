#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "YosypItemTypes.generated.h"

/** Категорія предмета (GDD 6.1 «Ресурси та економіка»). */
UENUM(BlueprintType)
enum class EYosypItemCategory : uint8
{
	/** Сировина для чана: цукор, дріжджі, перець... */
	Ingredient,
	/** Розхідники: порожні пляшки. */
	Consumable,
	/** Товар: готові напої. Вилучається при арешті (F-05.5). */
	Product,
	/** Інше: подушка з прологу тощо. */
	Misc
};

/** Рядок таблиці предметів Data/Items.csv → /Game/Data/DT_Items. Назва рядка — ID предмета. */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypItemRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Назва для гравця. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	EYosypItemCategory Category = EYosypItemCategory::Misc;

	/** Скільки штук вміщує один слот інвентаря. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "1"))
	int32 MaxStack = 1;

	/** Ціна в магазині, грн. 0 — у магазинах не продається. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0"))
	int32 BuyPrice = 0;

	/** Базова ціна продажу клієнту, грн (для напоїв). Ціна = f(інгредієнти, якість) — GDD 6.1; поки лише база. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "0"))
	int32 SellPrice = 0;
};

/** Рядок таблиці балансу Data/Balance.csv → /Game/Data/DT_Balance. Назва рядка — ключ параметра. */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypBalanceRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Balance")
	float Value = 0.f;

	/** Що означає параметр і звідки взялося значення. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Balance")
	FString Comment;
};

/** Рядок таблиці рецептів Data/Recipes.csv → /Game/Data/DT_Recipes (F-02). Назва рядка — ID рецепта. */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypRecipeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** ID готового напою з Data/Items.csv. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	FName Product;

	/** Точний склад чана: ID інгредієнта → кількість. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	TMap<FName, int32> Ingredients;

	/** Скільки пляшок дає одна партія. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = "1"))
	int32 Bottles = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	FString Comment;
};

/** Стопка однакових предметів в одному слоті. */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypItemStack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (ClampMin = "0"))
	int32 Count = 0;

	/**
	 * Якість напою (F-01.5). Стопки з різною якістю не змішуються.
	 * Формула якості визначається пізніше; поки всюди 0.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (ClampMin = "0"))
	int32 Quality = 0;

	bool IsEmpty() const { return Count <= 0 || ItemId.IsNone(); }
	bool CanMergeWith(FName InItemId, int32 InQuality) const { return ItemId == InItemId && Quality == InQuality; }
};
