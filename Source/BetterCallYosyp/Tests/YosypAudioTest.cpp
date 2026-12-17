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

#endif
