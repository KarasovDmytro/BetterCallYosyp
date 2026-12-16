#include "UI/YosypHUDWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypCharacter.h"
#include "Player/YosypHealthComponent.h"
#include "Player/YosypInteractionComponent.h"
#include "Player/YosypPlacementComponent.h"
#include "Police/YosypPoliceSubsystem.h"
#include "Production/YosypRecipeBookSubsystem.h"
#include "Styling/CoreStyle.h"
#include "World/YosypGoalsSubsystem.h"
#include "World/YosypPrologueSubsystem.h"
#include "World/YosypTimeSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypHUDWidget"

TSharedRef<SWidget> UYosypHUDWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void UYosypHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (GetVisibility() == ESlateVisibility::Collapsed || GetVisibility() == ESlateVisibility::Hidden)
	{
		return;
	}

	const APlayerController* PC = GetOwningPlayer();
	const AYosypCharacter* Character = PC ? Cast<AYosypCharacter>(PC->GetPawn()) : nullptr;
	if (!Character)
	{
		return;
	}

	UpdateStatusCard(*Character);
	UpdatePoliceBanner();
	UpdatePrologueBanner(*Character);
	UpdateToasts();
	UpdatePrompt(*Character);
	UpdateHotbar(*Character);
}

FSlateBrush UYosypHUDWidget::MakeRoundedBrush(
	const FLinearColor& FillColor,
	const FLinearColor& BorderColor,
	float CornerRadius,
	float BorderWidth) const
{
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(FillColor);
	Brush.OutlineSettings = FSlateBrushOutlineSettings(CornerRadius, FSlateColor(BorderColor), BorderWidth);
	return Brush;
}

UTextBlock* UYosypHUDWidget::MakeText(
	int32 FontSize,
	const FLinearColor& Color,
	bool bBold,
	float WrapAt,
	ETextJustify::Type Justify)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), static_cast<float>(FontSize)));
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetShadowOffset(FVector2D(1.f, 1.f));
	Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	Text->SetJustification(Justify);
	if (WrapAt > 0.f)
	{
		Text->SetAutoWrapText(true);
		Text->SetWrapTextAt(WrapAt);
	}
	Text->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Text;
}

UProgressBar* UYosypHUDWidget::MakeProgressBar(const FLinearColor& FillColor)
{
	UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	FProgressBarStyle Style = Bar->GetWidgetStyle();
	Style.BackgroundImage = MakeRoundedBrush(FLinearColor(0.02f, 0.02f, 0.02f, 0.78f), FLinearColor(0.25f, 0.22f, 0.18f, 0.65f), 4.f, 1.f);
	Style.FillImage = MakeRoundedBrush(FillColor, FLinearColor::Transparent, 4.f, 0.f);
	Bar->SetWidgetStyle(Style);
	Bar->SetFillColorAndOpacity(FLinearColor::White);
	Bar->SetPercent(1.f);
	Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Bar;
}

UBorder* UYosypHUDWidget::MakeCard(const FLinearColor& BorderColor, FMargin InPadding, float CornerRadius, float BorderWidth)
{
	UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Card->SetBrush(MakeRoundedBrush(PanelBackgroundColor, BorderColor, CornerRadius, BorderWidth));
	Card->SetPadding(InPadding);
	Card->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Card;
}

void UYosypHUDWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HUDRoot"));
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Root;

	BuildStatusCard(*Root);
	BuildTopCenterBanners(*Root);
	BuildCenterPrompt(*Root);
	BuildHotbar(*Root);
}

