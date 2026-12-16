#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YosypHUDWidget.generated.h"

class AYosypCharacter;
class UBorder;
class UCanvasPanel;
class UHorizontalBox;
class UProgressBar;
class UTextBlock;
class UVerticalBox;

USTRUCT()
struct FYosypHotbarSlotWidgets
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NumberText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;
};

/**
 * Основний UMG HUD (GDD 9.2): статус-картка зліва (гроші, час, здоров'я, репутація, поточна ціль),
 * центральні динамічні банери (увага поліції, пролог, тости замовлення/рецепта/цілі), приціл і підказка [E],
 * а також панель швидких слотів інвентаря внизу.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

protected:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|HUD")
	FLinearColor PanelBackgroundColor = FLinearColor(0.055f, 0.045f, 0.038f, 0.84f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|HUD")
	FLinearColor PanelBorderColor = FLinearColor(0.58f, 0.42f, 0.20f, 0.85f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|HUD")
	FLinearColor AccentGoldColor = FLinearColor(0.95f, 0.76f, 0.30f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|HUD")
	FLinearColor PrimaryTextColor = FLinearColor(0.95f, 0.92f, 0.86f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|HUD")
	FLinearColor MutedTextColor = FLinearColor(0.70f, 0.66f, 0.60f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|HUD")
	FLinearColor HealthBarColor = FLinearColor(0.84f, 0.21f, 0.16f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|HUD")
	FLinearColor ReputationBarColor = FLinearColor(0.88f, 0.62f, 0.22f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|HUD")
	FLinearColor SuccessColor = FLinearColor(0.36f, 0.84f, 0.42f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|HUD")
	FLinearColor DangerColor = FLinearColor(0.95f, 0.28f, 0.22f, 1.f);

private:
	void BuildLayout();
	void BuildStatusCard(UCanvasPanel& Root);
	void BuildTopCenterBanners(UCanvasPanel& Root);
	void BuildCenterPrompt(UCanvasPanel& Root);
	void BuildHotbar(UCanvasPanel& Root);
	void EnsureHotbarSlots(int32 SlotCount);

	void UpdateStatusCard(const AYosypCharacter& Character);
	void UpdatePoliceBanner();
	void UpdatePrologueBanner(const AYosypCharacter& Character);
	void UpdateToasts();
	void UpdatePrompt(const AYosypCharacter& Character);
	void UpdateHotbar(const AYosypCharacter& Character);

	FSlateBrush MakeRoundedBrush(const FLinearColor& FillColor, const FLinearColor& BorderColor, float CornerRadius, float BorderWidth = 1.5f) const;
	UTextBlock* MakeText(int32 FontSize, const FLinearColor& Color, bool bBold = false, float WrapAt = 0.f, ETextJustify::Type Justify = ETextJustify::Left);
	UProgressBar* MakeProgressBar(const FLinearColor& FillColor);
	UBorder* MakeCard(const FLinearColor& BorderColor, FMargin InPadding, float CornerRadius = 6.f, float BorderWidth = 1.5f);

	// --- Верхня ліва статус-картка ---
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ClockText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HealthValueText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> ReputationBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReputationValueText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CurrentGoalText;

	// --- Верхній центр: поліція, пролог, тости ---
	UPROPERTY(Transient)
	TObjectPtr<UBorder> PoliceBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PoliceStatusText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> PoliceBar;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PrologueBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PrologueObjectiveText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PrologueMessageText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> OrderToastBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OrderToastText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> RecipeToastBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RecipeToastText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> GoalToastBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GoalToastTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GoalToastJokeText;

	// --- Центр: підказка взаємодії / розстановки ---
	UPROPERTY(Transient)
	TObjectPtr<UBorder> PromptBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptText;

	// --- Низ: активний слот і панель інвентаря ---
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeldItemText;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> HotbarSlotsBox;

	UPROPERTY(Transient)
	TArray<FYosypHotbarSlotWidgets> HotbarSlots;
};
