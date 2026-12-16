#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "YosypBed.generated.h"

class UStaticMeshComponent;

/** Ліжко: E з вечора — лягти спати й завершити день. Тут Йосип прокидається вранці. */
UCLASS()
class BETTERCALLYOSYP_API AYosypBed : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypBed();

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;
	/** Модель з Yosyp Art (ключ Bed) замість коробки. */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Чи можна тут спати: ліжко поза будь-яким місцем або в тому, яким Йосип володіє (F-07). */
	bool IsUsable() const;

	/** Де стоїть і куди дивиться Йосип після пробудження. */
	FTransform GetWakeTransform() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Точка пробудження відносно ліжка. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp", meta = (MakeEditWidget))
	FVector WakeOffset = FVector(0.f, -120.f, 100.f);
};
