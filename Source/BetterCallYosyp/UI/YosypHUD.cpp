#include "UI/YosypHUD.h"

#include "CanvasItem.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Player/YosypCombatFeedbackSubsystem.h"
#include "Player/YosypHandsComponent.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypHealthComponent.h"
#include "Police/YosypPoliceSubsystem.h"
#include "Player/YosypCharacter.h"
#include "Player/YosypInteractionComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "World/YosypTimeSubsystem.h"
#include "Save/YosypSaveSubsystem.h"
#include "Player/YosypPlacementComponent.h"
#include "EngineUtils.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypDrinkEffectComponent.h"
#include "Production/YosypRecipeBookSubsystem.h"
#include "World/YosypPrologueSubsystem.h"
#include "World/YosypGoalsSubsystem.h"
#include "UI/YosypGameWidget.h"
#include "Blueprint/UserWidget.h"
#include "HAL/IConsoleManager.h"

#define LOCTEXT_NAMESPACE "YosypHUD"

namespace
{
	TAutoConsoleVariable<int32> CVarYosypHUD(TEXT("yosyp.HUD"), 1,
		TEXT("Інтерфейс гри: 1 - новий UMG «смт-ретро», 0 - старий текстовий (для порівняння)."), ECVF_Default);
}

bool AYosypHUD::IsRetroUI()
{
	return CVarYosypHUD.GetValueOnGameThread() != 0;
}

void AYosypHUD::BeginPlay()
{
	Super::BeginPlay();
	if (PlayerOwner && PlayerOwner->IsLocalController())
	{
		GameWidget = CreateWidget<UYosypGameWidget>(PlayerOwner, UYosypGameWidget::StaticClass());
		if (GameWidget)
		{
			GameWidget->AddToViewport(0);
		}
	}
}

void AYosypHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GameWidget)
	{
		GameWidget->RemoveFromParent();
		GameWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AYosypHUD::TogglePhone()
{
	if (IsRetroUI())
	{
		PhonePage = (PhonePage + 1) % 4;
		bPhoneVisible = PhonePage > 0;
	}
	else
	{
		bPhoneVisible = !bPhoneVisible;
		PhonePage = bPhoneVisible ? 1 : 0;
	}
	bInventoryListVisible &= !bPhoneVisible;
}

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
		return LOCTEXT("EmptySlot", "-");
	}
	return FText::Format(LOCTEXT("StackFormat", "{0} ×{1}"), UYosypDataLibrary::GetStackDisplayName(Stack.ItemId, Stack.Quality), Stack.Count);
}

void AYosypHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas || !Font)
	{
		return;
	}

	if (IsRetroUI())
	{
		// Новий інтерфейс малює UMG; тут лишаються лише підписи над головами клієнтів (прив'язані до світу).
		DrawDrinkEffects();
		DrawCombatFeedback();
		return;
	}

	DrawCombatFeedback();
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

	if (Character->IsPauseMenuOpen())
	{
		DrawPauseMenu(*Character);
		return;
	}

	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	if (Prologue && Prologue->IsShowingIntro())
	{
		DrawPrologueIntro();
		return;
	}
	if (Prologue && Prologue->IsActive())
	{
		DrawPrologueObjective(*Character);
	}

	DrawInteractionPrompt(*Character, Center);
	DrawMoney(*Character);
	DrawClock();
	DrawCurrentGoal();
	DrawGoalCompleted();
	DrawReputation();
	DrawHealth(*Character);
	DrawPoliceAttention();
	DrawHeldItem(*Character);
	DrawOrderNotification();
	DrawDrinkEffects();
	DrawRecipeDiscovered();
	DrawBargain(*Character);
	if (bInventoryListVisible)
	{
		DrawInventoryList(*Character);
	}
	if (bPhoneVisible)
	{
		DrawPhone();
	}
}

void AYosypHUD::DrawPanel(FVector2D Origin, FVector2D Size)
{
	FCanvasTileItem Panel(Origin, Size, FLinearColor(0.f, 0.f, 0.f, 0.6f));
	Panel.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Panel);
}

FText AYosypHUD::FormatHour(float Hour)
{
	const int32 TotalMinutes = FMath::FloorToInt(Hour * 60.f);
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), (TotalMinutes / 60) % 24, TotalMinutes % 60));
}

void AYosypHUD::DrawReputation()
{
	if (const UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		DrawLine(FText::Format(LOCTEXT("Reputation", "Репутація: {0}/{1}"), Reputation->GetReputation(), Reputation->GetMaxReputation()),
			FVector2D(32.f, StatsRowY(2)), TextColor);
	}
}

