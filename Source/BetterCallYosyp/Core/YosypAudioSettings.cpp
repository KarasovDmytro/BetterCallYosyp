#include "Core/YosypAudioSettings.h"

#include "BetterCallYosyp.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "AudioDevice.h"

namespace
{
	template <typename T>
	T* LoadAudioAssetIfExists(const TSoftObjectPtr<T>& Asset)
	{
		if (Asset.IsNull())
		{
			return nullptr;
		}
		if (T* Loaded = Asset.Get())
		{
			return Loaded;
		}
		const FString Package = Asset.ToSoftObjectPath().GetLongPackageName();
		if (Package.IsEmpty() || !FPackageName::DoesPackageExist(Package))
		{
			return nullptr;
		}
		return Asset.LoadSynchronous();
	}

	float PickPitch(const FYosypSoundEntry& Entry, float Scale)
	{
		const float MinP = FMath::Min(Entry.PitchMin, Entry.PitchMax);
		const float MaxP = FMath::Max(Entry.PitchMin, Entry.PitchMax);
		const float Base = FMath::IsNearlyEqual(MinP, MaxP) ? MinP : FMath::FRandRange(MinP, MaxP);
		return FMath::Clamp(Base * Scale, 0.25f, 3.f);
	}
}

USoundClass* UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel InChannel)
{
	const UYosypAudioSettings* Settings = GetDefault<UYosypAudioSettings>();
	switch (InChannel)
	{
	case EYosypVolumeChannel::Music:
		return LoadAudioAssetIfExists(Settings->MusicSoundClass);
	case EYosypVolumeChannel::Ambience:
		return LoadAudioAssetIfExists(Settings->AmbienceSoundClass);
	case EYosypVolumeChannel::Voice:
		return LoadAudioAssetIfExists(Settings->VoiceSoundClass);
	default:
		return LoadAudioAssetIfExists(Settings->SfxSoundClass);
	}
}

USoundMix* UYosypAudioSettings::GetVolumeMix()
{
	return LoadAudioAssetIfExists(GetDefault<UYosypAudioSettings>()->VolumeMix);
}

USoundBase* UYosypAudioSettings::LoadSound(const TSoftObjectPtr<USoundBase>& InSound)
{
	return LoadAudioAssetIfExists(InSound);
}

USoundBase* UYosypAudioSettings::Resolve(FName InKey, FYosypSoundEntry* OutEntry)
{
	if (InKey.IsNone())
	{
		return nullptr;
	}
	const UYosypAudioSettings* Settings = GetDefault<UYosypAudioSettings>();
	const FYosypSoundEntry* Entry = Settings ? Settings->Sounds.Find(InKey) : nullptr;
	if (!Entry || Entry->Sound.IsNull())
	{
		return nullptr;
	}
	if (OutEntry)
	{
		*OutEntry = *Entry;
	}
	return LoadAudioAssetIfExists(Entry->Sound);
}

void UYosypAudioSettings::Play2D(const UObject* InWorldContext, FName InKey, float InVolumeScale, float InPitchScale)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(InWorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	FYosypSoundEntry Entry;
	USoundBase* Sound = Resolve(InKey, &Entry);
	if (!Sound)
	{
		return;
	}
	// Через компонент, а не PlaySound2D: так звук отримує клас каналу «Звуки» (повзунок гучності в меню паузи).
	if (UAudioComponent* Comp = UGameplayStatics::CreateSound2D(World, Sound, FMath::Max(0.f, Entry.Volume * InVolumeScale),
		PickPitch(Entry, InPitchScale), 0.f, nullptr, /*bPersistAcrossLevelTransition*/ false, /*bAutoDestroy*/ true))
	{
		Comp->SoundClassOverride = GetSoundClass(EYosypVolumeChannel::Sfx);
		Comp->Play();
	}
}

UAudioComponent* UYosypAudioSettings::PlayVoice(const UObject* InWorldContext, FName InKey)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(InWorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || !World->IsGameWorld())
	{
		return nullptr;
	}
	FYosypSoundEntry Entry;
	USoundBase* Sound = Resolve(InKey, &Entry);
	if (!Sound)
	{
		return nullptr;
	}
	UAudioComponent* Comp = UGameplayStatics::CreateSound2D(World, Sound, FMath::Max(0.f, Entry.Volume), 1.f, 0.f, nullptr,
		/*bPersistAcrossLevelTransition*/ false, /*bAutoDestroy*/ true);
	if (Comp)
	{
		Comp->SoundClassOverride = GetSoundClass(EYosypVolumeChannel::Voice);
		Comp->Play();
	}
	return Comp;
}

void UYosypAudioSettings::PlayAtLocation(const UObject* InWorldContext, FName InKey, const FVector& InLocation,
	float InVolumeScale, float InPitchScale)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(InWorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	FYosypSoundEntry Entry;
	USoundBase* Sound = Resolve(InKey, &Entry);
	if (!Sound)
	{
		return;
	}
	USoundAttenuation* Atten = LoadAudioAssetIfExists(Entry.Attenuation);
	FAudioDevice::FCreateComponentParams Params(World);
	Params.SetLocation(InLocation);
	Params.AttenuationSettings = Atten;
	Params.bAutoDestroy = true;
	if (UAudioComponent* Comp = FAudioDevice::CreateComponent(Sound, Params))
	{
		Comp->SetVolumeMultiplier(FMath::Max(0.f, Entry.Volume * InVolumeScale));
		Comp->SetPitchMultiplier(PickPitch(Entry, InPitchScale));
		Comp->SoundClassOverride = GetSoundClass(EYosypVolumeChannel::Sfx);
		Comp->Play();
	}
}

UAudioComponent* UYosypAudioSettings::SyncLoop(AActor* InOwner, UAudioComponent* InExisting, FName InKey, bool bInShouldPlay)
{
	if (!InOwner || !InOwner->GetWorld() || !InOwner->GetWorld()->IsGameWorld())
	{
		return InExisting;
	}
	if (!bInShouldPlay)
	{
		if (IsValid(InExisting) && InExisting->IsPlaying())
		{
			InExisting->Stop();
		}
		return InExisting;
	}

	FYosypSoundEntry Entry;
	USoundBase* Sound = Resolve(InKey, &Entry);
	if (!Sound)
	{
		return InExisting;
	}
	USoundAttenuation* Atten = LoadAudioAssetIfExists(Entry.Attenuation);

	UAudioComponent* Component = InExisting;
	if (!IsValid(Component))
	{
		Component = NewObject<UAudioComponent>(InOwner);
		Component->bAutoActivate = false;
		Component->bAutoDestroy = false;
		if (InOwner->GetRootComponent())
		{
			Component->SetupAttachment(InOwner->GetRootComponent());
		}
		Component->RegisterComponent();
	}

	Component->SetSound(Sound);
	Component->AttenuationSettings = Atten;
	Component->bAllowSpatialization = Atten != nullptr;
	Component->SetVolumeMultiplier(FMath::Max(0.f, Entry.Volume));
	Component->SoundClassOverride = GetSoundClass(EYosypVolumeChannel::Sfx);
	if (!Component->IsPlaying())
	{
		Component->Play();
	}
	return Component;
}
