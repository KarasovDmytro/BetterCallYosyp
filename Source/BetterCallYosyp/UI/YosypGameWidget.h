#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YosypGameWidget.generated.h"

class AYosypCharacter;
class UBorder;
class UButton;
class UCanvasPanel;
class UHorizontalBox;
class UProgressBar;
class USizeBox;
class USlider;
class UTextBlock;
class UUniformGridPanel;
class UVerticalBox;

/** Рядок тексту для списків, що перебудовуються, лише коли змінився вміст. */
struct FYosypUILine
{
	FText Text;
	FLinearColor Color = FLinearColor::White;
	bool bBold = false;
	int32 Size = 0; // 0 — розмір списку
};

/** Рядок списку на екрані телефону: піксельна іконка, заголовок, підрядок зліва й справа, смужка «скільки лишилось». */
struct FYosypPhoneRow
{
	/** bottle, clock, check, box, star, jar (YosypUI::PixelIcon). */
	FName Icon;
	FText Title;
	FText Left;
	FText Right;
	/** Правий підпис світлим на темному (терміново). */
	bool bRightInverted = false;
	/** Заповнені клітинки смужки з PhoneBarCells; < 0 — без смужки. */
	int32 BarCells = -1;
	/** Неактивний рядок — блідим чорнилом. */
	bool bDim = false;
};

/**
 * Інтерфейс гри на UMG у стилі «смт-ретро» (плейтест 16.12.2026: текстовий HUD налазив сам на себе).
 * Увесь віджет збирається в C++ — без .uasset, тож зливається в git і перевіряється тестами.
 *
 * Що на екрані: табличка з грошима, часом, ціллю, репутацією й здоров'ям (зліва вгорі); приціл і підказка «[E] …»;
 * торба-хотбар унизу; кнопковий телефон (Q — сторінки: замовлення → рецепти → план → сховати); торба (Tab);
 * діалог торгу й меню паузи з кнопками (миша або цифри); підсумок дня — сторінка зошита; навчання; сповіщення.
 * Старий текстовий HUD лишається для порівняння: консоль `yosyp.HUD 0` (або чит `YosypHud Classic`).
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypGameWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Оновити все з поточного стану гри (щокадру з NativeTick; у тестах — вручну). */
	void Refresh();

	/** Чи потрібен зараз курсор миші (пауза, торг, підсумок дня). */
	bool WantsCursor() const;

	/** Для тестів: що зараз показано. */
	bool IsPhoneShown() const;
	bool IsBargainShown() const;
	bool IsPauseShown() const;
	bool IsPauseSettingsShown() const;
	bool IsSummaryShown() const;
	FText GetPhoneTitle() const;

	/** Для тестів: повзунки налаштувань у меню паузи — музика, звуки, фон, голоси, чутливість миші (nullptr поза діапазоном). */
	USlider* GetSettingsSlider(int32 Index) const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

