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
	/** Перцівка: «самовар», кашкет злітає (BoilAnim, раз). */
	Boil,
	/** Перцівка: видихає вогонь (FireBreathAnim, раз). */
	FireBreath,
	/** Перцівка: біжить із палаючою головою (PanicRunAnim). */
	PanicRun,
	/** Перцівка: пірнає головою в діжку (DunkAnim, раз). */
	Dunk,
	/** Іде назад на своє місце (WalkAnim). */
	Walk,
	/** «Синька» біля стіни (немає лавки): ті самі етапи, що SitDown…GetUp, але на землі спиною до стіни. */
	WallSitDown,
	WallSit,
	WallLieDown,
	WallSleep,
	WallGetUp,
	/** Хрінівка: «очі на лоба» — вирячує очі, сльози, набирає повітря й чхає (RedEyesAnim, раз на весь ефект). */
	RedEyes,
	/** «Синька» на високому прилавку (CounterMinHeight…CounterMaxHeight, лише з Counter*Anim): вилазить і сідає на край,
	 *  куняє, лягає вздовж прилавка, спить, злазить. */
	CounterSitDown,
	CounterSit,
	CounterLieDown,
	CounterSleep,
	CounterGetUp,
	/** Медова з перцем: «чайник» — червоніє, надуває щоки, затискає вуха, поки з них б'є пара, підстрибує й видихає
	 *  (EarSmokeAnim, раз на весь ефект). */
	EarSmoke,
	/** «Синька» з перечіпуванням (лише з Trip*Anim): задкуючи, чіпляється п'ятою за виступ позаду (TripMinStep…TripMaxStep),
	 *  махає руками й гепається на нього, сидить і куняє, лягає на спину й спить, підводиться. */
	TripFall,
	TripSit,
	TripLieDown,
	TripSleep,
	TripGetUp,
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

/** Етап перцівки в анімованого клієнта (AYosypClient, Orders/YosypClientFire.cpp). */
UENUM(BlueprintType)
enum class EYosypFirePhase : uint8
{
	None,
	/** «Самовар»: червоніє від шиї до маківки, пара з-під кашкета, кашкет злітає. */
	Boil,
	/** Видихає вогонь уперед — обпалює поліцію й відкидає Йосипа, обсмалює собі вуса. */
	Breath,
	/** Голова горить: бігає вулицею, шукає воду. */
	Panic,
	/** Побачив діжку з водою (актор з тегом YosypWater) — біжить до неї. */
	ToWater,
	/** Пірнає головою в діжку. */
	Dunk,
	/** Стоїть мокрий, з нього йде пара. */
	Wet,
	/** Іде назад на своє місце. */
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
 * Без лавки — каже «Фух… піду я перепочину», іде до найближчої стіни (у межах WallSearchDistance), сідає на землю
 * спиною до неї, куняє, лягає вздовж стіни й спить, як на лавці. Ні лавки, ні стіни — похитується на місці.
 * Поки це триває, торгу й бійки немає.
 *
 * Перцівка (якщо в персонажа є Boil/FireBreath/PanicRun/Dunk/WalkAnim, Orders/YosypClientFire.cpp): «самовар»
 * (обличчя червоніє від шиї до маківки, пара, кашкет злітає), вогонь з рота (оглушує поліцію в конусі попереду,
 * відкидає Йосипа, обсмалює вуса — сажа до кінця дня), PanicMinSeconds бігає наосліп біля свого місця, тоді біжить
 * до найближчого колодязя (актор з тегом YosypWater у межах WaterSearchRadius; NavMesh, якщо є), пірнає головою,
 * стоїть мокрий, іде на місце. Палаюча голова теж
 * обпалює тих, хто поруч. Без води за PanicMaxSeconds вогонь гасне сам.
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

	/** Немає лавки, але знайшов стіну, біля якої сяде на землю. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsSittingByWall() const { return bWallSeat; }

	/** Біля стіни (не Колян із RestSpot=Ground) не лягає: куняє й спить сидячи, спиною до стіни. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	bool IsSleepingSitting() const { return bSleepSitting; }

	/** Куди сяде (таз над лавкою) — для тестів. */
	FVector GetBenchSitPoint() const { return SitPoint; }

