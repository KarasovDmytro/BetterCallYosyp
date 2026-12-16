#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/YosypGoalTypes.h"
#include "YosypGoalsSubsystem.generated.h"

/**
 * «Бізнес-план Йосипа» — сходинки від халупи до достатку (Data/Goals.csv).
 * Одна поточна ціль на HUD під годинником, увесь список — на телефоні (Q). Цілі йдуть по черзі;
 * виконана ціль показує жарт. Під час прологу не працює. Нагород немає — лише напрям і гумор.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypGoalsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypGoalsSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Усі цілі по порядку. */
	TArray<FName> GetGoalIds() const;
	static const FYosypGoalRow* FindGoal(FName GoalId);

	/** Поточна ціль (NAME_None — усе виконано). */
	FName GetCurrentGoal() const;
	bool IsCompleted(FName GoalId) const { return Completed.Contains(GoalId); }
	int32 GetCompletedCount() const { return Completed.Num(); }

	/** Скільки зроблено з потрібного (для «340 / 500 грн»). */
	int32 GetProgress(FName GoalId) const;
	/** Чи виконано умову зараз. */
	bool IsSatisfied(FName GoalId) const;

	/** Перевірити поточну ціль зараз (тести; гра робить це щотіку). */
	void Evaluate();

	/** Остання виконана ціль і коли (для жарту на HUD). */
	FName GetLastCompleted() const { return LastCompleted; }
	float GetLastCompletedTime() const { return LastCompletedTime; }

	const TArray<FName>& GetCompleted() const { return Completed; }
	void RestoreState(const TArray<FName>& InCompleted);

private:
	UPROPERTY()
	TArray<FName> Completed;

	FName LastCompleted;
	float LastCompletedTime = -100.f;
	float CheckTimer = 0.f;
};
