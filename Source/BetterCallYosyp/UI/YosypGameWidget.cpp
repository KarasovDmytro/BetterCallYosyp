#include "UI/YosypGameWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/YosypDataLibrary.h"
#include "Core/YosypUserSettings.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypCharacter.h"
#include "Player/YosypHealthComponent.h"
#include "Player/YosypInteractionComponent.h"
#include "Player/YosypPlacementComponent.h"
#include "Police/YosypPoliceSubsystem.h"
#include "Production/YosypRecipeBookSubsystem.h"
#include "Save/YosypSaveSubsystem.h"
#include "Styling/CoreStyle.h"
#include "UI/YosypHUD.h"
#include "World/YosypGoalsSubsystem.h"
#include "World/YosypPrologueSubsystem.h"
#include "World/YosypTimeSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypGameWidget"

namespace YosypUI
{
	FLinearColor Hex(uint8 R, uint8 G, uint8 B, uint8 A = 255) { return FLinearColor::FromSRGBColor(FColor(R, G, B, A)); }

	// «Смт-ретро»: картон, папір у клітинку, кнопковий телефон із зеленим екраном.
	const FLinearColor Cardboard = Hex(0x8A, 0x64, 0x40, 235);
	const FLinearColor CardboardEdge = Hex(0x4A, 0x32, 0x1C);
	const FLinearColor CardboardInk = Hex(0xFF, 0xF3, 0xD6);
	const FLinearColor Paper = Hex(0xEF, 0xE6, 0xC8);
	const FLinearColor PaperEdge = Hex(0xB8, 0xA8, 0x80);
	const FLinearColor Ink = Hex(0x2A, 0x21, 0x18);
	const FLinearColor Pencil = Hex(0x7A, 0x70, 0x64);
	const FLinearColor PhoneBody = Hex(0x2B, 0x2D, 0x2C);
	const FLinearColor PhoneEdge = Hex(0x0E, 0x0F, 0x0F);
	const FLinearColor Screen = Hex(0x9D, 0xB2, 0x5E);
	const FLinearColor ScreenInk = Hex(0x1E, 0x2A, 0x10);
	const FLinearColor ScreenDim = Hex(0x55, 0x66, 0x3A);
	const FLinearColor Amber = Hex(0xF2, 0xB3, 0x3D);
	const FLinearColor Red = Hex(0xC0, 0x39, 0x2B);
	const FLinearColor Green = Hex(0x4E, 0x9A, 0x3A);
	const FLinearColor Shade = FLinearColor(0.f, 0.f, 0.f, 0.72f);

	// Телефон «цеглина»: корпус, клавіші, LCD.
	const FLinearColor PhoneShell = Hex(0x34, 0x39, 0x3F);
	const FLinearColor PhoneBezel = Hex(0x15, 0x18, 0x1A);
	const FLinearColor PhoneKey = Hex(0x4A, 0x50, 0x57);
	const FLinearColor PhoneKeyLight = Hex(0xB4, 0xBA, 0xC0);
	const FLinearColor PhoneKeyInk = Hex(0xE8, 0xEA, 0xEC);
	constexpr int32 PhoneBarCells = 10;

	/** Піксельні іконки 8×8 для екрана телефону ('#' — піксель). */
	const TCHAR* const* PixelIcon(FName Name)
	{
		static const TCHAR* Bottle[8] = {TEXT("...##..."), TEXT("...##..."), TEXT("..####.."), TEXT("..#..#.."), TEXT(".##..##."), TEXT(".######."), TEXT(".##..##."), TEXT(".######.")};
		static const TCHAR* Clock[8]  = {TEXT("..####.."), TEXT(".#....#."), TEXT("#...#..#"), TEXT("#...#..#"), TEXT("#..##..#"), TEXT("#......#"), TEXT(".#....#."), TEXT("..####..")};
		static const TCHAR* Check[8]  = {TEXT("........"), TEXT(".......#"), TEXT("......##"), TEXT("#....##."), TEXT("##..##.."), TEXT(".####..."), TEXT("..##...."), TEXT("........")};
		static const TCHAR* Box[8]    = {TEXT("########"), TEXT("#......#"), TEXT("#......#"), TEXT("#......#"), TEXT("#......#"), TEXT("#......#"), TEXT("#......#"), TEXT("########")};
		static const TCHAR* Star[8]   = {TEXT("...#...."), TEXT("...#...."), TEXT("..###..."), TEXT("#######."), TEXT(".#####.."), TEXT("..#.#..."), TEXT(".#...#.."), TEXT("........")};
		static const TCHAR* Jar[8]    = {TEXT("..####.."), TEXT(".######."), TEXT(".#....#."), TEXT(".#.##.#."), TEXT(".#.##.#."), TEXT(".#....#."), TEXT(".######."), TEXT("........")};
		static const TCHAR* Cross[8]  = {TEXT("........"), TEXT(".#....#."), TEXT("..#..#.."), TEXT("...##..."), TEXT("...##..."), TEXT("..#..#.."), TEXT(".#....#."), TEXT("........")};
		if (Name == TEXT("clock")) { return Clock; }
		if (Name == TEXT("check")) { return Check; }
		if (Name == TEXT("box"))   { return Box; }
		if (Name == TEXT("star"))  { return Star; }
		if (Name == TEXT("jar"))   { return Jar; }
		if (Name == TEXT("cross")) { return Cross; }
		return Bottle;
	}

	FString Signature(const FYosypPhoneRow& Row)
	{
		return FString::Printf(TEXT("%s|%s|%s|%s|%d|%d|%d"), *Row.Icon.ToString(), *Row.Title.ToString(), *Row.Left.ToString(),
			*Row.Right.ToString(), Row.bRightInverted ? 1 : 0, Row.BarCells, Row.bDim ? 1 : 0);
	}

	/** Скільки клітинок смужки лишилось від From до To, якщо зараз Now. */
	int32 CellsLeft(float From, float To, float Now)
	{
		const float Span = FMath::Max(To - From, 0.01f);
		return FMath::Clamp(FMath::CeilToInt((To - Now) / Span * PhoneBarCells), 0, PhoneBarCells);
	}

	FText Hour(float Value)
	{
		const int32 TotalMinutes = FMath::FloorToInt(Value * 60.f);
		return FText::FromString(FString::Printf(TEXT("%02d:%02d"), (TotalMinutes / 60) % 24, TotalMinutes % 60));
	}

	FString Signature(const FYosypUILine& Line)
	{
		return Line.Text.ToString() + Line.Color.ToString() + (Line.bBold ? TEXT("b") : TEXT("")) + FString::FromInt(Line.Size);
	}

	void Show(UWidget* Widget, bool bShow, ESlateVisibility Visible = ESlateVisibility::SelfHitTestInvisible)
	{
		if (Widget)
		{
			const ESlateVisibility Wanted = bShow ? Visible : ESlateVisibility::Collapsed;
			if (Widget->GetVisibility() != Wanted)
			{
				Widget->SetVisibility(Wanted);
			}
		}
	}

	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetAnchors(Anchors);
		Slot->SetAlignment(Alignment);
		Slot->SetPosition(Position);
		Slot->SetAutoSize(true);
		return Slot;
	}

	void Fill(UCanvasPanel* Canvas, UWidget* Widget)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		Slot->SetOffsets(FMargin(0.f));
	}
}


// ---------------------------------------------------------------- конструктори

UTextBlock* UYosypGameWidget::MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold, bool bWrap, bool bMono)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
	Block->SetText(Text);
	Block->SetFont(FCoreStyle::GetDefaultFontStyle(bMono ? TEXT("Mono") : bBold ? TEXT("Bold") : TEXT("Regular"), Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetAutoWrapText(bWrap);
	return Block;
}

UBorder* UYosypGameWidget::MakePanel(const FLinearColor& FillColor, const FLinearColor& Outline, float Radius, const FMargin& InPadding)
{
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrush(FSlateRoundedBoxBrush(FillColor, Radius, Outline, Outline.A > 0.f ? 2.f : 0.f));
	Panel->SetPadding(InPadding);
	return Panel;
}

UButton* UYosypGameWidget::MakeButton(const FText& Label, UTextBlock*& OutLabel)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	FButtonStyle Style;
	Style.SetNormal(FSlateRoundedBoxBrush(YosypUI::Paper, 6.f, YosypUI::PaperEdge, 2.f));
	Style.SetHovered(FSlateRoundedBoxBrush(YosypUI::Amber, 6.f, YosypUI::CardboardEdge, 2.f));
	Style.SetPressed(FSlateRoundedBoxBrush(YosypUI::Hex(0xD0, 0x92, 0x2A), 6.f, YosypUI::CardboardEdge, 2.f));
	Style.SetDisabled(FSlateRoundedBoxBrush(YosypUI::Hex(0xBF, 0xB8, 0xA4), 6.f, YosypUI::PaperEdge, 2.f));
	Style.SetNormalPadding(FMargin(14.f, 8.f));
	Style.SetPressedPadding(FMargin(14.f, 9.f, 14.f, 7.f));
	Button->SetStyle(Style);
	// Кнопка не забирає фокус клавіатури — клавіші лишаються грі: 1–5, E, Esc. (Сетер у UButton захищений, тож через рефлексію.)
	if (FBoolProperty* Focusable = FindFProperty<FBoolProperty>(UButton::StaticClass(), TEXT("IsFocusable")))
	{
		Focusable->SetPropertyValue_InContainer(Button, false);
	}
	OutLabel = MakeText(Label, 17, YosypUI::Ink);
	Button->SetContent(OutLabel);
	return Button;
}

UProgressBar* UYosypGameWidget::MakeBar(const FLinearColor& FillColor)
{
	UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>();
	FProgressBarStyle Style;
	Style.SetBackgroundImage(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, 0.45f), 4.f));
	Style.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));
	Style.SetMarqueeImage(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));
	Bar->SetWidgetStyle(Style);
	Bar->SetFillColorAndOpacity(FillColor);
	return Bar;
}

void UYosypGameWidget::SetLines(UVerticalBox* Box, const TArray<FYosypUILine>& Lines, TArray<FString>& Cache, int32 Size, bool bMono, bool bWrap)
{
	TArray<FString> Signatures;
	Signatures.Reserve(Lines.Num());
	for (const FYosypUILine& Line : Lines)
	{
		Signatures.Add(YosypUI::Signature(Line));
	}
	if (Signatures == Cache)
	{
		return;
	}
	Cache = MoveTemp(Signatures);
	Box->ClearChildren();
	for (const FYosypUILine& Line : Lines)
	{
		UTextBlock* Text = MakeText(Line.Text, Line.Size > 0 ? Line.Size : Size, Line.Color, Line.bBold, bWrap, bMono && !Line.bBold);
		if (UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Text))
		{
			BoxSlot->SetPadding(FMargin(0.f, 2.f));
		}
	}
}

// ---------------------------------------------------------------- побудова

void UYosypGameWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Build();
}

void UYosypGameWidget::Build()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}
	if (WidgetTree->RootWidget)
	{
		return;
	}
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	BuildStats();
	BuildCenter();
	BuildHotbar();
	BuildPhone();
	BuildInventory();
	BuildToasts();
	BuildBargain();
	BuildPrologue();
	BuildSummary();
	BuildPause();
}

void UYosypGameWidget::BuildStats()
{
	// Картонна табличка зліва вгорі: «892 грн» великими, під нею день, ціль, репутація, здоров'я.
	StatsPanel = MakePanel(YosypUI::Cardboard, YosypUI::CardboardEdge, 10.f, FMargin(18.f, 12.f));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	StatsPanel->SetContent(Column);

	MoneyText = MakeText(FText::GetEmpty(), 30, YosypUI::CardboardInk, true);
	ClockText = MakeText(FText::GetEmpty(), 16, YosypUI::CardboardInk);
	GoalText = MakeText(FText::GetEmpty(), 15, YosypUI::Amber, true, true);
	ReputationText = MakeText(FText::GetEmpty(), 14, YosypUI::CardboardInk);
	ReputationBar = MakeBar(YosypUI::Amber);
	HealthBar = MakeBar(YosypUI::Hex(0xB8, 0x32, 0x2A));

	Column->AddChildToVerticalBox(MoneyText);
	Column->AddChildToVerticalBox(ClockText)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	USizeBox* GoalBox = WidgetTree->ConstructWidget<USizeBox>();
	GoalBox->SetWidthOverride(300.f);
	GoalBox->SetContent(GoalText);
	Column->AddChildToVerticalBox(GoalBox)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	auto AddBar = [this, Column](UTextBlock* Label, UProgressBar* Bar)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>();
		LabelBox->SetWidthOverride(124.f);
		LabelBox->SetContent(Label);
		Row->AddChildToHorizontalBox(LabelBox)->SetVerticalAlignment(VAlign_Center);
		USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>();
		BarBox->SetWidthOverride(176.f);
		BarBox->SetHeightOverride(14.f);
		BarBox->SetContent(Bar);
		Row->AddChildToHorizontalBox(BarBox)->SetVerticalAlignment(VAlign_Center);
		Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 2.f));
	};
	AddBar(ReputationText, ReputationBar);
	AddBar(MakeText(LOCTEXT("Health", "Здоров'я"), 14, YosypUI::CardboardInk), HealthBar);

	YosypUI::Place(RootCanvas, StatsPanel, FAnchors(0.f, 0.f), FVector2D::ZeroVector, FVector2D(24.f, 24.f));
}

void UYosypGameWidget::BuildCenter()
{
	// Приціл — маленька крапка.
	UImage* Dot = WidgetTree->ConstructWidget<UImage>();
	Dot->SetBrush(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, 0.85f), 3.f, FLinearColor(0.f, 0.f, 0.f, 0.6f), 1.f, FVector2f(6.f, 6.f)));
	YosypUI::Place(RootCanvas, Dot, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

	// Підказка «[E] …» — паперова смужка під прицілом.
	PromptPanel = MakePanel(YosypUI::Paper, YosypUI::PaperEdge, 6.f, FMargin(12.f, 5.f));
	PromptText = MakeText(FText::GetEmpty(), 17, YosypUI::Ink);
	PromptPanel->SetContent(PromptText);
	YosypUI::Place(RootCanvas, PromptPanel, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.f), FVector2D(0.f, 28.f));

	// Увага поліції — угорі по центру.
	PoliceBox = MakePanel(YosypUI::Shade, FLinearColor::Transparent, 8.f, FMargin(14.f, 8.f));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	PoliceText = MakeText(FText::GetEmpty(), 18, YosypUI::Amber, true);
	PoliceText->SetJustification(ETextJustify::Center);
	PoliceBar = MakeBar(YosypUI::Amber);
	USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>();
	BarBox->SetWidthOverride(320.f);
	BarBox->SetHeightOverride(12.f);
	BarBox->SetContent(PoliceBar);
	Column->AddChildToVerticalBox(PoliceText)->SetHorizontalAlignment(HAlign_Center);
	Column->AddChildToVerticalBox(BarBox)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	PoliceBox->SetContent(Column);
	YosypUI::Place(RootCanvas, PoliceBox, FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 16.f));
}

void UYosypGameWidget::BuildHotbar()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	HeldText = MakeText(FText::GetEmpty(), 17, FLinearColor::White, true);
	HeldText->SetShadowOffset(FVector2D(1.f, 1.f));
	HeldText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	Column->AddChildToVerticalBox(HeldText)->SetHorizontalAlignment(HAlign_Center);
	HotbarBox = WidgetTree->ConstructWidget<UHorizontalBox>();
	Column->AddChildToVerticalBox(HotbarBox)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	YosypUI::Place(RootCanvas, Column, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -20.f));
}

void UYosypGameWidget::BuildPhone()
{
	// Кнопковий телефон-«цеглина»: корпус із динаміком і написом, LCD з рядком стану, іконками й смужками часу,
	// під екраном — клавіші (нижній ряд ховається за краєм екрана, ніби телефон тримають у руці).
	PhonePanel = WidgetTree->ConstructWidget<UBorder>();
	PhonePanel->SetBrush(FSlateRoundedBoxBrush(YosypUI::PhoneShell, FVector4(46.f, 46.f, 34.f, 34.f), YosypUI::PhoneEdge, 3.f));
	PhonePanel->SetPadding(FMargin(20.f, 18.f, 20.f, 0.f));
	UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>();
	PhonePanel->SetContent(Body);

	// Решітка динаміка.
	UBorder* Speaker = MakePanel(YosypUI::PhoneBezel, FLinearColor::Transparent, 6.f, FMargin(6.f, 4.f));
	UHorizontalBox* Holes = WidgetTree->ConstructWidget<UHorizontalBox>();
	for (int32 Index = 0; Index < 9; ++Index)
	{
		USizeBox* Hole = WidgetTree->ConstructWidget<USizeBox>();
		Hole->SetWidthOverride(4.f);
		Hole->SetHeightOverride(4.f);
		Hole->SetContent(MakePanel(YosypUI::Hex(0x45, 0x4A, 0x50), FLinearColor::Transparent, 2.f, FMargin(0.f)));
		Holes->AddChildToHorizontalBox(Hole)->SetPadding(FMargin(Index > 0 ? 5.f : 0.f, 0.f, 0.f, 0.f));
	}
	Speaker->SetContent(Holes);
	Body->AddChildToVerticalBox(Speaker)->SetHorizontalAlignment(HAlign_Center);
	Body->AddChildToVerticalBox(MakeText(LOCTEXT("PhoneBrand", "Н О К І Я"), 12, YosypUI::Hex(0xA8, 0xAC, 0xB0), true))
		->SetHorizontalAlignment(HAlign_Center);

	// Рамка й екран.
	UBorder* Bezel = WidgetTree->ConstructWidget<UBorder>();
	Bezel->SetBrush(FSlateRoundedBoxBrush(YosypUI::PhoneBezel, FVector4(14.f, 14.f, 22.f, 22.f)));
	Bezel->SetPadding(FMargin(12.f));
	Body->AddChildToVerticalBox(Bezel)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	UBorder* ScreenPanel = MakePanel(YosypUI::Screen, FLinearColor::Transparent, 6.f, FMargin(12.f, 8.f, 10.f, 6.f));
	USizeBox* ScreenBox = WidgetTree->ConstructWidget<USizeBox>();
	ScreenBox->SetWidthOverride(400.f);
	ScreenBox->SetMinDesiredHeight(268.f);
	ScreenBox->SetContent(ScreenPanel);
	Bezel->SetContent(ScreenBox);
	UVerticalBox* Screen = WidgetTree->ConstructWidget<UVerticalBox>();
	ScreenPanel->SetContent(Screen);
	const FLinearColor Ink = YosypUI::ScreenInk;

	// Рядок стану: антена, годинник, батарейка.
	UHorizontalBox* Status = WidgetTree->ConstructWidget<UHorizontalBox>();
	UHorizontalBox* Signal = WidgetTree->ConstructWidget<UHorizontalBox>();
	for (const float Height : {5.f, 8.f, 11.f, 14.f})
	{
		USizeBox* Bar = WidgetTree->ConstructWidget<USizeBox>();
		Bar->SetWidthOverride(4.f);
		Bar->SetHeightOverride(Height);
		Bar->SetContent(MakePanel(Ink, FLinearColor::Transparent, 0.f, FMargin(0.f)));
		UHorizontalBoxSlot* BarSlot = Signal->AddChildToHorizontalBox(Bar);
		BarSlot->SetVerticalAlignment(VAlign_Bottom);
		BarSlot->SetPadding(FMargin(0.f, 0.f, 2.f, 0.f));
	}
	Status->AddChildToHorizontalBox(Signal)->SetVerticalAlignment(VAlign_Center);
	Status->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	PhoneClock = MakeText(FText::GetEmpty(), 14, Ink, false, false, true);
	Status->AddChildToHorizontalBox(PhoneClock)->SetVerticalAlignment(VAlign_Center);
	Status->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UBorder* Battery = MakePanel(FLinearColor::Transparent, Ink, 0.f, FMargin(2.f));
	UHorizontalBox* Charge = WidgetTree->ConstructWidget<UHorizontalBox>();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		USizeBox* Cell = WidgetTree->ConstructWidget<USizeBox>();
		Cell->SetWidthOverride(6.f);
		Cell->SetHeightOverride(7.f);
		Cell->SetContent(MakePanel(Ink, FLinearColor::Transparent, 0.f, FMargin(0.f)));
		Charge->AddChildToHorizontalBox(Cell)->SetPadding(FMargin(Index > 0 ? 1.f : 0.f, 0.f, 0.f, 0.f));
	}
	Battery->SetContent(Charge);
	Status->AddChildToHorizontalBox(Battery)->SetVerticalAlignment(VAlign_Center);
	USizeBox* Nub = WidgetTree->ConstructWidget<USizeBox>();
	Nub->SetWidthOverride(3.f);
	Nub->SetHeightOverride(6.f);
	Nub->SetContent(MakePanel(Ink, FLinearColor::Transparent, 0.f, FMargin(0.f)));
	Status->AddChildToHorizontalBox(Nub)->SetVerticalAlignment(VAlign_Center);
	Screen->AddChildToVerticalBox(Status);

	// Заголовок сторінки: іконка, назва, крапки сторінок.
	UHorizontalBox* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	PhoneTitleIcon = WidgetTree->ConstructWidget<USizeBox>();
	PhoneTitleIcon->SetWidthOverride(16.f);
	PhoneTitleIcon->SetHeightOverride(16.f);
	TitleRow->AddChildToHorizontalBox(PhoneTitleIcon)->SetVerticalAlignment(VAlign_Center);
	PhoneTitle = MakeText(FText::GetEmpty(), 17, Ink, true);
	UHorizontalBoxSlot* TitleSlot = TitleRow->AddChildToHorizontalBox(PhoneTitle);
	TitleSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TitleSlot->SetVerticalAlignment(VAlign_Center);
	PhoneDots.Reset();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		USizeBox* Dot = WidgetTree->ConstructWidget<USizeBox>();
		Dot->SetWidthOverride(9.f);
		Dot->SetHeightOverride(9.f);
		UBorder* DotPanel = MakePanel(FLinearColor::Transparent, Ink, 0.f, FMargin(0.f));
		Dot->SetContent(DotPanel);
		PhoneDots.Add(DotPanel);
		UHorizontalBoxSlot* DotSlot = TitleRow->AddChildToHorizontalBox(Dot);
		DotSlot->SetVerticalAlignment(VAlign_Center);
		DotSlot->SetPadding(FMargin(5.f, 0.f, 0.f, 0.f));
	}
	Screen->AddChildToVerticalBox(TitleRow)->SetPadding(FMargin(0.f, 4.f, 0.f, 4.f));
	USizeBox* Rule = WidgetTree->ConstructWidget<USizeBox>();
	Rule->SetHeightOverride(2.f);
	Rule->SetContent(MakePanel(Ink, FLinearColor::Transparent, 0.f, FMargin(0.f)));
	Screen->AddChildToVerticalBox(Rule)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	PhoneLines = WidgetTree->ConstructWidget<UVerticalBox>();
	Screen->AddChildToVerticalBox(PhoneLines)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Підписи софт-клавіш унизу екрана.
	UHorizontalBox* Soft = WidgetTree->ConstructWidget<UHorizontalBox>();
	auto SoftKey = [this, Ink](const FText& Text)
	{
		UBorder* Key = MakePanel(Ink, FLinearColor::Transparent, 0.f, FMargin(7.f, 1.f));
		Key->SetContent(MakeText(Text, 13, YosypUI::Screen, false, false, true));
		return Key;
	};
	Soft->AddChildToHorizontalBox(SoftKey(LOCTEXT("PhoneSoftNext", "[Q] Далі")));
	Soft->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	Soft->AddChildToHorizontalBox(SoftKey(LOCTEXT("PhoneSoftBag", "[Tab] Торба")));
	Screen->AddChildToVerticalBox(Soft)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	// Клавіші: софт-клавіші й навігація, під ними перший ряд цифр.
	UHorizontalBox* NavRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	NavRow->AddChildToHorizontalBox(MakePhoneKey(LOCTEXT("PhoneKeyQ", "Q"), LOCTEXT("PhoneKeyQSmall", "далі"), 108.f, 34.f, false))
		->SetVerticalAlignment(VAlign_Center);
	NavRow->AddChildToHorizontalBox(MakePhoneKey(LOCTEXT("PhoneKeyNav", "НОКІЯ"), FText::GetEmpty(), 136.f, 46.f, true))
		->SetPadding(FMargin(14.f, 0.f));
	NavRow->AddChildToHorizontalBox(MakePhoneKey(LOCTEXT("PhoneKeyTab", "Tab"), LOCTEXT("PhoneKeyTabSmall", "торба"), 108.f, 34.f, false))
		->SetVerticalAlignment(VAlign_Center);
	Body->AddChildToVerticalBox(NavRow)->SetPadding(FMargin(6.f, 16.f, 6.f, 0.f));
	UHorizontalBox* Digits = WidgetTree->ConstructWidget<UHorizontalBox>();
	const TCHAR* Letters[] = {TEXT(""), TEXT("abc"), TEXT("def")};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Digits->AddChildToHorizontalBox(MakePhoneKey(FText::AsNumber(Index + 1), FText::FromString(Letters[Index]), Index == 1 ? 136.f : 108.f, 38.f, false))
			->SetPadding(FMargin(Index == 1 ? 14.f : 0.f, 0.f));
	}
	Body->AddChildToVerticalBox(Digits)->SetPadding(FMargin(6.f, 12.f, 6.f, 40.f));

	// Низ телефону (ряд цифр) ховається за краєм екрана.
	YosypUI::Place(RootCanvas, PhonePanel, FAnchors(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-30.f, 96.f));
}

