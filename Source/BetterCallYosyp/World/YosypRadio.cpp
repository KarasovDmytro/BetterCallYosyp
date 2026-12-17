#include "World/YosypRadio.h"

#include "BetterCallYosyp.h"
#include "Components/AudioComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Sound/AmbientSound.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"

namespace
{
	/** Коротші за це шматки в кінці пісні не запускаємо: інакше на стику пісень буде клацання. */
	constexpr float MinRemainingSeconds = 0.25f;
	/** Якщо звук зупинився сам (напр. наприкінці пісні), повторити запуск не частіше. */
	constexpr double RetrySeconds = 1.0;

	bool IsReplacedAmbient(const AAmbientSound* InAmbient, FName InSoundName)
	{
		const UAudioComponent* Comp = InAmbient ? InAmbient->GetAudioComponent() : nullptr;
		return Comp && Comp->Sound && !InSoundName.IsNone() && Comp->Sound->GetFName() == InSoundName;
	}
}

AYosypRadio::AYosypRadio()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	Audio = CreateDefaultSubobject<UAudioComponent>(TEXT("Audio"));
	Audio->bAutoActivate = false;
	Audio->bAllowSpatialization = true;
	Audio->bIsUISound = false;
	RootComponent = Audio;
}

void AYosypRadio::SetStation(const FYosypRadioStation& InStation)
{
	Station = InStation;
	bPlaylistLoaded = false;
}

void AYosypRadio::BeginPlay()
{
	Super::BeginPlay();
	SilenceReplacedAmbient();
	LoadPlaylist();
	Audio->SoundClassOverride = UYosypAudioSettings::GetSoundClass(EYosypVolumeChannel::Music);
	if (!bSettingsFromAmbient)
	{
		Audio->SetVolumeMultiplier(Station.Volume);
	}
	if (Audio->AttenuationSettings == nullptr && !Audio->bOverrideAttenuation && !Station.Attenuation.IsNull())
	{
		Audio->AttenuationSettings = Station.Attenuation.LoadSynchronous();
	}
}

void AYosypRadio::LoadPlaylist()
{
	bPlaylistLoaded = true;
	Songs.Reset();
	Durations.Reset();
	for (const TSoftObjectPtr<USoundBase>& Entry : Station.Playlist)
	{
		USoundBase* Sound = UYosypAudioSettings::LoadSound(Entry);
		if (!Sound)
		{
			UE_LOG(LogYosyp, Warning, TEXT("Radio %s: song %s is missing, skipped"), *Station.Name.ToString(), *Entry.ToString());
			continue;
		}
		// Тривалість без урахування петлі: зациклена пісня в плейлисті все одно грає один раз.
		const USoundWave* Wave = Cast<USoundWave>(Sound);
		const float Duration = Wave ? Wave->Duration : Sound->GetDuration();
		if (Duration <= 1.f || Duration >= INDEFINITELY_LOOPING_DURATION)
		{
			UE_LOG(LogYosyp, Warning, TEXT("Radio %s: song %s has no usable duration (%.1f s), skipped"),
				*Station.Name.ToString(), *Sound->GetName(), Duration);
			continue;
		}
		Songs.Add(Sound);
		Durations.Add(Duration);
	}
}

void AYosypRadio::SilenceReplacedAmbient()
{
	const FName Replaced = Station.ReplacesSound;
	for (TActorIterator<AAmbientSound> It(GetWorld()); It; ++It)
	{
		if (IsReplacedAmbient(*It, Replaced))
		{
			UAudioComponent* Comp = It->GetAudioComponent();
			Comp->bAutoActivate = false;
			Comp->Stop();
		}
	}
}

void AYosypRadio::CopySettingsFrom(const UAudioComponent* InSource)
{
	if (!InSource)
	{
		return;
	}
	bSettingsFromAmbient = true;
	Audio->SetVolumeMultiplier(InSource->VolumeMultiplier);
	Audio->AttenuationSettings = InSource->AttenuationSettings;
	Audio->bOverrideAttenuation = InSource->bOverrideAttenuation;
	Audio->AttenuationOverrides = InSource->AttenuationOverrides;
	Audio->bAllowSpatialization = InSource->bAllowSpatialization;
}