void AYosypHUD::DrawBar(FVector2D Origin, FVector2D Size, float Fraction, const FLinearColor& Color)
{
	FCanvasTileItem Back(Origin, Size, FLinearColor(0.f, 0.f, 0.f, 0.5f));
	Back.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Back);
	FCanvasTileItem Fill(Origin + FVector2D(2.f, 2.f), FVector2D((Size.X - 4.f) * FMath::Clamp(Fraction, 0.f, 1.f), Size.Y - 4.f), Color);
	Fill.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Fill);
}

void AYosypHUD::DrawHealth(const AYosypCharacter& Character)
{
	const UYosypHealthComponent* Health = Character.GetHealth();
	if (!Health)
	{
		return;
	}
	const FVector2D Origin(32.f, StatsRowY(3));
	DrawLine(LOCTEXT("HealthLabel", "Здоров'я"), Origin, TextColor);
	DrawBar(Origin + FVector2D(FontSize * 5.f, 2.f), FVector2D(200.f, FontSize), static_cast<float>(Health->GetHealth()) / Health->GetMaxHealth(),
		FLinearColor(0.8f, 0.15f, 0.15f, 0.9f));
}

void AYosypHUD::DrawPoliceAttention()
{
	const UYosypPoliceSubsystem* Police = UYosypPoliceSubsystem::Get(this);
	if (!Police)
	{
		return;
	}
	const float X = Canvas->ClipX * 0.5f;
	const float Y = 72.f;
	if (GetWorld()->GetTimeSeconds() - Police->GetLastEscapeTime() < 3.f)
	{
		DrawLine(LOCTEXT("Escaped", "Відірвався!"), FVector2D(X, Y), FLinearColor(0.4f, 0.9f, 0.4f), true, FontSize + 4);
		return;
	}
	// F-05.6: шкала видна лише коли увага ненульова.
	if (Police->GetAttention() <= 0.f)
	{
		return;
	}
	const bool bChase = Police->IsChaseActive();
	DrawLine(bChase ? LOCTEXT("Chase", "ПОГОНЯ! Тікай у двори") : LOCTEXT("Suspicion", "Поліція придивляється"),
		FVector2D(X, Y), bChase ? FLinearColor(1.f, 0.3f, 0.25f) : HighlightColor, true, bChase ? FontSize + 4 : FontSize);
	DrawBar(FVector2D(X - 150.f, Y + FontSize * 1.8f), FVector2D(300.f, 12.f), Police->GetAttention() / Police->GetMaxAttention(),
		bChase ? FLinearColor(0.9f, 0.15f, 0.1f, 0.9f) : FLinearColor(1.f, 0.75f, 0.2f, 0.9f));
}

void AYosypHUD::DrawPhone()
{
	const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (!Orders || !Time)
	{
		return;
	}
	const TArray<FYosypOrder> Visible = Orders->GetVisibleOrders();
	const float LineHeight = FontSize * 1.6f;
	const float Width = 600.f;
	const FVector2D Origin(Canvas->ClipX - Width - 32.f, Canvas->ClipY * 0.2f);
	const float PanelHeight = LineHeight * (FMath::Max(1, Visible.Num()) + 1) + 24.f;
	DrawPanel(Origin - FVector2D(12.f, 12.f), FVector2D(Width + 24.f, PanelHeight));
	DrawLine(LOCTEXT("PhoneTitle", "Телефон: замовлення (Q - закрити)"), Origin, HighlightColor);
	DrawRecipeBook(Origin.Y + PanelHeight + 12.f);
	DrawBusinessPlan();

	if (Visible.Num() == 0)
	{
		DrawLine(LOCTEXT("NoOrders", "Поки ніхто не дзвонив."), Origin + FVector2D(0.f, LineHeight), TextColor);
		return;
	}

	const float Now = Time->GetHour();
	for (int32 Index = 0; Index < Visible.Num(); ++Index)
	{
		const FYosypOrder& Order = Visible[Index];
		const FYosypClientRow* Client = UYosypDataLibrary::FindClient(Order.ClientId);
		const FText Name = Client ? Client->DisplayName : FText::FromName(Order.ClientId);
		const FText Drink = UYosypDataLibrary::GetItemDisplayName(Order.Product);

		FText Status;
		FLinearColor Color = TextColor;
		switch (Order.State)
		{
		case EYosypOrderState::Completed:
			Status = LOCTEXT("Done", "виконано");
			Color = FLinearColor(0.4f, 0.9f, 0.4f);
			break;
		case EYosypOrderState::Failed:
			Status = LOCTEXT("Failed", "зірвано");
			Color = FLinearColor(0.55f, 0.55f, 0.55f);
			break;
		default:
			if (Now <= Order.DeadlineHour)
			{
				Status = FText::Format(LOCTEXT("Until", "до {0}"), FormatHour(Order.DeadlineHour));
			}
			else
			{
				Status = FText::Format(LOCTEXT("Late", "запізнюєшся! піде о {0}"), FormatHour(Order.ExpireHour));
				Color = FLinearColor(1.f, 0.45f, 0.35f);
			}
			break;
		}
		DrawLine(FText::Format(LOCTEXT("OrderLine", "{0}: {1} - {2}"), Name, Drink, Status),
			Origin + FVector2D(0.f, LineHeight * (Index + 1)), Color);
	}
}

