#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "YosypHUD.generated.h"

class UFont;
class UYosypGameWidget;

/**
 * Тимчасовий HUD прототипу, малюється через Canvas, щоб не залежати від ассетів:
 * приціл і підказка «[E] …», гроші, репутація, здоров'я, увага поліції, час доби, предмет у руці, список інвентаря (Tab),
 * телефон із замовленнями (Q), сповіщення про нове замовлення, вікно торгу (1–3) і підсумок дня.
 * Справжній HUD (гроші, здоров'я, час доби — GDD 9.2) буде UMG-віджетом.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypHUD : public AHUD
{
	GENERATED_BODY()

public:
	AYosypHUD();

	virtual void DrawHUD() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Новий інтерфейс на UMG («смт-ретро», UYosypGameWidget) чи старий текстовий. Консоль: yosyp.HUD 1 / 0. */
	static bool IsRetroUI();

	/** Сторінка телефона в новому інтерфейсі: 0 — сховано, 1 — замовлення, 2 — рецепти, 3 — бізнес-план. */
	int32 GetPhonePage() const { return PhonePage; }

	UYosypGameWidget* GetGameWidget() const { return GameWidget; }

	UFUNCTION(BlueprintCallable, Category = "Yosyp|HUD")
	/** Інвентар і телефон — по черзі: відкриття одного закриває інше (плейтест: панелі накладалися). */
	void ToggleInventoryList()
	{
		bInventoryListVisible = !bInventoryListVisible;
		bPhoneVisible &= !bInventoryListVisible;
		PhonePage = bInventoryListVisible ? 0 : PhonePage;
	}

	UFUNCTION(BlueprintPure, Category = "Yosyp|HUD")
	bool IsInventoryListVisible() const { return bInventoryListVisible; }

	UFUNCTION(BlueprintCallable, Category = "Yosyp|HUD")
	/** Старий HUD: показати/сховати. Новий: Q гортає сторінки (замовлення → рецепти → план → сховати). */
	void TogglePhone();

	UFUNCTION(BlueprintPure, Category = "Yosyp|HUD")
	bool IsPhoneVisible() const { return bPhoneVisible; }

protected:
	UPROPERTY(EditAnywhere, Category = "Yosyp|HUD")
	FLinearColor CrosshairColor = FLinearColor(1.f, 1.f, 1.f, 0.8f);

	UPROPERTY(EditAnywhere, Category = "Yosyp|HUD")
	FLinearColor TextColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "Yosyp|HUD")
	FLinearColor HighlightColor = FLinearColor(1.f, 0.8f, 0.2f);

	UPROPERTY(EditAnywhere, Category = "Yosyp|HUD", meta = (ClampMin = "8"))
	int32 FontSize = 18;

	/** Шрифт HUD. Canvas малює лише UFont-ассети; Roboto містить кирилицю. */
	UPROPERTY(EditAnywhere, Category = "Yosyp|HUD")
	TObjectPtr<UFont> Font;

private:
	void DrawLine(const FText& Text, FVector2D Position, const FLinearColor& Color, bool bCentered = false, int32 SizeOverride = 0);
	void DrawInteractionPrompt(const class AYosypCharacter& Character, const FVector2D& Center);
	void DrawMoney(const AYosypCharacter& Character);
	void DrawHeldItem(const AYosypCharacter& Character);
	void DrawInventoryList(const AYosypCharacter& Character);
	void DrawClock();
	void DrawReputation();
	void DrawPhone();
	/** Записник рецептів під замовленнями на телефоні (F-02). */
	void DrawRecipeBook(float Top);
	/** Підписи ефектів над клієнтами й повідомлення про новий рецепт. */
	void DrawDrinkEffects();
	void DrawRecipeDiscovered();
	void DrawOrderNotification();
	void DrawBargain(const AYosypCharacter& Character);
	void DrawDaySummary();
	void DrawPauseMenu(const AYosypCharacter& Character);
	/** Пролог (F-08): картки виселення на чорному екрані й поточне завдання. */
	void DrawPrologueIntro();
	/** Лівий верхній стовпчик: рядок Row під грошима (0 — годинник, 1 — ціль, 2 — репутація, 3 — здоров'я). */
	float StatsRowY(int32 Row) const { return 28.f + FontSize * 2.2f + Row * FontSize * 1.7f; }
	/** Де починаються панелі зліва (інвентар, бізнес-план) — під стовпчиком показників. */
	float LeftPanelTop() const;
	/** Бізнес-план: поточна ціль під годинником, жарт за виконану, список на телефоні. */
	void DrawCurrentGoal();
	void DrawGoalCompleted();
	void DrawBusinessPlan();
	void DrawPrologueObjective(const AYosypCharacter& Character);
	/** Кілька рядків тексту з переносом по словах (до MaxChars символів у рядку). Повертає висоту. */
	float DrawWrapped(const FText& Text, FVector2D Position, const FLinearColor& Color, int32 MaxChars, bool bCentered);
	void DrawPanel(FVector2D Origin, FVector2D Size);
	void DrawBar(FVector2D Origin, FVector2D Size, float Fraction, const FLinearColor& Color);
	void DrawHealth(const AYosypCharacter& Character);
	void DrawPoliceAttention();

	static FText DescribeStack(const struct FYosypItemStack& Stack);
	static FText FormatHour(float Hour);

	UPROPERTY()
	TObjectPtr<UYosypGameWidget> GameWidget;

	int32 PhonePage = 0;
	bool bInventoryListVisible = false;
	bool bPhoneVisible = false;
};
