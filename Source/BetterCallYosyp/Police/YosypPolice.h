#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "YosypPolice.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** Стан патрульного (F-05, рисунок 5.1). «Втеча» — це повернення до патрулювання. */
UENUM(BlueprintType)
enum class EYosypPoliceState : uint8
{
	/** Нейтральний: ходить маршрутом (або стоїть на посту, якщо маршруту немає). */
	Patrol,
	/** Побачив продаж або удар — біжить за Йосипом і б'є дубинкою. */
	Chase,
	/** Оглушений ударом Йосипа: стоїть кілька секунд. */
	Stunned
};

/**
 * Поліцейський-патрульний (F-05). Заглушка: синій циліндр (червоний у погоні, сірий оглушений).
 * Зір — конус PoliceSightRange / PoliceSightAngle з перевіркою перешкод; присідання скорочує дальність.
 * Рішення «бачить/погоня/втеча» приймає UYosypPoliceSubsystem; тут — рух, удари й оглушення.
 * Маршрут — точки PatrolPoints (будь-які актори, напр. Target Point), які ставить дизайнер на рівні.
 * Ходить по NavMesh, якщо він є на рівні; без нього — напряму (для greybox і тестів).
 *
 * Стан-машина на C++, а не Behavior Tree: BT потребує .uasset, а логіка поки проста й покрита автотестом.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypPolice : public ACharacter
{
	GENERATED_BODY()

public:
	AYosypPolice();

	virtual void Tick(float DeltaSeconds) override;

	/** Чи бачить поліцейський актора: дальність, кут огляду, перешкоди; присідання ховає. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Police")
	bool CanSee(const AActor* Target) const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Police")
	EYosypPoliceState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Police")
	bool IsChasing() const { return State == EYosypPoliceState::Chase; }

	/** Почати погоню (викликає UYosypPoliceSubsystem). Оглушений почне, щойно оговтається. */
	void StartChase(APawn* Target);

	/** Втеча вдалася: повернутися до патрулювання. */
	void ReturnToPatrol();

	/** Новий день: на початкову точку, без погоні. */
	void ResetForNewDay();

	/** Удар Йосипа (ЛКМ). Кілька ударів поспіль оглушують; будь-який удар — привід для погоні. */
	void ReceivePunch(APawn* Attacker);

	/** Ударити дубинкою зараз, якщо Йосип поруч (для тіку й тестів). Повертає, чи влучив. */
	bool TryAttack();

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	/** Модель з Yosyp Art (ключ Police) замість циліндра; true — лишати підфарбовування станом. */
	bool ApplyArt();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Маршрут патрулювання по колу. Порожній — стоїть на місці й дивиться вперед. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Yosyp|Police")
	TArray<TObjectPtr<AActor>> PatrolPoints;

private:
	void SetState(EYosypPoliceState NewState);
	void UpdateColor();
	void TickPatrol(float DeltaSeconds);
	void TickChase(float DeltaSeconds);
	void MoveTowards(const FVector& Destination, float DeltaSeconds);
	void FaceTowards(const FVector& Location, float DeltaSeconds);

	EYosypPoliceState State = EYosypPoliceState::Patrol;

	UPROPERTY(Transient)
	TObjectPtr<APawn> ChaseTarget;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	FTransform SpawnTransform;
	int32 PatrolIndex = 0;
	float PatrolWaitLeft = 0.f;
	float StunLeft = 0.f;
	float AttackCooldownLeft = 0.f;
	int32 PunchesTaken = 0;
	float LastPunchTime = -1000.f;
	bool bChaseAfterStun = false;
	bool bUseNavigation = false;
	bool bMovingWithNav = false;
};