void UYosypHUDWidget::BuildStatusCard(UCanvasPanel& Root)
{
	UBorder* Card = MakeCard(PanelBorderColor, FMargin(14.f, 10.f), 8.f, 1.5f);
	USizeBox* CardSizer = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	CardSizer->SetMinDesiredWidth(355.f);
	CardSizer->SetVisibility(ESlateVisibility::HitTestInvisible);
	Card->SetContent(CardSizer);

	UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	VBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	CardSizer->SetContent(VBox);

	// Рядок 1: Гроші + Годинник.
	UHorizontalBox* TopRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TopRow->SetVisibility(ESlateVisibility::HitTestInvisible);
	MoneyText = MakeText(20, AccentGoldColor, true);
	ClockText = MakeText(13, PrimaryTextColor, false);

	UHorizontalBoxSlot* MoneySlot = TopRow->AddChildToHorizontalBox(MoneyText);
	MoneySlot->SetVerticalAlignment(VAlign_Bottom);

	USpacer* HeaderSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	HeaderSpacer->SetSize(FVector2D(16.f, 1.f));
	UHorizontalBoxSlot* SpacerSlot = TopRow->AddChildToHorizontalBox(HeaderSpacer);
	SpacerSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UHorizontalBoxSlot* ClockSlot = TopRow->AddChildToHorizontalBox(ClockText);
	ClockSlot->SetVerticalAlignment(VAlign_Bottom);

	UVerticalBoxSlot* TopSlot = VBox->AddChildToVerticalBox(TopRow);
	TopSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	// Рядок 2: Здоров'я.
	UHorizontalBox* HealthRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	HealthRow->SetVisibility(ESlateVisibility::HitTestInvisible);

	USizeBox* HealthLabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	HealthLabelBox->SetWidthOverride(86.f);
	UTextBlock* HealthLabel = MakeText(12, MutedTextColor, false);
	HealthLabel->SetText(LOCTEXT("HealthLabel", "Здоров'я"));
	HealthLabelBox->SetContent(HealthLabel);
	HealthRow->AddChildToHorizontalBox(HealthLabelBox)->SetVerticalAlignment(VAlign_Center);

	USizeBox* HealthBarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	HealthBarBox->SetWidthOverride(172.f);
	HealthBarBox->SetHeightOverride(12.f);
	HealthBar = MakeProgressBar(HealthBarColor);
	HealthBarBox->SetContent(HealthBar);
	UHorizontalBoxSlot* HBarSlot = HealthRow->AddChildToHorizontalBox(HealthBarBox);
	HBarSlot->SetVerticalAlignment(VAlign_Center);
	HBarSlot->SetPadding(FMargin(6.f, 0.f, 10.f, 0.f));

	HealthValueText = MakeText(12, PrimaryTextColor, true);
	HealthRow->AddChildToHorizontalBox(HealthValueText)->SetVerticalAlignment(VAlign_Center);

	VBox->AddChildToVerticalBox(HealthRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));

	// Рядок 3: Репутація.
	UHorizontalBox* RepRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	RepRow->SetVisibility(ESlateVisibility::HitTestInvisible);

	USizeBox* RepLabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	RepLabelBox->SetWidthOverride(86.f);
	UTextBlock* RepLabel = MakeText(12, MutedTextColor, false);
	RepLabel->SetText(LOCTEXT("RepLabel", "Репутація"));
	RepLabelBox->SetContent(RepLabel);
	RepRow->AddChildToHorizontalBox(RepLabelBox)->SetVerticalAlignment(VAlign_Center);

	USizeBox* RepBarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	RepBarBox->SetWidthOverride(172.f);
	RepBarBox->SetHeightOverride(10.f);
	ReputationBar = MakeProgressBar(ReputationBarColor);
	RepBarBox->SetContent(ReputationBar);
	UHorizontalBoxSlot* RBarSlot = RepRow->AddChildToHorizontalBox(RepBarBox);
	RBarSlot->SetVerticalAlignment(VAlign_Center);
	RBarSlot->SetPadding(FMargin(6.f, 0.f, 10.f, 0.f));

	ReputationValueText = MakeText(12, PrimaryTextColor, true);
	RepRow->AddChildToHorizontalBox(ReputationValueText)->SetVerticalAlignment(VAlign_Center);

	VBox->AddChildToVerticalBox(RepRow);

	// Рядок 4: Поточна ціль бізнес-плану.
	CurrentGoalText = MakeText(12, AccentGoldColor, false, 340.f);
	CurrentGoalText->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* GoalSlot = VBox->AddChildToVerticalBox(CurrentGoalText);
	GoalSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

	UCanvasPanelSlot* CardSlot = Root.AddChildToCanvas(Card);
	CardSlot->SetAnchors(FAnchors(0.f, 0.f));
	CardSlot->SetAlignment(FVector2D(0.f, 0.f));
	CardSlot->SetPosition(FVector2D(24.f, 20.f));
	CardSlot->SetAutoSize(true);
}

