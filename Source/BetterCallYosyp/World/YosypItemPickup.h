#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "YosypItemPickup.generated.h"

class UStaticMeshComponent;

/**
 * Предмет, що лежить на рівні: E — забрати в інвентар.
 * Якщо все не влізло, на рівні лишається залишок.
 * Вигляд (меш) задається в Blueprint-нащадку або прямо на рівні.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypItemPickup : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypItemPickup();

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual bool CanInteract_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;

	/** Налаштувати створений у грі предмет (пролог). */
	void Setup(FName InItemId, int32 InCount) { ItemId = InItemId; Count = InCount; ApplyArt(); }
	virtual void OnConstruction(const FTransform& Transform) override;
	/** Модель з Yosyp Art (ключ Item.<ItemId>) замість коробки. */
	void ApplyArt();

	FName GetItemId() const { return ItemId; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** ID предмета з Data/Items.csv. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp", meta = (GetOptions = "YosypDataLibrary.GetAllItemIds"))
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp", meta = (ClampMin = "1"))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp", meta = (ClampMin = "0"))
	int32 Quality = 0;
};
