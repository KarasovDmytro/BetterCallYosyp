#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YosypDayNightCycle.generated.h"

class ADirectionalLight;

/**
 * Рухає сонце й вмикає місяць відповідно до часу доби (UYosypTimeSubsystem).
 * Ставиться на рівень один раз; сонце й місяць призначаються в Details.
 * Значення тут — візуальні, підбираються в редакторі, а не в таблиці балансу.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypDayNightCycle : public AActor
{
	GENERATED_BODY()

public:
	AYosypDayNightCycle();

	virtual void Tick(float DeltaSeconds) override;

	/** Оновити світло для заданої години (працює й у редакторі для перегляду). */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Yosyp|DayNight")
	void PreviewHour();

protected:
	virtual void BeginPlay() override;

	void ApplyHour(float Hour);

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Yosyp|DayNight")
	TObjectPtr<ADirectionalLight> Sun;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Yosyp|DayNight")
	TObjectPtr<ADirectionalLight> Moon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|DayNight", meta = (ClampMin = "0", ClampMax = "24"))
	float SunriseHour = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|DayNight", meta = (ClampMin = "0", ClampMax = "24"))
	float SunsetHour = 20.5f;

	/** Найвища висота сонця опівдні, градуси. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|DayNight", meta = (ClampMin = "5", ClampMax = "90"))
	float MaxSunElevation = 60.f;

	/** Напрямок (yaw) сонця. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|DayNight")
	float SunYaw = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|DayNight", meta = (ClampMin = "0"))
	float SunIntensity = 8.f;

	/** Яскравість місяця вночі; має бути достатньою, щоб грати (вночі є клієнти). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|DayNight", meta = (ClampMin = "0"))
	float MoonIntensity = 0.6f;

	/** Година для кнопки PreviewHour у редакторі. */
	UPROPERTY(EditAnywhere, Category = "Yosyp|DayNight", meta = (ClampMin = "0", ClampMax = "26"))
	float PreviewHourValue = 12.f;
};
