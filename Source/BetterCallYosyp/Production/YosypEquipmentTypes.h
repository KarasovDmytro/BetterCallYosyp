#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "YosypEquipmentTypes.generated.h"

UENUM(BlueprintType)
enum class EYosypEquipmentKind : uint8
{
	Fermenter,
	Still
};

/**
 * Рядок таблиці обладнання Data/Equipment.csv → /Game/Data/DT_Equipment (F-07).
 * Назва рядка — ID обладнання; той самий ID має предмет-«коробка» в Data/Items.csv (категорія Equipment).
 */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypEquipmentRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment")
	EYosypEquipmentKind Kind = EYosypEquipmentKind::Fermenter;

	/** Рівень 1–3: стартове, краще, найкраще. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (ClampMin = "1"))
	int32 Tier = 1;

	/** У скільки разів швидше бродить чи жене (F-01.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (ClampMin = "0.1"))
	float SpeedMultiplier = 1.f;

	/** Скільки додає до якості напою (F-01.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment")
	int32 QualityBonus = 0;

	/** Розмір на сітці розстановки, клітинок (EquipmentGridCell у балансі). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (ClampMin = "1"))
	int32 SizeX = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (ClampMin = "1"))
	int32 SizeY = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment")
	FString Comment;
};

/** Рядок таблиці місць Data/Properties.csv → /Game/Data/DT_Properties (F-07). Назва рядка — ID місця. */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypPropertyRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Property")
	FText DisplayName;

	/** Ціна купівлі, грн. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Property", meta = (ClampMin = "0"))
	int32 Price = 0;

	/** Власне з початку гри (халупа). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Property")
	bool OwnedAtStart = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Property")
	FString Comment;
};
