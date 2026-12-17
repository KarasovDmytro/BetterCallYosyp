#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "World/YosypTimeTypes.h"
#include "Core/YosypArtSettings.h"
#include "YosypClient.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UYosypDrinkEffectComponent;
class UStaticMeshComponent;

/** Що зараз грає анімований клієнт (Yosyp Art → Characters, ключ Client.<ClientId>). */
UENUM(BlueprintType)
enum class EYosypClientAnim : uint8
{
	/** Стоїть на своєму місці (IdleAnim). */
	Idle,
	/** Торгується з Йосипом (TalkAnim). */
	Talk,
	/** Лізе битися (AngryAnim, цикл). */
	Angry,
	/** Удар по Йосипу (AttackAnim, раз). */
	Attack,
	/** Отримав удар від Йосипа (HitAnim, інакше StunnedAnim; раз). */
	Hit,
	/** Ефект горілки з салом (HopakAnim). */
	Hopak,
	/** «Синька» від самогону: хитається, задкує до лавки (WoozyAnim). */
	Woozy,
	/** Сідає на лавку (SitDownAnim, раз). */
	SitDown,
	/** Сидить, куняє (SitAnim). */
	Sit,
	/** Лягає на лавку (LieDownAnim, раз). */
	LieDown,
	/** Спить на лавці (SleepAnim). */
	Sleep,
	/** Встає з лавки (GetUpAnim, раз). */
	GetUp,
	/** Дрібні кроки до лавки й назад (ShuffleAnim). */
	Shuffle,
	Count UMETA(Hidden)
};

/** Етап «синьки» від самогону в анімованого клієнта (AYosypClient). */
UENUM(BlueprintType)
enum class EYosypDrunkPhase : uint8
{
	None,
	/** Синіє, каже «Фух, щось мені вчунок поганенько стало…», хитається. */
	Woozy,
	/** Задкує до лавки позаду. */
	ToBench,
	SitDown,
	/** Сидить і куняє. */
	Sit,
	LieDown,
	/** Спить на лавці (SamogonSleepSeconds у Data/Balance.csv). */
	Sleep,
	GetUp,
	/** Повертається на своє місце. */
	Return
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FYosypClientBoughtSignature, AYosypClient*, Client, FName, Product, int32, Price);

