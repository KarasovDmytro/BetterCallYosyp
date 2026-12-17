#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "World/YosypTimeTypes.h"
#include "YosypClientTypes.generated.h"

/** Рівень бюджету клієнта (GDD 7.3); суми — у Data/Balance.csv. */
UENUM(BlueprintType)
enum class EYosypBudget : uint8
{
	Low,
	Medium,
	High
};

/** Риса характеру клієнта (F-03.1). Запальні можуть полізти битися (F-02, F-06). */
UENUM(BlueprintType)
enum class EYosypTemper : uint8
{
	Calm,
	HotTempered
};

/** Де анімований клієнт відпочиває від самогону (AYosypClient). */
UENUM(BlueprintType)
enum class EYosypRestSpot : uint8
{
	/** Лавка за спиною; немає — стіна поруч; немає й стіни — хитається на місці. */
	Bench,
	/** Лавок не визнає: на землі біля стіни, а без стіни — просто на землі, де стояв. */
	Ground
};

/** Архетип клієнта: рядок Data/Clients.csv → /Game/Data/DT_Clients. Назва рядка — ID клієнта. */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypClientRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	EYosypBudget Budget = EYosypBudget::Low;

	/** Улюблений напій (ID з Data/Items.csv). Впливає на репутацію, а не на ціну (F-03.5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	FName Favorite;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	EYosypTemper Temper = EYosypTemper::Calm;

	/** Період доби, коли клієнт на своєму місці; решту часу його немає (GDD 7.3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	EYosypDayPeriod Period = EYosypDayPeriod::Day;

	/** З якої репутації клієнт починає мати справу з Йосипом (F-04: репутація відкриває клієнтів). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	int32 MinReputation = 0;

	/** Опис розкладу з GDD 7.3, напр. «ввечері між рейсами». */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	FString Schedule;

	/** Де відпочиває від самогону анімований клієнт. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	EYosypRestSpot RestSpot = EYosypRestSpot::Bench;

	/** Власні репліки «синьки»: як посинів і коли йде відпочити. Порожні — загальні з AYosypClient. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	FText DrunkSpeech;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client")
	FText RestSpeech;

	/** Власні репліки на торгу, під характер клієнта (дід каже «внучку», студент «бро»). Порожні - загальні з торгу. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client|Speech")
	FText ThanksSpeech;  // погодився на ціну «по-сусідськи»

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client|Speech")
	FText DealSpeech;    // «ціна як у всіх»

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client|Speech")
	FText GreedySpeech;  // погодився на «це ж елітна!»

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client|Speech")
	FText RefuseSpeech;  // відмовився від завеликої ціни

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client|Speech")
	FText WrongDrinkSpeech;  // дали не те, що замовляв

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Client|Speech")
	FText BusySpeech;    // у пролозі, поки торгувати ще не можна
};
