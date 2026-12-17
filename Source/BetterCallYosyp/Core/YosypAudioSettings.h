#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "YosypAudioSettings.generated.h"

class AActor;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/** Запис звуку в налаштуваннях гри: ассет, гучність, розкид висоти та затухання. */
USTRUCT(BlueprintType)
struct FYosypSoundEntry
{
	GENERATED_BODY()

	/** Ассет звуку (USoundWave / USoundCue / MetaSound). Порожньо — звук вимкнено. */
	UPROPERTY(EditAnywhere, Config, Category = "Audio")
	TSoftObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, Config, Category = "Audio", meta = (ClampMin = "0", ClampMax = "2"))
	float Volume = 1.f;

	UPROPERTY(EditAnywhere, Config, Category = "Audio", meta = (ClampMin = "0.25", ClampMax = "3"))
	float PitchMin = 1.f;

	UPROPERTY(EditAnywhere, Config, Category = "Audio", meta = (ClampMin = "0.25", ClampMax = "3"))
	float PitchMax = 1.f;

	/** Затухання у просторі для 3D-звуків. Порожньо — без затухання. */
	UPROPERTY(EditAnywhere, Config, Category = "Audio")
	TSoftObjectPtr<USoundAttenuation> Attenuation;
};

/**
 * Налаштування звуків гри (Project Settings -> Game -> Yosyp Audio).
 * Ключі зберігаються у Config/DefaultGame.ini, тож будь-який .wav можна замінити без правок коду чи карти.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Yosyp Audio"))
class BETTERCALLYOSYP_API UYosypAudioSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(EditAnywhere, Config, Category = "Audio")
	TMap<FName, FYosypSoundEntry> Sounds;

	/** Знайти й завантажити звук за ключем (nullptr, якщо ключ відсутній чи пакет ще не імпортовано). */
	static USoundBase* Resolve(FName InKey, FYosypSoundEntry* OutEntry = nullptr);

	/** Програти 2D-звук (інтерфейс, кроки, помах). */
	static void Play2D(const UObject* InWorldContext, FName InKey, float InVolumeScale = 1.f, float InPitchScale = 1.f);

	/** Програти 3D-звук у точці світу. */
	static void PlayAtLocation(const UObject* InWorldContext, FName InKey, const FVector& InLocation,
		float InVolumeScale = 1.f, float InPitchScale = 1.f);

	/** Увімкнути або зупинити зациклений просторовий звук, прикріплений до актора. */
	static UAudioComponent* SyncLoop(AActor* InOwner, UAudioComponent* InExisting, FName InKey, bool bInShouldPlay);
};
