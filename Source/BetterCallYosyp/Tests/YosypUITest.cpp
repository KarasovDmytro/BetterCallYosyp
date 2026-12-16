// Автотест нового інтерфейсу (UMG «смт-ретро»): віджет створюється, телефон гортається, пауза дає курсор,
// перемикач yosyp.HUD повертає старий HUD. Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Player/YosypCharacter.h"
#include "UI/YosypGameWidget.h"
#include "UI/YosypHUD.h"

namespace YosypUITest
{
	UWorld* GetUITestWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypUITest, "BetterCallYosyp.UI.RetroWidget",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypUITest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypUITest::GetUITestWorld();
	APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	AYosypHUD* HUD = PC ? PC->GetHUD<AYosypHUD>() : nullptr;
	AYosypCharacter* Player = PC ? Cast<AYosypCharacter>(PC->GetPawn()) : nullptr;
	if (!TestNotNull(TEXT("HUD"), HUD) || !TestNotNull(TEXT("Player"), Player))
	{
		return false;
	}
	UYosypGameWidget* Widget = HUD->GetGameWidget();
	if (!TestNotNull(TEXT("Retro widget created"), Widget))
	{
		return false;
	}
	IConsoleVariable* HudVar = IConsoleManager::Get().FindConsoleVariable(TEXT("yosyp.HUD"));
	if (!TestNotNull(TEXT("yosyp.HUD cvar"), HudVar))
	{
		return false;
	}
	HudVar->Set(1, ECVF_SetByConsole);
	TestTrue(TEXT("Retro UI by default"), AYosypHUD::IsRetroUI());

	// Телефон: Q гортає замовлення → рецепти → план → сховати.
	Widget->Refresh();
	TestFalse(TEXT("Phone hidden at start"), Widget->IsPhoneShown());
	HUD->TogglePhone();
	Widget->Refresh();
	TestTrue(TEXT("Phone shown"), Widget->IsPhoneShown());
	TestTrue(TEXT("Orders page"), Widget->GetPhoneTitle().ToString().Contains(TEXT("ЗАМОВЛЕННЯ")));
	HUD->TogglePhone();
	Widget->Refresh();
	TestTrue(TEXT("Recipes page"), Widget->GetPhoneTitle().ToString().Contains(TEXT("РЕЦЕПТИ")));
	HUD->TogglePhone();
	Widget->Refresh();
	TestTrue(TEXT("Plan page"), Widget->GetPhoneTitle().ToString().Contains(TEXT("ПЛАН")));
	HUD->TogglePhone();
	Widget->Refresh();
	TestFalse(TEXT("Phone hidden after last page"), Widget->IsPhoneShown());
	// Торба й телефон не накладаються.
	HUD->TogglePhone();
	HUD->ToggleInventoryList();
	TestEqual(TEXT("Inventory closes the phone"), HUD->GetPhonePage(), 0);
	HUD->ToggleInventoryList();

	// Пауза — меню з кнопками й курсор.
	Player->TogglePauseMenu();
	Widget->Refresh();
	TestTrue(TEXT("Pause menu shown"), Widget->IsPauseShown());
	TestTrue(TEXT("Cursor in pause"), Widget->WantsCursor());
	Player->TogglePauseMenu();
	Widget->Refresh();
	TestFalse(TEXT("Pause menu hidden"), Widget->IsPauseShown());
	TestFalse(TEXT("No cursor in play"), Widget->WantsCursor());

	// Старий HUD для порівняння.
	HudVar->Set(0, ECVF_SetByConsole);
	TestFalse(TEXT("Classic HUD"), AYosypHUD::IsRetroUI());
	Player->TogglePauseMenu();
	Widget->Refresh();
	TestFalse(TEXT("No retro cursor in classic HUD"), Widget->WantsCursor());
	Player->TogglePauseMenu();
	HudVar->Set(1, ECVF_SetByConsole);
	Widget->Refresh();
	return true;
}

#endif