/**
 * Клієнт (F-03.1): стоїть на своєму місці у свій період доби (Period у Data/Clients.csv), решту часу його немає.
 * Має справу з Йосипом лише з певної репутації (MinReputation, F-04).
 * E з напоєм у руці відкриває торг (UYosypBargainComponent): якщо клієнт замовив напій на телефоні — це доставка,
 * інакше — продаж «з рук», після якого клієнт якийсь час не купує (ClientCooldownSeconds).
 * Запальний клієнт (Temper) після покупки чи образи може полізти битися (F-02 «агресія», F-06):
 * б'є Йосипа, поки той поруч; кілька ударів у відповідь (ЛКМ) його заспокоюють.
 * Колір заглушки: червоний — лізе битися, жовтий — чекає замовлення, зелений — готовий купити,
 * сірий — щойно купив, темний — ще не знає Йосипа.
 *
 * Анімований персонаж (дід Михайло): Yosyp Art → Characters за ключем Client.<ClientId>, потім Client — Skeletal Mesh
 * (ступні в точці актора, yaw −90°), предмет у правій руці (ціпок), анімації за станом (EYosypClientAnim), слот обличчя
 * з FaceTint (червоніє в бійці, синіє від самогону). Тоді клієнт повертається обличчям до Йосипа, а гопак танцює
 * анімацією, а не підскоками заглушки. Поки персонажа не імпортовано — статичний Art або циліндр, як раніше.
 *
 * «Синька» від самогону (якщо в персонажа є WoozyAnim): клієнт поступово синіє, каже «Фух, щось мені вчунок поганенько
 * стало…», задкує до лавки позаду (шукає її трасуванням: поверхня BenchMinHeight…BenchMaxHeight у межах
 * BenchSearchDistance за спиною), сідає, куняє, лягає й спить SamogonSleepSeconds, тоді встає й вертається на місце.
 * Без лавки просто похитується. Поки це триває, торгу й бійки немає.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypClient : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypClient();

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	FName GetClientId() const { return ClientId; }

	/** Чи вистачає репутації, щоб клієнт мав справу з Йосипом. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsUnlocked() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	int32 GetMinReputation() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsReadyToBuy() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	FText GetClientName() const;

	/** Чи клієнт зараз на місці (його період доби). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsPresent() const { return bPresent; }

	/** Клієнт купив напій. Для косметичного ефекту (F-02) у Blueprint. */
	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Client")
	FYosypClientBoughtSignature OnBought;

	/** Зняти паузу після покупки (новий день, чит YosypResetClients). */
	void ResetCooldown();

	/** Пауза після продажу «з рук» (або відмови на торгу). */
	void StartCooldown();

	/** Торг завершився покупкою: клієнт випиває й показує ефект напою (F-02), Blueprint отримує OnBought. */
	void NotifyBought(FName Product, int32 Price, int32 Quality = 0);

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	UYosypDrinkEffectComponent* GetDrinkEffect() const { return DrinkEffect; }

	/** Лізе битися? Лише запальні; Chance — імовірність, Roll у [0,1) для тестів (від'ємний — випадковий). */
	bool TryBecomeAggressive(APawn* Target, float Chance, float Roll = -1.f);

	/** Полізти битися з Target. */
	void BecomeAggressive(APawn* Target);

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsAggressive() const { return bAggressive; }

	/** Удар зараз, якщо ціль поруч (таймер і тести). Повертає, чи влучив. */
	bool TryAttack();

	/** Йосип ударив клієнта (ЛКМ). */
	void ReceivePunch(APawn* Attacker);

	/** Скільки ударів у відповідь уже отримав агресивний клієнт (до ClientHitsToCalm). */
	int32 GetPunchesTaken() const { return PunchesTaken; }

	/** Заспокоївся: більше не б'ється. */
	void CalmDown();

	virtual void Tick(float DeltaSeconds) override;

	/** Чи стоїть анімований персонаж (а не заглушка). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool HasCharacter() const { return bHasCharacter; }

	/** Яку анімацію клієнт показує зараз. Стан рахується й без персонажа, але тоді тік вимкнено: оновлюється на подіях
	 *  (удар, отриманий удар) і в Tick, який автотест викликає сам. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	EYosypClientAnim GetCurrentAnim() const { return CurrentAnim; }

	/** Відтінок обличчя за станом (білий — звичайне): удар, самогон, бійка. Рахується й без персонажа. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	FLinearColor GetFaceTint() const;

	/** Чи взаємодіє з Йосипом (торг, бійка, удар) — тоді анімований клієнт дивиться на нього. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsInteractingWithPlayer() const;

	/** Почати «синьку» від самогону (NotifyBought робить це сам). Повертає, чи почалася (потрібні персонаж і WoozyAnim). */
	bool StartDrunkSequence();

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	EYosypDrunkPhase GetDrunkPhase() const { return DrunkPhase; }

	/** Перервати «синьку» одразу: клієнт знову на своєму місці, звичайний (пішов додому, новий напій, тести). */
	void StopDrunkSequence() { AbortDrunk(); }

	/** Знайшов лавку для «синьки» (інакше хитається на місці). */
	bool HasBench() const { return bBenchFound; }

	/** Куди сяде (таз над лавкою) — для тестів. */
	FVector GetBenchSitPoint() const { return SitPoint; }

	/** Що клієнт зараз каже (HUD пише над ним); порожньо — мовчить. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	FText GetSpeech() const;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UYosypDrinkEffectComponent> DrinkEffect;

	/** Анімований персонаж; прихований, поки його немає в Yosyp Art → Characters. Колізія лишається на Mesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<USkeletalMeshComponent> CharacterMesh;

	/** Предмет у правій руці персонажа (ціпок діда Михайла). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> HandProp;

	/** З якої відстані (см) анімований клієнт повертається обличчям до Йосипа — лише під час взаємодії
	 *  (торг, бійка, удар); решту часу він дивиться туди, куди його поставили на карті. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client", meta = (ClampMin = "0"))
	float FaceRadius = 500.f;

	/** Градусів за секунду. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client", meta = (ClampMin = "1"))
	float TurnSpeed = 180.f;

	/** Відтінок обличчя (FaceTint) у бійці й від самогону («синька»). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client")
	FLinearColor AngryFaceTint = FLinearColor(1.f, 0.42f, 0.36f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client")
	FLinearColor BlueFaceTint = FLinearColor(0.2f, 0.35f, 1.f);

	/** Коротке яскраве почервоніння, коли Йосип б'є клієнта (с і колір). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client", meta = (ClampMin = "0"))
	float HitFlashSeconds = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client")
	FLinearColor HitFlashTint = FLinearColor(1.f, 0.25f, 0.2f);

	/** «Синька»: що каже, як посиніє. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	FText DrunkSpeech;

	/** Скільки секунд хитається на місці, перш ніж іти до лавки. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0"))
	float WoozySeconds = 3.f;

	/** За скільки секунд обличчя набирає синяву (зміна щабля). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0.01"))
	float BlueRampSeconds = 1.5f;

	/** Наскільки (0…1) синіє одразу, як випив; сівши на лавку — повністю. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0", ClampMax = "1"))
	float WoozyBlueAmount = 0.45f;

	/** Як далеко за спиною шукати лавку, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0"))
	float BenchSearchDistance = 250.f;

	/** Висота сидіння лавки над підлогою, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float BenchMinHeight = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float BenchMaxHeight = 70.f;

	/** Швидкість, з якою задкує до лавки й вертається, см/с. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "1"))
	float DrunkWalkSpeed = 45.f;

	/** Скільки секунд сидить і куняє, перш ніж лягти. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0"))
	float SitSeconds = 6.f;

	/** Домовленості з анімаціями (Art/Characters/Shared/drunk_sleep_anims.py: SEAT, STEP), см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float AnimSeatHeight = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float SitStepForward = 36.f;

	/** Від таза лежачого до голови (вліво) і до ніг (управо) — скільки лавки треба з кожного боку, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float LieHeadRoom = 75.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float LieFeetRoom = 65.f;

	/** Архетип з Data/Clients.csv. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client", meta = (GetOptions = "YosypDataLibrary.GetAllClientIds"))
	FName ClientId;

private:
	void UpdateColor();

	UFUNCTION()
	void HandlePeriodChanged(EYosypDayPeriod NewPeriod);

	UFUNCTION()
	void HandleOrdersChanged();

	UFUNCTION()
	void HandleReputationChanged(int32 NewReputation, int32 Delta);

	void SetPresent(bool bInPresent);

	bool ApplyCharacterArt();
	void LoadCharacterAnimations();
	void AttachHandProp();
	/** Вибрати анімацію за станом; одноразові (Attack, Hit) догравають до кінця. */
	void UpdateAnimState(float DeltaSeconds);
	void PlayOneShot(EYosypClientAnim Anim);
	bool PlayClientAnim(EYosypClientAnim Anim, bool bLoop, float PlayRate = 1.f);
	void UpdateFaceTint();
	void UpdateFacing(float DeltaSeconds);
	bool IsTalkingWithPlayer() const;
	bool HasAnim(EYosypClientAnim Anim) const;
	float GetAnimLength(EYosypClientAnim Anim, float Fallback) const;
	/** Знайти лавку за спиною (від RestYaw); заповнює SitPoint, StandPoint, BenchSeatOffset. */
	bool FindBench();
	void SetDrunkPhase(EYosypDrunkPhase Phase);
	void TickDrunk(float DeltaSeconds);
	/** Перервати «синьку» (пішов додому): назад на місце, звичайне обличчя. */
	void AbortDrunk();
	void SetSeatOffset(float Alpha);
	/** Крок до точки; true — дійшов. */
	bool MoveToward(const FVector& Target, float DeltaSeconds);

	FYosypCharacterArtEntry CharacterArt;
	bool bHasCharacter = false;
	EYosypClientAnim CurrentAnim = EYosypClientAnim::Idle;
	/** Скільки ще грає одноразова анімація (Attack/Hit), с. */
	float OneShotLeft = 0.f;
	/** Скільки ще світиться почервоніння від удару, с. */
	float HitFlashLeft = 0.f;
	/** Куди клієнт дивиться без взаємодії (поворот актора на карті). */
	float RestYaw = 0.f;

	EYosypDrunkPhase DrunkPhase = EYosypDrunkPhase::None;
	float DrunkPhaseTime = 0.f;
	float DrunkPhaseLength = 0.f;
	/** 0…1: наскільки посинів. */
	float BlueAmount = 0.f;
	bool bBenchFound = false;
	FVector HomeLocation = FVector::ZeroVector;
	FVector SitPoint = FVector::ZeroVector;
	FVector StandPoint = FVector::ZeroVector;
	/** Різниця між справжньою лавкою й AnimSeatHeight, см. */
	float BenchSeatOffset = 0.f;
	float CharacterMeshBaseZ = 0.f;

	/** Індекс = EYosypClientAnim. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Anims;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FaceMaterial;

	bool bPresent = true;
	bool bAggressive = false;
	int32 PunchesTaken = 0;

	UPROPERTY(Transient)
	TObjectPtr<APawn> AggressionTarget;

	FTimerHandle AttackTimer;
	FTimerHandle CalmTimer;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	FTimerHandle CooldownTimer;
};
