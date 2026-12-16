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
 * Клієнт (F-03.1): стоїть на своєму місці у свій період доби (Period у Data/Clients.csv), решту часу його немає.
 * Має справу з Йосипом лише з певної репутації (MinReputation, F-04).
 * E з напоєм у руці відкриває торг (UYosypBargainComponent): якщо клієнт замовив напій на телефоні — це доставка,
 * інакше — продаж «з рук», після якого клієнт якийсь час не купує (ClientCooldownSeconds).
 * Колір заглушки: жовтий — чекає замовлення, зелений — готовий купити, сірий — щойно купив, темний — ще не знає Йосипа.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypClient : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypClient();

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	FName GetClientId() const { return ClientId; }

	/** Чи вистачає репутації, щоб клієнт мав справу з Йосипом. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsUnlocked() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	int32 GetMinReputation() const;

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

	/** Пауза після продажу «з рук» (або відмови на торгу). */
	void StartCooldown();

	/** Торг завершився покупкою: оновити вигляд і повідомити Blueprint (OnBought). */
	void NotifyBought(FName Product, int32 Price);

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

	UFUNCTION()
	void HandleOrdersChanged();

	UFUNCTION()
	void HandleReputationChanged(int32 NewReputation, int32 Delta);

	void SetPresent(bool bInPresent);

	bool bPresent = true;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	FTimerHandle CooldownTimer;
};
