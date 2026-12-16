#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "YosypShopItem.generated.h"

class UStaticMeshComponent;

/**
 * Товар на прилавку (ринок баби Параски, магазин розхідників): E — купити одну штуку.
 * Ціна — BuyPrice у Data/Items.csv. Запас не обмежений.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypShopItem : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypShopItem();

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual bool CanInteract_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;
	/** Модель з Yosyp Art (Shop.<ItemId>, потім Item.<ItemId>) замість коробки. */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Ціна однієї штуки, грн. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Shop")
	int32 GetPrice() const;

	FName GetItemId() const { return ItemId; }

	/** Прилавок баби Параски — той, що продає інгредієнти (там у пролозі продають подушку). */
	bool IsMarketStall() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Хто продає, для підказки: «Баба Параска», «Магазин». */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Shop")
	FText ShopName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Shop", meta = (GetOptions = "YosypDataLibrary.GetAllItemIds"))
	FName ItemId;
};