	/** Почати сцену перцівки (NotifyBought робить це сам). Повертає, чи почалася (потрібні персонаж і анімації). */
	bool StartFireSequence(int32 Quality = 0);

	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	EYosypFirePhase GetFirePhase() const { return FirePhase; }

	/** Перервати перцівку одразу: клієнт на своєму місці (пішов додому, новий напій, тести). Сажа на вусах лишається. */
	void StopFireSequence() { AbortFire(); }

	/** 0…1: наскільки обсмалені вуса й брови (до кінця дня). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	float GetSootAmount() const { return SootAmount; }

	/** Межа червоного на обличчі, см від ступнів (параметр HeatLevel; дуже мале — не червоніє). */
	float GetHeatLevel() const { return HeatLevel; }

	/** 0…1: наскільки почервоніли білки очей від хрінівки (параметр EyeRed матеріалу обличчя). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Client")
	float GetEyeRedAmount() const { return EyeRedAmount; }

	/** Скільки разів чих від хрінівки влучив у Йосипа (для тестів). */
	int32 GetSneezeHits() const { return SneezeHits; }

	/** Чи вже чхнув у цій хрінівці. */
	bool HasSneezed() const { return bSneezed; }

	/** Через скільки секунд від початку хрінівки чхає (SneezeTime). */
	float GetSneezeTime() const { return SneezeTime; }

	/** Медова з перцем: скільки клубків пари вже вилетіло з вух і чи видихнув хмарку (для тестів). */
	int32 GetKettleSteamPuffs() const { return KettleSteamPuffs; }
	bool HasKettleExhaled() const { return bKettleExhaled; }
	float GetKettleJetStart() const { return KettleJetStart; }
	float GetKettleExhaleTime() const { return KettleExhaleTime; }

	/** «Синька»: чи вилазить на високий прилавок (а не на лавку чи під стіну). */
	bool IsCounterSeat() const { return bCounterSeat; }

	/** «Синька»: чи перечепиться через виступ позаду (Trip*Anim) і яка його висота, см. */
	bool IsTripSeat() const { return bTripSeat; }
	float GetTripLedgeHeight() const { return TripLedgeHeight; }

	/** Скільки разів вогонь цього клієнта відкинув Йосипа (для тестів). */
	int32 GetPlayerKnockbacks() const { return PlayerKnockbacks; }

	/** Біжить до цієї діжки (nullptr — ще не знайшов). */
	AActor* GetWaterTarget() const { return WaterActor.Get(); }

	/** Чи зайнятий клієнт ефектом напою («синька», перцівка): тоді без торгу й бійки. */
	bool IsBusyWithDrink() const { return DrunkPhase != EYosypDrunkPhase::None || FirePhase != EYosypFirePhase::None; }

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

