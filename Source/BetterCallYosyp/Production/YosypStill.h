#pragma once

#include "CoreMinimal.h"
#include "Production/YosypEquipmentBase.h"
#include "YosypStill.generated.h"

UENUM(BlueprintType)
enum class EYosypStillState : uint8
{
	Idle,
	/** Перегін іде автоматично (F-01.3). */
	Distilling,
	/** Напій готовий, чекає на розлив у пляшки (F-01.4). */
	ReadyToBottle
};

/**
 * Самогонний апарат. Брагу отримує автоматично від з'єднаного чана, сам жене напій,
 * а гравець розливає його в порожні пляшки (E біля апарата).
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypStill : public AYosypEquipmentBase
{
	GENERATED_BODY()

public:
	AYosypStill();

	UFUNCTION(BlueprintPure, Category = "Yosyp|Production")
	EYosypStillState GetState() const { return State; }

	/** Чи може апарат зараз прийняти брагу. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Production")
	bool CanAcceptBatch() const { return State == EYosypStillState::Idle; }

	/** Почати перегін партії за рецептом. Викликає чан. */
	bool StartDistillation(FName RecipeId, int32 Quality);

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;
	virtual void FinishTimerNow() override;
	virtual void WriteSave(FYosypEquipmentSave& Out) const override;
	virtual void ReadSave(const FYosypEquipmentSave& In) override;

protected:
	virtual void BeginPlay() override;

private:
	void SetState(EYosypStillState NewState);
	void FinishDistillation();

	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	EYosypStillState State = EYosypStillState::Idle;

	/** ID напою, що жениться або чекає на розлив. */
	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	FName Product;

	/** Скільки пляшок ще можна розлити. */
	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	int32 BottlesLeft = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	int32 Quality = 0;

	FTimerHandle DistillTimer;
};
