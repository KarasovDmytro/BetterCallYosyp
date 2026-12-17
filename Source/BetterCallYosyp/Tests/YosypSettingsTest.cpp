// Автотести налаштувань гравця: гучність музики, звуків і фону та чутливість миші зберігаються між запусками,
// звуки гри грають із класом свого каналу, повзунки в меню паузи показують збережені значення.
// Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AudioDevice.h"
#include "AudioThread.h"
#include "Components/AudioComponent.h"
#include "Components/Slider.h"
#include "Core/YosypAudioSettings.h"
#include "World/YosypPrologueSubsystem.h"
#include "Core/YosypUserSettings.h"
#include "Core/YosypVolumeSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Player/YosypCharacter.h"
#include "Sound/AmbientSound.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "UI/YosypGameWidget.h"
#include "UI/YosypHUD.h"
#include "Tests/AutomationCommon.h"
#include "World/YosypRadio.h"

namespace YosypSettingsTest
{
	UWorld* GetGameWorld()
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

	/** Значення гравця до тесту: тест їх змінює й повертає назад (у редакторі це справжній GameUserSettings.ini). */
	struct FSavedValues
	{
		float Music = UYosypUserSettings::GetVolume(EYosypVolumeChannel::Music);
		float Sfx = UYosypUserSettings::GetVolume(EYosypVolumeChannel::Sfx);
		float Ambience = UYosypUserSettings::GetVolume(EYosypVolumeChannel::Ambience);
		float Voice = UYosypUserSettings::GetVolume(EYosypVolumeChannel::Voice);
		float Mouse = UYosypUserSettings::GetMouseSensitivity();

		void Restore() const
		{
			UYosypUserSettings::SetVolume(EYosypVolumeChannel::Music, Music);
			UYosypUserSettings::SetVolume(EYosypVolumeChannel::Sfx, Sfx);
			UYosypUserSettings::SetVolume(EYosypVolumeChannel::Ambience, Ambience);
			UYosypUserSettings::SetVolume(EYosypVolumeChannel::Voice, Voice);
			UYosypUserSettings::SetMouseSensitivity(Mouse);
			UYosypUserSettings::Save();
		}
	};

