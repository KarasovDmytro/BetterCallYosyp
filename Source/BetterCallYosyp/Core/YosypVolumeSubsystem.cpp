#include "Core/YosypVolumeSubsystem.h"

#include "Components/AudioComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/AmbientSound.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

UYosypVolumeSubsystem* UYosypVolumeSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypVolumeSubsystem>() : nullptr;
}

bool UYosypVolumeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UYosypVolumeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	TagAmbientSounds();
	ApplyVolumes();
}

void UYosypVolumeSubsystem::TagAmbientSounds()
{
	USoundClass* Ambience = UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel::Ambience);
	if (!Ambience)
	{
		return;
	}
	for (TActorIterator<AAmbientSound> It(GetWorld()); It; ++It)
	{
		UAudioComponent* Comp = It->GetAudioComponent();
		if (!Comp || Comp->SoundClassOverride == Ambience)
		{
			continue;
		}
		Comp->SoundClassOverride = Ambience;
		// Клас береться в момент запуску звуку, тож петлю, що вже грає, перезапускаємо (на старті світу це непомітно).
		if (Comp->IsPlaying())
		{
			Comp->Stop();
			Comp->Play();
		}
	}
}

void UYosypVolumeSubsystem::ApplyVolumes()
{
	UWorld* World = GetWorld();
	USoundMix* Mix = UYosypAudioSettings::GetVolumeMix();
	if (!World || !Mix)
	{
		return;
	}
	const EYosypVolumeChannel Channels[] = { EYosypVolumeChannel::Music, EYosypVolumeChannel::Sfx, EYosypVolumeChannel::Ambience, EYosypVolumeChannel::Voice };
	for (const EYosypVolumeChannel Channel : Channels)
	{
		if (USoundClass* Class = UYosypAudioSettings::GetSoundClass(Channel))
		{
			UGameplayStatics::SetSoundMixClassOverride(World, Mix, Class, UYosypUserSettings::GetVolume(Channel),
				/*Pitch*/ 1.f, /*FadeIn*/ 0.f, /*bApplyToChildren*/ true);
		}
	}
	if (!bMixPushed)
	{
		bMixPushed = true;
		UGameplayStatics::PushSoundMixModifier(World, Mix);
	}
}