	/** Як далеко за спиною шукати лавку чи прилавок, см (Степанові до лавки на зупинці ~3 м, Ніні до прилавка ~4.6 м). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0"))
	float BenchSearchDistance = 500.f;

	/** Висота сидіння лавки над підлогою, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float BenchMinHeight = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float BenchMaxHeight = 70.f;

	/** Скільки місця на сидінні до стіни над ним, щоб сісти, см (менше — цоколь під стіною, а не лавка). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float BenchMinDepth = 25.f;

	/** Висота верху прилавка, на який вилазить персонаж із Counter*Anim, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float CounterMinHeight = 75.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float CounterMaxHeight = 115.f;

	/** Висота прилавка в анімаціях Counter* (drunk_sleep_anims.py: COUNTER), см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float AnimCounterHeight = 100.f;

	/** Швидкість, з якою задкує до лавки й вертається, см/с. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "1"))
	float DrunkWalkSpeed = 45.f;

	/** Як швидко розвертається до стіни чи прилавка й спиною до них, градусів за секунду. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "1"))
	float DrunkTurnSpeed = 200.f;

	/** Скільки секунд сидить і куняє, перш ніж лягти. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0"))
	float SitSeconds = 6.f;

	/** Швидкість дрімоти (WallSit), коли спить сидячи під стіною: менше 1 — дихає повільніше, ніж куняючи. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0.05"))
	float SittingSleepRate = 0.55f;

	/** На скільки см ближче до краю прилавка сідає (ніж 22 см на лавці): ноги звисають перед скатертиною, а не крізь неї. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0", ClampMax = "15"))
	float CounterEdgeGap = 7.f;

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

	/** Без лавки: що каже, коли йде до стіни відпочити. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	FText WallSpeech;

	/** Як далеко від свого місця шукати стіну, біля якої сісти, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk", meta = (ClampMin = "0"))
	float WallSearchDistance = 600.f;

	/** Домовленості з анімаціями біля стіни (drunk_sleep_anims.py: WALL_STEP, WALL_GAP), см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float WallStepForward = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float WallSitGap = 40.f;

	/** Виступ позаду, через який перечіпляється персонаж із Trip*Anim (бордюр, підлога зупинки): висота, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float TripMinStep = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float TripMaxStep = 30.f;

	/** Скільки рівного місця за краєм виступу треба, щоб лягти на спину, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float TripLieRoom = 110.f;

	/** Домовленості з анімаціями Trip* (drunk_sleep_anims.py: LEDGE, TRIP_EDGE): висота виступу й де край відносно
	 *  точки актора, коли чіпляє його п'ятою, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float AnimTripLedgeHeight = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	float TripHeelGap = 10.f;

	/** Що каже, коли перечепився й гепнувся, і коли сидить на виступі. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	FText TripSpeech;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Drunk")
	FText TripSitSpeech;

	/** Перцівка: що каже, коли закипає; коли голова горить; мокрий. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire")
	FText BoilSpeech;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire")
	FText PanicSpeech;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire")
	FText WetSpeech;

	/** Гопак: рум'янець на обличчі (FaceTint), поки танцює. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Hopak")
	FLinearColor HopakFaceTint = FLinearColor(1.f, 0.7f, 0.64f);

	/** Вигуки під час гопака — по черзі, кожні HopakSpeechSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Hopak")
	TArray<FText> HopakSpeech;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Hopak", meta = (ClampMin = "0.2"))
	float HopakSpeechSeconds = 1.6f;

	/** Нога вважається викинутою, коли стопа далі за стільки см попереду таза (пил — коли нога тупає назад). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Hopak", meta = (ClampMin = "1"))
	float HopakKickDistance = 30.f;

	/** Хрінівка: що каже, поки очі на лобі; набираючи повітря перед чихом; коли чхає. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Khrinivka")
	FText RedEyesSpeech;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Khrinivka")
	FText SneezeWindupSpeech;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Khrinivka")
	FText SneezeSpeech;

	/** Через скільки секунд від початку хрінівки чхає — кадр чиху в анімаціях RedEyes
	 *  (Art/Characters/Shared/khrin_anims.py: SNEEZE_AT). Набирати повітря починає на SneezeWindupSeconds раніше. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Khrinivka", meta = (ClampMin = "0"))
	float SneezeTime = 4.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Khrinivka", meta = (ClampMin = "0"))
	float SneezeWindupSeconds = 1.f;

	/** Чих: дальність (см) і половина кута конуса (°), у якому Йосипа відкидає й застилає очі сльозами. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Khrinivka", meta = (ClampMin = "0"))
	float SneezeRange = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Khrinivka", meta = (ClampMin = "0", ClampMax = "180"))
	float SneezeHalfAngle = 50.f;

	/** Медова з перцем («чайник», лише з EarSmokeAnim): що каже, поки закипає; поки з вух свистить пара; коли видихає. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Kettle")
	FText KettleHeatSpeech;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Kettle")
	FText KettleWhistleSpeech;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Kettle")
	FText KettleExhaleSpeech;

	/** Коли з вух б'є пара і коли видихає хмарку, с від початку ефекту — ті самі кадри, що в анімаціях EarSmoke
	 *  (Art/Characters/Shared/kettle_anims.py: JET_START, JET_END, EXHALE). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Kettle", meta = (ClampMin = "0"))
	float KettleJetStart = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Kettle", meta = (ClampMin = "0"))
	float KettleJetEnd = 4.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Kettle", meta = (ClampMin = "0"))
	float KettleExhaleTime = 4.7f;

	/** Колір «самовара» (параметр HeatTint) і закіптюженого обличчя, поки голова горить. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire")
	FLinearColor HeatTint = FLinearColor(1.f, 0.32f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire")
	FLinearColor SootFaceTint = FLinearColor(0.34f, 0.3f, 0.28f);

	/** Вогонь з рота: дальність (см) і половина кута конуса (°). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "0"))
	float FireBreathRange = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "0", ClampMax = "180"))
	float FireBreathHalfAngle = 30.f;

	/** Палаюча голова обпалює всіх у цьому радіусі, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "0"))
	float FireTouchRadius = 130.f;

	/** Швидкості, під які зроблено цикли PanicRun і Walk (fire_anims.py), см/с. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "1"))
	float PanicRunSpeed = 187.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "1"))
	float FireWalkSpeed = 64.f;

	/** Скільки секунд бігає наосліп, перш ніж почати шукати воду, і коли вогонь гасне сам, с. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "0"))
	float PanicMinSeconds = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "1"))
	float PanicMaxSeconds = 60.f;

	/** Як далеко від свого місця бігає, см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "100"))
	float PanicLeash = 900.f;

	/** У якому радіусі шукає колодязь чи діжку (актор з тегом YosypWater), см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "0"))
	float WaterSearchRadius = 8000.f;

	/** Від краю діжки до точки актора, коли пірнає (fire_anims.py: DUNK_GAP), см. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire")
	float DunkStandGap = 30.f;

	/** Скільки стоїть мокрий, с. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire", meta = (ClampMin = "0"))
	float WetSeconds = 20.f;

	/** Тег актора-води на карті. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Client|Fire")
	FName WaterTag = TEXT("YosypWater");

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

	/** Ефекти напоїв анімованого клієнта поза сценами (YosypClientDrinkFx.cpp): гопак — пил з-під ніг;
	 *  хрінівка — червоніють білки (EyeRed), течуть сльози. */
	void TickDrinkFx(float DeltaSeconds);
	void UpdateFacing(float DeltaSeconds);
	bool IsTalkingWithPlayer() const;
	bool HasAnim(EYosypClientAnim Anim) const;
	float GetAnimLength(EYosypClientAnim Anim, float Fallback) const;
	/** Знайти лавку за спиною (від RestYaw); заповнює SitPoint, StandPoint, BenchSeatOffset. */
	bool FindBench();
	/** Знайти стіну поруч зі своїм місцем (з місцем уздовж неї, щоб лягти); заповнює SitPoint, StandPoint, SeatYaw. */
	bool FindWall();
	/** Сісти на землю там, де стоїть (стопи над точкою актора, обличчям за RestYaw). */
	void SetupGroundRest();
	/** Знайти виступ за спиною ближче за MaxDistance, з рівним місцем за ним, щоб лягти; заповнює SitPoint, StandPoint,
	 *  BenchSeatOffset, TripLedgeHeight. */
	bool FindTripLedge(float MaxDistance);
	/** Хрінівка: чхнути — бризки з носа, Йосипа в конусі відкидає, а очі йому застилають сльози. */
	void Sneeze();
	/** Медова з перцем у клієнта з EarSmokeAnim: HeatLevel, пара з вух, хмарка з рота. */
	void TickKettle(float DeltaSeconds);
	/** Анімація етапу на лавці або її варіант біля стіни (bWallSeat), на прилавку (bCounterSeat) чи на виступі (bTripSeat). */
	EYosypClientAnim SeatAnim(EYosypClientAnim BenchAnim) const;
	void SetDrunkPhase(EYosypDrunkPhase Phase);
	void TickDrunk(float DeltaSeconds);
	/** Перервати «синьку» (пішов додому): назад на місце, звичайне обличчя. */
	void AbortDrunk();
	void SetSeatOffset(float Alpha);
	/** Крок до точки; true — дійшов. */
	bool MoveToward(const FVector& Target, float DeltaSeconds);