void AYosypHUD::DrawRecipeBook(float Top)
{
	const UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this);
	if (!Book)
	{
		return;
	}
	const TArray<FName> All = UYosypDataLibrary::GetAllRecipeIds();
	const float LineHeight = FontSize * 1.6f;
	const float Width = 600.f;
	const FVector2D Origin(Canvas->ClipX - Width - 32.f, Top + 12.f);
	DrawPanel(Origin - FVector2D(12.f, 12.f), FVector2D(Width + 24.f, LineHeight * (All.Num() + 1) + 24.f));
	DrawLine(LOCTEXT("RecipeBookTitle", "Записник рецептів"), Origin, HighlightColor);
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		const FYosypRecipeRow* Recipe = UYosypDataLibrary::FindRecipe(All[Index]);
		const FVector2D Position = Origin + FVector2D(0.f, LineHeight * (Index + 1));
		if (!Recipe || !Book->IsKnown(All[Index]))
		{
			DrawLine(LOCTEXT("UnknownRecipe", "??? - ще не відкрито (експериментуй з чаном)"), Position, FLinearColor(0.5f, 0.5f, 0.5f));
			continue;
		}
		TArray<FString> Parts;
		for (const TPair<FName, int32>& Ingredient : Recipe->Ingredients)
		{
			Parts.Add(FString::Printf(TEXT("%s %d"), *UYosypDataLibrary::GetItemDisplayName(Ingredient.Key).ToString(), Ingredient.Value));
		}
		DrawLine(FText::Format(LOCTEXT("RecipeLine", "{0}: {1}"), UYosypDataLibrary::GetItemDisplayName(Recipe->Product),
			FText::FromString(FString::Join(Parts, TEXT(", ")))), Position, TextColor);
	}
}

void AYosypHUD::DrawDrinkEffects()
{
	// Над верхом голови клієнта, см.
	constexpr float HeadLabelLift = 25.f;
	const APawn* Pawn = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	for (TActorIterator<AYosypClient> It(GetWorld()); It; ++It)
	{
		const UYosypDrinkEffectComponent* Effect = It->GetDrinkEffect();
		const bool bEffect = Effect && Effect->IsPlaying();
		const FText Speech = It->GetSpeech();
		if ((!bEffect && Speech.IsEmpty()) || FVector::Dist(It->GetActorLocation(), Pawn->GetActorLocation()) > 3000.f)
		{
			continue;
		}
		// Одразу над головою (справжній зріст клієнта + трохи), а не на метр вище: так напис у полі зору поруч з клієнтом.
		const float Head = Effect ? Effect->GetHeadHeight() : 180.f;
		const FVector Screen = Project(It->GetActorLocation() + FVector(0.f, 0.f, Head + HeadLabelLift));
		if (Screen.Z > 0.f)
		{
			if (bEffect)
			{
				DrawLine(Effect->GetLabel(), FVector2D(Screen.X, Screen.Y), FLinearColor(1.f, 0.85f, 0.2f), true, FontSize + 4);
			}
			if (!Speech.IsEmpty())
			{
				// Репліка клієнта («Фух, щось мені вчунок поганенько стало…», хропіння) — під підписом ефекту.
				DrawLine(Speech, FVector2D(Screen.X, Screen.Y + FontSize + 10.f), FLinearColor(0.85f, 0.9f, 1.f), true, FontSize);
			}
		}
	}
}

