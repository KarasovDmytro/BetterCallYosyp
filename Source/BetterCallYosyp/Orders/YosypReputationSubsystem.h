#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypReputationSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FYosypReputationChangedSignature, int32, NewReputation, int32, Delta);

/**
 * Репутація Йосипа в смт (F-04): одна шкала 0..ReputationMax (рішення команди 16.12.2026).
 * Відкриває нових клієнтів (MinReputation у Data/Clients.csv) і підвищує шанс продати дорожче на торгу.
 * Росте за вчасні замовлення й улюблені напої, падає за запізнення, провал і не той напій.
 * Усі зміни — ключі Rep* у Data/Balance.csv.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypReputationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypReputationSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Reputation")
	int32 GetReputation() const { return Reputation; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Reputation")
	int32 GetMaxReputation() const { return MaxReputation; }

	/** Скільки репутації набрано (або втрачено) з початку дня. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Reputation")
	int32 GetDeltaToday() const { return DeltaToday; }

	/** Змінити репутацію на Delta (з обмеженням 0..Max). Reason — лише для логу. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Reputation")
	void AddReputation(int32 Delta, const FString& Reason);

	/** Змінити на значення ключа балансу (напр. RepOrderOnTime). */
	void AddFromBalance(FName BalanceKey, const FString& Reason);

	/** Встановити точне значення (чит, тести, завантаження збереження). */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Reputation")
	void SetReputation(int32 NewReputation);

	/** Відновити зі збереження (F-09). */
	void RestoreState(int32 InReputation, int32 InDeltaToday);

	/** Обнулити денну статистику; викликається на початку нового дня. */
	void ResetDailyStats() { DeltaToday = 0; }

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Reputation")
	FYosypReputationChangedSignature OnReputationChanged;

private:
	int32 Reputation = 0;
	int32 MaxReputation = 100;
	int32 DeltaToday = 0;
};