	// ---- перцівка (Orders/YosypClientFire.cpp)
	bool HasFireAnims() const;
	void SetFirePhase(EYosypFirePhase Phase);
	void TickFire(float DeltaSeconds);
	void AbortFire();
	/** Крок до точки з обходом стін (сфера по WorldStatic); bBlocked — нікуди не пройти. true — дійшов. */
	bool RunToward(const FVector& Target, float Speed, float DeltaSeconds, bool& bBlocked, const AActor* IgnoreActor = nullptr);
	/** Нова випадкова точка для бігу наосліп (у межах PanicLeash від свого місця). */
	void PickPanicTarget();
	/** Чи пройде клієнт по прямій (сфера на висоті колін по WorldStatic). */
	bool IsPathFree(const FVector& From, const FVector& To, const AActor* IgnoreActor = nullptr) const;
	/** Найближча вода в межах WaterSearchRadius; заповнює WaterActor і WaterStandPoint. */
	bool FindWater();
	/** Наступна точка шляху до колодязя (NavMesh або напряму). */
	FVector GetWaterWaypoint() const;
	/** Обпалити поліцію (Scorch) і відкинути Йосипа в конусі (HalfAngle 180 — навколо). */
	void BurnAround(const FVector& Forward, float Range, float HalfAngle);
	/** Голова персонажа (кістка head) у просторі актора; Scale — зріст / 165 см. */
	FVector GetLocalHead() const;
	float GetCharacterScale() const;
	void EmitFireEffects(float DeltaSeconds, float Alpha);
	/** Чи закіптюжене обличчя (голова горить або ще не вмився). */
	bool IsFaceSooty() const;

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
	bool bWallSeat = false;
	bool bCounterSeat = false;
	bool bTripSeat = false;
	bool bSleepSitting = false;
	/** До прилавка йде обличчям уперед (WalkAnim), а не задкує. */
	bool bWalkToSeat = false;
	float TripLedgeHeight = 0.f;
	/** Куди дивиться, сидячи біля стіни (спиною до неї). */
	float SeatYaw = 0.f;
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