UWidget* UYosypGameWidget::MakePixelIcon(FName Icon, const FLinearColor& Color)
{
	constexpr float Pixel = 2.f;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	const TCHAR* const* Rows = YosypUI::PixelIcon(Icon);
	for (int32 Y = 0; Y < 8; ++Y)
	{
		// Суміжні пікселі рядка — одна плашка.
		for (int32 X = 0; X < 8;)
		{
			if (Rows[Y][X] != TEXT('#'))
			{
				++X;
				continue;
			}
			int32 End = X;
			while (End < 8 && Rows[Y][End] == TEXT('#'))
			{
				++End;
			}
			UBorder* Run = MakePanel(Color, FLinearColor::Transparent, 0.f, FMargin(0.f));
			UCanvasPanelSlot* RunSlot = Canvas->AddChildToCanvas(Run);
			RunSlot->SetPosition(FVector2D(X * Pixel, Y * Pixel));
			RunSlot->SetSize(FVector2D((End - X) * Pixel, Pixel));
			X = End;
		}
	}
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	Box->SetWidthOverride(8.f * Pixel);
	Box->SetHeightOverride(8.f * Pixel);
	Box->SetContent(Canvas);
	return Box;
}

UWidget* UYosypGameWidget::MakeSegmentBar(int32 Filled, int32 Total, const FLinearColor& Ink)
{
	UBorder* Frame = MakePanel(FLinearColor::Transparent, Ink, 0.f, FMargin(2.f));
	UHorizontalBox* Cells = WidgetTree->ConstructWidget<UHorizontalBox>();
	for (int32 Index = 0; Index < Total; ++Index)
	{
		USizeBox* Cell = WidgetTree->ConstructWidget<USizeBox>();
		Cell->SetHeightOverride(4.f);
		Cell->SetContent(MakePanel(Index < Filled ? Ink : FLinearColor::Transparent, FLinearColor::Transparent, 0.f, FMargin(0.f)));
		UHorizontalBoxSlot* CellSlot = Cells->AddChildToHorizontalBox(Cell);
		CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CellSlot->SetPadding(FMargin(Index > 0 ? 1.f : 0.f, 0.f, 0.f, 0.f));
	}
	Frame->SetContent(Cells);
	return Frame;
}

UWidget* UYosypGameWidget::MakePhoneKey(const FText& Label, const FText& Small, float Width, float Height, bool bLight)
{
	UBorder* Key = WidgetTree->ConstructWidget<UBorder>();
	Key->SetBrush(FSlateRoundedBoxBrush(bLight ? YosypUI::PhoneKeyLight : YosypUI::PhoneKey, Height * 0.5f, YosypUI::PhoneBezel, 2.f));
	Key->SetHorizontalAlignment(HAlign_Center);
	Key->SetVerticalAlignment(VAlign_Center);
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	const FLinearColor Color = bLight ? YosypUI::PhoneBezel : YosypUI::PhoneKeyInk;
	Row->AddChildToHorizontalBox(MakeText(Label, 14, Color, true))->SetVerticalAlignment(VAlign_Center);
	if (!Small.IsEmpty())
	{
		UHorizontalBoxSlot* SmallSlot = Row->AddChildToHorizontalBox(MakeText(Small, 11, YosypUI::Hex(0xC4, 0xC8, 0xCC)));
		SmallSlot->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
		SmallSlot->SetVerticalAlignment(VAlign_Center);
	}
	Key->SetContent(Row);
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	Box->SetWidthOverride(Width);
	Box->SetHeightOverride(Height);
	Box->SetContent(Key);
	return Box;
}

void UYosypGameWidget::SetPhoneRows(const TArray<FYosypPhoneRow>& Rows)
{
	TArray<FString> Signatures;
	for (const FYosypPhoneRow& Row : Rows)
	{
		Signatures.Add(YosypUI::Signature(Row));
	}
	if (Signatures == PhoneCache)
	{
		return;
	}
	PhoneCache = MoveTemp(Signatures);
	PhoneLines->ClearChildren();
	for (const FYosypPhoneRow& Row : Rows)
	{
		const FLinearColor Ink = Row.bDim ? YosypUI::ScreenDim : YosypUI::ScreenInk;
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Line->AddChildToHorizontalBox(MakePixelIcon(Row.Icon, Ink))->SetPadding(FMargin(0.f, 2.f, 8.f, 0.f));
		UVerticalBox* Text = WidgetTree->ConstructWidget<UVerticalBox>();
		if (!Row.Title.IsEmpty())
		{
			Text->AddChildToVerticalBox(MakeText(Row.Title, 15, Ink, true, true));
		}
		if (!Row.Left.IsEmpty() || !Row.Right.IsEmpty())
		{
			UHorizontalBox* Sub = WidgetTree->ConstructWidget<UHorizontalBox>();
			Sub->AddChildToHorizontalBox(MakeText(Row.Left, 13, Ink, false, true, true))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			if (!Row.Right.IsEmpty())
			{
				UWidget* Right = MakeText(Row.Right, 13, Row.bRightInverted ? YosypUI::Screen : Ink, false, false, true);
				if (Row.bRightInverted)
				{
					UBorder* Badge = MakePanel(Ink, FLinearColor::Transparent, 0.f, FMargin(4.f, 0.f));
					Badge->SetContent(Right);
					Right = Badge;
				}
				UHorizontalBoxSlot* RightSlot = Sub->AddChildToHorizontalBox(Right);
				RightSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
				RightSlot->SetVerticalAlignment(VAlign_Top);
			}
			Text->AddChildToVerticalBox(Sub);
		}
		if (Row.BarCells >= 0)
		{
			Text->AddChildToVerticalBox(MakeSegmentBar(Row.BarCells, YosypUI::PhoneBarCells, Ink))->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
		}
		Line->AddChildToHorizontalBox(Text)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		PhoneLines->AddChildToVerticalBox(Line)->SetPadding(FMargin(0.f, 0.f, 0.f, 7.f));
	}
}

void UYosypGameWidget::BuildInventory()
{
	InventoryPanel = MakePanel(YosypUI::Cardboard, YosypUI::CardboardEdge, 10.f, FMargin(16.f, 12.f));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	InventoryPanel->SetContent(Column);
	Column->AddChildToVerticalBox(MakeText(LOCTEXT("BagTitle", "Торба  (Tab - закрити, колесо або цифри - вибрати)"), 16, YosypUI::CardboardInk, true))
		->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	InventoryGrid = WidgetTree->ConstructWidget<UUniformGridPanel>();
	InventoryGrid->SetSlotPadding(FMargin(4.f));
	Column->AddChildToVerticalBox(InventoryGrid);
	YosypUI::Place(RootCanvas, InventoryPanel, FAnchors(0.f, 0.5f), FVector2D(0.f, 0.f), FVector2D(24.f, -40.f));
}

