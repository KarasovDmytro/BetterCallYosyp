#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YosypInteractionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYosypFocusChangedSignature, AActor*, NewFocus);

/**
 * Шукає, на який інтерактивний об'єкт (IYosypInteractable) дивиться гравець,
 * і виконує взаємодію з ним. Промінь іде з точки огляду контролера (камери).
 */
UCLASS(ClassGroup = (Yosyp), meta = (BlueprintSpawnableComponent))
class BETTERCALLYOSYP_API UYosypInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYosypInteractionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Об'єкт під прицілом або nullptr. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Interaction")
	AActor* GetFocusedActor() const { return FocusedActor.Get(); }

	/** Підказка для об'єкта під прицілом; порожня, якщо об'єкта немає. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Interaction")
	FText GetFocusedPrompt() const;

	/** Взаємодіяти з об'єктом під прицілом. Повертає true, якщо взаємодія відбулася. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Interaction")
	bool TryInteract();

	/** Спрацьовує, коли під прицілом з'явився інший об'єкт (або зник). */
	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Interaction")
	FYosypFocusChangedSignature OnFocusChanged;

	/** Максимальна відстань взаємодії від камери, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Interaction", meta = (ClampMin = "0"))
	float InteractionDistance = 250.f;

	UPROPERTY(EditAnywhere, Category = "Yosyp|Interaction")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

private:
	APawn* GetOwnerPawn() const;
	AActor* FindInteractableInView() const;

	TWeakObjectPtr<AActor> FocusedActor;
};