void AYosypHUD::DrawCombatFeedback()
{
	const APawn* Pawn = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	const float Now = GetWorld()->GetTimeSeconds();

	if (const UYosypCombatFeedbackSubsystem* Feedback = UYosypCombatFeedbackSubsystem::Get(this))
	{
		for (const FYosypCombatLabel& Label : Feedback->GetLabels())
		{
			const AActor* Target = Label.Target.Get();
			if (!Target)
			{
				continue;
			}
			// Підпис спливає вгору й тане.
			const float Age = (Now - Label.StartTime) / UYosypCombatFeedbackSubsystem::LabelSeconds;
			const FVector Screen = Project(Target->GetActorLocation() + FVector(0.f, 0.f, 100.f + 60.f * Age));
			if (Screen.Z > 0.f)
			{
				// Ціль поруч — голова вилазить за верх екрана; підпис тримаємо під банером погоні.
				FLinearColor Color = Label.Color;
				Color.A = 1.f - FMath::Square(FMath::Clamp(Age, 0.f, 1.f));
				DrawLine(Label.Text, FVector2D(Screen.X, FMath::Max(Screen.Y, Canvas->ClipY * 0.14f)), Color, true, FontSize + 8);
			}
		}
	}

	const UYosypHandsComponent* Hands = Pawn ? Pawn->FindComponentByClass<UYosypHandsComponent>() : nullptr;
	// Удар без моделі рук: біла дуга-розмах справа наліво через приціл.
	const float Swing = Hands ? Hands->GetSwingAlpha() : 0.f;
	if (Swing > 0.01f)
	{
		const FVector2D ArcCenter(Canvas->ClipX * 0.62f, Canvas->ClipY * 1.15f);
		const float Radius = Canvas->ClipY * 0.68f;
		const float Head = 1.f - Swing;  // дуга «пролітає»: голова біжить уперед, хвіст тане
		constexpr int32 Segments = 24;
		for (int32 I = 0; I < Segments; ++I)
		{
			const float T0 = float(I) / Segments;
			const float T1 = float(I + 1) / Segments;
			if (T1 > FMath::Min(1.f, Head * 2.f + 0.35f))
			{
				break;
			}
			const auto Point = [&](float T)
			{
				const float Angle = FMath::DegreesToRadians(-30.f - 85.f * T);
				return ArcCenter + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius;
			};
			FCanvasLineItem Line(Point(T0), Point(T1));
			Line.LineThickness = 2.f + 10.f * FMath::Sin(PI * T1);
			Line.SetColor(FLinearColor(1.f, 0.97f, 0.9f, Swing * 0.85f * FMath::Sin(PI * T1)));
			Line.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Line);
		}
	}

	// Влучання: червоний хрестик довкола прицілу.
	const float Marker = Hands ? Hands->GetHitMarkerAlpha() : 0.f;
	if (Marker > 0.01f)
	{
		const FVector2D C(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
		for (const FVector2D Dir : {FVector2D(1.f, 1.f), FVector2D(-1.f, 1.f), FVector2D(1.f, -1.f), FVector2D(-1.f, -1.f)})
		{
			FCanvasLineItem Line(C + Dir * 7.f, C + Dir * 17.f);
			Line.LineThickness = 3.f;
			Line.SetColor(FLinearColor(0.95f, 0.1f, 0.05f, Marker));
			Line.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Line);
		}
	}

	// Хрінівкою чхнули в обличчя: блакитна пелена й великі краплі, що стікають екраном.
	const float Tears = Hands ? Hands->GetTearsAlpha() : 0.f;
	if (Tears > 0.01f)
	{
		const float W = Canvas->ClipX;
		const float H = Canvas->ClipY;
		FCanvasTileItem Wash(FVector2D::ZeroVector, FVector2D(W, H), FLinearColor(0.55f, 0.75f, 1.f, 0.16f * Tears));
		Wash.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Wash);
		auto Hash = [](float Value) { return FMath::Frac(FMath::Sin(Value) * 43758.5453f); };
		for (int32 Index = 0; Index < 22; ++Index)
		{
			const float Seed = 1.f + Index * 12.9898f;
			const float Radius = FMath::Min(W, H) * (0.012f + 0.024f * Hash(Seed * 3.1f));
			const float X = W * Hash(Seed);
			const float Y = (H + Radius * 8.f) * FMath::Frac(Hash(Seed * 2.3f) + Now * (0.04f + 0.10f * Hash(Seed * 1.7f))) - Radius * 2.f;
			FCanvasTileItem Trail(FVector2D(X - Radius * 0.3f, Y - Radius * 5.f), FVector2D(Radius * 0.6f, Radius * 5.f),
				FLinearColor(0.75f, 0.88f, 1.f, 0.16f * Tears));
			Trail.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Trail);
			FCanvasNGonItem Drop(FVector2D(X, Y), FVector2D(Radius, Radius * 1.15f), 16, FLinearColor(0.78f, 0.9f, 1.f, 0.35f * Tears));
			Drop.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Drop);
			FCanvasNGonItem Glint(FVector2D(X - Radius * 0.35f, Y - Radius * 0.4f), FVector2D(Radius * 0.25f, Radius * 0.25f), 8,
				FLinearColor(1.f, 1.f, 1.f, 0.55f * Tears));
			Glint.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Glint);
		}
	}

	const float Alpha = Hands ? Hands->GetHurtAlpha() : 0.f;
	if (Alpha <= 0.01f)
	{
		return;
	}
	// Червона віньєтка: смуги від країв екрана до центру, що слабшають.
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const int32 Steps = 48;
	const float Depth = FMath::Min(W, H) * 0.22f;
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const float Inset = Depth * Step / Steps;
		const float Thick = Depth / Steps;
		const FLinearColor Color(0.75f, 0.f, 0.f, Alpha * 0.5f * FMath::Square(1.f - float(Step) / Steps));
		auto Tile = [this, &Color](float X, float Y, float TileW, float TileH)
		{
			FCanvasTileItem Item(FVector2D(X, Y), FVector2D(TileW, TileH), Color);
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
		};
		Tile(Inset, Inset, W - 2.f * Inset, Thick);
		Tile(Inset, H - Inset - Thick, W - 2.f * Inset, Thick);
		Tile(Inset, Inset + Thick, Thick, H - 2.f * (Inset + Thick));
		Tile(W - Inset - Thick, Inset + Thick, Thick, H - 2.f * (Inset + Thick));
	}
}

