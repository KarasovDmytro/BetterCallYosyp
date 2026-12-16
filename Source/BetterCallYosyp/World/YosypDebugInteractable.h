#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "YosypDebugInteractable.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Тестовий куб для перевірки взаємодії в прототипі: E перемикає його колір.
 * У грі не використовується; заодно це приклад, як реалізувати IYosypInteractable у C++.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypDebugInteractable : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypDebugInteractable();

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Назва об'єкта в підказці. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp")
	FLinearColor OffColor = FLinearColor(0.6f, 0.08f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp")
	FLinearColor OnColor = FLinearColor(0.1f, 0.6f, 0.1f);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Yosyp")
	bool bIsOn = false;

private:
	void ApplyColor();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;
};
