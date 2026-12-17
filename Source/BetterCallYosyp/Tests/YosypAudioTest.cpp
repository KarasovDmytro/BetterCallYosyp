// Автотест аудіосистеми (Yosyp Audio): звуки, петлі, затухання й ембієнт на карті.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/AudioComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Core/YosypIndoorAudioSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "World/YosypClubRadio.h"
#include "World/YosypProperty.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Sound/AmbientSound.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"

namespace
{
	UWorld* GetAudioTestWorld()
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypAudioTest, "BetterCallYosyp.Audio.ProjectAudio",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypAudioTest::RunTest(const FString& Parameters)
{
	UWorld* World = GetAudioTestWorld();
	if (!TestNotNull(TEXT("Game world"), World))
	{
		return false;
	}

	const TCHAR* Keys[] = {
		TEXT("Footstep"),
		TEXT("Footstep2"),
		TEXT("Footstep3"),
		TEXT("Footstep4"),
		TEXT("FermentStart"),
		TEXT("FermenterLoop"),
		TEXT("StillLoop"),
		TEXT("BottleFill"),
		TEXT("Repair"),
		TEXT("EquipmentPlace"),
		TEXT("Cash"),
		TEXT("Error"),
		TEXT("PunchSwing"),
		TEXT("PunchHit"),
		TEXT("PoliceWhistle"),
		TEXT("PoliceSirenLoop"),
		TEXT("PoliceStun")
	};
	for (const TCHAR* Key : Keys)
	{
		USoundBase* Sound = UYosypAudioSettings::Resolve(Key);
		TestNotNull(*FString::Printf(TEXT("YosypAudio '%s' resolves"), Key), Sound);
	}

	const TCHAR* LoopKeys[] = { TEXT("FermenterLoop"), TEXT("StillLoop"), TEXT("PoliceSirenLoop") };
	for (const TCHAR* Key : LoopKeys)
	{
		USoundWave* Wave = Cast<USoundWave>(UYosypAudioSettings::Resolve(Key));
		TestNotNull(*FString::Printf(TEXT("Loop '%s' is USoundWave"), Key), Wave);
		if (Wave)
		{
			TestTrue(*FString::Printf(TEXT("Loop '%s' has bLooping"), Key), Wave->bLooping);
		}
	}

	TSet<FString> FoundAmbient;
	for (TActorIterator<AAmbientSound> It(World); It; ++It)
	{
		const AAmbientSound* Ambient = *It;
		const FString Label = Ambient->GetActorNameOrLabel();
		if (Label.StartsWith(TEXT("District_Audio_")))
		{
			FoundAmbient.Add(Label);
			const UAudioComponent* Comp = Ambient->GetAudioComponent();
			TestNotNull(*FString::Printf(TEXT("%s has AudioComponent"), *Label), Comp);
			if (Comp)
			{
				TestNotNull(*FString::Printf(TEXT("%s has Sound"), *Label), Comp->Sound.Get());
				TestNotNull(*FString::Printf(TEXT("%s has AttenuationSettings"), *Label), Comp->AttenuationSettings.Get());
				if (const USoundWave* Wave = Cast<USoundWave>(Comp->Sound))
				{
					TestTrue(*FString::Printf(TEXT("%s SoundWave is looping"), *Label), Wave->bLooping);
				}
			}
		}
	}
	TestTrue(TEXT("District_Audio_Village present"), FoundAmbient.Contains(TEXT("District_Audio_Village")));
	TestTrue(TEXT("District_Audio_Market present"), FoundAmbient.Contains(TEXT("District_Audio_Market")));
	TestTrue(TEXT("District_Audio_Club present"), FoundAmbient.Contains(TEXT("District_Audio_Club")));

	// Безпечний виклик під -nosound.
	UYosypAudioSettings::Play2D(World, TEXT("Cash"));
	UYosypAudioSettings::PlayAtLocation(World, TEXT("EquipmentPlace"), FVector::ZeroVector);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypIndoorAudioTest, "BetterCallYosyp.Audio.IndoorMuffle",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypIndoorAudioTest::RunTest(const FString& Parameters)
{
	UWorld* World = GetAudioTestWorld();
	if (!TestNotNull(TEXT("Game world"), World))
	{
		return false;
	}
	UYosypIndoorAudioSubsystem* Indoor = UYosypIndoorAudioSubsystem::Get(World);
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
	TActorIterator<AYosypProperty> PropertyIt(World);
	AYosypProperty* Property = PropertyIt ? *PropertyIt : nullptr;
	if (!TestNotNull(TEXT("Indoor audio subsystem"), Indoor) || !TestNotNull(TEXT("Player character"), Player)
		|| !TestNotNull(TEXT("Property zone on map"), Property))
	{
		return false;
	}

	const FVector Start = Player->GetActorLocation();
	const float HalfHeight = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// Надворі: звук клубу без фільтра.
	Player->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
	Indoor->ApplyNow();
	const TArray<UAudioComponent*> Comps = Indoor->GetMuffledComponents();
	TestTrue(TEXT("Club music is tracked for indoor muffling"), Comps.Num() > 0);
	TestFalse(TEXT("Player starts outdoors"), Indoor->IsPlayerIndoors());
	TArray<float> OutdoorVolume;
	for (const UAudioComponent* Comp : Comps)
	{
		OutdoorVolume.Add(Comp->VolumeMultiplier);
		TestFalse(TEXT("No low-pass outdoors"), Comp->bEnableLowPassFilter);
	}

	// У приміщенні: тихіше й глухо.
	const FVector Floor = Property->FindComponentByClass<UBoxComponent>()->Bounds.Origin
		- FVector(0.f, 0.f, Property->FindComponentByClass<UBoxComponent>()->Bounds.BoxExtent.Z);
	Player->SetActorLocation(Floor + FVector(0.f, 0.f, HalfHeight + 2.f), false, nullptr, ETeleportType::TeleportPhysics);
	Indoor->ApplyNow();
	TestTrue(TEXT("Player inside property counts as indoors"), Indoor->IsPlayerIndoors());
	for (int32 i = 0; i < Comps.Num(); ++i)
	{
		TestTrue(TEXT("Club music quieter indoors"), Comps[i]->VolumeMultiplier < OutdoorVolume[i] * 0.5f);
		TestTrue(TEXT("Club music low-passed indoors"), Comps[i]->bEnableLowPassFilter && Comps[i]->LowPassFilterFrequency < 1000.f);
	}

	// Знову надворі: звук повертається.
	Player->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
	Indoor->ApplyNow();
	for (int32 i = 0; i < Comps.Num(); ++i)
	{
		TestEqual(TEXT("Club music volume restored outdoors"), Comps[i]->VolumeMultiplier, OutdoorVolume[i]);
		TestFalse(TEXT("Low-pass off outdoors again"), Comps[i]->bEnableLowPassFilter);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClubRadioPositionTest, "BetterCallYosyp.Audio.ClubRadioPosition",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypClubRadioPositionTest::RunTest(const FString& Parameters)
{
	const TArray<float> Durations = { 170.f, 167.f, 223.f };
	int32 Index = INDEX_NONE;
	float Offset = 0.f;

	TestTrue(TEXT("Start of the air"), AYosypClubRadio::ComputePosition(Durations, 0.0, Index, Offset));
	TestEqual(TEXT("t=0: first song"), Index, 0);
	TestEqual(TEXT("t=0: from the start"), Offset, 0.f);

	AYosypClubRadio::ComputePosition(Durations, 100.0, Index, Offset);
	TestEqual(TEXT("t=100: still first song"), Index, 0);
	TestEqual(TEXT("t=100: second 100"), Offset, 100.f, 0.01f);

	AYosypClubRadio::ComputePosition(Durations, 200.0, Index, Offset);
	TestEqual(TEXT("t=200: second song"), Index, 1);
	TestEqual(TEXT("t=200: second 30 of it"), Offset, 30.f, 0.01f);

	AYosypClubRadio::ComputePosition(Durations, 170.0 + 167.0 + 5.0, Index, Offset);
	TestEqual(TEXT("Third song after the second"), Index, 2);
	TestEqual(TEXT("Third song: second 5"), Offset, 5.f, 0.01f);

	AYosypClubRadio::ComputePosition(Durations, 560.0 * 3.0 + 12.0, Index, Offset);
	TestEqual(TEXT("Playlist goes round"), Index, 0);
	TestEqual(TEXT("Round: second 12 of the first song"), Offset, 12.f, 0.01f);

	TestFalse(TEXT("Empty playlist has no position"), AYosypClubRadio::ComputePosition(TArray<float>(), 50.0, Index, Offset));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClubRadioTest, "BetterCallYosyp.Audio.ClubRadio",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypClubRadioTest::RunTest(const FString& Parameters)
{
	UWorld* World = GetAudioTestWorld();
	if (!TestNotNull(TEXT("Game world"), World))
	{
		return false;
	}
	const UYosypAudioSettings* Settings = GetDefault<UYosypAudioSettings>();
	TestTrue(TEXT("Club playlist has 3+ songs"), Settings->ClubPlaylist.Num() >= 3);

	UYosypClubRadioSubsystem* Subsystem = UYosypClubRadioSubsystem::Get(World);
	AYosypClubRadio* Radio = Subsystem ? Subsystem->GetRadio() : nullptr;
	if (!TestNotNull(TEXT("Club radio placed on the map"), Radio))
	{
		return false;
	}
	TestEqual(TEXT("Every playlist song loaded"), Radio->GetSongCount(), Settings->ClubPlaylist.Num());
	for (int32 i = 0; i < Radio->GetSongCount(); ++i)
	{
		TestTrue(*FString::Printf(TEXT("Song %d is a whole song (> 60 s)"), i), Radio->GetSongDuration(i) > 60.f);
		if (const USoundWave* Wave = Cast<USoundWave>(Radio->GetSong(i)))
		{
			TestFalse(*FString::Printf(TEXT("Song %d is not looping"), i), Wave->bLooping);
		}
	}

	// Радіо стоїть на місці старого звуку клубу, а той вимкнено.
	for (TActorIterator<AAmbientSound> It(World); It; ++It)
	{
		const UAudioComponent* Comp = It->GetAudioComponent();
		if (Comp && Comp->Sound && Comp->Sound->GetFName() == Settings->ClubRadioReplacesSound)
		{
			TestTrue(TEXT("Radio stands where the club sound was"),
				FVector::Dist(Radio->GetActorLocation(), It->GetActorLocation()) < 1.f);
			TestFalse(TEXT("Old club loop is silenced"), Comp->IsPlaying() || Comp->bAutoActivate);
		}
	}
	TestNotNull(TEXT("Radio has attenuation"), Radio->GetAudio()->AttenuationSettings.Get());

	UYosypIndoorAudioSubsystem* Indoor = UYosypIndoorAudioSubsystem::Get(World);
	if (Indoor)
	{
		Indoor->ApplyNow();
		TestTrue(TEXT("Radio is muffled indoors"), Indoor->GetMuffledComponents().Contains(Radio->GetAudio()));
	}

	const float Audible = Radio->GetAudibleDistance();
	TestTrue(TEXT("Radio fades out with distance"), Audible > 0.f);
	if (Radio->GetSongCount() < 2 || Audible <= 0.f)
	{
		return false;
	}
	const FVector Near = Radio->GetActorLocation() + FVector(200.f, 0.f, 0.f);
	const FVector Far = Radio->GetActorLocation() + FVector(Audible + 5000.f, 0.f, 0.f);
	const float First = Radio->GetSongDuration(0);

	// Йосип далеко: радіо мовчить, але «ефір» іде далі.
	Radio->UpdateRadio(10.0, Far);
	TestFalse(TEXT("Far away: out of range"), Radio->IsListenerInRange());

	// Повернувся за 40 с до кінця першої пісні: чує її з цього місця, а не з початку.
	Radio->UpdateRadio(First - 40.0, Near);
	TestTrue(TEXT("Near: in range"), Radio->IsListenerInRange());
	TestEqual(TEXT("Near: first song plays"), Radio->GetLastStartIndex(), 0);
	TestEqual(TEXT("Near: from where it should be, not from 0"), Radio->GetLastStartOffset(), First - 40.f, 0.05f);

	// Пішов і повернувся, коли вже грає друга пісня.
	Radio->UpdateRadio(First + 1.0, Far);
	TestFalse(TEXT("Walked away again"), Radio->IsListenerInRange());
	Radio->UpdateRadio(First + 25.0, Near);
	TestEqual(TEXT("Back later: second song"), Radio->GetLastStartIndex(), 1);
	TestEqual(TEXT("Back later: second 25 of it"), Radio->GetLastStartOffset(), 25.f, 0.05f);

	// Стоїть поруч: наступна пісня вмикається сама.
	const double ThirdStart = First + Radio->GetSongDuration(1);
	Radio->UpdateRadio(ThirdStart + 0.5, Near);
	TestEqual(TEXT("Next song starts by itself"), Radio->GetLastStartIndex(), Radio->GetSongCount() > 2 ? 2 : 0);
	return true;
}

#endif
