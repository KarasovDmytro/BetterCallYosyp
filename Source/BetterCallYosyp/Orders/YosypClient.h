#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "World/YosypTimeTypes.h"
#include "YosypClient.generated.h"

class UMaterialInstanceDynamic;
class UYosypDrinkEffectComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FYosypClientBoughtSignature, AYosypClient*, Client, FName, Product, int32, Price);

/**
 * Клієнт (F-03.1): стоїть на своєму місці у свій період доби (Period у Data/Clients.csv), решту часу його немає.
 * Має справу з Йосипом лише з певної репутації (MinReputation, F-04).
 * E з напоєм у руці відкриває торг (UYosypBargainComponent): якщо клієнт замовив напій на телефоні — це доставка,
 * інакше — продаж «з рук», після якого клієнт якийсь час не купує (ClientCooldownSeconds).
 * Запальний клієнт (Temper) після покупки чи образи може полізти битися (F-02 «агресія», F-06):
 * б'є Йосипа, поки той поруч; кілька ударів у відповідь (ЛКМ) його заспокоюють.
 * Колір заглушки: червоний — лізе битися, жовтий — чекає замовлення, зелений — готовий купити,
 * сірий — щойно купив, темний — ще не знає Йосипа.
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

	/** Торг завершився покупкою: клієнт випиває й показує ефект напою (F-02), Blueprint отримує OnBought. */
	void NotifyBought(FName Product, int32 Price, int32 Quality = 0);

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	UYosypDrinkEffectComponent* GetDrinkEffect() const { return DrinkEffect; }

	/** Лізе битися? Лише запальні; Chance — імовірність, Roll у [0,1) для тестів (від'ємний — випадковий). */
	bool TryBecomeAggressive(APawn* Target, float Chance, float Roll = -1.f);

	/** Полізти битися з Target. */
	void BecomeAggressive(APawn* Target);

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsAggressive() const { return bAggressive; }

	/** Удар зараз, якщо ціль поруч (таймер і тести). Повертає, чи влучив. */
	bool TryAttack();

	/** Йосип ударив клієнта (ЛКМ). */
	void ReceivePunch(APawn* Attacker);

	/** Заспокоївся: більше не б'ється. */
	void CalmDown();

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UYosypDrinkEffectComponent> DrinkEffect;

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
	bool bAggressive = false;
	int32 PunchesTaken = 0;

	UPROPERTY(Transient)
	TObjectPtr<APawn> AggressionTarget;

	FTimerHandle AttackTimer;
	FTimerHandle CalmTimer;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	FTimerHandle CooldownTimer;
};