void AYosypHUD::DrawRecipeDiscovered()
{
	const UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this);
	const FYosypRecipeRow* Recipe = Book ? UYosypDataLibrary::FindRecipe(Book->GetLastDiscovered()) : nullptr;
	if (!Recipe || GetWorld()->GetTimeSeconds() - Book->GetLastDiscoveredTime() > 5.f)
	{
		return;
	}
	DrawLine(FText::Format(LOCTEXT("RecipeDiscovered", "Новий рецепт: {0}! Записано в телефон."), UYosypDataLibrary::GetItemDisplayName(Recipe->Product)),
		FVector2D(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.22f), FLinearColor(0.4f, 0.9f, 0.4f), true, FontSize + 4);
}

void AYosypHUD::DrawOrderNotification()
{
	const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	float ReceivedAt = 0.f;
	const FYosypOrder* Order = Orders ? Orders->GetLastReceived(ReceivedAt) : nullptr;
	if (!Order || GetWorld()->GetTimeSeconds() - ReceivedAt > 6.f)
	{
		return;
	}
	const FYosypClientRow* Client = UYosypDataLibrary::FindClient(Order->ClientId);
	const FText Name = Client ? Client->DisplayName : FText::FromName(Order->ClientId);
	DrawLine(FText::Format(LOCTEXT("NewOrder", "Дзвінок! {0} замовляє: {1}   [Q] - телефон"), Name,
		UYosypDataLibrary::GetItemDisplayName(Order->Product)), FVector2D(Canvas->ClipX * 0.5f, 32.f), HighlightColor, true, FontSize + 2);
}

void AYosypHUD::DrawBargain(const AYosypCharacter& Character)
{
	const UYosypBargainComponent* Bargain = Character.GetBargain();
	if (!Bargain)
	{
		return;
	}
	const float LineHeight = FontSize * 1.7f;

	if (!Bargain->IsOpen())
	{
		float Age = 0.f;
		const FText Reply = Bargain->GetLastReply(Age);
		if (Age < 4.f && !Reply.IsEmpty())
		{
			DrawLine(Reply, FVector2D(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.68f), HighlightColor, true);
		}
		return;
	}

	const AYosypClient* Client = Bargain->GetClient();
	const FYosypBargainOffer& Offer = Bargain->GetOffer();
	const FText Drink = UYosypDataLibrary::GetStackDisplayName(Bargain->GetProduct(), Bargain->GetQuality());
	const float Width = 560.f;
	const FVector2D Origin(Canvas->ClipX * 0.5f - Width * 0.5f, Canvas->ClipY * 0.6f);
	const int32 Lines = Bargain->IsWrongDrink() ? 6 : 5;
	DrawPanel(Origin - FVector2D(12.f, 12.f), FVector2D(Width + 24.f, LineHeight * Lines + 24.f));

	float Y = Origin.Y;
	DrawLine(FText::Format(LOCTEXT("BargainTitle", "{0}: «Ну, і скільки за {1}?»"), Client ? Client->GetClientName() : FText::GetEmpty(), Drink),
		FVector2D(Origin.X, Y), HighlightColor);
	Y += LineHeight;
	if (Bargain->IsWrongDrink())
	{
		DrawLine(FText::Format(LOCTEXT("WrongWarn", "Він замовляв {0} - репутація впаде!"), UYosypDataLibrary::GetItemDisplayName(Bargain->GetOrderedProduct())),
			FVector2D(Origin.X, Y), FLinearColor(1.f, 0.45f, 0.35f));
		Y += LineHeight;
	}
	DrawLine(FText::Format(LOCTEXT("OptNeighborly", "[1] «Для вас - по-сусідськи»: {0} грн"), Offer.NeighborlyPrice), FVector2D(Origin.X, Y), TextColor);
	Y += LineHeight;
	DrawLine(FText::Format(LOCTEXT("OptFair", "[2] «Ціна як у всіх»: {0} грн"), Offer.FairPrice), FVector2D(Origin.X, Y), TextColor);
	Y += LineHeight;
	DrawLine(Offer.CanBeGreedy()
		? FText::Format(LOCTEXT("OptGreedy", "[3] «Це ж елітна!»: {0} грн (може відмовитись)"), Offer.GreedyPrice)
		: LOCTEXT("OptGreedyNo", "[3] - більше в нього грошей нема"),
		FVector2D(Origin.X, Y), Offer.CanBeGreedy() ? TextColor : FLinearColor(0.5f, 0.5f, 0.5f));
	Y += LineHeight;
	DrawLine(LOCTEXT("BargainLeave", "[E] - піти без угоди"), FVector2D(Origin.X, Y), FLinearColor(0.7f, 0.7f, 0.7f));
}