void UYosypGameWidget::BuildToasts()
{
	// Верх екрана — одна колонка: записка навчання (BuildPrologue кладе її в ObjectiveHolder), під нею повідомлення.
	// Так повідомлення ніколи не ховається під записку, хоч скільки в ній рядків.
	UVerticalBox* TopColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	ObjectiveHolder = WidgetTree->ConstructWidget<USizeBox>();
	TopColumn->AddChildToVerticalBox(ObjectiveHolder)->SetHorizontalAlignment(HAlign_Center);
	ToastLines = WidgetTree->ConstructWidget<UVerticalBox>();
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	Box->SetMinDesiredWidth(760.f); // інакше колонка звужується до записки й повідомлення ламається на короткі рядки
	Box->SetMaxDesiredWidth(760.f);
	Box->SetContent(ToastLines);
	TopColumn->AddChildToVerticalBox(Box)->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
	YosypUI::Place(RootCanvas, TopColumn, FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 84.f));
}

void UYosypGameWidget::BuildBargain()
{
	// Торг: паперова «репліка» клієнта і три кнопки-відповіді.
	BargainPanel = MakePanel(YosypUI::Paper, YosypUI::PaperEdge, 12.f, FMargin(20.f, 16.f));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	BargainPanel->SetContent(Column);
	BargainTitle = MakeText(FText::GetEmpty(), 19, YosypUI::Ink, true, true);
	BargainWarning = MakeText(FText::GetEmpty(), 15, YosypUI::Red, true, true);
	Column->AddChildToVerticalBox(BargainTitle);
	Column->AddChildToVerticalBox(BargainWarning)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));

	for (int32 Index = 0; Index < 3; ++Index)
	{
		UTextBlock* Label = nullptr;
		BargainButtons[Index] = MakeButton(FText::GetEmpty(), Label);
		BargainLabels[Index] = Label;
		Column->AddChildToVerticalBox(BargainButtons[Index])->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	}
	BargainButtons[0]->OnClicked.AddDynamic(this, &UYosypGameWidget::OnBargainNeighborly);
	BargainButtons[1]->OnClicked.AddDynamic(this, &UYosypGameWidget::OnBargainFair);
	BargainButtons[2]->OnClicked.AddDynamic(this, &UYosypGameWidget::OnBargainGreedy);
	UTextBlock* LeaveLabel = nullptr;
	UButton* Leave = MakeButton(LOCTEXT("BargainLeave", "[E]  Піти без угоди"), LeaveLabel);
	LeaveLabel->SetColorAndOpacity(FSlateColor(YosypUI::Pencil));
	Leave->OnClicked.AddDynamic(this, &UYosypGameWidget::OnBargainLeave);
	Column->AddChildToVerticalBox(Leave)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	Box->SetWidthOverride(560.f);
	Box->SetContent(BargainPanel);
	YosypUI::Place(RootCanvas, Box, FAnchors(0.5f, 0.55f), FVector2D(0.5f, 0.f), FVector2D::ZeroVector);
	BargainPanel->SetVisibility(ESlateVisibility::Collapsed);

	// Відповідь клієнта після торгу.
	ReplyPanel = MakePanel(YosypUI::Paper, YosypUI::PaperEdge, 10.f, FMargin(16.f, 8.f));
	ReplyText = MakeText(FText::GetEmpty(), 17, YosypUI::Ink, false, true);
	ReplyPanel->SetContent(ReplyText);
	USizeBox* ReplyBox = WidgetTree->ConstructWidget<USizeBox>();
	ReplyBox->SetMaxDesiredWidth(640.f);
	ReplyBox->SetContent(ReplyPanel);
	YosypUI::Place(RootCanvas, ReplyBox, FAnchors(0.5f, 0.66f), FVector2D(0.5f, 0.f), FVector2D::ZeroVector);
}

void UYosypGameWidget::BuildPrologue()
{
	// Завдання навчання — паперова записка вгорі.
	ObjectivePanel = MakePanel(YosypUI::Paper, YosypUI::PaperEdge, 10.f, FMargin(18.f, 8.f));
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	ObjectivePanel->SetContent(Row);
	Row->AddChildToHorizontalBox(MakeText(LOCTEXT("ObjectiveTitle", "Навчання"), 14, YosypUI::Pencil, true))
		->SetPadding(FMargin(0.f, 2.f, 16.f, 0.f));
	ObjectiveText = MakeText(FText::GetEmpty(), 17, YosypUI::Ink, false, true);
	Row->AddChildToHorizontalBox(ObjectiveText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	// Широка й низька: завдання вміщується в один-два рядки й не закриває пів екрана.
	ObjectiveHolder->SetMaxDesiredWidth(1180.f);
	ObjectiveHolder->SetContent(ObjectivePanel);

	// Картки виселення: живі кадри (AYosypPrologueCutscene) у кіношних смугах, текст картки — субтитрами внизу.
	IntroOverlay = MakePanel(FLinearColor::Transparent, FLinearColor::Transparent, 0.f, FMargin(0.f));
	UVerticalBox* Letterbox = WidgetTree->ConstructWidget<UVerticalBox>();
	USizeBox* TopBar = WidgetTree->ConstructWidget<USizeBox>();
	TopBar->SetHeightOverride(96.f);
	TopBar->SetContent(MakePanel(FLinearColor::Black, FLinearColor::Transparent, 0.f, FMargin(0.f)));
	Letterbox->AddChildToVerticalBox(TopBar);
	Letterbox->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UBorder* BottomBar = MakePanel(FLinearColor::Black, FLinearColor::Transparent, 0.f, FMargin(40.f, 18.f, 40.f, 22.f));
	UVerticalBox* Subtitles = WidgetTree->ConstructWidget<UVerticalBox>();
	IntroText = MakeText(FText::GetEmpty(), 24, YosypUI::Paper, false, true);
	IntroText->SetJustification(ETextJustify::Center);
	USizeBox* TextBox = WidgetTree->ConstructWidget<USizeBox>();
	TextBox->SetWidthOverride(1100.f);
	TextBox->SetMinDesiredHeight(70.f);
	TextBox->SetContent(IntroText);
	Subtitles->AddChildToVerticalBox(TextBox)->SetHorizontalAlignment(HAlign_Center);
	UHorizontalBox* Hints = WidgetTree->ConstructWidget<UHorizontalBox>();
	IntroCounter = MakeText(FText::GetEmpty(), 16, YosypUI::Amber, true);
	Hints->AddChildToHorizontalBox(IntroCounter)->SetVerticalAlignment(VAlign_Center);
	Hints->AddChildToHorizontalBox(MakeText(LOCTEXT("IntroSkip", "      [Esc / P] меню - там навчання можна пропустити"), 14, YosypUI::Pencil))
		->SetVerticalAlignment(VAlign_Center);
	Subtitles->AddChildToVerticalBox(Hints)->SetHorizontalAlignment(HAlign_Center);
	BottomBar->SetContent(Subtitles);
	Letterbox->AddChildToVerticalBox(BottomBar);
	IntroOverlay->SetContent(Letterbox);
	YosypUI::Fill(RootCanvas, IntroOverlay);
}

void UYosypGameWidget::BuildSummary()
{
	// Підсумок дня — сторінка зошита: папір, червоне поле зліва.
	SummaryOverlay = MakePanel(YosypUI::Shade, FLinearColor::Transparent, 0.f, FMargin(0.f));
	SummaryOverlay->SetHorizontalAlignment(HAlign_Center);
	SummaryOverlay->SetVerticalAlignment(VAlign_Center);
	YosypUI::Fill(RootCanvas, SummaryOverlay);

	UBorder* Page = MakePanel(YosypUI::Paper, YosypUI::PaperEdge, 4.f, FMargin(0.f));
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Page->SetContent(Row);
	UBorder* Margin = MakePanel(YosypUI::Hex(0xD9, 0x6B, 0x5F), FLinearColor::Transparent, 0.f, FMargin(0.f));
	USizeBox* MarginBox = WidgetTree->ConstructWidget<USizeBox>();
	MarginBox->SetWidthOverride(3.f);
	MarginBox->SetContent(Margin);
	Row->AddChildToHorizontalBox(MarginBox)->SetPadding(FMargin(48.f, 0.f, 0.f, 0.f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	UHorizontalBoxSlot* ColumnSlot = Row->AddChildToHorizontalBox(Column);
	ColumnSlot->SetPadding(FMargin(24.f, 26.f, 40.f, 26.f));
	ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	SummaryTitle = MakeText(FText::GetEmpty(), 28, YosypUI::Ink, true);
	Column->AddChildToVerticalBox(SummaryTitle)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	SummaryLines = WidgetTree->ConstructWidget<UVerticalBox>();
	Column->AddChildToVerticalBox(SummaryLines);
	UTextBlock* Label = nullptr;
	UButton* Continue = MakeButton(LOCTEXT("SummaryContinue", "[E]  Новий день"), Label);
	Continue->OnClicked.AddDynamic(this, &UYosypGameWidget::OnSummaryContinue);
	Column->AddChildToVerticalBox(Continue)->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));

	USizeBox* PageBox = WidgetTree->ConstructWidget<USizeBox>();
	PageBox->SetWidthOverride(620.f);
	PageBox->SetContent(Page);
	SummaryOverlay->SetContent(PageBox);
}

void UYosypGameWidget::BuildPause()
{
	PauseOverlay = MakePanel(YosypUI::Shade, FLinearColor::Transparent, 0.f, FMargin(0.f));
	PauseOverlay->SetHorizontalAlignment(HAlign_Center);
	PauseOverlay->SetVerticalAlignment(VAlign_Center);
	YosypUI::Fill(RootCanvas, PauseOverlay);

	UBorder* Card = MakePanel(YosypUI::Cardboard, YosypUI::CardboardEdge, 12.f, FMargin(28.f, 22.f));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Card->SetContent(Column);
	UTextBlock* Title = MakeText(LOCTEXT("PauseTitle", "Пауза"), 32, YosypUI::CardboardInk, true);
	Column->AddChildToVerticalBox(Title)->SetHorizontalAlignment(HAlign_Center);
	PauseDayText = MakeText(FText::GetEmpty(), 16, YosypUI::CardboardInk);
	Column->AddChildToVerticalBox(PauseDayText)->SetHorizontalAlignment(HAlign_Center);

	auto Add = [this, Column](const FText& Text, UTextBlock** OutLabel = nullptr) -> UButton*
	{
		UTextBlock* Label = nullptr;
		UButton* Button = MakeButton(Text, Label);
		if (OutLabel)
		{
			*OutLabel = Label;
		}
		Column->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		return Button;
	};
	Add(LOCTEXT("PauseResume", "[Esc / P]  Продовжити"))->OnClicked.AddDynamic(this, &UYosypGameWidget::OnPauseResume);
	Add(LOCTEXT("PauseSave", "[1]  Зберегти"))->OnClicked.AddDynamic(this, &UYosypGameWidget::OnPauseSave);
	PauseLoadButton = Add(LOCTEXT("PauseLoad", "[2]  Завантажити збереження"));
	PauseLoadButton->OnClicked.AddDynamic(this, &UYosypGameWidget::OnPauseLoad);
	UTextBlock* NewGameLabel = nullptr;
	Add(LOCTEXT("PauseNew", "[3]  Нова гра"), &NewGameLabel)->OnClicked.AddDynamic(this, &UYosypGameWidget::OnPauseNewGame);
	PauseNewGameLabel = NewGameLabel;
	Add(LOCTEXT("PauseQuit", "[4]  Зберегти й вийти"))->OnClicked.AddDynamic(this, &UYosypGameWidget::OnPauseQuit);
	PauseSkipButton = Add(LOCTEXT("PauseSkip", "[5]  Пропустити навчання"));
	PauseSkipButton->OnClicked.AddDynamic(this, &UYosypGameWidget::OnPauseSkipPrologue);
	Add(LOCTEXT("PauseSettings", "[6]  Налаштування"))->OnClicked.AddDynamic(this, &UYosypGameWidget::OnPauseSettings);

	PauseMessage = MakeText(FText::GetEmpty(), 16, YosypUI::Amber, true, true);
	Column->AddChildToVerticalBox(PauseMessage)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	Column->AddChildToVerticalBox(MakeText(LOCTEXT("PauseAutosave", "Гра зберігається сама на початку кожного дня."), 13, YosypUI::CardboardInk))
		->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

	// Меню паузи й розділ «Налаштування» — дві картки на тому самому місці по центру; видно одну (RefreshPause).
	PauseMainBox = WidgetTree->ConstructWidget<USizeBox>();
	PauseMainBox->SetWidthOverride(460.f);
	PauseMainBox->SetContent(Card);
	PauseSettingsBox = WidgetTree->ConstructWidget<USizeBox>();
	PauseSettingsBox->SetWidthOverride(460.f);
	PauseSettingsBox->SetContent(BuildSettingsCard());
	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>();
	Stack->AddChildToVerticalBox(PauseMainBox);
	Stack->AddChildToVerticalBox(PauseSettingsBox);
	PauseOverlay->SetContent(Stack);
}

UBorder* UYosypGameWidget::BuildSettingsCard()
{
	UBorder* Card = MakePanel(YosypUI::Cardboard, YosypUI::CardboardEdge, 12.f, FMargin(28.f, 22.f));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Card->SetContent(Column);
	Column->AddChildToVerticalBox(MakeText(LOCTEXT("SettingsTitle", "Налаштування"), 32, YosypUI::CardboardInk, true))
		->SetHorizontalAlignment(HAlign_Center);

	MusicSlider = AddSettingsSlider(Column, LOCTEXT("SettingsMusic", "Музика (радіо в клубі)"), 0.f, 1.f, 0.05f, MusicValue);
	MusicSlider->OnValueChanged.AddDynamic(this, &UYosypGameWidget::OnMusicVolumeChanged);
	SfxSlider = AddSettingsSlider(Column, LOCTEXT("SettingsSfx", "Звуки"), 0.f, 1.f, 0.05f, SfxValue);
	SfxSlider->OnValueChanged.AddDynamic(this, &UYosypGameWidget::OnSfxVolumeChanged);
	AmbienceSlider = AddSettingsSlider(Column, LOCTEXT("SettingsAmbience", "Фон (село, ринок)"), 0.f, 1.f, 0.05f, AmbienceValue);
	AmbienceSlider->OnValueChanged.AddDynamic(this, &UYosypGameWidget::OnAmbienceVolumeChanged);
	VoiceSlider = AddSettingsSlider(Column, LOCTEXT("SettingsVoice", "Голоси (пролог)"), 0.f, 1.f, 0.05f, VoiceValue);
	VoiceSlider->OnValueChanged.AddDynamic(this, &UYosypGameWidget::OnVoiceVolumeChanged);
	MouseSlider = AddSettingsSlider(Column, LOCTEXT("SettingsMouse", "Чутливість миші"),
		UYosypUserSettings::MinMouseSensitivity, UYosypUserSettings::MaxMouseSensitivity, 0.05f, MouseValue);
	MouseSlider->OnValueChanged.AddDynamic(this, &UYosypGameWidget::OnMouseSensitivityChanged);

	UTextBlock* BackLabel = nullptr;
	UButton* Back = MakeButton(LOCTEXT("SettingsBack", "[Esc]  Назад"), BackLabel);
	Back->OnClicked.AddDynamic(this, &UYosypGameWidget::OnSettingsBack);
	Column->AddChildToVerticalBox(Back)->SetPadding(FMargin(0.f, 22.f, 0.f, 0.f));
	Column->AddChildToVerticalBox(MakeText(LOCTEXT("SettingsSaved", "Зберігається між запусками гри."), 13, YosypUI::CardboardInk))
		->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	SyncSettingsSliders();
	return Card;
}

USlider* UYosypGameWidget::AddSettingsSlider(UVerticalBox* Column, const FText& Label, float Min, float Max, float Step, TObjectPtr<UTextBlock>& OutValue)
{
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
	Header->AddChildToHorizontalBox(MakeText(Label, 17, YosypUI::CardboardInk))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	OutValue = MakeText(FText::GetEmpty(), 17, YosypUI::Amber, true);
	Header->AddChildToHorizontalBox(OutValue);
	Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 14.f, 0.f, 2.f));

	USlider* Slider = WidgetTree->ConstructWidget<USlider>();
	Slider->SetMinValue(Min);
	Slider->SetMaxValue(Max);
	Slider->SetStepSize(Step);
	Slider->SetSliderBarColor(YosypUI::Paper);
	Slider->SetSliderHandleColor(YosypUI::Amber);
	// Як і кнопки, повзунок не тримає фокус клавіатури: Esc / P / 1–5 лишаються меню паузи.
	if (FBoolProperty* Focusable = FindFProperty<FBoolProperty>(USlider::StaticClass(), TEXT("IsFocusable")))
	{
		Focusable->SetPropertyValue_InContainer(Slider, false);
	}
	Slider->OnMouseCaptureEnd.AddDynamic(this, &UYosypGameWidget::OnSettingsSliderReleased);
	Column->AddChildToVerticalBox(Slider);
	return Slider;
}

