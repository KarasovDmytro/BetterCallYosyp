#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/YosypTimeTypes.h"
#include "YosypTimeSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYosypPeriodChangedSignature, EYosypDayPeriod, NewPeriod);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYosypDayStartedSignature, int32, Day);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYosypDayEndedSignature, const FYosypDaySummary&, Summary);

/**
 * Час доби (GDD: день ≈ 10 хв, зміна доби). Йде від DayStartHour (6:00) до DayEndHour (2:00).
 * Кінець дня: Йосип лягає на ліжко (з вечора) або о 2:00 засинає де стоїть.
 * Тоді гра стає на паузу й показує підсумок; E — новий день, Йосип прокидається біля ліжка.
 * За ніч завершується все виробництво (бродіння, перегін) і скидається пауза клієнтів.
 * Кінець дня провалює недоставлені замовлення; новий день приносить нові.
 * Години після півночі рахуються як 24+ (1:30 = 25.5), щоб «ніч» належала поточному дню.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypTimeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypTimeSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	int32 GetDay() const { return Day; }

	/** Поточна година; після півночі > 24. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	float GetHour() const { return Hour; }

	/** Ігрові години від початку гри (день × 24 + година): для «скільки часу минуло» між днями. */
	float GetTotalHours() const { return Day * 24.f + Hour; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	EYosypDayPeriod GetPeriod() const { return PeriodForHour(Hour); }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	EYosypDayPeriod PeriodForHour(float InHour) const;

	/** Годинник «HH:MM». */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	FText GetClockText() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	static FText GetPeriodName(EYosypDayPeriod Period);

	/** Чи можна зараз лягти спати (з початку вечора). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	bool CanSleepNow() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	float GetSleepAllowedHour() const { return EveningStart; }

	/** День завершено, на екрані підсумок. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	bool IsShowingSummary() const { return bShowingSummary; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Time")
	const FYosypDaySummary& GetLastSummary() const { return LastSummary; }

	/** Завершити день: пауза й підсумок. Втрати (арешт, лікарня) записуються в підсумок. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Time")
	void EndDay(EYosypDayEndReason Reason, int32 MoneyLost = 0, int32 GoodsConfiscated = 0);

	/** Закрити підсумок і почати новий день о DayStartHour. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Time")
	void StartNextDay();

	/** Відновити зі збереження (F-09): день і година. */
	void RestoreState(int32 InDay, float InHour);

	/** Перевести годинник (тести, чити). Години до DayStartHour вважаються ніччю того ж дня. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Time")
	void SetHour(float NewHour);

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Time")
	FYosypPeriodChangedSignature OnPeriodChanged;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Time")
	FYosypDayStartedSignature OnDayStarted;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Time")
	FYosypDayEndedSignature OnDayEnded;

private:
	void LoadBalance();
	void ApplyHour(float NewHour);
	void MovePlayerToBed() const;

	int32 Day = 1;
	float Hour = 6.f;
	bool bShowingSummary = false;
	EYosypDayPeriod LastPeriod = EYosypDayPeriod::Morning;
	FYosypDaySummary LastSummary;

	// З Data/Balance.csv.
	float DayStart = 6.f;
	float DayEnd = 26.f;
	float HoursPerSecond = 20.f / 600.f;
	float DayPeriodStart = 11.f;
	float EveningStart = 17.f;
	float NightStart = 22.f;
};
