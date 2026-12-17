#pragma once

#include "CoreMinimal.h"
#include "Production/YosypEquipmentBase.h"
#include "YosypFermenter.generated.h"

class AYosypStill;
class UAudioComponent;

UENUM(BlueprintType)
enum class EYosypFermenterState : uint8
{
	Empty,
	/** Є інгредієнти, бродіння ще не запущено. */
	Loaded,
	/** Брага бродить (F-01.2). */
	Fermenting,
	/** Брага готова, але апарат зайнятий або не під'єднаний. */
	WaitingForStill
};

/**
 * Чан (F-01.1–F-01.2). Гравець з інгредієнтом у руці тисне E — кладе одну штуку.
 * З порожніми руками (чи не з інгредієнтом): якщо склад точно збігається з рецептом —
 * запускає бродіння, інакше забирає інгредієнти назад.
 * Після бродіння брага сама переходить у з'єднаний апарат (F-01.3).
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypFermenter : public AYosypEquipmentBase
{
	GENERATED_BODY()

public:
	AYosypFermenter();

	UFUNCTION(BlueprintPure, Category = "Yosyp|Production")
	EYosypFermenterState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Production")
	const TMap<FName, int32>& GetContents() const { return Contents; }

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;
	virtual void FinishTimerNow() override;
	virtual bool IsIdle() const override { return State == EYosypFermenterState::Empty && Contents.IsEmpty(); }

	/** Апарат, куди піде брага (може бути nullptr). */
	AYosypStill* GetLinkedStill() const { return Still; }
	virtual void WriteSave(FYosypEquipmentSave& Out) const override;
	virtual void ReadSave(const FYosypEquipmentSave& In) override;

protected:
	virtual void BeginPlay() override;

	/** Апарат, куди йде брага. Якщо не задано, на старті береться найближчий. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Yosyp|Production")
	TObjectPtr<AYosypStill> Still;

private:
	enum class EAction : uint8 { None, AddIngredient, StartFermentation, TakeBack };

	/** Що зробить E зараз; OutIngredient — ID інгредієнта в руці для AddIngredient. */
	EAction GetAction(const APawn* Interactor, FName& OutIngredient) const;
	FText DescribeContents() const;

	void SetState(EYosypFermenterState NewState);
	void FinishFermentation();
	void TryTransferToStill();
	/** Найближчий апарат у межах EquipmentLinkRange (вільний — у пріоритеті). */
	AYosypStill* FindNearbyStill() const;

	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	EYosypFermenterState State = EYosypFermenterState::Empty;

	/** Що лежить у чані: ID інгредієнта → кількість. */
	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	TMap<FName, int32> Contents;

	/** Рецепт партії, що бродить або чекає на апарат. */
	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	FName BatchRecipe;

	/** Якість партії (F-01.5): база + «щедра порція» (+ обладнання — F-07). */
	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Production")
	int32 BatchQuality = 0;

	FTimerHandle FermentTimer;
	FTimerHandle RetryTransferTimer;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WorkAudio;
};
