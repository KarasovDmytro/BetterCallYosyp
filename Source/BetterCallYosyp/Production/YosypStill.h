#pragma once

#include "CoreMinimal.h"
#include "Production/YosypEquipmentBase.h"
#include "YosypStill.generated.h"

class UAudioComponent;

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
	bool CanAcceptBatch() const { return State == EYosypStillState::Idle && !bBroken; }

	/** Зламаний (іржавий апарат на початку прологу, F-08): брагу не приймає, лагодять змійовиком. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Production")
	bool IsBroken() const { return bBroken; }

	void SetBroken(bool bInBroken) { bBroken = bInBroken; }

	/** Почати перегін партії за рецептом. Викликає чан. */
	bool StartDistillation(FName RecipeId, int32 Quality);

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;
	virtual void FinishTimerNow() override;
	virtual bool IsIdle() const override { return State == EYosypStillState::Idle; }
	virtual void WriteSave(FYosypEquipmentSave& Out) const override;
	virtual void ReadSave(const FYosypEquipmentSave& In) override;

	/** Якість, з якою зараз розіллються пляшки (з урахуванням «застояності»). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Production")
	int32 GetBottlingQuality() const;

	/** Перевести «годинник готовності» (тести). */
	void SetReadyAtHours(float Hours) { ReadyAtHours = Hours; }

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

	/** Якість партії з чана (F-01.5). */
	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	int32 Quality = 0;

	/** Коли напій став готовим (ігрові години); застояний довше за QualityStaleHours втрачає якість. */
	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	float ReadyAtHours = 0.f;

	FTimerHandle DistillTimer;

	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	bool bBroken = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WorkAudio;
};