void UYosypGameWidget::SyncSettingsSliders()
{
	const float Music = UYosypUserSettings::GetVolume(EYosypVolumeChannel::Music);
	const float Sfx = UYosypUserSettings::GetVolume(EYosypVolumeChannel::Sfx);
	const float Ambience = UYosypUserSettings::GetVolume(EYosypVolumeChannel::Ambience);
	const float Voice = UYosypUserSettings::GetVolume(EYosypVolumeChannel::Voice);
	const float Mouse = UYosypUserSettings::GetMouseSensitivity();
	MusicSlider->SetValue(Music);
	SfxSlider->SetValue(Sfx);
	AmbienceSlider->SetValue(Ambience);
	VoiceSlider->SetValue(Voice);
	MouseSlider->SetValue(Mouse);
	auto Percent = [](float V) { return FText::Format(LOCTEXT("SettingsPercent", "{0}%"), FMath::RoundToInt(V * 100.f)); };
	MusicValue->SetText(Percent(Music));
	SfxValue->SetText(Percent(Sfx));
	AmbienceValue->SetText(Percent(Ambience));
	VoiceValue->SetText(Percent(Voice));
	MouseValue->SetText(FText::Format(LOCTEXT("SettingsMouseValue", "×{0}"), FText::AsNumber(Mouse, &FNumberFormattingOptions().SetMinimumFractionalDigits(2).SetMaximumFractionalDigits(2))));
}

USlider* UYosypGameWidget::GetSettingsSlider(int32 Index) const
{
	switch (Index)
	{
	case 0: return MusicSlider;
	case 1: return SfxSlider;
	case 2: return AmbienceSlider;
	case 3: return VoiceSlider;
	case 4: return MouseSlider;
	default: return nullptr;
	}
}

void UYosypGameWidget::OnMusicVolumeChanged(float Value)
{
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Music, FMath::GridSnap(Value, 0.05f)); // повзунок мишею не прилипає до кроку
	SyncSettingsSliders();
}

void UYosypGameWidget::OnSfxVolumeChanged(float Value)
{
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Sfx, FMath::GridSnap(Value, 0.05f)); // повзунок мишею не прилипає до кроку
	SyncSettingsSliders();
}

void UYosypGameWidget::OnAmbienceVolumeChanged(float Value)
{
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Ambience, FMath::GridSnap(Value, 0.05f)); // повзунок мишею не прилипає до кроку
	SyncSettingsSliders();
}

void UYosypGameWidget::OnVoiceVolumeChanged(float Value)
{
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Voice, FMath::GridSnap(Value, 0.05f)); // повзунок мишею не прилипає до кроку
	SyncSettingsSliders();
}

void UYosypGameWidget::OnMouseSensitivityChanged(float Value)
{
	UYosypUserSettings::SetMouseSensitivity(FMath::GridSnap(Value, 0.05f));
	SyncSettingsSliders();
}

void UYosypGameWidget::OnSettingsSliderReleased()
{
	UYosypUserSettings::Save();
}

// ---------------------------------------------------------------- оновлення

AYosypCharacter* UYosypGameWidget::GetYosyp() const
{
	const APlayerController* PC = GetOwningPlayer();
	return PC ? Cast<AYosypCharacter>(PC->GetPawn()) : nullptr;
}

void UYosypGameWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Refresh();
}

void UYosypGameWidget::NativeDestruct()
{
	if (bCursorShown)
	{
		bCursorShown = false;
		if (APlayerController* PC = GetOwningPlayer())
		{
			PC->SetShowMouseCursor(false);
			PC->ResetIgnoreLookInput();
			PC->SetInputMode(FInputModeGameOnly());
		}
	}
	Super::NativeDestruct();
}

void UYosypGameWidget::Refresh()
{
	if (!RootCanvas)
	{
		return;
	}
	const bool bEnabled = AYosypHUD::IsRetroUI();
	YosypUI::Show(RootCanvas, bEnabled);
	AYosypCharacter* Character = GetYosyp();
	if (!bEnabled || !Character)
	{
		UpdateCursor();
		return;
	}

	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	const bool bSummary = Time && Time->IsShowingSummary();
	const bool bPause = !bSummary && Character->IsPauseMenuOpen();
	const bool bIntro = !bSummary && !bPause && Prologue && Prologue->IsShowingIntro();
	const bool bWorld = !bSummary && !bPause && !bIntro;

	RefreshStats(*Character);
	YosypUI::Show(StatsPanel, !bIntro);
	RefreshSummary();
	RefreshPause(*Character);
	RefreshPrologue(*Character);

	for (UWidget* Widget : TArray<UWidget*>{PromptPanel, PoliceBox, HeldText, HotbarBox, PhonePanel, InventoryPanel, BargainPanel, ReplyPanel, ToastLines})
	{
		if (!bWorld)
		{
			YosypUI::Show(Widget, false);
		}
	}
	if (bWorld)
	{
		YosypUI::Show(HeldText, true);
		YosypUI::Show(HotbarBox, true);
		YosypUI::Show(ToastLines, true);
		RefreshCenter(*Character);
		RefreshHotbar(*Character);
		RefreshPhone();
		RefreshInventory(*Character);
		RefreshBargain(*Character);
		RefreshToasts(*Character);
	}
	UpdateCursor();
}

