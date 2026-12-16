#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypCombatFeedbackSubsystem.generated.h"

class UMaterialInstanceDynamic;

/** Підпис над головою після удару: «Удар 1/2», «Оглушено!», «Розлютився!». */
USTRUCT()
struct FYosypCombatLabel
{
	GENERATED_BODY()

	TWeakObjectPtr<AActor> Target;
	FText Text;
	FLinearColor Color = FLinearColor::White;
	float StartTime = 0.f;
};

/**
 * Видимий результат удару Йосипа: ціль на мить червоніє, поліцейського відкидає назад, над головою спливає,
 * скільки ще треба вдарити (до оглушення поліцейського чи до того, як заспокоїться клієнт).
 * Підписи малює HUD (GetLabels), бо там є шрифт із кирилицею.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypCombatFeedbackSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypCombatFeedbackSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Йосип влучив у Target (Attacker — він сам): спалах, поштовх і підпис. Викликати після ReceivePunch. */
	void OnPunchLanded(AActor* Target, AActor* Attacker, const FText& Label, const FLinearColor& Color);

	/** Живі підписи (старші за LabelSeconds уже прибрано). */
	const TArray<FYosypCombatLabel>& GetLabels() const { return Labels; }

	/** Чи світиться ціль червоним просто зараз (для тестів). */
	bool IsFlashing(const AActor* Target) const;

	static constexpr float LabelSeconds = 1.2f;
	static constexpr float FlashSeconds = 0.25f;

private:
	void SetFlash(AActor* Target, bool bOn);
	void LoadFlashMaterial();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlashMaterial;

	TArray<FYosypCombatLabel> Labels;
	TMap<TWeakObjectPtr<AActor>, float> Flashes;
};