void UYosypHUDWidget::BuildTopCenterBanners(UCanvasPanel& Root)
{
	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Stack->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// 1. Поліція (увага / погоня / відірвався).
	PoliceBorder = MakeCard(DangerColor, FMargin(18.f, 10.f), 8.f, 1.5f);
	PoliceBorder->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBox* PoliceVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	PoliceStatusText = MakeText(15, DangerColor, true, 0.f, ETextJustify::Center);
	PoliceVBox->AddChildToVerticalBox(PoliceStatusText)->SetHorizontalAlignment(HAlign_Center);

	USizeBox* PoliceBarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	PoliceBarBox->SetWidthOverride(300.f);
	PoliceBarBox->SetHeightOverride(10.f);
	PoliceBar = MakeProgressBar(DangerColor);
	PoliceBarBox->SetContent(PoliceBar);
	UVerticalBoxSlot* PBarSlot = PoliceVBox->AddChildToVerticalBox(PoliceBarBox);
	PBarSlot->SetHorizontalAlignment(HAlign_Center);
	PBarSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	PoliceBorder->SetContent(PoliceVBox);
	UVerticalBoxSlot* PoliceSlot = Stack->AddChildToVerticalBox(PoliceBorder);
	PoliceSlot->SetHorizontalAlignment(HAlign_Center);
	PoliceSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	// 2. Пролог (F-08).
	PrologueBorder = MakeCard(PanelBorderColor, FMargin(18.f, 10.f), 8.f, 1.5f);
	PrologueBorder->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBox* PrologueVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

	UTextBlock* PrologueTag = MakeText(11, AccentGoldColor, true, 0.f, ETextJustify::Center);
	PrologueTag->SetText(LOCTEXT("PrologueTag", "НАВЧАННЯ"));
	PrologueVBox->AddChildToVerticalBox(PrologueTag)->SetHorizontalAlignment(HAlign_Center);

	PrologueObjectiveText = MakeText(14, PrimaryTextColor, false, 620.f, ETextJustify::Center);
	PrologueVBox->AddChildToVerticalBox(PrologueObjectiveText)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));

	PrologueMessageText = MakeText(13, AccentGoldColor, true, 620.f, ETextJustify::Center);
	PrologueMessageText->SetVisibility(ESlateVisibility::Collapsed);
	PrologueVBox->AddChildToVerticalBox(PrologueMessageText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	PrologueBorder->SetContent(PrologueVBox);
	UVerticalBoxSlot* PrologueSlot = Stack->AddChildToVerticalBox(PrologueBorder);
	PrologueSlot->SetHorizontalAlignment(HAlign_Center);
	PrologueSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	// 3. Тост нового замовлення.
	OrderToastBorder = MakeCard(AccentGoldColor, FMargin(16.f, 8.f), 6.f, 1.5f);
	OrderToastBorder->SetVisibility(ESlateVisibility::Collapsed);
	OrderToastText = MakeText(14, AccentGoldColor, true, 640.f, ETextJustify::Center);
	OrderToastBorder->SetContent(OrderToastText);
	UVerticalBoxSlot* OrderSlot = Stack->AddChildToVerticalBox(OrderToastBorder);
	OrderSlot->SetHorizontalAlignment(HAlign_Center);
	OrderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	// 4. Тост відкритого рецепта.
	RecipeToastBorder = MakeCard(SuccessColor, FMargin(16.f, 8.f), 6.f, 1.5f);
	RecipeToastBorder->SetVisibility(ESlateVisibility::Collapsed);
	RecipeToastText = MakeText(14, SuccessColor, true, 640.f, ETextJustify::Center);
	RecipeToastBorder->SetContent(RecipeToastText);
	UVerticalBoxSlot* RecipeSlot = Stack->AddChildToVerticalBox(RecipeToastBorder);
	RecipeSlot->SetHorizontalAlignment(HAlign_Center);
	RecipeSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	// 5. Тост виконаної цілі бізнес-плану.
	GoalToastBorder = MakeCard(AccentGoldColor, FMargin(18.f, 10.f), 8.f, 1.5f);
	GoalToastBorder->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBox* GoalVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	GoalToastTitleText = MakeText(14, AccentGoldColor, true, 620.f, ETextJustify::Center);
	GoalToastJokeText = MakeText(13, PrimaryTextColor, false, 620.f, ETextJustify::Center);
	GoalVBox->AddChildToVerticalBox(GoalToastTitleText)->SetHorizontalAlignment(HAlign_Center);
	GoalVBox->AddChildToVerticalBox(GoalToastJokeText)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	GoalToastBorder->SetContent(GoalVBox);
	Stack->AddChildToVerticalBox(GoalToastBorder)->SetHorizontalAlignment(HAlign_Center);

	UCanvasPanelSlot* StackSlot = Root.AddChildToCanvas(Stack);
	StackSlot->SetAnchors(FAnchors(0.5f, 0.f));
	StackSlot->SetAlignment(FVector2D(0.5f, 0.f));
	StackSlot->SetPosition(FVector2D(0.f, 18.f));
	StackSlot->SetAutoSize(true);
}

