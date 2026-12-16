#include "UI/YosypHUD.h"

#include "CanvasItem.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Player/YosypCharacter.h"
#include "Player/YosypInteractionComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "World/YosypTimeSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypHUD"

AYosypHUD::AYosypHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	if (Roboto.Succeeded())
	{
		Font = Roboto.Object;
	}
}

void AYosypHUD::DrawLine(const FText& Text, FVector2D Position, const FLinearColor& Color, bool bCentered, int32 SizeOverride)
{
	FCanvasTextItem Item(Position, Text, FSlateFontInfo(Font, SizeOverride > 0 ? SizeOverride : FontSize), Color);
	Item.bCentreX = bCentered;
	Item.EnableShadow(FLinearColor::Black);
	Canvas->DrawItem(Item);
}

FText AYosypHUD::DescribeStack(const FYosypItemStack& Stack)
{
	if (Stack.IsEmpty())
	{
		return LOCTEXT("EmptySlot", "—");
	}
	return FText::Format(LOCTEXT("StackFormat", "{0} ×{1}"), UYosypDataLibrary::GetItemDisplayName(Stack.ItemId), Stack.Count);
}

void AYosypHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas || !Font)
	{
		return;
	}

	const FVector2D Center(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);

	// Приціл: квадрат 4x4 px у центрі екрана.
	FCanvasTileItem Dot(Center - FVector2D(2.f, 2.f), FVector2D(4.f, 4.f), CrosshairColor);
	Dot.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Dot);

	const AYosypCharacter* Character = PlayerOwner ? Cast<AYosypCharacter>(PlayerOwner->GetPawn()) : nullptr;
	if (!Character)
	{
		return;
	}

	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (Time && Time->IsShowingSummary())
	{
		DrawMoney(*Character);
		DrawDaySummary();
		return;
	}

	DrawInteractionPrompt(*Character, Center);
	DrawMoney(*Character);
	DrawClock();
	DrawHeldItem(*Character);
	if (bInventoryListVisible)
	{
		DrawInventoryList(*Character);
	}
}

void AYosypHUD::DrawInteractionPrompt(const AYosypCharacter& Character, const FVector2D& Center)
{
	const UYosypInteractionComponent* Interaction = Character.GetInteractionComponent();
	if (Interaction && Interaction->GetFocusedActor())
	{
		DrawLine(FText::Format(LOCTEXT("PromptFormat", "[E] {0}"), Interaction->GetFocusedPrompt()),
			Center + FVector2D(0.f, 24.f), TextColor, /*bCentered*/ true);
	}
}

void AYosypHUD::DrawMoney(const AYosypCharacter& Character)
{
	if (const UYosypWalletComponent* Wallet = Character.GetWallet())
	{
		DrawLine(FText::Format(LOCTEXT("Money", "Гроші: {0} грн"), FText::AsNumber(Wallet->GetMoney())),
			FVector2D(32.f, 28.f), TextColor, false, FontSize + 4);
	}
}

void AYosypHUD::DrawHeldItem(const AYosypCharacter& Character)
{
	const UYosypInventoryComponent* Inventory = Character.GetInventory();
	if (!Inventory || Inventory->GetNumSlots() == 0)
	{
		return;
	}
	const FYosypItemStack Held = Inventory->GetSelectedStack();
	const FText What = Held.IsEmpty() ? LOCTEXT("EmptyHands", "Руки порожні") : DescribeStack(Held);
	const FText Line = FText::Format(LOCTEXT("HeldFormat", "[{0}/{1}]  {2}"),
		Inventory->GetSelectedIndex() + 1, Inventory->GetNumSlots(), What);
	DrawLine(Line, FVector2D(Canvas->ClipX * 0.5f, Canvas->ClipY - 64.f), TextColor, true);
}

void AYosypHUD::DrawInventoryList(const AYosypCharacter& Character)
{
	const UYosypInventoryComponent* Inventory = Character.GetInventory();
	if (!Inventory)
	{
		return;
	}

	const float LineHeight = FontSize * 1.6f;
	const FVector2D Origin(32.f, Canvas->ClipY * 0.25f);
	const FVector2D PanelSize(380.f, LineHeight * (Inventory->GetNumSlots() + 1) + 24.f);

	FCanvasTileItem Panel(Origin - FVector2D(12.f, 12.f), PanelSize, FLinearColor(0.f, 0.f, 0.f, 0.55f));
	Panel.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Panel);

	DrawLine(LOCTEXT("InventoryTitle", "Інвентар (Tab — закрити)"), Origin, HighlightColor);

	const TArray<FYosypItemStack>& Slots = Inventory->GetSlots();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const bool bSelected = Index == Inventory->GetSelectedIndex();
		const FText Line = FText::Format(LOCTEXT("SlotFormat", "{0}{1}. {2}"),
			bSelected ? FText::FromString(TEXT("> ")) : FText::FromString(TEXT("    ")), Index + 1, DescribeStack(Slots[Index]));
		DrawLine(Line, Origin + FVector2D(0.f, LineHeight * (Index + 1)), bSelected ? HighlightColor : TextColor);
	}
}

void AYosypHUD::DrawClock()
{
	if (const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		DrawLine(FText::Format(LOCTEXT("Clock", "День {0} · {1} · {2}"), Time->GetDay(), Time->GetClockText(),
			UYosypTimeSubsystem::GetPeriodName(Time->GetPeriod())), FVector2D(32.f, 28.f + FontSize * 1.8f), TextColor);
	}
}

void AYosypHUD::DrawDaySummary()
{
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (!Time)
	{
		return;
	}
	const FYosypDaySummary& Summary = Time->GetLastSummary();

	FCanvasTileItem Backdrop(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY), FLinearColor(0.f, 0.f, 0.f, 0.75f));
	Backdrop.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Backdrop);

	const float X = Canvas->ClipX * 0.5f;
	float Y = Canvas->ClipY * 0.3f;
	const float Step = FontSize * 2.f;
	DrawLine(FText::Format(LOCTEXT("SummaryTitle", "День {0} завершено"), Summary.Day), FVector2D(X, Y), HighlightColor, true, FontSize + 10);
	Y += Step * 1.5f;
	DrawLine(Summary.bPassedOut
		? LOCTEXT("PassedOut", "О другій ночі Йосип заснув просто там, де стояв.")
		: LOCTEXT("Slept", "Йосип ліг спати у своєму ліжку."), FVector2D(X, Y), TextColor, true);
	Y += Step * 1.5f;
	DrawLine(FText::Format(LOCTEXT("Earned", "Зароблено: {0} грн"), FText::AsNumber(Summary.Earned)), FVector2D(X, Y), TextColor, true);
	Y += Step;
	DrawLine(FText::Format(LOCTEXT("Spent", "Витрачено: {0} грн"), FText::AsNumber(Summary.Spent)), FVector2D(X, Y), TextColor, true);
	Y += Step;
	DrawLine(FText::Format(LOCTEXT("Total", "У кишені: {0} грн"), FText::AsNumber(Summary.Money)), FVector2D(X, Y), TextColor, true);
	Y += Step * 2.f;
	DrawLine(LOCTEXT("Continue", "[E] — новий день"), FVector2D(X, Y), HighlightColor, true);
}

#undef LOCTEXT_NAMESPACE
