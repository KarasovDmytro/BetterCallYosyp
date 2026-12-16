#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Inventory/YosypItemTypes.h"
#include "Orders/YosypOrderTypes.h"
#include "Production/YosypEquipmentBase.h"
#include "YosypSaveGame.generated.h"

/**
 * Збереження гри (F-09): усе, що має пережити перезапуск.
 * Не зберігаються: погоня й увага поліції (скидаються), торг, агресія й паузи клієнтів.
 * Поле Version збільшуй, коли змінюєш формат так, що старі збереження стають несумісними.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	FDateTime SavedAt;

	// --- Час ---
	UPROPERTY()
	int32 Day = 1;

	UPROPERTY()
	float Hour = 6.f;

	// --- Йосип ---
	UPROPERTY()
	FTransform PlayerTransform;

	UPROPERTY()
	FRotator ControlRotation = FRotator::ZeroRotator;

	UPROPERTY()
	int32 Health = 100;

	UPROPERTY()
	int32 Money = 0;

	UPROPERTY()
	int32 EarnedToday = 0;

	UPROPERTY()
	int32 SpentToday = 0;

	UPROPERTY()
	TArray<FYosypItemStack> Slots;

	UPROPERTY()
	int32 SelectedSlot = 0;

	// --- Репутація й замовлення ---
	UPROPERTY()
	int32 Reputation = 0;

	UPROPERTY()
	int32 ReputationDeltaToday = 0;

	UPROPERTY()
	TArray<FYosypOrder> Orders;

	UPROPERTY()
	int32 NextOrderId = 1;

	UPROPERTY()
	int32 OrdersCompleted = 0;

	UPROPERTY()
	int32 OrdersFailed = 0;

	// --- Записник рецептів (F-02) ---
	UPROPERTY()
	TArray<FName> KnownRecipes;

	// --- Майно ---
	UPROPERTY()
	TArray<FYosypEquipmentSave> Equipment;
};