void UYosypHUDWidget::BuildCenterPrompt(UCanvasPanel& Root)
{
	// Приціл у центрі екрана (акуратна крапка з темною обводкою).
	UBorder* Crosshair = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Crosshair->SetBrush(MakeRoundedBrush(FLinearColor(1.f, 1.f, 1.f, 0.9f), FLinearColor(0.f, 0.f, 0.f, 0.85f), 3.f, 1.2f));
	Crosshair->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* CrossSlot = Root.AddChildToCanvas(Crosshair);
	CrossSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	CrossSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	CrossSlot->SetPosition(FVector2D::ZeroVector);
	CrossSlot->SetSize(FVector2D(6.f, 6.f));

	// Підказка [E] або режиму розстановки під прицілом.
	PromptBorder = MakeCard(PanelBorderColor, FMargin(14.f, 7.f), 6.f, 1.5f);
	PromptBorder->SetVisibility(ESlateVisibility::Collapsed);
	PromptText = MakeText(14, PrimaryTextColor, true, 520.f, ETextJustify::Center);
	PromptBorder->SetContent(PromptText);

	UCanvasPanelSlot* PromptSlot = Root.AddChildToCanvas(PromptBorder);
	PromptSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PromptSlot->SetAlignment(FVector2D(0.5f, 0.f));
	PromptSlot->SetPosition(FVector2D(0.f, 24.f));
	PromptSlot->SetAutoSize(true);
}