void AYosypHUD::DrawInteractionPrompt(const AYosypCharacter& Character, const FVector2D& Center)
{
	const UYosypPlacementComponent* Placement = Character.GetPlacement();
	if (Placement && Placement->IsPlacing())
	{
		DrawLine(Placement->GetPrompt(), Center + FVector2D(0.f, 24.f),
			Placement->IsPlacementValid() ? TextColor : FLinearColor(1.f, 0.45f, 0.35f), /*bCentered*/ true);
		return;
	}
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
	const FVector2D Origin(32.f, LeftPanelTop());
	const FVector2D PanelSize(380.f, LineHeight * (Inventory->GetNumSlots() + 1) + 24.f);

	FCanvasTileItem Panel(Origin - FVector2D(12.f, 12.f), PanelSize, FLinearColor(0.f, 0.f, 0.f, 0.55f));
	Panel.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Panel);

	DrawLine(LOCTEXT("InventoryTitle", "Інвентар (Tab - закрити)"), Origin, HighlightColor);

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
			UYosypTimeSubsystem::GetPeriodName(Time->GetPeriod())), FVector2D(32.f, StatsRowY(0)), TextColor);
	}
}

float AYosypHUD::LeftPanelTop() const
{
	return FMath::Max(Canvas->ClipY * 0.25f, StatsRowY(4) + 24.f);
}

void AYosypHUD::DrawCurrentGoal()
{
	const UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this);
	if (!Goals || UYosypPrologueSubsystem::IsRunning(this))
	{
		return;
	}
	const FName Current = Goals->GetCurrentGoal();
	const FYosypGoalRow* Row = UYosypGoalsSubsystem::FindGoal(Current);
	const FVector2D Position(32.f, StatsRowY(1));
	if (!Row)
	{
		if (Goals->GetCompletedCount() > 0)
		{
			DrawLine(LOCTEXT("PlanDone", "Бізнес-план виконано. Йосип живе як люди."), Position, HighlightColor);
		}
		return;
	}
	FText Text = Row->Text;
	if (Row->Type == EYosypGoalType::Money || Row->Type == EYosypGoalType::Reputation || Row->Type == EYosypGoalType::KnownRecipes)
	{
		Text = FText::Format(LOCTEXT("GoalProgress", "{0} ({1}/{2})"), Text, FMath::Min(Goals->GetProgress(Current), Row->Target), Row->Target);
	}
	DrawLine(FText::Format(LOCTEXT("GoalLine", "Ціль: {0}"), Text), Position, HighlightColor);
}

void AYosypHUD::DrawGoalCompleted()
{
	const UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this);
	const FYosypGoalRow* Row = Goals ? UYosypGoalsSubsystem::FindGoal(Goals->GetLastCompleted()) : nullptr;
	if (!Row || GetWorld()->GetTimeSeconds() - Goals->GetLastCompletedTime() > UYosypDataLibrary::GetBalanceValue(TEXT("GoalJokeSeconds"), 6.f))
	{
		return;
	}
	const float X = Canvas->ClipX * 0.5f;
	const float Y = Canvas->ClipY * 0.22f;
	DrawPanel(FVector2D(X - 420.f, Y - 12.f), FVector2D(840.f, FontSize * 5.f));
	DrawLine(FText::Format(LOCTEXT("GoalDone", "Ціль виконано: {0}"), Row->Text), FVector2D(X, Y), HighlightColor, true);
	DrawWrapped(Row->Joke, FVector2D(X, Y + FontSize * 1.8f), TextColor, 80, true);
}