	/** Поточна гучність класу звуку в аудіопристрої світу (-1, якщо пристрою чи класу немає). Читається на аудіопотоці. */
	float GetClassVolume(UWorld* World, USoundClass* Class)
	{
		FAudioDevice* Device = World ? World->GetAudioDeviceRaw() : nullptr;
		if (!Device || !Class)
		{
			return -1.f;
		}
		float Volume = -1.f;
		FAudioThread::RunCommandOnAudioThread([Device, Class, &Volume]()
		{
			if (const FSoundClassProperties* Props = Device->GetSoundClassCurrentProperties(Class))
			{
				Volume = Props->Volume;
			}
		});
		FAudioCommandFence Fence;
		Fence.BeginFence();
		Fence.Wait();
		return Volume;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypUserSettingsTest, "BetterCallYosyp.Settings.Persist",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypUserSettingsTest::RunTest(const FString& Parameters)
{
	UYosypUserSettings* Settings = UYosypUserSettings::Get();
	if (!TestNotNull(TEXT("Engine uses UYosypUserSettings (DefaultEngine.ini GameUserSettingsClassName)"), Settings))
	{
		return false;
	}
	const YosypSettingsTest::FSavedValues Before;

	// Межі.
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Music, 1.7f);
	TestEqual(TEXT("Volume clamps to 1"), UYosypUserSettings::GetVolume(EYosypVolumeChannel::Music), 1.f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Music, -0.3f);
	TestEqual(TEXT("Volume clamps to 0"), UYosypUserSettings::GetVolume(EYosypVolumeChannel::Music), 0.f);
	UYosypUserSettings::SetMouseSensitivity(100.f);
	TestEqual(TEXT("Sensitivity clamps to max"), UYosypUserSettings::GetMouseSensitivity(), UYosypUserSettings::MaxMouseSensitivity);

	// Канали незалежні й переживають перезапуск: записати, зіпсувати в пам'яті, перечитати з диска.
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Music, 0.25f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Sfx, 0.6f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Ambience, 0.1f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Voice, 0.45f);
	UYosypUserSettings::SetMouseSensitivity(1.75f);
	UYosypUserSettings::Save();
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Music, 0.9f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Sfx, 0.9f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Ambience, 0.9f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Voice, 0.9f);
	UYosypUserSettings::SetMouseSensitivity(0.5f);
	Settings->LoadSettings(/*bForceReload*/ true);
	TestEqual(TEXT("Music volume persisted"), UYosypUserSettings::GetVolume(EYosypVolumeChannel::Music), 0.25f, 0.001f);
	TestEqual(TEXT("Sfx volume persisted"), UYosypUserSettings::GetVolume(EYosypVolumeChannel::Sfx), 0.6f, 0.001f);
	TestEqual(TEXT("Ambience volume persisted"), UYosypUserSettings::GetVolume(EYosypVolumeChannel::Ambience), 0.1f, 0.001f);
	TestEqual(TEXT("Voice volume persisted"), UYosypUserSettings::GetVolume(EYosypVolumeChannel::Voice), 0.45f, 0.001f);
	TestEqual(TEXT("Mouse sensitivity persisted"), UYosypUserSettings::GetMouseSensitivity(), 1.75f, 0.001f);

	Before.Restore();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypVolumeChannelsTest, "BetterCallYosyp.Settings.VolumeChannels",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypVolumeChannelsTest::RunTest(const FString& Parameters)
{
	USoundClass* Music = UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel::Music);
	USoundClass* Sfx = UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel::Sfx);
	USoundClass* Ambience = UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel::Ambience);
	USoundClass* Voice = UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel::Voice);
	if (!TestNotNull(TEXT("Music sound class"), Music) || !TestNotNull(TEXT("Sfx sound class"), Sfx)
		|| !TestNotNull(TEXT("Ambience sound class"), Ambience) || !TestNotNull(TEXT("Voice sound class"), Voice)
		|| !TestNotNull(TEXT("Volume mix"), UYosypAudioSettings::GetVolumeMix()))
	{
		return false;
	}
	const TSet<USoundClass*> Classes = { Music, Sfx, Ambience, Voice };
	TestEqual(TEXT("Channels use different classes"), Classes.Num(), 4);

	// Кожна картка прологу озвучена.
	for (int32 Card = 0; Card < 4; ++Card)
	{
		TestNotNull(*FString::Printf(TEXT("Voice for prologue card %d"), Card),
			UYosypAudioSettings::Resolve(UYosypPrologueSubsystem::GetIntroVoiceKey(Card)));
	}

	UWorld* World = YosypSettingsTest::GetGameWorld();
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Volume subsystem"), UYosypVolumeSubsystem::Get(World)))
	{
		return false;
	}

	// Радіо (клуб і ринок) — канал «Музика».
	int32 Radios = 0;
	for (TActorIterator<AYosypRadio> Radio(World); Radio; ++Radio)
	{
		++Radios;
		TestTrue(FString::Printf(TEXT("%s radio plays in the Music channel"), *Radio->GetStationName().ToString()), Radio->GetAudio()->SoundClassOverride == Music);
	}
	TestTrue(TEXT("Radios on the map"), Radios >= 2);

	// Ембієнт карти — канал «Фон» (радіо замінює AMB_ClubLoop, але й той позначено).
	int32 Ambients = 0;
	int32 Tagged = 0;
	for (TActorIterator<AAmbientSound> It(World); It; ++It)
	{
		++Ambients;
		Tagged += It->GetAudioComponent() && It->GetAudioComponent()->SoundClassOverride == Ambience ? 1 : 0;
	}
	TestTrue(TEXT("Map has ambient sounds"), Ambients > 0);
	TestEqual(TEXT("Every ambient sound is in the Ambience channel"), Tagged, Ambients);

	// Петлі обладнання й сирени (SyncLoop) — канал «Звуки».
	AActor* Owner = World->SpawnActor<AActor>();
	UAudioComponent* Loop = UYosypAudioSettings::SyncLoop(Owner, nullptr, TEXT("StillLoop"), true);
	if (TestNotNull(TEXT("Loop component"), Loop))
	{
		TestTrue(TEXT("Loops play in the Sfx channel"), Loop->SoundClassOverride == Sfx);
	}
	Owner->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypSettingsMenuTest, "BetterCallYosyp.Settings.PauseMenu",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypSettingsMenuTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypSettingsTest::GetGameWorld();
	APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	AYosypHUD* HUD = PC ? PC->GetHUD<AYosypHUD>() : nullptr;
	AYosypCharacter* Player = PC ? Cast<AYosypCharacter>(PC->GetPawn()) : nullptr;
	UYosypGameWidget* Widget = HUD ? HUD->GetGameWidget() : nullptr;
	if (!TestNotNull(TEXT("Player"), Player) || !TestNotNull(TEXT("Retro widget"), Widget))
	{
		return false;
	}
	if (IConsoleVariable* HudVar = IConsoleManager::Get().FindConsoleVariable(TEXT("yosyp.HUD")))
	{
		HudVar->Set(1, ECVF_SetByConsole);
	}
	const YosypSettingsTest::FSavedValues Before;

	for (int32 Index = 0; Index < 5; ++Index)
	{
		TestNotNull(*FString::Printf(TEXT("Settings slider %d"), Index), Widget->GetSettingsSlider(Index));
	}
	if (!Widget->GetSettingsSlider(4))
	{
		return false;
	}

	// Значення, змінені поза меню, з'являються на повзунках при відкритті паузи.
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Music, 0.3f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Sfx, 0.55f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Ambience, 0.8f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Voice, 0.65f);
	UYosypUserSettings::SetMouseSensitivity(2.f);
	if (Player->IsPauseMenuOpen())
	{
		Player->TogglePauseMenu();
		Widget->Refresh();
	}
	Player->TogglePauseMenu();
	Widget->Refresh();
	TestTrue(TEXT("Pause menu shown"), Widget->IsPauseShown());
	TestFalse(TEXT("Settings are a separate section, hidden at first"), Widget->IsPauseSettingsShown());
	Player->ChoosePauseOption(6);
	Widget->Refresh();
	TestTrue(TEXT("[6] opens the settings section"), Widget->IsPauseSettingsShown());
	TestEqual(TEXT("Music slider"), Widget->GetSettingsSlider(0)->GetValue(), 0.3f, 0.001f);
	TestEqual(TEXT("Sfx slider"), Widget->GetSettingsSlider(1)->GetValue(), 0.55f, 0.001f);
	TestEqual(TEXT("Ambience slider"), Widget->GetSettingsSlider(2)->GetValue(), 0.8f, 0.001f);
	TestEqual(TEXT("Voice slider"), Widget->GetSettingsSlider(3)->GetValue(), 0.65f, 0.001f);
	TestEqual(TEXT("Mouse slider"), Widget->GetSettingsSlider(4)->GetValue(), 2.f, 0.001f);
	Player->ChoosePauseOption(1);
	TestTrue(TEXT("Menu digits do nothing inside settings"), Player->GetPauseMenuMessage().IsEmpty());
	Player->TogglePauseMenu(); // Esc у налаштуваннях — назад до меню, пауза лишається
	Widget->Refresh();
	TestTrue(TEXT("Esc returns to the pause menu"), Widget->IsPauseShown() && !Widget->IsPauseSettingsShown());
	Player->ChoosePauseOption(6);
	Player->TogglePauseMenu();
	Player->TogglePauseMenu();
	Player->TogglePauseMenu(); // назад, закрити, знову відкрити
	Widget->Refresh();
	TestFalse(TEXT("Pause reopens on the main menu"), Widget->IsPauseSettingsShown());
	Player->TogglePauseMenu();
	Widget->Refresh();
	TestFalse(TEXT("Pause menu hidden"), Widget->IsPauseShown());

	Before.Restore();
	return true;
}

