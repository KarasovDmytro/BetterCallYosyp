#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypPrologueSubsystem.generated.h"

class UAudioComponent;
class AYosypPrologueCutscene;

class AYosypStill;
class AYosypItemPickup;
class AYosypMoldPatch;

/** Кроки пролога-навчання (GDD F-08). Порядок важливий: зберігається числом. */
UENUM(BlueprintType)
enum class EYosypPrologueStep : uint8
{
	None,           // пролог не запускався (тести з -NoYosypPrologue)
	Intro,          // 1. сцена виселення — текстові картки
	GoToShack,      // 2. дійти до халупи
	FindSupplies,   // 3. знайти змійовик і дріжджі
	RepairStill,    // 3. полагодити іржавий апарат
	PlaceFermenter, // 4. поставити чан за сіткою
	LoadFermenter,  // 5. цукор + дріжджі в чан
	SellPillow,     // 6. продати подушку бабі Парасці
	BuyBottles,     // 6. купити пляшки
	Bottle,         // 7. дочекатися перегону й розлити
	Deliver,        // 8–9. замовлення діда Михайла, торг, ефект
	Finale,         // 10. навчання завершено, удалині патруль
	Done
};

/**
 * Пролог-навчання (F-08). Рішення команди 16.12.2026:
 *  - виселення — текстові картки на чорному екрані (E — далі), потім гра біля халупи;
 *  - іржавий апарат зламаний, доки Йосип не знайде в халупі змійовик (предмет Coil);
 *  - обмеження лише на те, що веде в глухий кут: годинник стоїть, поліції й бійок нема, спати не можна,
 *    купувати можна лише пляшки, торгувати — лише з дідом Михайлом за його замовленням;
 *  - подушку продають бабі Парасці: E з подушкою в руці на її прилавку (будь-який товар-інгредієнт);
 *  - батьки дають 2 мішки цукру (рецепт самогону не змінювали);
 *  - пролог можна пропустити в меню паузи.
 * Кроки перевіряються умовами, тож якщо гравець зробив щось наперед, зайві кроки проскакують самі.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypPrologueSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypPrologueSubsystem* Get(const UObject* WorldContext);

	/** Чи діють обмеження навчання (для інших систем). */
	static bool IsRunning(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Prologue")
	EYosypPrologueStep GetStep() const { return Step; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Prologue")
	bool IsActive() const { return Step != EYosypPrologueStep::None && Step != EYosypPrologueStep::Done; }

	/** Почати пролог з нуля: стартовий набір, зламаний апарат, картки виселення. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Prologue")
	void Begin();

	/** Пропустити: апарат полагоджено, подушку продано, вільна гра. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Prologue")
	void Skip();

	// --- Картки виселення ---
	bool IsShowingIntro() const { return Step == EYosypPrologueStep::Intro; }
	int32 GetIntroCardCount() const;
	int32 GetIntroCardIndex() const { return IntroCard; }
	FText GetIntroCard() const;
	/** E на картці: наступна, після останньої — гра. */
	void AdvanceIntro();
	/** Ключ озвучки картки в Yosyp Audio -> Sounds (VO_Prologue_Card<N>). */
	static FName GetIntroVoiceKey(int32 Card);
	/** Живі кадри під картками (nullptr поза картками). */
	AYosypPrologueCutscene* GetCutscene() const { return Cutscene; }

	// --- Підказка на HUD ---
	FText GetObjective() const;
	/** Куди йти (для відстані на HUD); може бути nullptr. */
	AActor* GetObjectiveTarget() const;

	/** Клієнт, з яким зараз можна торгуватися (замовлення навчання). */
	bool IsTradeAllowed(FName ClientId) const;
	/** Чи можна зараз купити цей товар. */
	bool IsPurchaseAllowed(FName ItemId) const;

	/** Ціна подушки в баби Параски. */
	static int32 GetPillowPrice();
	/** Продати подушку з руки (прилавок Параски). */
	bool SellPillow(APawn* Seller);

	/** Збереження. */
	void RestoreState(EYosypPrologueStep InStep);

	/** Коротке повідомлення по центру екрана (жарти навчання). */
	void ShowMessage(const FText& Text);
	FText GetMessage() const;

	/** Пляма плісняви, з якої нашкрібають дріжджі (може бути nullptr). */
	AYosypMoldPatch* GetMoldPatch() const { return MoldPatch; }

	/** Тести: закінчити фінальну паузу одразу. */
	void FinishFinaleNow() { FinaleEndTime = 0.f; }

	/** Перевірити умови кроків зараз (тести; гра робить це щотіку). */
	void Evaluate();

	static const FName CoilId;
	static const FName MykhailoId;

private:
	void SetStep(EYosypPrologueStep NewStep);
	bool IsStepDone(EYosypPrologueStep InStep);
	void OnEnterStep(EYosypPrologueStep InStep);
	void SpawnMissingSupplies();
	void EnsureOrder();
	void Finish();

	AYosypStill* FindShackStill() const;
	APawn* GetPlayer() const;
	int32 CountPlayerItem(FName ItemId) const;
	bool HasFermentationStarted() const;

	EYosypPrologueStep Step = EYosypPrologueStep::None;
	/** Пролог ще треба запустити (новий світ без збереження), щойно з'явиться гравець. */
	bool bPendingBegin = false;
	int32 IntroCard = 0;
	int32 OrderId = INDEX_NONE;
	float FinaleEndTime = 0.f;
	float LastOrderTime = -100.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AYosypItemPickup>> SpawnedPickups;

	UPROPERTY(Transient)
	TObjectPtr<AYosypMoldPatch> MoldPatch;

	/** Озвучка поточної картки: обривається, коли гравець гортає далі. */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> IntroVoice;

	/** Декорація з камерою під картками: ставиться за селом на час карток. */
	UPROPERTY(Transient)
	TObjectPtr<AYosypPrologueCutscene> Cutscene;

	void PlayIntroVoice();
	void StopIntroVoice();
	/** Кадр і голос поточної картки. */
	void ShowIntroCard();
	void EndCutscene();

	FText Message;
	float MessageTime = -100.f;
};
