#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YosypWalletComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FYosypMoneyChangedSignature, int32, NewMoney, int32, Delta);

/** Гроші Йосипа в гривнях (GDD 6.1). Стартова сума — ключ StartingMoney у Data/Balance.csv. */
UCLASS(ClassGroup = (Yosyp), meta = (BlueprintSpawnableComponent))
class BETTERCALLYOSYP_API UYosypWalletComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYosypWalletComponent();

	UFUNCTION(BlueprintPure, Category = "Yosyp|Money")
	int32 GetMoney() const { return Money; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Money")
	bool CanAfford(int32 Amount) const { return Amount <= Money; }

	/** Додає гроші (Amount > 0). */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Money")
	void AddMoney(int32 Amount);

	/** Списує Amount, якщо грошей вистачає. Інакше нічого не змінює й повертає false. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Money")
	bool TrySpend(int32 Amount);

	/** Забирає частку грошей (0..1), напр. при арешті чи в лікарні. Повертає забрану суму. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Money")
	int32 TakeShare(float Share);

	/** Зароблено й витрачено з початку дня (для підсумку дня). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Money")
	int32 GetEarnedToday() const { return EarnedToday; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Money")
	int32 GetSpentToday() const { return SpentToday; }

	/** Відновити зі збереження (F-09). */
	void RestoreState(int32 InMoney, int32 InEarnedToday, int32 InSpentToday);

	/** Обнулити денну статистику; викликається на початку нового дня. */
	void ResetDailyStats() { EarnedToday = 0; SpentToday = 0; }

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Money")
	FYosypMoneyChangedSignature OnMoneyChanged;

protected:
	virtual void InitializeComponent() override;

private:
	void SetMoney(int32 NewMoney);

	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Money")
	int32 Money = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Money")
	int32 EarnedToday = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Money")
	int32 SpentToday = 0;
};