// Повзунок справді міняє гучність: мікс перевизначає клас каналу в аудіопристрої. Без звуку (-nosound у run-tests.sh)
// пристрою немає — тоді тест лише повідомляє про пропуск; перевірка зі звуком: прибрати -nosound і запустити цей тест.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypVolumeAppliedTest, "BetterCallYosyp.Settings.VolumeApplied",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypVolumeAppliedTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypSettingsTest::GetGameWorld();
	if (!World || !World->GetAudioDeviceRaw())
	{
		AddInfo(TEXT("No audio device (-nosound): skipping the mixer check."));
		return true;
	}
	TSharedRef<YosypSettingsTest::FSavedValues> Before = MakeShared<YosypSettingsTest::FSavedValues>();
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Music, 0.3f);
	UYosypUserSettings::SetVolume(EYosypVolumeChannel::Ambience, 0.f);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, Before]()
	{
		const float Music = YosypSettingsTest::GetClassVolume(World, UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel::Music));
		const float Ambience = YosypSettingsTest::GetClassVolume(World, UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel::Ambience));
		const float Sfx = YosypSettingsTest::GetClassVolume(World, UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel::Sfx));
		TestEqual(TEXT("Music class volume follows the slider"), Music, 0.3f, 0.01f);
		TestEqual(TEXT("Ambience class muted"), Ambience, 0.f, 0.01f);
		TestEqual(TEXT("Sfx class untouched"), Sfx, UYosypUserSettings::GetVolume(EYosypVolumeChannel::Sfx), 0.01f);
		Before->Restore();
		return true;
	}));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
