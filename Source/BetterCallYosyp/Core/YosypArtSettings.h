#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "YosypArtSettings.generated.h"

class UAnimSequence;
class UMaterialInterface;
class USkeletalMesh;
class UStaticMesh;
class UStaticMeshComponent;

/** Модель і матеріал, що замінюють заглушку-примітив одного виду об'єктів. */
USTRUCT(BlueprintType)
struct FYosypArtEntry
{
	GENERATED_BODY()

	/** Модель. Порожньо — лишається заглушка. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Матеріал на всі слоти моделі. Порожньо — матеріали, з якими модель імпортована. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	TSoftObjectPtr<UMaterialInterface> Material;

	/** Масштаб моделі (1 = як імпортована, 1 юніт = 1 см). */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	FVector Scale = FVector::OneVector;

	/** Зсув від точки актора. Для клієнтів, обладнання й ліжка точка актора — на підлозі, тож модель з півотом «під ногами» ставиться з нульовим зсувом. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Config, Category = "Art")
	FRotator Rotation = FRotator::ZeroRotator;

	/**
	 * Підфарбовувати модель кольором стану (клієнт чекає — жовтий, поліція в погоні — червона, чан готовий — зелений…).
	 * Працює, лише якщо в матеріалі є векторний параметр «Color». Вимкнено — модель завжди у своїх кольорах.
	 */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	bool bTintByState = false;
};

/**
 * Анімований персонаж (Skeletal Mesh) замість заглушки: модель, предмет у правій руці, анімації за станом.
 * Має пріоритет над статичною моделлю з Art під тим самим ключем (без нього — статична модель або заглушка).
 * Скелет — імена UE5 Mannequin (hand_r, lowerarm_r…), модель дивиться в +Y, півот під ногами (Art/Characters/<Name>/).
 */
USTRUCT(BlueprintType)
struct FYosypCharacterArtEntry
{
	GENERATED_BODY()

	/** Ключ, як у Art: Police, Vendor.<VendorId>, Client.<ClientId>, Client… */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	FName Key;

	/** Модель. Порожньо або ще не імпортована — запис не діє. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	/** Предмет у правій руці (кістка hand_r): півот у хваті, вісь Z уздовж предмета. Порожньо — без нього. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	TSoftObjectPtr<UStaticMesh> HandProp;

	/** Слот матеріалу обличчя з векторним параметром FaceTint — ним показується стан (погоня — червоне). Порожньо — без нього. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	FName FaceSlot;

	/** Слот вусів і брів зі скалярним параметром Soot (0…1): перцівка обпалює їх до сажі. Порожньо — без нього. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	FName HairSlot;

	/** Анімації на скелеті цієї моделі (на місці, без root motion). Порожня — без неї. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> IdleAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> WalkAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> RunAnim;

	/** Удар (грає один раз). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> AttackAnim;

	/** Оглушений кількома ударами Йосипа (поліція, цикл, поки оглушений). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> StunnedAnim;

	/** Отримав удар від Йосипа (грає один раз): поліція — удар, що ще не оглушив; клієнт — будь-який удар.
	 *  Порожньо — клієнт бере StunnedAnim, поліція нічого окремого не грає. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> HitAnim;

	/** Придивляється (поліція при високій увазі). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> SuspiciousAnim;

	/** Торг / розмова (цикл; продавець — поки Йосип купує на її прилавку, клієнт — поки триває торг). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> TalkAnim;

	/** Обурення: продавець — раз; клієнт — цикл, поки лізе битися. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> AngryAnim;

	/** Гопак — ефект горілки з салом у клієнта (цикл, поки триває ефект). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> HopakAnim;

	/** «Очі на лоба» — ефект хрінівки у клієнта (раз на весь ефект, DrinkEffectSeconds): вирячує очі (кістки eye_l/eye_r),
	 *  плаче, набирає повітря й чхає на кадрі AYosypClient::SneezeTime. Без неї — червоні кулі-заглушки. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> RedEyesAnim;

	/** «Чайник» — ефект медової з перцем у клієнта (раз на весь ефект, DrinkEffectSeconds): червоніє (HeatLevel), затискає
	 *  вуха, поки з них б'є пара (AYosypClient::KettleJetStart…KettleJetEnd), і видихає хмарку. Без неї — сірі кулі-заглушки. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> EarSmokeAnim;

	/** «Синька» від самогону (клієнт): хитається з рукою на лобі (цикл; і поки задкує до лавки). Без неї клієнт лише синіє. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> WoozyAnim;

	/** Сідає на лавку (раз): починає стоячи на SitStepForward попереду точки актора, закінчує сидячи над нею. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> SitDownAnim;

	/** Сидить на лавці, куняє (цикл). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> SitAnim;

	/** Лягає на лавку на спину, головою вліво (раз). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> LieDownAnim;

	/** Спить на лавці (цикл). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> SleepAnim;

	/** Встає з лавки (раз): закінчує стоячи, як починається SitDownAnim. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> GetUpAnim;

	/** Дрібні кроки назад, хитаючись (цикл): клієнт задкує до лавки; задом наперед — повертається на місце.
	 *  Без неї задкує з WoozyAnim. Швидкість циклу — DrunkWalkSpeed у AYosypClient. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> ShuffleAnim;

	/** Перцівка (Art/Characters/Shared/fire_anims.py): «самовар» — заціпеніє, пара, кашкет злітає, як кришка (раз). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> BoilAnim;

	/** Перцівка: набирає повітря й видихає вогонь уперед (раз). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> FireBreathAnim;

	/** Перцівка: біжить із палаючою головою, гасить маківку долонею (цикл; швидкість — PanicRunSpeed у AYosypClient). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> PanicRunAnim;

	/** Перцівка: пірнає головою в діжку з водою й виринає (раз; край діжки — DunkStandGap попереду). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> DunkAnim;

	/** «Синька» без лавки: сідає на землю спиною до стіни, куняє, лягає вздовж стіни, спить, встає
	 *  (drunk_sleep_anims.py: WallSitDown/WallSit/WallLieDown/WallSleep/WallGetUp). Без них — лише хитається на місці. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> WallSitDownAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> WallSitAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> WallLieDownAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> WallSleepAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> WallGetUpAnim;

	/** «Синька» на високому прилавку за спиною (AYosypClient::CounterMinHeight…CounterMaxHeight): вилазить і сідає на край,
	 *  куняє, лягає вздовж, спить, злазить (drunk_sleep_anims.py: CounterSitDown…CounterGetUp). Без них прилавки не бере. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> CounterSitDownAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> CounterSitAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> CounterLieDownAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> CounterSleepAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> CounterGetUpAnim;

	/** «Синька» з перечіпуванням (необов'язково, Степан біля зупинки): задкуючи, чіпляється за виступ позаду, гепається
	 *  на нього, сидить, лягає на спину, спить, підводиться (Art/Characters/Shared/drunk_sleep_anims.py: Trip*). */
	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> TripFallAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> TripSitAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> TripLieDownAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> TripSleepAnim;

