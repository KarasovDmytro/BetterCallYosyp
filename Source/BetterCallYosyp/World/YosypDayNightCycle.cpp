#include "World/YosypDayNightCycle.h"

#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "World/YosypTimeSubsystem.h"

AYosypDayNightCycle::AYosypDayNightCycle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AYosypDayNightCycle::BeginPlay()
{
	Super::BeginPlay();
	if (const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		ApplyHour(Time->GetHour());
	}
}

void AYosypDayNightCycle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		ApplyHour(Time->GetHour());
	}
}

void AYosypDayNightCycle::PreviewHour()
{
	ApplyHour(PreviewHourValue);
}

void AYosypDayNightCycle::ApplyHour(float Hour)
{
	const float H = FMath::Fmod(Hour, 24.f);
	const float DayLength = FMath::Max(1.f, SunsetHour - SunriseHour);
	const float T = (H - SunriseHour) / DayLength;               // 0 — схід, 1 — захід
	const bool bDay = T > 0.f && T < 1.f;
	// Вдень — дуга над горизонтом; вночі сонце трохи під горизонтом.
	const float Elevation = bDay ? FMath::Sin(T * PI) * MaxSunElevation : -10.f;

	if (Sun)
	{
		Sun->SetActorRotation(FRotator(-Elevation, SunYaw + 180.f * FMath::Clamp(T, 0.f, 1.f), 0.f));
		// Плавне згасання біля горизонту.
		const float Fade = FMath::Clamp(Elevation / 8.f, 0.f, 1.f);
		Sun->GetLightComponent()->SetIntensity(SunIntensity * Fade);
	}
	if (Moon)
	{
		const float SunFade = FMath::Clamp(Elevation / 8.f, 0.f, 1.f);
		Moon->GetLightComponent()->SetIntensity(MoonIntensity * (1.f - SunFade));
	}
}
