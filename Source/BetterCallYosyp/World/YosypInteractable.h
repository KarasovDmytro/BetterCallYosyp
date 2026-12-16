#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "YosypInteractable.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UYosypInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Усе, з чим гравець взаємодіє клавішею E: чан, апарат, пляшки, прилавок, клієнт.
 * Реалізуй в C++-класі (функції з суфіксом _Implementation) або в Blueprint
 * (Class Settings → Interfaces → Add → YosypInteractable).
 */
class BETTERCALLYOSYP_API IYosypInteractable
{
	GENERATED_BODY()

public:
	/** Текст підказки під прицілом, наприклад «Чан: залити воду». */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Yosyp|Interaction")
	FText GetInteractionPrompt(APawn* Interactor) const;

	/** Чи можна взаємодіяти зараз. Якщо false, підказка не показується. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Yosyp|Interaction")
	bool CanInteract(APawn* Interactor) const;

	/** Викликається, коли гравець натиснув E, дивлячись на цей об'єкт. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Yosyp|Interaction")
	void Interact(APawn* Interactor);

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const { return FText::GetEmpty(); }
	virtual bool CanInteract_Implementation(APawn* Interactor) const { return true; }
	virtual void Interact_Implementation(APawn* Interactor) {}
};
