#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "YosypProperty.generated.h"

class AYosypEquipmentBase;
class UBoxComponent;
class UStaticMeshComponent;
struct FYosypPropertyRow;

/**
 * Місце проживання (F-07): халупа, підвал, сарай. Зона-коробка на карті (в грі невидима) і табличка біля входу.
 * Ціна й назва — у Data/Properties.csv (PropertyId); місткість — площа зони в клітинках сітки (EquipmentGridCell).
 * Табличка: E — купити, якщо місце не твоє. На власному місці обладнання ставиться за сіткою (UYosypPlacementComponent).
 * Низ коробки — рівень підлоги; коробка має покривати лише підлогу приміщення, без стін.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypProperty : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypProperty();

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Property")
	FName GetPropertyId() const { return PropertyId; }

	const FYosypPropertyRow* GetRow() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Property")
	FText GetDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Property")
	bool IsOwned() const;

	/** Точка всередині зони. */
	bool ContainsPoint(const FVector& Point) const;

	/** Місце, у якому стоїть точка (nullptr — ні в якому). */
	static AYosypProperty* FindAt(const UWorld* World, const FVector& Point);

	/** Місткість: скільки клітинок сітки вміщує підлога. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Property")
	int32 GetCapacityCells() const;

	/** Скільки клітинок займає обладнання всередині. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Property")
	int32 GetUsedCells() const;

	/**
	 * Розрахувати місце для обладнання за сіткою.
	 * Point — куди дивиться гравець, RotationSteps — поворот на 90°.
	 * OutTransform — центр на підлозі (низ коробки). Повертає, чи поміщається й не налазить на інше обладнання.
	 */
	bool ComputePlacement(FName EquipmentId, const FVector& Point, int32 RotationSteps, FTransform& OutTransform, const AActor* Ignore = nullptr) const;

	/** Прямокутник обладнання в локальних координатах зони (XY: центр і половини розмірів). */
	bool GetFootprint(const AYosypEquipmentBase& Equipment, FVector2D& OutCenter, FVector2D& OutHalfSize) const;

	/** Розмір клітинки, см. */
	static float GetCellSize();

	/** Задати ID і розмір (чити, тести). */
	void Setup(FName InPropertyId, const FVector& HalfExtent);

	/** Коробка приміщення (для систем спавну всередині, наприклад плісняви в підвалі). */
	const UBoxComponent* GetAreaBox() const { return Area; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UBoxComponent> Area;

	/** Табличка біля входу: на неї дивляться, щоб купити місце. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Sign;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Property", meta = (GetOptions = "YosypDataLibrary.GetAllPropertyIds"))
	FName PropertyId;
};
