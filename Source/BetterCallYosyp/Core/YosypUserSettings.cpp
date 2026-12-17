#include "Core/YosypUserSettings.h"

#include "Core/YosypVolumeSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

UYosypUserSettings* UYosypUserSettings::Get()
{
	return GEngine ? Cast<UYosypUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

float UYosypUserSettings::GetVolume(EYosypVolumeChannel Channel)
{
	const UYosypUserSettings* Settings = Get();
	if (!Settings)
	{
		return 1.f;
	}
	switch (Channel)
	{
	case EYosypVolumeChannel::Music:
		return FMath::Clamp(Settings->MusicVolume, 0.f, 1.f);
	case EYosypVolumeChannel::Ambience:
		return FMath::Clamp(Settings->AmbienceVolume, 0.f, 1.f);
	case EYosypVolumeChannel::Voice:
		return FMath::Clamp(Settings->VoiceVolume, 0.f, 1.f);
	default:
		return FMath::Clamp(Settings->SfxVolume, 0.f, 1.f);
	}
}

void UYosypUserSettings::SetVolume(EYosypVolumeChannel Channel, float Volume)
{
	UYosypUserSettings* Settings = Get();
	if (!Settings)
	{
		return;
	}
	Volume = FMath::Clamp(Volume, 0.f, 1.f);
	switch (Channel)
	{
	case EYosypVolumeChannel::Music:
		Settings->MusicVolume = Volume;
		break;
	case EYosypVolumeChannel::Ambience:
		Settings->AmbienceVolume = Volume;
		break;
	case EYosypVolumeChannel::Voice:
		Settings->VoiceVolume = Volume;
		break;
	default:
		Settings->SfxVolume = Volume;
		break;
	}
	if (GEngine)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (UYosypVolumeSubsystem* Volumes = UYosypVolumeSubsystem::Get(Context.World()))
			{
				Volumes->ApplyVolumes();
			}
		}
	}
}

float UYosypUserSettings::GetMouseSensitivity()
{
	const UYosypUserSettings* Settings = Get();
	return Settings ? FMath::Clamp(Settings->MouseSensitivity, MinMouseSensitivity, MaxMouseSensitivity) : 1.f;
}

void UYosypUserSettings::SetMouseSensitivity(float Sensitivity)
{
	if (UYosypUserSettings* Settings = Get())
	{
		Settings->MouseSensitivity = FMath::Clamp(Sensitivity, MinMouseSensitivity, MaxMouseSensitivity);
	}
}

void UYosypUserSettings::Save()
{
	if (UYosypUserSettings* Settings = Get())
	{
		Settings->SaveSettings();
	}
}

void UYosypUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	MusicVolume = 1.f;
	SfxVolume = 1.f;
	AmbienceVolume = 1.f;
	VoiceVolume = 1.f;
	MouseSensitivity = 1.f;
}
