#pragma once

#include "CoreMinimal.h"
#include "Core/YosypArtSettings.h"
#include "GameFramework/Character.h"
#include "YosypPolice.generated.h"

class UAnimSequence;
class UAudioComponent;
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

/** Анімація патрульного (вибір — у AYosypPolice::UpdateAnimation); Count — нічого не грає. */
enum class EYosypPoliceAnim : uint8
{
	Idle,
	Walk,
	Run,
	Attack,
	Stunned,
	Suspicious,
	/** Отримав удар, що ще не оглушив (HitAnim, раз). */
	Hit,
	Count
};

/**
 * Поліцейський-патрульний (F-05). Заглушка: синій циліндр (червоний у погоні, сірий оглушений).
 * Зір — конус PoliceSightRange / PoliceSightAngle з перевіркою перешкод; присідання скорочує дальність.
 * Рішення «бачить/погоня/втеча» приймає UYosypPoliceSubsystem; тут — рух, удари й оглушення.
 * Маршрут — точки PatrolPoints (будь-які актори, напр. Target Point), які ставить дизайнер на рівні.
 * Ходить по NavMesh, якщо він є на рівні; без нього — напряму (для greybox і тестів).
 *
 * Вигляд (Yosyp Art, ключ Police): анімований персонаж із Characters (дільничний Саня з дубинкою в правій руці;
 * стан — відтінком обличчя FaceTint), інакше статична модель з Art, інакше циліндр. Анімації персонажа вибираються
 * тут за станом і швидкістю (idle / ходьба / біг з play rate за швидкістю, удар, оглушення, підозра) і грають через
 * single-node режим меша, без Anim Blueprint, тож перемикання миттєве, без змішування.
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

	/** Обпалило вогнем клієнта після перцівки: оглушений на Seconds (Йосип не винен, тож без погоні;
	 *  погоня, що вже йшла, триває після оглушення). */
	void Scorch(float Seconds);

	/** Скільки ударів поспіль уже отримав (до оглушення — PoliceHitsToStun). */
	int32 GetPunchesTaken() const { return PunchesTaken; }

	/** Маршрут патрулювання (тести й діагностика). */
	const TArray<TObjectPtr<AActor>>& GetPatrolPoints() const { return PatrolPoints; }

	/** До якої точки маршруту йде зараз (індекс у PatrolPoints). */
	int32 GetPatrolIndex() const { return PatrolPoints.Num() > 0 ? PatrolIndex % PatrolPoints.Num() : INDEX_NONE; }

	/** Чи ходить через NavMesh (false — напряму). */
	bool IsUsingNavigation() const { return bUseNavigation; }

	/** Ударити дубинкою зараз, якщо Йосип поруч (для тіку й тестів). Повертає, чи влучив. */
	bool TryAttack();

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	/** Модель з Yosyp Art (ключ Police) замість циліндра; true — лишати підфарбовування станом. */
	bool ApplyArt();
	/** Анімований персонаж з Yosyp Art → Characters (ключ Police). false — немає або не імпортований. */
	bool ApplyCharacterArt();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Предмет у правій руці анімованого персонажа (дубинка), на кістці hand_r. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> HandProp;

	/** Маршрут патрулювання по колу. Порожній — стоїть на місці й дивиться вперед. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Yosyp|Police")
	TArray<TObjectPtr<AActor>> PatrolPoints;

	/** Точка маршруту вважається досягнутою ближче за це (2D, см); з NavMesh — ще й коли навігація каже «вже на місці». */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Police", meta = (ClampMin = "10"))
	float PatrolArriveRadius = 80.f;

private:
	void SetState(EYosypPoliceState NewState);
	void UpdateColor();
	void AttachHandProp();
	void LoadAnimations();
	void UpdateAnimation(float DeltaSeconds);
	/** Запустити анімацію, якщо вона імпортована. false — немає такої. */
	bool PlayPoliceAnim(EYosypPoliceAnim Anim, bool bLoop);
	void TickPatrol(float DeltaSeconds);
	void TickChase(float DeltaSeconds);
	/** Іти до точки (NavMesh або напряму). true — уже на місці. */
	bool MoveTowards(const FVector& Destination, float DeltaSeconds);
	void FaceTowards(const FVector& Location, float DeltaSeconds);

	EYosypPoliceState State = EYosypPoliceState::Patrol;

	UPROPERTY(Transient)
	TObjectPtr<APawn> ChaseTarget;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	/** Копія запису персонажа з Yosyp Art (валідна, якщо bHasCharacter). */
	UPROPERTY(Transient)
	FYosypCharacterArtEntry CharacterArt;

	/** Слот обличчя персонажа (параметр FaceTint). */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FaceMaterial;

	/** Анімації за індексом EYosypPoliceAnim; nullptr — не імпортована. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Anims;

	bool bHasCharacter = false;
	EYosypPoliceAnim CurrentAnim = EYosypPoliceAnim::Count;
	/** Скільки ще догравати удар чи «отримав удар», перш ніж повернутися до бігу. */
	float OneShotLeft = 0.f;
	/** Скільки ще обличчя яскраво червоне після удару Йосипа, с. */
	float HitFlashLeft = 0.f;
	/** Цього кадру патрульний зупинився й придивляється до Йосипа. */
	bool bWatching = false;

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
	/** До цього часу йти напряму: NavMesh не знайшов шляху. */
	float DirectMoveUntil = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SirenAudio;
};
