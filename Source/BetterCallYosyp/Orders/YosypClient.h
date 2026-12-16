#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "World/YosypTimeTypes.h"
#include "YosypClient.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FYosypClientBoughtSignature, AYosypClient*, Client, FName, Product, int32, Price);

/**
 * Клієнт-заглушка для прототипу: стоїть на місці, купує напій, який Йосип тримає в руці.
 * Платить базову ціну напою (SellPrice), але не більше свого бюджету (F-03.4).
 * Після покупки якийсь час не купує (ClientCooldownSeconds).
 * Буває на місці лише у свій період доби (Period у Data/Clients.csv), решту часу його немає.
 * Замовлення через телефон, торг і вподобання (F-03) з'являться у вертикальному зрізі.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypClient : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypClient();

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;

	/** Скільки клієнт заплатить за пляшку напою. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	int32 GetOfferFor(FName Product) const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsReadyToBuy() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	FText GetClientName() const;

	/** Чи клієнт зараз на місці (його період доби). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsPresent() const { return bPresent; }

	/** Клієнт купив напій. Для косметичного ефекту (F-02) у Blueprint. */
	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Client")
	FYosypClientBoughtSignature OnBought;

	/** Зняти паузу після покупки (новий день, чит YosypResetClients). */
	void ResetCooldown();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Архетип з Data/Clients.csv. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client", meta = (GetOptions = "YosypDataLibrary.GetAllClientIds"))
	FName ClientId;

private:
	void UpdateColor();

	UFUNCTION()
	void HandlePeriodChanged(EYosypDayPeriod NewPeriod);

	void SetPresent(bool bInPresent);

	bool bPresent = true;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	FTimerHandle CooldownTimer;
};
