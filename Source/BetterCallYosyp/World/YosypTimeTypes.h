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

	/** Заснув о 2:00 де стояв, а не ліг на ліжко. */
	UPROPERTY(BlueprintReadOnly, Category = "Time")
	bool bPassedOut = false;
};