void AYosypHUD::DrawBusinessPlan()
{
	const UYosypGoalsSubsystem* Goals = UYosypGoalsSubsystem::Get(this);
	if (!Goals)
	{
		return;
	}
	const TArray<FName> Ids = Goals->GetGoalIds();
	const float LineHeight = FontSize * 1.6f;
	const FVector2D Origin(32.f, LeftPanelTop());
	DrawPanel(Origin - FVector2D(12.f, 12.f), FVector2D(540.f, LineHeight * (Ids.Num() + 1) + 24.f));
	DrawLine(LOCTEXT("PlanTitle", "Бізнес-план Йосипа"), Origin, HighlightColor);
	const FName Current = Goals->GetCurrentGoal();
	for (int32 Index = 0; Index < Ids.Num(); ++Index)
	{
		const FYosypGoalRow* Row = UYosypGoalsSubsystem::FindGoal(Ids[Index]);
		const bool bDone = Goals->IsCompleted(Ids[Index]);
		const FText Mark = bDone ? LOCTEXT("PlanDoneMark", "[x]") : Ids[Index] == Current ? LOCTEXT("PlanNowMark", "[>]") : LOCTEXT("PlanTodoMark", "[ ]");
		DrawLine(FText::Format(LOCTEXT("PlanRow", "{0} {1}"), Mark, Row ? Row->Text : FText::FromName(Ids[Index])),
			Origin + FVector2D(0.f, LineHeight * (Index + 1)),
			bDone ? FLinearColor(0.5f, 0.7f, 0.5f) : Ids[Index] == Current ? TextColor : FLinearColor(0.55f, 0.55f, 0.55f));
	}
}

void AYosypHUD::DrawPauseMenu(const AYosypCharacter& Character)
{
	FCanvasTileItem Backdrop(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY), FLinearColor(0.f, 0.f, 0.f, 0.75f));
	Backdrop.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Backdrop);

	const float X = Canvas->ClipX * 0.5f;
	float Y = Canvas->ClipY * 0.3f;
	const float Step = FontSize * 2.f;
	DrawLine(LOCTEXT("PauseTitle", "Пауза"), FVector2D(X, Y), HighlightColor, true, FontSize + 10);
	Y += Step * 1.5f;
	if (const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		DrawLine(FText::Format(LOCTEXT("PauseDay", "День {0}, {1}"), Time->GetDay(), Time->GetClockText()), FVector2D(X, Y), TextColor, true);
		Y += Step * 1.5f;
	}
	const UYosypSaveSubsystem* Save = UYosypSaveSubsystem::Get(this);
	DrawLine(LOCTEXT("PauseResume", "[Esc / P]  Продовжити"), FVector2D(X, Y), TextColor, true);
	Y += Step;
	DrawLine(LOCTEXT("PauseSave", "[1]  Зберегти"), FVector2D(X, Y), TextColor, true);
	Y += Step;
	DrawLine(LOCTEXT("PauseLoad", "[2]  Завантажити останнє збереження"), FVector2D(X, Y),
		Save && Save->HasSave() ? TextColor : FLinearColor(0.5f, 0.5f, 0.5f), true);
	Y += Step;
	DrawLine(LOCTEXT("PauseNew", "[3]  Нова гра"), FVector2D(X, Y),
		Character.IsNewGamePending() ? FLinearColor(1.f, 0.45f, 0.35f) : TextColor, true);
	Y += Step;
	DrawLine(LOCTEXT("PauseQuit", "[4]  Зберегти й вийти"), FVector2D(X, Y), TextColor, true);
	Y += Step;
	if (UYosypPrologueSubsystem::IsRunning(this))
	{
		DrawLine(LOCTEXT("PauseSkipPrologue", "[5]  Пропустити навчання"), FVector2D(X, Y), TextColor, true);
		Y += Step;
	}
	Y += Step * 0.5f;
	if (!Character.GetPauseMenuMessage().IsEmpty())
	{
		DrawLine(Character.GetPauseMenuMessage(), FVector2D(X, Y), HighlightColor, true);
		Y += Step;
	}
	DrawLine(LOCTEXT("PauseAutosave", "Гра зберігається сама на початку кожного дня."), FVector2D(X, Y), FLinearColor(0.6f, 0.6f, 0.6f), true);
}

float AYosypHUD::DrawWrapped(const FText& Text, FVector2D Position, const FLinearColor& Color, int32 MaxChars, bool bCentered)
{
	TArray<FString> Words;
	Text.ToString().ParseIntoArray(Words, TEXT(" "));
	TArray<FString> Lines;
	FString Line;
	for (const FString& Word : Words)
	{
		if (!Line.IsEmpty() && Line.Len() + 1 + Word.Len() > MaxChars)
		{
			Lines.Add(Line);
			Line.Reset();
		}
		Line += Line.IsEmpty() ? Word : TEXT(" ") + Word;
	}
	if (!Line.IsEmpty())
	{
		Lines.Add(Line);
	}
	const float LineHeight = FontSize * 1.5f;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		DrawLine(FText::FromString(Lines[Index]), Position + FVector2D(0.f, Index * LineHeight), Color, bCentered);
	}
	return Lines.Num() * LineHeight;
}

