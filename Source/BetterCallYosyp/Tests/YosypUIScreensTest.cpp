// Знімки екрана нового інтерфейсу для порівняння (scripts/ui-screens.sh). Без рендера (run-tests.sh, -nullrhi) нічого не робить.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "EngineUtils.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Player/YosypCharacter.h"
#include "Production/YosypFermenter.h"
#include "Production/YosypRecipeBookSubsystem.h"
#include "Production/YosypStill.h"
#include "Player/YosypHandsComponent.h"
#include "Player/YosypHealthComponent.h"
#include "Police/YosypPolice.h"
#include "Engine/StaticMesh.h"
#include "World/YosypBed.h"
#include "World/YosypItemPickup.h"
#include "Tests/AutomationCommon.h"
#include "UI/YosypHUD.h"
#include "UnrealClient.h"
#include "World/YosypPrologueSubsystem.h"
#include "World/YosypTimeSubsystem.h"

namespace YosypUIScreens
{
	UWorld* GetScreensWorld()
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

	APlayerController* PC() { UWorld* World = GetScreensWorld(); return World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr; }
	AYosypCharacter* Yosyp() { APlayerController* Controller = PC(); return Controller ? Cast<AYosypCharacter>(Controller->GetPawn()) : nullptr; }
	AYosypHUD* HUD() { APlayerController* Controller = PC(); return Controller ? Controller->GetHUD<AYosypHUD>() : nullptr; }