void UYosypHUDWidget::BuildHotbar(UCanvasPanel& Root)
{
	UVerticalBox* BottomBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	BottomBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	HeldItemText = MakeText(14, AccentGoldColor, true, 0.f, ETextJustify::Center);
	UVerticalBoxSlot* HeldSlot = BottomBox->AddChildToVerticalBox(HeldItemText);
	HeldSlot->SetHorizontalAlignment(HAlign_Center);
	HeldSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	HotbarSlotsBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	HotbarSlotsBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	BottomBox->AddChildToVerticalBox(HotbarSlotsBox)->SetHorizontalAlignment(HAlign_Center);

	UTextBlock* HintText = MakeText(11, MutedTextColor, false, 0.f, ETextJustify::Center);
	HintText->SetText(LOCTEXT("BottomControlsHint", "Колесо миші — слот   ·   [Tab] Інвентар   ·   [Q] Телефон   ·   [P / Esc] Пауза"));
	UVerticalBoxSlot* HintSlot = BottomBox->AddChildToVerticalBox(HintText);
	HintSlot->SetHorizontalAlignment(HAlign_Center);
	HintSlot->SetPadding(FMargin(0.f, 5.f, 0.f, 0.f));

	EnsureHotbarSlots(8);

	UCanvasPanelSlot* HotbarSlot = Root.AddChildToCanvas(BottomBox);
	HotbarSlot->SetAnchors(FAnchors(0.5f, 1.f));
	HotbarSlot->SetAlignment(FVector2D(0.5f, 1.f));
	HotbarSlot->SetPosition(FVector2D(0.f, -16.f));
	HotbarSlot->SetAutoSize(true);
}

void UYosypHUDWidget::EnsureHotbarSlots(int32 SlotCount)
{
	if (!HotbarSlotsBox || SlotCount <= 0 || HotbarSlots.Num() == SlotCount)
	{
		return;
	}

	HotbarSlotsBox->ClearChildren();
	HotbarSlots.Empty(SlotCount);

	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		USizeBox* SlotSizer = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SlotSizer->SetWidthOverride(88.f);
		SlotSizer->SetHeightOverride(54.f);

		UBorder* Frame = MakeCard(PanelBorderColor, FMargin(6.f, 4.f), 6.f, 1.2f);
		SlotSizer->SetContent(Frame);

		UVerticalBox* Inner = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Inner->SetVisibility(ESlateVisibility::HitTestInvisible);
		Frame->SetContent(Inner);

		UHorizontalBox* TopRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* NumberText = MakeText(10, MutedTextColor, true);
		NumberText->SetText(FText::AsNumber(Index + 1));
		TopRow->AddChildToHorizontalBox(NumberText);

		USpacer* TopSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
		TopRow->AddChildToHorizontalBox(TopSpacer)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		UTextBlock* CountText = MakeText(11, AccentGoldColor, true);
		TopRow->AddChildToHorizontalBox(CountText);

		Inner->AddChildToVerticalBox(TopRow);

		UTextBlock* NameText = MakeText(10, PrimaryTextColor, false, 74.f, ETextJustify::Center);
		UVerticalBoxSlot* NameSlot = Inner->AddChildToVerticalBox(NameText);
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
		NameSlot->SetHorizontalAlignment(HAlign_Center);

		UHorizontalBoxSlot* BoxSlot = HotbarSlotsBox->AddChildToHorizontalBox(SlotSizer);
		BoxSlot->SetPadding(FMargin(3.f, 0.f));

		FYosypHotbarSlotWidgets Entry;
		Entry.Frame = Frame;
		Entry.NumberText = NumberText;
		Entry.CountText = CountText;
		Entry.NameText = NameText;
		HotbarSlots.Add(Entry);
	}
}

