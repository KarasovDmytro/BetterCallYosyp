#pragma once

#include "CoreMinimal.h"
#include "Core/YosypUserSettings.h"
#include "Engine/DeveloperSettings.h"
#include "YosypAudioSettings.generated.h"

class AActor;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;
class USoundClass;
class USoundMix;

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
/** Радіостанція: де грає (замість якого ембієнт-звуку карти) і що. */
USTRUCT(BlueprintType)
struct FYosypRadioStation
{
	GENERATED_BODY()

	/** Ім'я станції (Club, Market) — для тестів і логів. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Radio")
	FName Name;

	/** Пісні по черзі, по колу. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Radio")
	TArray<TSoftObjectPtr<USoundBase>> Playlist;

	/** Ембієнт-звук на карті (ім'я ассета), замість якого грає радіо: воно стає на його місце, а сам звук вимикається. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Radio")
	FName ReplacesSound;

	/** Гучність, якщо на карті немає звуку, який станція замінює (інакше береться гучність того звуку). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Radio", meta = (ClampMin = "0", ClampMax = "2"))
	float Volume = 0.4f;

	/** Затухання, якщо на карті немає звуку, який станція замінює. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Radio")
	TSoftObjectPtr<USoundAttenuation> Attenuation;

	/** Глухне, коли Йосип у своєму приміщенні (як музика клубу за стіною). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Radio")
	bool bMuffledIndoors = false;
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Yosyp Audio"))
class BETTERCALLYOSYP_API UYosypAudioSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(EditAnywhere, Config, Category = "Audio")
	TMap<FName, FYosypSoundEntry> Sounds;

	/** Ембієнт-звуки на карті (ім'я ассета звуку), які глухнуть, коли Йосип у приміщенні (зона AYosypProperty). */
	UPROPERTY(EditAnywhere, Config, Category = "Audio|Indoor")
	TArray<FName> IndoorMuffledSounds;

	/** Гучність приглушених звуків у приміщенні (множник). */
	UPROPERTY(EditAnywhere, Config, Category = "Audio|Indoor", meta = (ClampMin = "0", ClampMax = "1"))
	float IndoorVolume = 0.3f;

	/** Частота зрізу фільтра низьких частот у приміщенні: «музика за стіною». */
	UPROPERTY(EditAnywhere, Config, Category = "Audio|Indoor", meta = (ClampMin = "100", ClampMax = "20000"))
	float IndoorLowPassHz = 600.f;

	/** За скільки секунд звук переходить між «надворі» і «в приміщенні». */
	UPROPERTY(EditAnywhere, Config, Category = "Audio|Indoor", meta = (ClampMin = "0.05", ClampMax = "5"))
	float IndoorFadeSeconds = 0.6f;

	/**
	 * Радіостанції (AYosypRadio): у кожної свій плейлист, пісні по черзі, по колу. Радіо «грає» й тоді, коли Йосипа
	 * поруч немає: підходиш — чуєш пісню з того місця, де вона мала б бути. Станції, порядок і пісні міняються тут.
	 */
	UPROPERTY(EditAnywhere, Config, Category = "Audio|Radio")
	TArray<FYosypRadioStation> RadioStations;

	/** Станція з ім'ям InName (nullptr — такої немає). */
	const FYosypRadioStation* FindRadioStation(FName InName) const
	{
		return RadioStations.FindByPredicate([InName](const FYosypRadioStation& Station) { return Station.Name == InName; });
	}

	/** Класи звуку каналів гучності (UYosypVolumeSubsystem, повзунки в меню паузи). Створює scripts/import_audio.py. */
	UPROPERTY(EditAnywhere, Config, Category = "Audio|Volume")
	TSoftObjectPtr<USoundClass> MusicSoundClass;

	UPROPERTY(EditAnywhere, Config, Category = "Audio|Volume")
	TSoftObjectPtr<USoundClass> SfxSoundClass;

	UPROPERTY(EditAnywhere, Config, Category = "Audio|Volume")
	TSoftObjectPtr<USoundClass> AmbienceSoundClass;

	UPROPERTY(EditAnywhere, Config, Category = "Audio|Volume")
	TSoftObjectPtr<USoundClass> VoiceSoundClass;

	/** Мікс, у якому гучність каналу перевизначає його клас. */
	UPROPERTY(EditAnywhere, Config, Category = "Audio|Volume")
	TSoftObjectPtr<USoundMix> VolumeMix;

	/** Клас звуку каналу (nullptr, якщо не налаштовано чи не імпортовано). */
	static USoundClass* GetSoundClass(EYosypVolumeChannel InChannel);

	static USoundMix* GetVolumeMix();

	/** Завантажити ассет звуку (nullptr, якщо шлях порожній чи пакет ще не імпортовано). */
	static USoundBase* LoadSound(const TSoftObjectPtr<USoundBase>& InSound);

	/** Знайти й завантажити звук за ключем (nullptr, якщо ключ відсутній чи пакет ще не імпортовано). */
	static USoundBase* Resolve(FName InKey, FYosypSoundEntry* OutEntry = nullptr);

	/** Програти 2D-звук (інтерфейс, кроки, помах). */
	static void Play2D(const UObject* InWorldContext, FName InKey, float InVolumeScale = 1.f, float InPitchScale = 1.f);

	/** Озвучена репліка (канал «Голоси»), 2D. Повертає компонент, щоб репліку можна було обірвати; nullptr — звуку немає. */
	static UAudioComponent* PlayVoice(const UObject* InWorldContext, FName InKey);

	/** Програти 3D-звук у точці світу. */
	static void PlayAtLocation(const UObject* InWorldContext, FName InKey, const FVector& InLocation,
		float InVolumeScale = 1.f, float InPitchScale = 1.f);

	/** Увімкнути або зупинити зациклений просторовий звук, прикріплений до актора. */
	static UAudioComponent* SyncLoop(AActor* InOwner, UAudioComponent* InExisting, FName InKey, bool bInShouldPlay);
};