void AYosypHUD::DrawPrologueIntro()
{
	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	// Живі кадри (AYosypPrologueCutscene) у кіношних смугах, текст — субтитрами в нижній смузі.
	const float Bar = Canvas->ClipY * 0.2f;
	FCanvasTileItem TopBar(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY * 0.09f), FLinearColor::Black);
	Canvas->DrawItem(TopBar);
	FCanvasTileItem BottomBar(FVector2D(0.f, Canvas->ClipY - Bar), FVector2D(Canvas->ClipX, Bar), FLinearColor::Black);
	Canvas->DrawItem(BottomBar);
	const float X = Canvas->ClipX * 0.5f;
	float Y = Canvas->ClipY - Bar + FontSize;
	Y += DrawWrapped(Prologue->GetIntroCard(), FVector2D(X, Y), TextColor, 60, true);
	Y += FontSize * 2.f;
	DrawLine(FText::Format(LOCTEXT("IntroNext", "[E] далі   ({0}/{1})"), Prologue->GetIntroCardIndex() + 1, Prologue->GetIntroCardCount()),
		FVector2D(X, Y), HighlightColor, true);
	DrawLine(LOCTEXT("IntroSkip", "[Esc / P] меню - там навчання можна пропустити"),
		FVector2D(X, Canvas->ClipY - FontSize * 3.f), FLinearColor(0.5f, 0.5f, 0.5f), true);
}

void AYosypHUD::DrawPrologueObjective(const AYosypCharacter& Character)
{
	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	FText Objective = Prologue->GetObjective();
	if (Objective.IsEmpty())
	{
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
	const float Width = FMath::Min(Canvas->ClipX - 40.f, 900.f);
	const FVector2D Origin((Canvas->ClipX - Width) * 0.5f, 70.f);
	DrawPanel(Origin, FVector2D(Width, FontSize * 5.5f));
	DrawLine(LOCTEXT("ObjectiveTitle", "Навчання"), Origin + FVector2D(Width * 0.5f, 8.f), HighlightColor, true);
	DrawWrapped(Objective, Origin + FVector2D(Width * 0.5f, 8.f + FontSize * 1.6f), TextColor, 80, true);
	const FText Message = Prologue->GetMessage();
	if (!Message.IsEmpty())
	{
		DrawLine(Message, FVector2D(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.36f), HighlightColor, true);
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
	FText How;
	switch (Summary.Reason)
	{
	case EYosypDayEndReason::PassedOut: How = LOCTEXT("PassedOut", "О другій ночі Йосип заснув просто там, де стояв."); break;
	case EYosypDayEndReason::Arrested:  How = LOCTEXT("Arrested", "Йосипа затримала поліція. Ніч у відділку, зранку відпустили."); break;
	case EYosypDayEndReason::Hospital:  How = LOCTEXT("Hospital", "Йосипа побили. Ніч у лікарні, зранку виписали."); break;
	default:                            How = LOCTEXT("Slept", "Йосип ліг спати у своєму ліжку."); break;
	}
	DrawLine(How, FVector2D(X, Y), TextColor, true);
	if (Summary.MoneyLost > 0 || Summary.GoodsConfiscated > 0)
	{
		Y += Step;
		DrawLine(Summary.GoodsConfiscated > 0
			? FText::Format(LOCTEXT("LostBoth", "Забрали {0} грн і {1} пляшок товару."), FText::AsNumber(Summary.MoneyLost), Summary.GoodsConfiscated)
			: FText::Format(LOCTEXT("LostMoney", "Забрали {0} грн."), FText::AsNumber(Summary.MoneyLost)),
			FVector2D(X, Y), FLinearColor(1.f, 0.45f, 0.35f), true);
	}
	Y += Step * 1.5f;
	DrawLine(FText::Format(LOCTEXT("Earned", "Зароблено: {0} грн"), FText::AsNumber(Summary.Earned)), FVector2D(X, Y), TextColor, true);
	Y += Step;
	DrawLine(FText::Format(LOCTEXT("Spent", "Витрачено: {0} грн"), FText::AsNumber(Summary.Spent)), FVector2D(X, Y), TextColor, true);
	Y += Step;
	DrawLine(FText::Format(LOCTEXT("Total", "У кишені: {0} грн"), FText::AsNumber(Summary.Money)), FVector2D(X, Y), TextColor, true);
	Y += Step * 1.5f;
	DrawLine(FText::Format(LOCTEXT("SummaryOrders", "Замовлення: виконано {0}, зірвано {1}"), Summary.OrdersCompleted, Summary.OrdersFailed),
		FVector2D(X, Y), TextColor, true);
	Y += Step;
	DrawLine(FText::Format(LOCTEXT("SummaryRep", "Репутація: {0} ({1})"), Summary.Reputation,
		FText::FromString(FString::Printf(TEXT("%+d"), Summary.ReputationDelta))), FVector2D(X, Y), TextColor, true);
	Y += Step * 2.f;
	DrawLine(LOCTEXT("Continue", "[E] - новий день"), FVector2D(X, Y), HighlightColor, true);
}

#undef LOCTEXT_NAMESPACE