void UYosypHUDWidget::UpdateStatusCard(const AYosypCharacter& Character)
{
	if (const UYosypWalletComponent* Wallet = Character.GetWallet())
	{
		MoneyText->SetText(FText::Format(LOCTEXT("MoneyFormat", "{0} грн"), FText::AsNumber(Wallet->GetMoney())));
	}

	if (const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		ClockText->SetText(FText::Format(LOCTEXT("ClockFormat", "День {0} · {1} · {2}"),
			Time->GetDay(), Time->GetClockText(), UYosypTimeSubsystem::GetPeriodName(Time->GetPeriod())));
	}

	if (const UYosypHealthComponent* Health = Character.GetHealth())
	{
		const int32 Current = Health->GetHealth();
		const int32 Max = FMath::Max(1, Health->GetMaxHealth());
		HealthBar->SetPercent(static_cast<float>(Current) / static_cast<float>(Max));
		HealthValueText->SetText(FText::Format(LOCTEXT("FractionFormat", "{0}/{1}"), Current, Max));
	}

	if (const UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		const int32 Current = Reputation->GetReputation();
		const int32 Max = FMath::Max(1, Reputation->GetMaxReputation());
		ReputationBar->SetPercent(static_cast<float>(Current) / static_cast<float>(Max));
		ReputationValueText->SetText(FText::Format(LOCTEXT("FractionFormat", "{0}/{1}"), Current, Max));
	}

	const UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this);
	if (!Goals || UYosypPrologueSubsystem::IsRunning(this))
	{
		CurrentGoalText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const FName CurrentGoal = Goals->GetCurrentGoal();
	const FYosypGoalRow* Row = UYosypGoalsSubsystem::FindGoal(CurrentGoal);
	if (!Row)
	{
		if (Goals->GetCompletedCount() > 0)
		{
			CurrentGoalText->SetText(LOCTEXT("PlanDone", "Бізнес-план виконано. Йосип живе як люди."));
			CurrentGoalText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			CurrentGoalText->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}

	FText GoalText = Row->Text;
	if (Row->Type == EYosypGoalType::Money || Row->Type == EYosypGoalType::Reputation || Row->Type == EYosypGoalType::KnownRecipes)
	{
		GoalText = FText::Format(LOCTEXT("GoalProgress", "{0} ({1}/{2})"),
			GoalText, FMath::Min(Goals->GetProgress(CurrentGoal), Row->Target), Row->Target);
	}
	CurrentGoalText->SetText(FText::Format(LOCTEXT("GoalLine", "Ціль: {0}"), GoalText));
	CurrentGoalText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UYosypHUDWidget::UpdatePoliceBanner()
{
	const UYosypPoliceSubsystem* Police = UYosypPoliceSubsystem::Get(this);
	const UWorld* World = GetWorld();
	if (!Police || !World)
	{
		PoliceBorder->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	if (World->GetTimeSeconds() - Police->GetLastEscapeTime() < 3.f)
	{
		PoliceBorder->SetBrush(MakeRoundedBrush(PanelBackgroundColor, SuccessColor, 8.f, 1.5f));
		PoliceStatusText->SetColorAndOpacity(FSlateColor(SuccessColor));
		PoliceStatusText->SetText(LOCTEXT("Escaped", "Відірвався!"));
		PoliceBar->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
		PoliceBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (Police->GetAttention() <= 0.f)
	{
		PoliceBorder->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const bool bChase = Police->IsChaseActive();
	const FLinearColor Tone = bChase ? DangerColor : AccentGoldColor;
	PoliceBorder->SetBrush(MakeRoundedBrush(PanelBackgroundColor, Tone, 8.f, 1.8f));
	PoliceStatusText->SetColorAndOpacity(FSlateColor(Tone));
	PoliceStatusText->SetText(bChase ? LOCTEXT("Chase", "ПОГОНЯ! Тікай у двори") : LOCTEXT("Suspicion", "Поліція придивляється"));

	FProgressBarStyle Style = PoliceBar->GetWidgetStyle();
	Style.FillImage = MakeRoundedBrush(Tone, FLinearColor::Transparent, 4.f, 0.f);
	PoliceBar->SetWidgetStyle(Style);
	PoliceBar->SetPercent(Police->GetAttention() / FMath::Max(1.f, Police->GetMaxAttention()));
	PoliceBar->GetParent()->SetVisibility(ESlateVisibility::HitTestInvisible);
	PoliceBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UYosypHUDWidget::UpdatePrologueBanner(const AYosypCharacter& Character)
{
	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	if (!Prologue || !Prologue->IsActive())
	{
		PrologueBorder->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	FText Objective = Prologue->GetObjective();
	if (Objective.IsEmpty())
	{
		PrologueBorder->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	if (const AActor* Target = Prologue->GetObjectiveTarget())
	{
		const int32 Meters = FMath::RoundToInt(FVector::Dist(Target->GetActorLocation(), Character.GetActorLocation()) / 100.f);
		if (Meters >= 3)
		{
			Objective = FText::Format(LOCTEXT("ObjectiveDistance", "{0}   ({1} м)"), Objective, Meters);
		}
	}

	PrologueObjectiveText->SetText(Objective);

	const FText Message = Prologue->GetMessage();
	if (Message.IsEmpty())
	{
		PrologueMessageText->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		PrologueMessageText->SetText(Message);
		PrologueMessageText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	PrologueBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UYosypHUDWidget::UpdateToasts()
{
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : -1000.f;

	// Нове замовлення.
	const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	float ReceivedAt = -1000.f;
	const FYosypOrder* Order = Orders ? Orders->GetLastReceived(ReceivedAt) : nullptr;
	if (Order && Now - ReceivedAt <= 6.f)
	{
		const FYosypClientRow* Client = UYosypDataLibrary::FindClient(Order->ClientId);
		const FText ClientName = Client ? Client->DisplayName : FText::FromName(Order->ClientId);
		OrderToastText->SetText(FText::Format(LOCTEXT("NewOrderToast", "Дзвінок! {0} замовляє: {1}   [Q] — телефон"),
			ClientName, UYosypDataLibrary::GetItemDisplayName(Order->Product)));
		OrderToastBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		OrderToastBorder->SetVisibility(ESlateVisibility::Collapsed);
	}

	// Новий рецепт.
	const UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this);
	const FYosypRecipeRow* Recipe = Book ? UYosypDataLibrary::FindRecipe(Book->GetLastDiscovered()) : nullptr;
	if (Recipe && Now - Book->GetLastDiscoveredTime() <= 5.f)
	{
		RecipeToastText->SetText(FText::Format(LOCTEXT("NewRecipeToast", "Новий рецепт: {0}! Записано в телефон."),
			UYosypDataLibrary::GetItemDisplayName(Recipe->Product)));
		RecipeToastBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		RecipeToastBorder->SetVisibility(ESlateVisibility::Collapsed);
	}

	// Виконана ціль бізнес-плану.
	const UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this);
	const FYosypGoalRow* GoalRow = Goals ? UYosypGoalsSubsystem::FindGoal(Goals->GetLastCompleted()) : nullptr;
	const float JokeSeconds = UYosypDataLibrary::GetBalanceValue(TEXT("GoalJokeSeconds"), 6.f);
	if (GoalRow && Now - Goals->GetLastCompletedTime() <= JokeSeconds)
	{
		GoalToastTitleText->SetText(FText::Format(LOCTEXT("GoalDoneTitle", "Ціль виконано: {0}"), GoalRow->Text));
		GoalToastJokeText->SetText(GoalRow->Joke);
		GoalToastBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		GoalToastBorder->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UYosypHUDWidget::UpdatePrompt(const AYosypCharacter& Character)
{
	const UYosypPlacementComponent* Placement = Character.GetPlacement();
	if (Placement && Placement->IsPlacing())
	{
		const bool bValid = Placement->IsPlacementValid();
		const FLinearColor Tone = bValid ? PrimaryTextColor : DangerColor;
		PromptBorder->SetBrush(MakeRoundedBrush(PanelBackgroundColor, bValid ? AccentGoldColor : DangerColor, 6.f, 1.5f));
		PromptText->SetColorAndOpacity(FSlateColor(Tone));
		PromptText->SetText(Placement->GetPrompt());
		PromptBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	const UYosypInteractionComponent* Interaction = Character.GetInteractionComponent();
	if (Interaction && Interaction->GetFocusedActor())
	{
		PromptBorder->SetBrush(MakeRoundedBrush(PanelBackgroundColor, PanelBorderColor, 6.f, 1.5f));
		PromptText->SetColorAndOpacity(FSlateColor(PrimaryTextColor));
		PromptText->SetText(FText::Format(LOCTEXT("PromptFormat", "[E] {0}"), Interaction->GetFocusedPrompt()));
		PromptBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	PromptBorder->SetVisibility(ESlateVisibility::Collapsed);
}

void UYosypHUDWidget::UpdateHotbar(const AYosypCharacter& Character)
{
	const UYosypInventoryComponent* Inventory = Character.GetInventory();
	if (!Inventory || Inventory->GetNumSlots() == 0)
	{
		HeldItemText->SetVisibility(ESlateVisibility::Collapsed);
		HotbarSlotsBox->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	EnsureHotbarSlots(Inventory->GetNumSlots());
	HotbarSlotsBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	HeldItemText->SetVisibility(ESlateVisibility::HitTestInvisible);

	const int32 SelectedIndex = Inventory->GetSelectedIndex();
	const FYosypItemStack Held = Inventory->GetSelectedStack();
	if (Held.IsEmpty())
	{
		HeldItemText->SetColorAndOpacity(FSlateColor(MutedTextColor));
		HeldItemText->SetText(LOCTEXT("EmptyHands", "Руки порожні"));
	}
	else
	{
		HeldItemText->SetColorAndOpacity(FSlateColor(AccentGoldColor));
		HeldItemText->SetText(FText::Format(LOCTEXT("HeldFormat", "{0} ×{1}"),
			UYosypDataLibrary::GetStackDisplayName(Held.ItemId, Held.Quality), Held.Count));
	}

	const TArray<FYosypItemStack>& Slots = Inventory->GetSlots();
	const FLinearColor SelectedFill(0.14f, 0.11f, 0.07f, 0.92f);
	const FLinearColor IdleFill = PanelBackgroundColor;
	const FLinearColor IdleBorder(PanelBorderColor.R, PanelBorderColor.G, PanelBorderColor.B, 0.45f);

	for (int32 Index = 0; Index < HotbarSlots.Num(); ++Index)
	{
		const bool bSelected = Index == SelectedIndex;
		const FYosypItemStack Stack = Slots.IsValidIndex(Index) ? Slots[Index] : FYosypItemStack();
		FYosypHotbarSlotWidgets& SlotWidgets = HotbarSlots[Index];

		SlotWidgets.Frame->SetBrush(MakeRoundedBrush(
			bSelected ? SelectedFill : IdleFill,
			bSelected ? AccentGoldColor : IdleBorder,
			6.f,
			bSelected ? 2.f : 1.f));
		SlotWidgets.NumberText->SetColorAndOpacity(FSlateColor(bSelected ? AccentGoldColor : MutedTextColor));

		if (Stack.IsEmpty())
		{
			SlotWidgets.CountText->SetText(FText::GetEmpty());
			SlotWidgets.NameText->SetColorAndOpacity(FSlateColor(MutedTextColor));
			SlotWidgets.NameText->SetText(LOCTEXT("EmptySlot", "—"));
		}
		else
		{
			SlotWidgets.CountText->SetText(FText::Format(LOCTEXT("CountFormat", "×{0}"), Stack.Count));
			SlotWidgets.NameText->SetColorAndOpacity(FSlateColor(bSelected ? PrimaryTextColor : FLinearColor(0.85f, 0.82f, 0.76f, 1.f)));
			SlotWidgets.NameText->SetText(UYosypDataLibrary::GetItemDisplayName(Stack.ItemId));
		}
	}
}

#undef LOCTEXT_NAMESPACE
