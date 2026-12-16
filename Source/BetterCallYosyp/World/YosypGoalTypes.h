#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "YosypGoalTypes.generated.h"

/** Що треба зробити, щоб виконати ціль «Бізнес-плану Йосипа». */
UENUM(BlueprintType)
enum class EYosypGoalType : uint8
{
	KnownRecipes, // відомо щонайменше Target рецептів
	Money,        // у гаманці щонайменше Target грн
	Reputation,   // репутація щонайменше Target
	Equipment,    // обладнання Param стоїть у світі або лежить в інвентарі
	Property      // місце Param куплене
};

/** Рядок Data/Goals.csv: сходинки «Від халупи до достатку» (плейтест 16.12.2026: після прологу бракувало мети). */
USTRUCT(BlueprintType)
struct FYosypGoalRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Порядок у бізнес-плані (менше — раніше). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yosyp")
	int32 Order = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yosyp")
	EYosypGoalType Type = EYosypGoalType::Money;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yosyp")
	int32 Target = 0;

	/** ID обладнання чи місця для типів Equipment / Property. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yosyp")
	FName Param;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yosyp")
	FText Text;

	/** Жарт, коли ціль виконано. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yosyp")
	FText Joke;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yosyp")
	FString Comment;
};