void UYosypGameWidget::RefreshStats(const AYosypCharacter& Character)
{
	if (const UYosypWalletComponent* Wallet = Character.GetWallet())
	{
		MoneyText->SetText(FText::Format(LOCTEXT("Money", "{0} грн"), FText::AsNumber(Wallet->GetMoney())));
	}
	if (const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		ClockText->SetText(FText::Format(LOCTEXT("Clock", "День {0} · {1} · {2}"), Time->GetDay(), Time->GetClockText(),
			UYosypTimeSubsystem::GetPeriodName(Time->GetPeriod())));
	}

	FText Goal;
	const UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this);
	if (Goals && !UYosypPrologueSubsystem::IsRunning(this))
	{
		const FName Current = Goals->GetCurrentGoal();
		if (const FYosypGoalRow* Row = UYosypGoalsSubsystem::FindGoal(Current))
		{
			Goal = Row->Text;
			if (Row->Type == EYosypGoalType::Money || Row->Type == EYosypGoalType::Reputation || Row->Type == EYosypGoalType::KnownRecipes)
			{
				Goal = FText::Format(LOCTEXT("GoalProgress", "{0} ({1}/{2})"), Goal, FMath::Min(Goals->GetProgress(Current), Row->Target), Row->Target);
			}
			Goal = FText::Format(LOCTEXT("GoalLine", "Ціль: {0}"), Goal);
		}
		else if (Goals->GetCompletedCount() > 0)
		{
			Goal = LOCTEXT("PlanDone", "Бізнес-план виконано. Йосип живе як люди.");
		}
	}
	GoalText->SetText(Goal);
	YosypUI::Show(GoalText->GetParent(), !Goal.IsEmpty());

	if (const UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		ReputationText->SetText(FText::Format(LOCTEXT("Reputation", "Репутація {0}"), Reputation->GetReputation()));
		ReputationBar->SetPercent(static_cast<float>(Reputation->GetReputation()) / FMath::Max(1, Reputation->GetMaxReputation()));
	}
	if (const UYosypHealthComponent* Health = Character.GetHealth())
	{
		HealthBar->SetPercent(static_cast<float>(Health->GetHealth()) / FMath::Max(1, Health->GetMaxHealth()));
	}
}

void UYosypGameWidget::RefreshCenter(const AYosypCharacter& Character)
{
	FText Prompt;
	FLinearColor Color = YosypUI::Ink;
	const UYosypPlacementComponent* Placement = Character.GetPlacement();
	const UYosypBargainComponent* Bargain = Character.GetBargain();
	if (Placement && Placement->IsPlacing())
	{
		Prompt = Placement->GetPrompt();
		Color = Placement->IsPlacementValid() ? YosypUI::Ink : YosypUI::Red;
	}
	else if (const UYosypInteractionComponent* Interaction = Character.GetInteractionComponent();
		Interaction && Interaction->GetFocusedActor() && !(Bargain && Bargain->IsOpen()))
	{
		Prompt = FText::Format(LOCTEXT("Prompt", "[E] {0}"), Interaction->GetFocusedPrompt());
	}
	PromptText->SetText(Prompt);
	PromptText->SetColorAndOpacity(FSlateColor(Color));
	YosypUI::Show(PromptPanel, !Prompt.IsEmpty());

	const UYosypPoliceSubsystem* Police = UYosypPoliceSubsystem::Get(this);
	const bool bEscaped = Police && GetWorld()->GetTimeSeconds() - Police->GetLastEscapeTime() < 3.f;
	const bool bAttention = Police && Police->GetAttention() > 0.f;
	YosypUI::Show(PoliceBox, bEscaped || bAttention);
	if (bEscaped)
	{
		PoliceText->SetText(LOCTEXT("Escaped", "Відірвався!"));
		PoliceText->SetColorAndOpacity(FSlateColor(YosypUI::Green));
		YosypUI::Show(PoliceBar, false);
	}
	else if (bAttention)
	{
		const bool bChase = Police->IsChaseActive();
		PoliceText->SetText(bChase ? LOCTEXT("Chase", "ПОГОНЯ! Тікай у двори") : LOCTEXT("Suspicion", "Поліція придивляється"));
		PoliceText->SetColorAndOpacity(FSlateColor(bChase ? YosypUI::Red : YosypUI::Amber));
		PoliceBar->SetFillColorAndOpacity(bChase ? YosypUI::Red : YosypUI::Amber);
		PoliceBar->SetPercent(Police->GetAttention() / FMath::Max(1.f, Police->GetMaxAttention()));
		YosypUI::Show(PoliceBar, true);
	}
}

void UYosypGameWidget::RefreshHotbar(const AYosypCharacter& Character)
{
	const UYosypInventoryComponent* Inventory = Character.GetInventory();
	if (!Inventory)
	{
		return;
	}
	const FYosypItemStack Held = Inventory->GetSelectedStack();
	HeldText->SetText(Held.IsEmpty() ? LOCTEXT("EmptyHands", "Руки порожні")
		: FText::Format(LOCTEXT("Held", "{0} ×{1}"), UYosypDataLibrary::GetStackDisplayName(Held.ItemId, Held.Quality), Held.Count));

	TArray<FString> Sig;
	const TArray<FYosypItemStack>& Slots = Inventory->GetSlots();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		Sig.Add(FString::Printf(TEXT("%s|%d|%d|%d"), *Slots[Index].ItemId.ToString(), Slots[Index].Count, Slots[Index].Quality,
			Index == Inventory->GetSelectedIndex() ? 1 : 0));
	}
	if (Sig == HotbarCache)
	{
		return;
	}
	HotbarCache = MoveTemp(Sig);
	HotbarBox->ClearChildren();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const bool bSelected = Index == Inventory->GetSelectedIndex();
		UBorder* Cell = MakePanel(bSelected ? YosypUI::Amber : FLinearColor(0.f, 0.f, 0.f, 0.55f), bSelected ? YosypUI::CardboardEdge : FLinearColor(1.f, 1.f, 1.f, 0.25f), 6.f,
			FMargin(4.f));
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Column->AddChildToVerticalBox(MakeText(FText::AsNumber(Index + 1), 11, bSelected ? YosypUI::Ink : FLinearColor(1.f, 1.f, 1.f, 0.55f), true));
		FString Short;
		if (!Slots[Index].IsEmpty())
		{
			Short = UYosypDataLibrary::GetItemDisplayName(Slots[Index].ItemId).ToString();
			int32 Bracket = INDEX_NONE;
			if (Short.FindChar(TEXT('('), Bracket))
			{
				Short = Short.Left(Bracket).TrimEnd(); // «Цукор (мішок)» → «Цукор»
			}
			Short = Short.Len() > 8 ? Short.Left(7) + TEXT(".") : Short;
			if (Slots[Index].Count > 1)
			{
				Short += FString::Printf(TEXT("\n×%d"), Slots[Index].Count);
			}
		}
		Column->AddChildToVerticalBox(MakeText(FText::FromString(Short), 12, bSelected ? YosypUI::Ink : FLinearColor::White, bSelected));
		Cell->SetContent(Column);
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
		Box->SetWidthOverride(80.f);
		Box->SetHeightOverride(62.f);
		Box->SetContent(Cell);
		HotbarBox->AddChildToHorizontalBox(Box)->SetPadding(FMargin(3.f, 0.f));
	}
}