bool AYosypRadio::ComputePosition(const TArray<float>& InDurations, double InTime, int32& OutIndex, float& OutOffset)
{
	double Total = 0.0;
	for (const float Duration : InDurations)
	{
		Total += FMath::Max(Duration, 0.f);
	}
	if (Total <= 0.0)
	{
		OutIndex = INDEX_NONE;
		OutOffset = 0.f;
		return false;
	}
	double T = FMath::Fmod(InTime, Total);
	if (T < 0.0)
	{
		T += Total;
	}
	for (int32 i = 0; i < InDurations.Num(); ++i)
	{
		const double Duration = FMath::Max(InDurations[i], 0.f);
		if (T < Duration)
		{
			OutIndex = i;
			OutOffset = static_cast<float>(T);
			return true;
		}
		T -= Duration;
	}
	// Похибка округлення на самому стику кола — це вже початок першої пісні.
	OutIndex = 0;
	OutOffset = 0.f;
	return true;
}

double AYosypRadio::GetRadioTime() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

float AYosypRadio::GetAudibleDistance() const
{
	const FSoundAttenuationSettings* Settings = Audio->GetAttenuationSettingsToApply();
	return Settings && Settings->bAttenuate ? Settings->GetMaxDimension() : 0.f;
}

void AYosypRadio::UpdateRadio(double InRadioTime, const FVector& InListener)
{
	if (!bPlaylistLoaded)
	{
		LoadPlaylist();
	}
	int32 Index = INDEX_NONE;
	float Offset = 0.f;
	if (!ComputePosition(Durations, InRadioTime, Index, Offset))
	{
		return;
	}

	const float MaxDistance = GetAudibleDistance();
	const float Distance = FVector::Dist(InListener, GetActorLocation());
	bInRange = MaxDistance <= 0.f || Distance < MaxDistance + (bInRange ? RangeHysteresis : 0.f);
	if (!bInRange)
	{
		if (PlayingIndex != INDEX_NONE)
		{
			StopSong();
		}
		return;
	}

	const bool bSongChanged = PlayingIndex != Index;
	const bool bStoppedByItself = !Audio->IsPlaying() && InRadioTime - LastStartRadioTime > RetrySeconds;
	if ((bSongChanged || bStoppedByItself) && Durations[Index] - Offset > MinRemainingSeconds)
	{
		StartSong(Index, Offset, InRadioTime);
	}
}

void AYosypRadio::StartSong(int32 InIndex, float InOffset, double InRadioTime)
{
	PlayingIndex = InIndex;
	LastStartIndex = InIndex;
	LastStartOffset = InOffset;
	LastStartRadioTime = InRadioTime;
	Audio->SetSound(Songs[InIndex]);
	Audio->Play(InOffset);
}

void AYosypRadio::StopSong()
{
	PlayingIndex = INDEX_NONE;
	Audio->Stop();
}

void AYosypRadio::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	FVector Listener, Front, Right;
	PC->GetAudioListenerPosition(Listener, Front, Right);
	UpdateRadio(GetRadioTime(), Listener);
}

UYosypRadioSubsystem* UYosypRadioSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypRadioSubsystem>() : nullptr;
}

bool UYosypRadioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

AYosypRadio* UYosypRadioSubsystem::GetRadio(FName InStation) const
{
	for (const TWeakObjectPtr<AYosypRadio>& Radio : Radios)
	{
		if (Radio.IsValid() && Radio->GetStationName() == InStation)
		{
			return Radio.Get();
		}
	}
	return nullptr;
}

void UYosypRadioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	for (const FYosypRadioStation& Station : GetDefault<UYosypAudioSettings>()->RadioStations)
	{
		if (Station.Playlist.IsEmpty())
		{
			continue;
		}
		const AAmbientSound* Anchor = nullptr;
		for (TActorIterator<AAmbientSound> It(&InWorld); It; ++It)
		{
			if (IsReplacedAmbient(*It, Station.ReplacesSound))
			{
				Anchor = *It;
				break;
			}
		}
		if (!Anchor)
		{
			UE_LOG(LogYosyp, Log, TEXT("Radio %s: no ambient sound %s on the map, radio not placed"),
				*Station.Name.ToString(), *Station.ReplacesSound.ToString());
			continue;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.bDeferConstruction = true;
		const FTransform Transform(Anchor->GetActorLocation());
		AYosypRadio* Spawned = InWorld.SpawnActor<AYosypRadio>(AYosypRadio::StaticClass(), Transform, Params);
		if (Spawned)
		{
			Spawned->SetStation(Station);
			Spawned->CopySettingsFrom(Anchor->GetAudioComponent());
			Spawned->FinishSpawning(Transform);
			Radios.Add(Spawned);
		}
	}
}
