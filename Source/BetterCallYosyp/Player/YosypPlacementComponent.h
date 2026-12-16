#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YosypPlacementComponent.generated.h"

class AYosypEquipmentBase;
class AYosypProperty;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Розстановка обладнання за сіткою (F-07). Вмикається сама, коли в руці «коробка» обладнання (категорія Equipment):
 * на підлозі видно плиту-примарку під розмір обладнання — зелену, якщо можна поставити, червону — якщо ні.
 * E — поставити, R — повернути на 90°. Порожнє обладнання на своїй власності R забирає назад в інвентар.
 */
UCLASS(ClassGroup = (Yosyp), meta = (BlueprintSpawnableComponent))
class BETTERCALLYOSYP_API UYosypPlacementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYosypPlacementComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** У руці обладнання — режим розстановки. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Placement")
	bool IsPlacing() const { return !HeldEquipment.IsNone(); }

	/** Чи можна поставити туди, куди зараз дивиться Йосип. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Placement")
	bool IsPlacementValid() const { return bValid; }

	/** Підказка для HUD. */
	FText GetPrompt() const;

	/** Повернути на 90°. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Placement")
	void Rotate();

	/** Оновити стан за точкою на підлозі (тік робить це за поглядом; тести — напряму). */
	void EvaluateAt(const FVector& FloorPoint);

	/** Поставити обладнання з руки. Повертає поставлений актор. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Placement")
	AYosypEquipmentBase* TryPlace();

	/** Забрати порожнє обладнання в інвентар. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Placement")
	bool TryPickUp(AActor* Target);

	/** Чому Target не можна забрати (порожньо — можна). */
	static FText GetPickUpBlocker(const AActor* Interactor, const AYosypEquipmentBase& Target);

	/** Створити обладнання з таблиці (розстановка, завантаження збереження). */
	static AYosypEquipmentBase* SpawnEquipment(UWorld* World, FName EquipmentId, const FTransform& Transform);

	const FTransform& GetPlacementTransform() const { return PlacementTransform; }

private:
	/** Обладнання в руці (NAME_None — нема). */
	FName FindHeldEquipment() const;
	void UpdateGhost();

	FName HeldEquipment;
	int32 RotationSteps = 0;
	bool bValid = false;
	bool bHasPoint = false;
	FText Blocker;
	FTransform PlacementTransform;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Ghost;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GhostMaterial;
};