void UYosypGameWidget::RefreshPhone()
{
	const APlayerController* PC = GetOwningPlayer();
	const AYosypHUD* HUD = PC ? PC->GetHUD<AYosypHUD>() : nullptr;
	const int32 Page = HUD ? HUD->GetPhonePage() : 0;
	YosypUI::Show(PhonePanel, Page > 0);
	if (Page <= 0)
	{
		return;
	}
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	const float Now = Time ? Time->GetHour() : 0.f;
	if (Time)
	{
		PhoneClock->SetText(YosypUI::Hour(Now));
	}
	if (Page != PhoneDrawnPage)
	{
		PhoneDrawnPage = Page;
		static const FName TitleIcons[] = {TEXT("bottle"), TEXT("jar"), TEXT("star")};
		PhoneTitleIcon->SetContent(MakePixelIcon(TitleIcons[FMath::Clamp(Page - 1, 0, 2)], YosypUI::ScreenInk));
		for (int32 Index = 0; Index < PhoneDots.Num(); ++Index)
		{
			PhoneDots[Index]->SetBrush(FSlateRoundedBoxBrush(Index == Page - 1 ? YosypUI::ScreenInk : FLinearColor::Transparent, 0.f, YosypUI::ScreenInk, 2.f));
		}
	}

	TArray<FYosypPhoneRow> Rows;
	if (Page == 1)
	{
		PhoneTitle->SetText(LOCTEXT("PhoneOrders", "ЗАМОВЛЕННЯ"));
		const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
		const TArray<FYosypOrder> Visible = Orders ? Orders->GetVisibleOrders() : TArray<FYosypOrder>();
		if (Visible.Num() == 0)
		{
			FYosypPhoneRow& Row = Rows.AddDefaulted_GetRef();
			Row.Icon = TEXT("clock");
			Row.Left = LOCTEXT("NoOrders", "Поки ніхто не дзвонив.");
			Row.bDim = true;
		}
		for (const FYosypOrder& Order : Visible)
		{
			const FYosypClientRow* Client = UYosypDataLibrary::FindClient(Order.ClientId);
			FYosypPhoneRow& Row = Rows.AddDefaulted_GetRef();
			Row.Title = Client ? Client->DisplayName : FText::FromName(Order.ClientId);
			Row.Left = UYosypDataLibrary::GetItemDisplayName(Order.Product);
			switch (Order.State)
			{
			case EYosypOrderState::Completed:
				Row.Icon = TEXT("check");
				Row.Right = LOCTEXT("Done", "виконано");
				Row.bDim = true;
				break;
			case EYosypOrderState::Failed:
				Row.Icon = TEXT("cross");
				Row.Right = LOCTEXT("Failed", "зірвано");
				Row.bDim = true;
				break;
			default:
				if (Now <= Order.DeadlineHour)
				{
					Row.Icon = TEXT("bottle");
					Row.Right = FText::Format(LOCTEXT("Until", "до {0}"), YosypUI::Hour(Order.DeadlineHour));
					Row.BarCells = YosypUI::CellsLeft(Order.ArriveHour, Order.DeadlineHour, Now);
				}
				else
				{
					// Запізнюємось: світлим на темному, смужка — скільки ще чекатиме.
					Row.Icon = TEXT("clock");
					Row.Right = FText::Format(LOCTEXT("Late", "ПІДЕ о {0}!"), YosypUI::Hour(Order.ExpireHour));
					Row.bRightInverted = true;
					Row.BarCells = YosypUI::CellsLeft(Order.DeadlineHour, Order.ExpireHour, Now);
				}
				break;
			}
		}
	}
	else if (Page == 2)
	{
		const UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this);
		const TArray<FName> All = UYosypDataLibrary::GetAllRecipeIds();
		int32 Known = 0;
		for (const FName RecipeId : All)
		{
			const FYosypRecipeRow* Recipe = UYosypDataLibrary::FindRecipe(RecipeId);
			FYosypPhoneRow& Row = Rows.AddDefaulted_GetRef();
			if (!Recipe || !Book || !Book->IsKnown(RecipeId))
			{
				Row.Icon = TEXT("box");
				Row.Title = LOCTEXT("UnknownRecipe", "? ? ?");
				Row.Left = LOCTEXT("UnknownRecipeHint", "експериментуй з чаном");
				Row.bDim = true;
				continue;
			}
			++Known;
			Row.Icon = TEXT("check");
			Row.Title = UYosypDataLibrary::GetItemDisplayName(Recipe->Product);
			TArray<FString> Parts;
			for (const TPair<FName, int32>& Ingredient : Recipe->Ingredients)
			{
				Parts.Add(FString::Printf(TEXT("%s ×%d"), *UYosypDataLibrary::GetItemDisplayName(Ingredient.Key).ToString(), Ingredient.Value));
			}
			Row.Left = FText::FromString(FString::Join(Parts, TEXT(" · ")));
		}
		PhoneTitle->SetText(FText::Format(LOCTEXT("PhoneRecipes", "РЕЦЕПТИ  {0}/{1}"), Known, All.Num()));
	}
	else
	{
		PhoneTitle->SetText(LOCTEXT("PhonePlan", "БІЗНЕС-ПЛАН"));
		if (const UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this))
		{
			const FName Current = Goals->GetCurrentGoal();
			for (const FName GoalId : Goals->GetGoalIds())
			{
				const FYosypGoalRow* Goal = UYosypGoalsSubsystem::FindGoal(GoalId);
				const bool bDone = Goals->IsCompleted(GoalId);
				FYosypPhoneRow& Row = Rows.AddDefaulted_GetRef();
				Row.Left = Goal ? Goal->Text : FText::FromName(GoalId);
				if (bDone)
				{
					Row.Icon = TEXT("check");
				}
				else if (GoalId == Current)
				{
					// Поточна ціль: жирним, з прогресом і смужкою.
					Row.Icon = TEXT("star");
					Row.Title = Row.Left;
					Row.Left = FText::GetEmpty();
					const int32 Target = Goal ? FMath::Max(1, Goal->Target) : 1;
					const int32 Progress = FMath::Clamp(Goals->GetProgress(GoalId), 0, Target);
					if (Target > 1)
					{
						Row.Right = FText::Format(LOCTEXT("PlanProgress", "{0}/{1}"), Progress, Target);
						Row.Left = LOCTEXT("PlanProgressLabel", "прогрес");
					}
					Row.BarCells = FMath::Clamp(FMath::FloorToInt(float(Progress) / Target * YosypUI::PhoneBarCells), 0, YosypUI::PhoneBarCells);
				}
				else
				{
					Row.Icon = TEXT("box");
					Row.bDim = true;
				}
			}
		}
	}
	SetPhoneRows(Rows);
}

void UYosypGameWidget::RefreshInventory(const AYosypCharacter& Character)
{
	const APlayerController* PC = GetOwningPlayer();
	const AYosypHUD* HUD = PC ? PC->GetHUD<AYosypHUD>() : nullptr;
	const UYosypInventoryComponent* Inventory = Character.GetInventory();
	const bool bShown = HUD && HUD->IsInventoryListVisible() && Inventory;
	YosypUI::Show(InventoryPanel, bShown);
	if (!bShown)
	{
		return;
	}
	TArray<FString> Sig;
	const TArray<FYosypItemStack>& Slots = Inventory->GetSlots();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		Sig.Add(FString::Printf(TEXT("%s|%d|%d|%d"), *Slots[Index].ItemId.ToString(), Slots[Index].Count, Slots[Index].Quality,
			Index == Inventory->GetSelectedIndex() ? 1 : 0));
	}
	if (Sig == InventoryCache)
	{
		return;
	}
	InventoryCache = MoveTemp(Sig);
	InventoryGrid->ClearChildren();
	const int32 Columns = 4;
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const bool bSelected = Index == Inventory->GetSelectedIndex();
		UBorder* Cell = MakePanel(bSelected ? YosypUI::Amber : YosypUI::Paper, bSelected ? YosypUI::CardboardEdge : YosypUI::PaperEdge, 6.f, FMargin(8.f, 6.f));
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Column->AddChildToVerticalBox(MakeText(FText::AsNumber(Index + 1), 12, YosypUI::Pencil, true));
		const FYosypItemStack& Stack = Slots[Index];
		Column->AddChildToVerticalBox(MakeText(Stack.IsEmpty() ? LOCTEXT("EmptySlot", "порожньо")
			: UYosypDataLibrary::GetStackDisplayName(Stack.ItemId, Stack.Quality), 14, Stack.IsEmpty() ? YosypUI::Pencil : YosypUI::Ink, !Stack.IsEmpty(), true));
		if (!Stack.IsEmpty())
		{
			Column->AddChildToVerticalBox(MakeText(FText::Format(LOCTEXT("Count", "×{0}"), Stack.Count), 14, YosypUI::Ink));
		}
		Cell->SetContent(Column);
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
		Box->SetWidthOverride(150.f);
		Box->SetHeightOverride(96.f);
		Box->SetContent(Cell);
		InventoryGrid->AddChildToUniformGrid(Box, Index / Columns, Index % Columns);
	}
}

void UYosypGameWidget::RefreshBargain(const AYosypCharacter& Character)
{
	const UYosypBargainComponent* Bargain = Character.GetBargain();
	const bool bOpen = Bargain && Bargain->IsOpen();
	YosypUI::Show(BargainPanel, bOpen, ESlateVisibility::Visible);

	float Age = 100.f;
	const FText Reply = Bargain && !bOpen ? Bargain->GetLastReply(Age) : FText::GetEmpty();
	ReplyText->SetText(Reply);
	YosypUI::Show(ReplyPanel, !bOpen && Age < 4.f && !Reply.IsEmpty());
	if (!bOpen)
	{
		return;
	}
	const AYosypClient* Client = Bargain->GetClient();
	const FYosypBargainOffer& Offer = Bargain->GetOffer();
	const FText Drink = UYosypDataLibrary::GetStackDisplayName(Bargain->GetProduct(), Bargain->GetQuality());
	BargainTitle->SetText(FText::Format(LOCTEXT("BargainTitle", "{0}: «Ну, і скільки за {1}?»"), Client ? Client->GetClientName() : FText::GetEmpty(), Drink));
	const bool bWrong = Bargain->IsWrongDrink();
	BargainWarning->SetText(bWrong
		? FText::Format(LOCTEXT("WrongWarn", "Він замовляв {0} - репутація впаде!"), UYosypDataLibrary::GetItemDisplayName(Bargain->GetOrderedProduct()))
		: FText::GetEmpty());
	YosypUI::Show(BargainWarning, bWrong);
	BargainLabels[0]->SetText(FText::Format(LOCTEXT("OptNeighborly", "[1]  «Для вас - по-сусідськи»   {0} грн"), Offer.NeighborlyPrice));
	BargainLabels[1]->SetText(FText::Format(LOCTEXT("OptFair", "[2]  «Ціна як у всіх»   {0} грн"), Offer.FairPrice));
	BargainLabels[2]->SetText(Offer.CanBeGreedy()
		? FText::Format(LOCTEXT("OptGreedy", "[3]  «Це ж елітна!»   {0} грн  (може відмовитись)"), Offer.GreedyPrice)
		: LOCTEXT("OptGreedyNo", "[3]  - більше в нього грошей нема"));
	BargainButtons[2]->SetIsEnabled(Offer.CanBeGreedy());
}

void UYosypGameWidget::RefreshPause(const AYosypCharacter& Character)
{
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	const bool bShown = Character.IsPauseMenuOpen() && !(Time && Time->IsShowingSummary());
	YosypUI::Show(PauseOverlay, bShown, ESlateVisibility::Visible);
	const bool bSettings = bShown && Character.IsPauseSettingsOpen();
	YosypUI::Show(PauseMainBox, !bSettings, ESlateVisibility::Visible);
	YosypUI::Show(PauseSettingsBox, bSettings, ESlateVisibility::Visible);
	if (bSettings != bSettingsWasShown)
	{
		bSettingsWasShown = bSettings;
		if (bSettings)
		{
			SyncSettingsSliders(); // налаштування могли змінитися поза меню (консоль, інший світ)
		}
		else
		{
			UYosypUserSettings::Save(); // вийшли з налаштувань — записати (страховка, якщо повзунок рухали не мишею)
		}
	}
	if (!bShown)
	{
		return;
	}
	if (Time)
	{
		PauseDayText->SetText(FText::Format(LOCTEXT("PauseDay", "День {0}, {1}"), Time->GetDay(), Time->GetClockText()));
	}
	const UYosypSaveSubsystem* Save = UYosypSaveSubsystem::Get(this);
	PauseLoadButton->SetIsEnabled(Save && Save->HasSave());
	PauseNewGameLabel->SetText(Character.IsNewGamePending() ? LOCTEXT("PauseNewConfirm", "[3]  Точно? Натисни ще раз") : LOCTEXT("PauseNew", "[3]  Нова гра"));
	PauseNewGameLabel->SetColorAndOpacity(FSlateColor(Character.IsNewGamePending() ? YosypUI::Red : YosypUI::Ink));
	YosypUI::Show(PauseSkipButton, UYosypPrologueSubsystem::IsRunning(this), ESlateVisibility::Visible);
	PauseMessage->SetText(Character.GetPauseMenuMessage());
	YosypUI::Show(PauseMessage, !Character.GetPauseMenuMessage().IsEmpty());
}

