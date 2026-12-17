#include "Core/YosypIndoorAudioSubsystem.h"

#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/AmbientSound.h"
#include "Sound/SoundBase.h"
#include "World/YosypRadio.h"
#include "World/YosypProperty.h"

UYosypIndoorAudioSubsystem* UYosypIndoorAudioSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypIndoorAudioSubsystem>() : nullptr;
}

bool UYosypIndoorAudioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UYosypIndoorAudioSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UYosypIndoorAudioSubsystem, STATGROUP_Tickables);
}

void UYosypIndoorAudioSubsystem::CollectComponents()
{
	bCollected = true;
	Tracked.Reset();
	// Радіо клубу глухне: це та сама музика клубу за стіною. Ринок — ні (станції без bMuffledIndoors).
	for (TActorIterator<AYosypRadio> It(GetWorld()); It; ++It)
	{
		if (UAudioComponent* Comp = It->GetStation().bMuffledIndoors ? It->GetAudio() : nullptr)
		{
			Tracked.Add({ Comp, Comp->VolumeMultiplier });
		}
	}
	const TArray<FName>& Names = GetDefault<UYosypAudioSettings>()->IndoorMuffledSounds;
	for (TActorIterator<AAmbientSound> It(GetWorld()); It; ++It)
	{
		UAudioComponent* Comp = It->GetAudioComponent();
		if (Comp && Comp->Sound && Names.Contains(Comp->Sound->GetFName()))
		{
			Tracked.Add({ Comp, Comp->VolumeMultiplier });
		}
	}
}

bool UYosypIndoorAudioSubsystem::ComputeIndoors() const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!Pawn)
	{
		return false;
	}
	FVector Feet = Pawn->GetActorLocation();
	if (const ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		Feet.Z -= Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 10.f;
	}
	return AYosypProperty::FindAt(GetWorld(), Feet) != nullptr;
}

void UYosypIndoorAudioSubsystem::Apply()
{
	const UYosypAudioSettings* Settings = GetDefault<UYosypAudioSettings>();
	const float Alpha = IndoorAlpha;
	// Частота зрізу — експоненційно, щоб перехід звучав рівно.
	const float Cutoff = FMath::Exp(FMath::Lerp(FMath::Loge(20000.f), FMath::Loge(Settings->IndoorLowPassHz), Alpha));
	for (const FTracked& Item : Tracked)
	{
		UAudioComponent* Comp = Item.Component.Get();
		if (!Comp)
		{
			continue;
		}
		Comp->SetVolumeMultiplier(Item.BaseVolume * FMath::Lerp(1.f, Settings->IndoorVolume, Alpha));
		// Set* змінюють лише звук, що вже грає; поля компонента — для наступного запуску звуку.
		Comp->bEnableLowPassFilter = Alpha > 0.001f;
		Comp->LowPassFilterFrequency = Cutoff;
		Comp->SetLowPassFilterEnabled(Comp->bEnableLowPassFilter);
		Comp->SetLowPassFilterFrequency(Cutoff);
	}
}

void UYosypIndoorAudioSubsystem::Tick(float DeltaTime)
{
	if (!bCollected)
	{
		CollectComponents();
	}
	if (Tracked.Num() == 0)
	{
		return;
	}
	bIndoors = ComputeIndoors();
	const float Target = bIndoors ? 1.f : 0.f;
	if (IndoorAlpha == Target)
	{
		return;
	}
	const float Step = DeltaTime / FMath::Max(GetDefault<UYosypAudioSettings>()->IndoorFadeSeconds, 0.01f);
	IndoorAlpha = FMath::Clamp(IndoorAlpha + (Target > IndoorAlpha ? Step : -Step), 0.f, 1.f);
	Apply();
}

void UYosypIndoorAudioSubsystem::ApplyNow()
{
	if (!bCollected)
	{
		CollectComponents();
	}
	bIndoors = ComputeIndoors();
	IndoorAlpha = bIndoors ? 1.f : 0.f;
	Apply();
}

TArray<UAudioComponent*> UYosypIndoorAudioSubsystem::GetMuffledComponents() const
{
	TArray<UAudioComponent*> Result;
	for (const FTracked& Item : Tracked)
	{
		if (UAudioComponent* Comp = Item.Component.Get())
		{
			Result.Add(Comp);
		}
	}
	return Result;
}
