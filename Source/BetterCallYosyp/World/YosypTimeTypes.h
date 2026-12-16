#pragma once

#include "CoreMinimal.h"
#include "YosypTimeTypes.generated.h"

/** Період доби (розклад клієнтів, GDD 7.3). Межі — у Data/Balance.csv. */
UENUM(BlueprintType)
enum class EYosypDayPeriod : uint8
{
	Morning,
	Day,
	Evening,
	Night
};

/** Чим закінчився день (GDD 4.4: поразка не завершує гру, лише день). */
UENUM(BlueprintType)
enum class EYosypDayEndReason : uint8
{
	/** Ліг на ліжко. */
	Slept,
	/** О 2:00 заснув де стояв. */
	PassedOut,
	/** Поліція забила дубинками (F-05.4). */
	Arrested,
	/** Побили в бійці з клієнтом (F-06). */
	Hospital
};

/** Підсумок дня (GDD 4.1, крок 6 «Вечір»). */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypDaySummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 Day = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 Earned = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 Spent = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 Money = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 OrdersCompleted = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 OrdersFailed = 0;

	/** Репутація на кінець дня і її зміна за день (F-04). */
	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 Reputation = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 ReputationDelta = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Time")
	EYosypDayEndReason Reason = EYosypDayEndReason::Slept;

	/** Скільки грошей забрали при арешті чи в лікарні (GDD 4.4). */
	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 MoneyLost = 0;

	/** Скільки пляшок товару вилучила поліція (F-05.5). */
	UPROPERTY(BlueprintReadOnly, Category = "Time")
	int32 GoodsConfiscated = 0;
};