void UYosypGameWidget::RefreshSummary()
{
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	const bool bShown = Time && Time->IsShowingSummary();
	YosypUI::Show(SummaryOverlay, bShown, ESlateVisibility::Visible);
	if (!bShown)
	{
		return;
	}
	const FYosypDaySummary& Summary = Time->GetLastSummary();
	SummaryTitle->SetText(FText::Format(LOCTEXT("SummaryTitle", "День {0} завершено"), Summary.Day));

	FText How;
	switch (Summary.Reason)
	{
	case EYosypDayEndReason::PassedOut: How = LOCTEXT("PassedOut", "О другій ночі Йосип заснув просто там, де стояв."); break;
	case EYosypDayEndReason::Arrested:  How = LOCTEXT("Arrested", "Йосипа затримала поліція. Ніч у відділку, зранку відпустили."); break;
	case EYosypDayEndReason::Hospital:  How = LOCTEXT("Hospital", "Йосипа побили. Ніч у лікарні, зранку виписали."); break;
	default:                            How = LOCTEXT("Slept", "Йосип ліг спати у своєму ліжку."); break;
	}
	TArray<FYosypUILine> Lines;
	Lines.Add({How, YosypUI::Ink, false, 18});
	if (Summary.MoneyLost > 0 || Summary.GoodsConfiscated > 0)
	{
		Lines.Add({Summary.GoodsConfiscated > 0
			? FText::Format(LOCTEXT("LostBoth", "Забрали {0} грн і {1} пляшок товару."), FText::AsNumber(Summary.MoneyLost), Summary.GoodsConfiscated)
			: FText::Format(LOCTEXT("LostMoney", "Забрали {0} грн."), FText::AsNumber(Summary.MoneyLost)), YosypUI::Red, true});
	}
	Lines.Add({FText::GetEmpty(), YosypUI::Ink});
	Lines.Add({FText::Format(LOCTEXT("Earned", "Зароблено ............ {0} грн"), FText::AsNumber(Summary.Earned)), YosypUI::Ink});
	Lines.Add({FText::Format(LOCTEXT("Spent", "Витрачено ............ {0} грн"), FText::AsNumber(Summary.Spent)), YosypUI::Ink});
	Lines.Add({FText::Format(LOCTEXT("Total", "У кишені ............. {0} грн"), FText::AsNumber(Summary.Money)), YosypUI::Ink, true});
	Lines.Add({FText::GetEmpty(), YosypUI::Ink});
	Lines.Add({FText::Format(LOCTEXT("SummaryOrders", "Замовлення: виконано {0}, зірвано {1}"), Summary.OrdersCompleted, Summary.OrdersFailed), YosypUI::Ink});
	Lines.Add({FText::Format(LOCTEXT("SummaryRep", "Репутація: {0} ({1})"), Summary.Reputation,
		FText::FromString(FString::Printf(TEXT("%+d"), Summary.ReputationDelta))), Summary.ReputationDelta < 0 ? YosypUI::Red : YosypUI::Green, true});
	SetLines(SummaryLines, Lines, SummaryCache, 17, /*bMono*/ false, /*bWrap*/ true);
}

void UYosypGameWidget::RefreshPrologue(const AYosypCharacter& Character)
{
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	const bool bBlocked = (Time && Time->IsShowingSummary()) || Character.IsPauseMenuOpen();
	const bool bIntro = !bBlocked && Prologue && Prologue->IsShowingIntro();
	YosypUI::Show(IntroOverlay, bIntro);
	if (bIntro)
	{
		IntroText->SetText(Prologue->GetIntroCard());
		IntroCounter->SetText(FText::Format(LOCTEXT("IntroNext", "[E] далі   ({0}/{1})"), Prologue->GetIntroCardIndex() + 1, Prologue->GetIntroCardCount()));
	}

	FText Objective = !bBlocked && !bIntro && Prologue && Prologue->IsActive() ? Prologue->GetObjective() : FText::GetEmpty();
	if (!Objective.IsEmpty())
	{
		if (const AActor* Target = Prologue->GetObjectiveTarget())
		{
			const int32 Meters = FMath::RoundToInt(FVector::Dist(Target->GetActorLocation(), Character.GetActorLocation()) / 100.f);
			if (Meters >= 3)
			{
				Objective = FText::Format(LOCTEXT("ObjectiveDistance", "{0}   ({1} м)"), Objective, Meters);
			}
		}
	}
	ObjectiveText->SetText(Objective);
	YosypUI::Show(ObjectivePanel, !Objective.IsEmpty());
}

void UYosypGameWidget::RefreshToasts(const AYosypCharacter& Character)
{
	const float Now = GetWorld()->GetTimeSeconds();
	TArray<FYosypUILine> Lines;

	const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	float ReceivedAt = 0.f;
	if (const FYosypOrder* Order = Orders ? Orders->GetLastReceived(ReceivedAt) : nullptr; Order && Now - ReceivedAt <= 6.f)
	{
		const FYosypClientRow* Client = UYosypDataLibrary::FindClient(Order->ClientId);
		Lines.Add({FText::Format(LOCTEXT("NewOrder", "Дзвінок! {0} замовляє: {1}.  [Q] - телефон"),
			Client ? Client->DisplayName : FText::FromName(Order->ClientId), UYosypDataLibrary::GetItemDisplayName(Order->Product)), YosypUI::Amber, true, 18});
	}
	const UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this);
	if (const FYosypRecipeRow* Recipe = Book ? UYosypDataLibrary::FindRecipe(Book->GetLastDiscovered()) : nullptr;
		Recipe && Now - Book->GetLastDiscoveredTime() <= 5.f)
	{
		Lines.Add({FText::Format(LOCTEXT("RecipeDiscovered", "Новий рецепт: {0}! Записано в телефон."),
			UYosypDataLibrary::GetItemDisplayName(Recipe->Product)), YosypUI::Hex(0x8F, 0xD0, 0x6E), true, 20});
	}
	const UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this);
	if (const FYosypGoalRow* Row = Goals ? UYosypGoalsSubsystem::FindGoal(Goals->GetLastCompleted()) : nullptr;
		Row && Now - Goals->GetLastCompletedTime() <= UYosypDataLibrary::GetBalanceValue(TEXT("GoalJokeSeconds"), 6.f))
	{
		Lines.Add({FText::Format(LOCTEXT("GoalDone", "Ціль виконано: {0}"), Row->Text), YosypUI::Amber, true, 20});
		Lines.Add({Row->Joke, FLinearColor::White, false, 17});
	}
	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	if (Prologue && Prologue->IsActive() && !Prologue->GetMessage().IsEmpty())
	{
		Lines.Add({Prologue->GetMessage(), YosypUI::Amber, true, 19});
	}
	SetLines(ToastLines, Lines, ToastCache, 18, /*bMono*/ false, /*bWrap*/ true);
	// Тінь під текстом, щоб читався на будь-якому небі.
	for (UWidget* Child : ToastLines->GetAllChildren())
	{
		if (UTextBlock* Text = Cast<UTextBlock>(Child))
		{
			Text->SetJustification(ETextJustify::Center);
			Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
			Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
		}
	}
}

// ---------------------------------------------------------------- курсор і кнопки

bool UYosypGameWidget::WantsCursor() const
{
	const AYosypCharacter* Character = GetYosyp();
	if (!AYosypHUD::IsRetroUI() || !Character)
	{
		return false;
	}
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	const UYosypBargainComponent* Bargain = Character->GetBargain();
	return (Time && Time->IsShowingSummary()) || Character->IsPauseMenuOpen() || (Bargain && Bargain->IsOpen());
}

void UYosypGameWidget::UpdateCursor()
{
	const bool bWant = WantsCursor();
	APlayerController* PC = GetOwningPlayer();
	if (bWant == bCursorShown || !PC)
	{
		return;
	}
	bCursorShown = bWant;
	PC->SetShowMouseCursor(bWant);
	if (bWant)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetIgnoreLookInput(true); // миша рухає курсор, а не камеру
	}
	else
	{
		PC->ResetIgnoreLookInput();
		PC->SetInputMode(FInputModeGameOnly());
	}
}

bool UYosypGameWidget::IsPhoneShown() const { return PhonePanel && PhonePanel->GetVisibility() != ESlateVisibility::Collapsed; }
bool UYosypGameWidget::IsBargainShown() const { return BargainPanel && BargainPanel->GetVisibility() != ESlateVisibility::Collapsed; }
bool UYosypGameWidget::IsPauseShown() const { return PauseOverlay && PauseOverlay->GetVisibility() != ESlateVisibility::Collapsed; }
bool UYosypGameWidget::IsPauseSettingsShown() const { return IsPauseShown() && PauseSettingsBox && PauseSettingsBox->GetVisibility() != ESlateVisibility::Collapsed; }
bool UYosypGameWidget::IsSummaryShown() const { return SummaryOverlay && SummaryOverlay->GetVisibility() != ESlateVisibility::Collapsed; }
FText UYosypGameWidget::GetPhoneTitle() const { return PhoneTitle ? PhoneTitle->GetText() : FText::GetEmpty(); }

void UYosypGameWidget::OnBargainNeighborly()
{
	if (AYosypCharacter* Character = GetYosyp()) { Character->GetBargain()->Choose(EYosypBargainOption::Neighborly); }
}

void UYosypGameWidget::OnBargainFair()
{
	if (AYosypCharacter* Character = GetYosyp()) { Character->GetBargain()->Choose(EYosypBargainOption::Fair); }
}

void UYosypGameWidget::OnBargainGreedy()
{
	if (AYosypCharacter* Character = GetYosyp()) { Character->GetBargain()->Choose(EYosypBargainOption::Greedy); }
}

void UYosypGameWidget::OnBargainLeave()
{
	if (AYosypCharacter* Character = GetYosyp()) { Character->GetBargain()->Cancel(); }
}

void UYosypGameWidget::OnPauseResume()
{
	if (AYosypCharacter* Character = GetYosyp(); Character && Character->IsPauseMenuOpen()) { Character->TogglePauseMenu(); }
}

void UYosypGameWidget::OnPauseSave() { if (AYosypCharacter* Character = GetYosyp()) { Character->ChoosePauseOption(1); } }
void UYosypGameWidget::OnPauseLoad() { if (AYosypCharacter* Character = GetYosyp()) { Character->ChoosePauseOption(2); } }
void UYosypGameWidget::OnPauseNewGame() { if (AYosypCharacter* Character = GetYosyp()) { Character->ChoosePauseOption(3); } }
void UYosypGameWidget::OnPauseQuit() { if (AYosypCharacter* Character = GetYosyp()) { Character->ChoosePauseOption(4); } }
void UYosypGameWidget::OnPauseSettings() { if (AYosypCharacter* Character = GetYosyp()) { Character->ChoosePauseOption(6); } }
void UYosypGameWidget::OnSettingsBack() { if (AYosypCharacter* Character = GetYosyp()) { Character->SetPauseSettingsOpen(false); } }
void UYosypGameWidget::OnPauseSkipPrologue() { if (AYosypCharacter* Character = GetYosyp()) { Character->ChoosePauseOption(5); } }

void UYosypGameWidget::OnSummaryContinue()
{
	if (UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this); Time && Time->IsShowingSummary())
	{
		Time->StartNextDay();
	}
}

#undef LOCTEXT_NAMESPACE