private:
	void Build();
	void BuildStats();
	void BuildCenter();
	void BuildHotbar();
	void BuildPhone();
	void BuildInventory();
	void BuildBargain();
	void BuildPause();
	/** Розділ «Налаштування» меню паузи: гучність музики, звуків і фону, чутливість миші, «Назад». */
	UBorder* BuildSettingsCard();
	/** Повзунок налаштування з підписом і значенням; OutValue — текст значення праворуч. */
	USlider* AddSettingsSlider(UVerticalBox* Column, const FText& Label, float Min, float Max, float Step, TObjectPtr<UTextBlock>& OutValue);
	/** Підтягнути повзунки до збережених налаштувань. */
	void SyncSettingsSliders();
	void BuildSummary();
	void BuildPrologue();
	void BuildToasts();

	void RefreshStats(const AYosypCharacter& Character);
	void RefreshCenter(const AYosypCharacter& Character);
	void RefreshHotbar(const AYosypCharacter& Character);
	void RefreshPhone();
	void RefreshInventory(const AYosypCharacter& Character);
	void RefreshBargain(const AYosypCharacter& Character);
	void RefreshPause(const AYosypCharacter& Character);
	void RefreshSummary();
	void RefreshPrologue(const AYosypCharacter& Character);
	void RefreshToasts(const AYosypCharacter& Character);
	void UpdateCursor();

	// --- Конструктори дрібних віджетів ---
	UTextBlock* MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold = false, bool bWrap = false, bool bMono = false);
	UBorder* MakePanel(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, const FMargin& InPadding);
	UButton* MakeButton(const FText& Label, UTextBlock*& OutLabel);
	UProgressBar* MakeBar(const FLinearColor& Fill);
	UCanvasPanel* Root() const { return RootCanvas; }

	/** Перебудувати список рядків, якщо вміст змінився. */
	void SetLines(UVerticalBox* Box, const TArray<FYosypUILine>& Lines, TArray<FString>& Cache, int32 Size, bool bMono, bool bWrap);
	/** Піксельна іконка 8×8 (кожен піксель — 2×2) з плашок, без текстур. */
	UWidget* MakePixelIcon(FName Icon, const FLinearColor& Color);
	/** Сегментна смужка LCD: Filled з Total клітинок. */
	UWidget* MakeSegmentBar(int32 Filled, int32 Total, const FLinearColor& Ink);
	/** Клавіша телефону (декор). */
	UWidget* MakePhoneKey(const FText& Label, const FText& Small, float Width, float Height, bool bLight);
	/** Перебудувати рядки телефону, лише коли змінився вміст. */
	void SetPhoneRows(const TArray<FYosypPhoneRow>& Rows);

	AYosypCharacter* GetYosyp() const;

	UFUNCTION() void OnBargainNeighborly();
	UFUNCTION() void OnBargainFair();
	UFUNCTION() void OnBargainGreedy();
	UFUNCTION() void OnBargainLeave();
	UFUNCTION() void OnPauseResume();
	UFUNCTION() void OnPauseSave();
	UFUNCTION() void OnPauseLoad();
	UFUNCTION() void OnPauseNewGame();
	UFUNCTION() void OnPauseQuit();
	UFUNCTION() void OnPauseSkipPrologue();
	UFUNCTION() void OnPauseSettings();
	UFUNCTION() void OnSettingsBack();
	UFUNCTION() void OnSummaryContinue();
	UFUNCTION() void OnMusicVolumeChanged(float Value);
	UFUNCTION() void OnSfxVolumeChanged(float Value);
	UFUNCTION() void OnAmbienceVolumeChanged(float Value);
	UFUNCTION() void OnVoiceVolumeChanged(float Value);
	UFUNCTION() void OnMouseSensitivityChanged(float Value);
	/** Повзунок відпущено — записати налаштування на диск. */
	UFUNCTION() void OnSettingsSliderReleased();

	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas;

	// Табличка показників
	UPROPERTY() TObjectPtr<UBorder> StatsPanel;
	UPROPERTY() TObjectPtr<UTextBlock> MoneyText;
	UPROPERTY() TObjectPtr<UTextBlock> ClockText;
	UPROPERTY() TObjectPtr<UTextBlock> GoalText;
	UPROPERTY() TObjectPtr<UTextBlock> ReputationText;
	UPROPERTY() TObjectPtr<UProgressBar> ReputationBar;
	UPROPERTY() TObjectPtr<UProgressBar> HealthBar;

	// Центр
	UPROPERTY() TObjectPtr<UBorder> PromptPanel;
	UPROPERTY() TObjectPtr<UTextBlock> PromptText;
	UPROPERTY() TObjectPtr<UBorder> PoliceBox;
	UPROPERTY() TObjectPtr<UTextBlock> PoliceText;
	UPROPERTY() TObjectPtr<UProgressBar> PoliceBar;

	// Хотбар
	UPROPERTY() TObjectPtr<UTextBlock> HeldText;
	UPROPERTY() TObjectPtr<UHorizontalBox> HotbarBox;
	TArray<FString> HotbarCache;

	// Телефон
	UPROPERTY() TObjectPtr<UBorder> PhonePanel;
	UPROPERTY() TObjectPtr<UTextBlock> PhoneTitle;
	UPROPERTY() TObjectPtr<UVerticalBox> PhoneLines;
	TArray<FString> PhoneCache;
	UPROPERTY() TObjectPtr<UTextBlock> PhoneClock;
	UPROPERTY() TObjectPtr<USizeBox> PhoneTitleIcon;
	UPROPERTY() TArray<TObjectPtr<UBorder>> PhoneDots;
	/** Сторінка, для якої намальовано іконку заголовка й крапки. */
	int32 PhoneDrawnPage = 0;

	// Торба (Tab)
	UPROPERTY() TObjectPtr<UBorder> InventoryPanel;
	UPROPERTY() TObjectPtr<UUniformGridPanel> InventoryGrid;
	TArray<FString> InventoryCache;

	// Торг
	UPROPERTY() TObjectPtr<UBorder> BargainPanel;
	UPROPERTY() TObjectPtr<UTextBlock> BargainTitle;
	UPROPERTY() TObjectPtr<UTextBlock> BargainWarning;
	UPROPERTY() TObjectPtr<UButton> BargainButtons[3];
	UPROPERTY() TObjectPtr<UTextBlock> BargainLabels[3];
	UPROPERTY() TObjectPtr<UBorder> ReplyPanel;
	UPROPERTY() TObjectPtr<UTextBlock> ReplyText;

	// Пауза
	UPROPERTY() TObjectPtr<UBorder> PauseOverlay;
	UPROPERTY() TObjectPtr<UTextBlock> PauseDayText;
	UPROPERTY() TObjectPtr<UTextBlock> PauseMessage;
	UPROPERTY() TObjectPtr<UButton> PauseLoadButton;
	UPROPERTY() TObjectPtr<UTextBlock> PauseNewGameLabel;
	UPROPERTY() TObjectPtr<UButton> PauseSkipButton;
	UPROPERTY() TObjectPtr<USlider> MusicSlider;
	UPROPERTY() TObjectPtr<USlider> SfxSlider;
	UPROPERTY() TObjectPtr<USlider> AmbienceSlider;
	UPROPERTY() TObjectPtr<USlider> VoiceSlider;
	UPROPERTY() TObjectPtr<USlider> MouseSlider;
	UPROPERTY() TObjectPtr<UTextBlock> MusicValue;
	UPROPERTY() TObjectPtr<UTextBlock> SfxValue;
	UPROPERTY() TObjectPtr<UTextBlock> AmbienceValue;
	UPROPERTY() TObjectPtr<UTextBlock> VoiceValue;
	UPROPERTY() TObjectPtr<UTextBlock> MouseValue;
	/** Картки меню паузи й розділу «Налаштування» (видно одну). */
	UPROPERTY() TObjectPtr<USizeBox> PauseMainBox;
	UPROPERTY() TObjectPtr<USizeBox> PauseSettingsBox;
	/** Розділ «Налаштування» був відкритий минулого оновлення: на вході повзунки синхронізуються, на виході налаштування зберігаються. */
	bool bSettingsWasShown = false;

	// Підсумок дня
	UPROPERTY() TObjectPtr<UBorder> SummaryOverlay;
	UPROPERTY() TObjectPtr<UTextBlock> SummaryTitle;
	UPROPERTY() TObjectPtr<UVerticalBox> SummaryLines;
	TArray<FString> SummaryCache;

	// Навчання
	UPROPERTY() TObjectPtr<UBorder> IntroOverlay;
	UPROPERTY() TObjectPtr<UTextBlock> IntroText;
	UPROPERTY() TObjectPtr<UTextBlock> IntroCounter;
	UPROPERTY() TObjectPtr<UBorder> ObjectivePanel;
	UPROPERTY() TObjectPtr<USizeBox> ObjectiveHolder;
	UPROPERTY() TObjectPtr<UTextBlock> ObjectiveText;

	// Сповіщення
	UPROPERTY() TObjectPtr<UVerticalBox> ToastLines;
	TArray<FString> ToastCache;

	bool bCursorShown = false;
};