	void Shot(const TCHAR* Name)
	{
		const FString Path = FPaths::ProjectSavedDir() / TEXT("Screenshots/YosypUI") / FString(Name) + TEXT(".png");
		FScreenshotRequest::RequestScreenshot(Path, /*bShowUI*/ true, /*bAddUniqueSuffix*/ false);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypUIScreensTest, "BetterCallYosyp.Screens.Retro",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypUIScreensTest::RunTest(const FString& Parameters)
{
	using namespace YosypUIScreens;
	if (!FApp::CanEverRender() || !Yosyp() || !HUD())
	{
		return true; // немає рендера — знімати нічого
	}
	auto Step = [this](TFunction<void()> Action, const TCHAR* ShotName)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Action]() { Action(); return true; }));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([ShotName]() { Shot(ShotName); return true; }));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	};

	Step([]
	{
		IConsoleManager::Get().FindConsoleVariable(TEXT("yosyp.HUD"))->Set(1, ECVF_SetByConsole);
		UYosypPrologueSubsystem::Get(GetScreensWorld())->Begin();
	}, TEXT("01_prologue_intro"));
	Step([]
	{
		UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(GetScreensWorld());
		for (int32 Index = 0; Index < 6 && Prologue->IsShowingIntro(); ++Index) { Prologue->AdvanceIntro(); }
	}, TEXT("02_prologue_objective"));
	Step([]
	{
		// Повідомлення навчання (жовте) має стояти під запискою, а не ховатися за нею.
		UYosypPrologueSubsystem::Get(GetScreensWorld())->ShowMessage(
			NSLOCTEXT("YosypUIScreens", "ScrapedShot", "Йосип нашкріб зі стіни щось живе. Хай буде дріжджами."));
	}, TEXT("02b_prologue_message"));
	Step([]
	{
		UWorld* World = GetScreensWorld();
		UYosypPrologueSubsystem::Get(World)->Skip();
		UYosypTimeSubsystem::Get(World)->SetHour(9.5f);
		AYosypCharacter* Player = Yosyp();
		Player->GetWallet()->AddMoney(892 - Player->GetWallet()->GetMoney());
		Player->GetInventory()->Clear();
		Player->GetInventory()->AddItem(TEXT("Samohon"), 3, 4);
		Player->GetInventory()->AddItem(TEXT("Sugar"), 2);
		Player->GetInventory()->AddItem(TEXT("Yeast"), 1);
		Player->GetInventory()->AddItem(TEXT("EmptyBottle"), 5);
		Player->GetInventory()->SelectSlot(0);
		if (UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(World)) { Book->Discover(TEXT("Pertsivka")); }
		UYosypOrderSubsystem::Get(World)->GenerateForDay(true);
	}, TEXT("03_world"));
	Step([] { HUD()->TogglePhone(); }, TEXT("04_phone_orders"));
	Step([] { HUD()->TogglePhone(); }, TEXT("05_phone_recipes"));
	Step([] { HUD()->TogglePhone(); }, TEXT("06_phone_plan"));
	Step([] { HUD()->TogglePhone(); HUD()->ToggleInventoryList(); }, TEXT("07_inventory"));
	Step([]
	{
		HUD()->ToggleInventoryList();
		AYosypCharacter* Player = Yosyp();
		for (TActorIterator<AYosypClient> It(GetScreensWorld()); It; ++It)
		{
			if (!It->IsPresent())
			{
				continue;
			}
			// Торг закривається, якщо відійти, тож стаємо поруч із клієнтом і дивимося на нього.
			const FVector Spot = It->GetActorLocation() + It->GetActorForwardVector() * 160.f + FVector(0.f, 0.f, 90.f);
			Player->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
			const FRotator Look = (It->GetActorLocation() + FVector(0.f, 0.f, 150.f) - Spot).Rotation();
			Player->GetController()->SetControlRotation(Look);
			if (Player->GetBargain()->StartBargain(*It))
			{
				break;
			}
		}
	}, TEXT("08_bargain"));
	Step([] { Yosyp()->GetBargain()->Cancel(); Yosyp()->TogglePauseMenu(); }, TEXT("09_pause"));
	Step([] { Yosyp()->ChoosePauseOption(6); }, TEXT("09b_pause_settings"));
	Step([]
	{
		Yosyp()->TogglePauseMenu(); // з налаштувань — назад до меню
		Yosyp()->TogglePauseMenu();
		UYosypTimeSubsystem::Get(GetScreensWorld())->EndDay(EYosypDayEndReason::Arrested, 120, 2);
	}, TEXT("10_day_summary"));
	Step([]
	{
		UYosypTimeSubsystem::Get(GetScreensWorld())->StartNextDay();
		IConsoleManager::Get().FindConsoleVariable(TEXT("yosyp.HUD"))->Set(0, ECVF_SetByConsole);
		HUD()->TogglePhone();
	}, TEXT("11_classic_for_comparison"));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]
	{
		IConsoleManager::Get().FindConsoleVariable(TEXT("yosyp.HUD"))->Set(1, ECVF_SetByConsole);
		for (int32 Guard = 0; Guard < 4 && HUD()->GetPhonePage() != 0; ++Guard)
		{
			HUD()->TogglePhone();
		}
		return true;
	}));
	// Моделі з Art/Models: обладнання в ряд, предмети ближче. Дивимося туди, де найбільше вільного місця.
	static FVector Floor, Forward, Right;
	Step([]
	{
		UWorld* World = GetScreensWorld();
		AYosypCharacter* Player = Yosyp();
		UYosypTimeSubsystem::Get(World)->SetHour(13.f);
		if (TActorIterator<APlayerStart> Start(World); Start)
		{
			Player->SetActorLocation(Start->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
		const FVector Eye = Player->GetActorLocation() + FVector(0.f, 0.f, 60.f);
		FHitResult Hit;
		World->LineTraceSingleByChannel(Hit, Eye, Eye - FVector(0.f, 0.f, 500.f), ECC_Visibility, FCollisionQueryParams(NAME_None, false, Player));
		Floor = Hit.bBlockingHit ? Hit.ImpactPoint : Player->GetActorLocation() - FVector(0.f, 0.f, 90.f);
		float BestYaw = 0.f, BestFree = -1.f;
		for (int32 Index = 0; Index < 16; ++Index)
		{
			const float Yaw = Index * 22.5f;
			const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
			const bool bBlocked = World->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 900.f, ECC_Visibility, FCollisionQueryParams(NAME_None, false, Player));
			const float Free = bBlocked ? Hit.Distance : 900.f;
			if (Free > BestFree)
			{
				BestFree = Free;
				BestYaw = Yaw;
			}
		}
		Forward = FRotator(0.f, BestYaw, 0.f).Vector();
		Right = FRotator(0.f, BestYaw + 90.f, 0.f).Vector();
		const TCHAR* Equipment[] = {TEXT("FermenterWood"), TEXT("FermenterPlastic"), TEXT("FermenterSteel"), TEXT("StillRusty"), TEXT("StillCopper"), TEXT("StillColumn")};
		for (int32 Index = 0; Index < 6; ++Index)
		{
			const FVector At = Floor + Forward * 520.f + Right * ((Index - 2.5f) * 125.f);
			const FTransform Transform(FRotator(0.f, BestYaw + 180.f, 0.f), At);
			AYosypEquipmentBase* Actor = Index < 3
				? static_cast<AYosypEquipmentBase*>(World->SpawnActorDeferred<AYosypFermenter>(AYosypFermenter::StaticClass(), Transform))
				: static_cast<AYosypEquipmentBase*>(World->SpawnActorDeferred<AYosypStill>(AYosypStill::StaticClass(), Transform));
			Actor->SetEquipmentId(Equipment[Index]);
			Actor->FinishSpawning(Transform);
		}
		const TCHAR* Items[] = {TEXT("Sugar"), TEXT("Yeast"), TEXT("EmptyBottle"), TEXT("Samohon"), TEXT("Pertsivka"), TEXT("VodkaWithSalo"),
			TEXT("HoneyPepper"), TEXT("Khrinivka"), TEXT("Coil"), TEXT("Pillow"), TEXT("FermenterPlastic"), TEXT("StillCopper"),
			TEXT("Potato"), TEXT("Nuts"), TEXT("Honey"), TEXT("Jam"), TEXT("Fruit"), TEXT("Pepper"), TEXT("Horseradish"), TEXT("Salo")};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Items); ++Index)
		{
			const float Row = Index < 6 ? 230.f : Index < 12 ? 300.f : 175.f;
			const float Column = Index < 12 ? (Index % 6) - 2.5f : (Index - 12) - 3.5f;
			const FVector At = Floor + FVector(0.f, 0.f, 20.f) + Forward * Row + Right * (Column * 45.f);
			if (AYosypItemPickup* Pickup = World->SpawnActor<AYosypItemPickup>(At, FRotator(0.f, BestYaw + 200.f, 0.f)))
			{
				Pickup->Setup(Items[Index], 1);
			}
		}
		{
			const FTransform BedAt(FRotator(0.f, BestYaw + 90.f, 0.f), Floor + Forward * 640.f + Right * 420.f);
			World->SpawnActor<AYosypBed>(AYosypBed::StaticClass(), BedAt);
		}
		Player->SetActorRotation(FRotator(0.f, BestYaw, 0.f));
		Player->GetController()->SetControlRotation(FRotator(-12.f, BestYaw, 0.f));
	}, TEXT("12_models"));
	Step([]
	{
		Yosyp()->GetController()->SetControlRotation(FRotator(-35.f, Forward.Rotation().Yaw, 0.f));
	}, TEXT("13_items_close"));

	// Бійка: кулак у випаді, поліцейський червоніє, над ним «Удар 1/2»; потім Йосипа б'ють — червона віньєтка.
	static TWeakObjectPtr<AYosypPolice> Target;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		AYosypCharacter* Player = Yosyp();
		FVector Eye;
		FRotator View;
		Player->GetActorEyesViewPoint(Eye, View);
		const FVector Ahead = FRotator(0.f, View.Yaw, 0.f).Vector();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Target = GetScreensWorld()->SpawnActor<AYosypPolice>(Eye + Ahead * 130.f - FVector(0.f, 0.f, 60.f), FRotator(0.f, View.Yaw + 180.f, 0.f), Params);
		Player->GetController()->SetControlRotation(FRotator(-8.f, View.Yaw, 0.f));
		Player->GetInventory()->SelectSlot(0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		Yosyp()->GetController()->SetControlRotation((Target->GetActorLocation() + FVector(0.f, 0.f, 50.f) - Yosyp()->GetPawnViewLocation()).Rotation());
		Yosyp()->GetHands()->PlayPunch(Yosyp()->Punch() != nullptr);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.06f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { Shot(TEXT("14_punch")); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		Yosyp()->GetHealth()->ApplyDamage(25, EYosypDamageSource::Client);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.12f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { Shot(TEXT("15_hurt")); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		Yosyp()->GetHealth()->RestoreFull();
		if (Target.IsValid())
		{
			Target->Destroy();
		}
		return true;
	}));

	return true;
}

#endif
