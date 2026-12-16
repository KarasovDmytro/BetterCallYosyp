#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YosypHealthComponent.generated.h"

/** Хто завдав шкоди: від цього залежить наслідок нуля здоров'я (F-06). */
UENUM(BlueprintType)
enum class EYosypDamageSource : uint8
{
	/** Дубинка поліції → арешт (F-05.4). */
	Police,
	/** Агресивний клієнт → лікарня (F-06). */
	Client
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FYosypHealthChangedSignature, int32, NewHealth, int32, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYosypHealthDepletedSignature, EYosypDamageSource, Source);

/**
 * Здоров'я Йосипа (F-06): одна шкала 0..PlayerMaxHealth (Data/Balance.csv).
 * За день не відновлюється; повне — на початку нового дня.
 * На нулі сповіщає OnHealthDepleted з джерелом останнього удару; наслідки (арешт, лікарня) — в AYosypCharacter.
 */
UCLASS(ClassGroup = (Yosyp), meta = (BlueprintSpawnableComponent))
class BETTERCALLYOSYP_API UYosypHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYosypHealthComponent();

	UFUNCTION(BlueprintPure, Category = "Yosyp|Health")
	int32 GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Health")
	int32 GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Health")
	bool IsDepleted() const { return Health <= 0; }

	/** Завдати шкоди. Після нуля подальші удари ігноруються, доки здоров'я не відновлять. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Health")
	void ApplyDamage(int32 Amount, EYosypDamageSource Source);

	/** Відновити зі збереження (F-09). */
	void RestoreState(int32 InHealth);

	/** Повне здоров'я (новий день). */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Health")
	void RestoreFull();

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Health")
	FYosypHealthChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Health")
	FYosypHealthDepletedSignature OnHealthDepleted;

protected:
	virtual void InitializeComponent() override;

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Health")
	int32 Health = 100;

	int32 MaxHealth = 100;
};
