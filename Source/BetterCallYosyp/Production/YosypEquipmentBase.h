#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "YosypEquipmentBase.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Спільна основа виробничого обладнання (чан, апарат).
 * Поки немає арту, стан видно за кольором заглушки (GDD F-01 «Фідбек»).
 * Анімації й звуки додаються в Blueprint-нащадку через подію OnEquipmentStateChanged.
 */
UCLASS(Abstract)
class BETTERCALLYOSYP_API AYosypEquipmentBase : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypEquipmentBase();

	/** Миттєво завершити поточний таймер (бродіння чи перегін): за ніч, чит YosypFinishProduction, тести. */
	virtual void FinishTimerNow() {}

	/** Завершити все виробництво на рівні: чан віддає брагу в апарат, апарат доганяє (за ніч). */
	static void FinishAllInWorld(UWorld* World);

protected:
	virtual void BeginPlay() override;

	/** Викликається при кожній зміні стану. Реалізуй у Blueprint для анімацій, звуків, ефектів. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yosyp|Production")
	void OnEquipmentStateChanged();

	/** Оновити колір заглушки й сповістити Blueprint. */
	void NotifyStateChanged(const FLinearColor& StateColor);

	/** Секунди, що лишилися до кінця таймера; 0, якщо таймер не активний. */
	float GetTimerRemaining(const FTimerHandle& Handle) const;

	static FText FormatSeconds(float Seconds);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Назва обладнання в підказках. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp")
	FText DisplayName;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;
};