	/** Слот вусів і брів (параметр Soot). */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HairMaterial;

	EYosypFirePhase FirePhase = EYosypFirePhase::None;
	float FirePhaseTime = 0.f;
	float FirePhaseLength = 0.f;
	float PanicTime = 0.f;
	float NextWaterCheck = 0.f;
	float PanicRetarget = 0.f;
	float StuckTime = 0.f;
	float FxAccumulator = 0.f;
	float SootAmount = 0.f;
	float HeatLevel = -1000.f;
	float EyeRedAmount = 0.f;
	float TearAccumulator = 0.f;
	bool bSneezed = false;
	int32 SneezeHits = 0;
	/** «Чайник»: пара з вух (лічильник для тестів), чи вже видихнув, чи це він зараз тримає HeatLevel. */
	float KettleAccumulator = 0.f;
	int32 KettleSteamPuffs = 0;
	bool bKettleExhaled = false;
	bool bKettleHeat = false;
	/** Гопак: чи викинута зараз ліва / права нога (пил — коли тупає назад). */
	bool bHopakKick[2] = {false, false};
	/** Гопак: обидві ноги високо над землею (стрибок-розніжка) — на приземленні пил кільцем. */
	bool bHopakJump = false;
	bool bWashed = false;
	bool bBreathBurned = false;
	int32 PlayerKnockbacks = 0;
	FVector RunTarget = FVector::ZeroVector;
	FVector WaterStandPoint = FVector::ZeroVector;
	FVector WaterCenter = FVector::ZeroVector;
	float WaterStandRadius = 0.f;
	TWeakObjectPtr<AActor> WaterActor;
	/** Шлях до колодязя (точки NavMesh; без нього — одна точка) і поточна точка. */
	TArray<FVector> WaterPath;
	int32 WaterPathIndex = 0;
	/** Кого вже обпалило й коли знову можна (с, час світу). */
	TMap<TWeakObjectPtr<AActor>, float> BurnCooldowns;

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