	UPROPERTY(EditAnywhere, Config, Category = "Animations")
	TSoftObjectPtr<UAnimSequence> TripGetUpAnim;

	/** Швидкість руху (см/с), під яку зроблено цикл ходьби: play rate = швидкість / це значення, щоб ступні не ковзали. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations", meta = (ClampMin = "1"))
	float WalkAnimSpeed = 150.f;

	/** Те саме для циклу бігу. */
	UPROPERTY(EditAnywhere, Config, Category = "Animations", meta = (ClampMin = "1"))
	float RunAnimSpeed = 340.f;
};

/**
 * Арт замість заглушок (Project Settings → Game → Yosyp Art). Зберігається в Config/DefaultGame.ini (текст, зливається git),
 * тож щоб підключити модель, не треба чіпати ні карту, ні код.
 *
 * Ключі (спершу точний, потім загальний):
 *  - Police — поліцейський;
 *  - Vendor.<VendorId>, потім Vendor — продавець за прилавком (баба Параска: Vendor.Paraska);
 *  - Client.<ClientId>, потім Client — клієнти (ID з Data/Clients.csv);
 *  - Equipment.<EquipmentId>, потім Fermenter / Still — чан і апарат (ID з Data/Equipment.csv);
 *  - Item.<ItemId> — предмет на підлозі й на прилавку (ID з Data/Items.csv); Shop.<ItemId> — лише на прилавку;
 *  - Bed — ліжко.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Yosyp Art"))
class BETTERCALLYOSYP_API UYosypArtSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Art")
	TMap<FName, FYosypArtEntry> Art;

	/** Анімовані персонажі (Skeletal Mesh) за тими самими ключами; мають пріоритет над Art. */
	UPROPERTY(Config, EditAnywhere, Category = "Characters", meta = (TitleProperty = "Key"))
	TArray<FYosypCharacterArtEntry> Characters;

	/** Перший заданий персонаж зі списку ключів (з моделлю) або nullptr. */
	static const FYosypCharacterArtEntry* FindCharacter(std::initializer_list<FName> Keys);

	/** Перший заданий ключ зі списку (з моделлю) або nullptr. */
	static const FYosypArtEntry* Find(std::initializer_list<FName> Keys);

	/**
	 * Поставити арт на компонент замість заглушки. Повертає true, якщо модель знайдено й поставлено;
	 * bOutTint — чи лишати підфарбовування станом. Без арту компонент не змінюється.
	 */
	static bool Apply(UStaticMeshComponent* Component, std::initializer_list<FName> Keys, bool& bOutTint);

	/** Ключ виду «Prefix.Id». */
	static FName Key(const TCHAR* Prefix, FName Id);
};
