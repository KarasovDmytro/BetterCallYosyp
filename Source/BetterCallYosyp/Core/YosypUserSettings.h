#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "YosypUserSettings.generated.h"

/** Канал гучності в налаштуваннях гравця. */
UENUM(BlueprintType)
enum class EYosypVolumeChannel : uint8
{
	/** Музика: радіо клубу. */
	Music,
	/** Звуки: кроки, удари, гроші, обладнання, поліція. */
	Sfx,
	/** Фон: ембієнт на карті (село, ринок). */
	Ambience,
	/** Голоси: озвучені репліки (картки прологу). */
	Voice
};

/**
 * Налаштування гравця, що переживають перезапуск гри: гучність музики, звуків, фону й голосів та чутливість миші.
 * Зберігаються рушієм у Saved/Config/<платформа>/GameUserSettings.ini (не в збереженні гри: «Нова гра» їх не скидає).
 * Клас підключено в Config/DefaultEngine.ini (GameUserSettingsClassName). Гучність застосовує UYosypVolumeSubsystem.
 */
UCLASS(Config = GameUserSettings, ConfigDoNotCheckDefaults)
class BETTERCALLYOSYP_API UYosypUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	/** Налаштування гравця; nullptr, якщо рушій не створив наш клас (тоді діють значення за замовчуванням). */
	static UYosypUserSettings* Get();

	/** Гучність каналу 0..1 (без налаштувань — 1). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Settings")
	static float GetVolume(EYosypVolumeChannel Channel);

	/** Змінити гучність каналу (0..1) і одразу застосувати до всіх ігрових світів. Зберігає лише SaveSettings(). */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Settings")
	static void SetVolume(EYosypVolumeChannel Channel, float Volume);

	/** Множник чутливості миші (MinMouseSensitivity..MaxMouseSensitivity; без налаштувань — 1). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Settings")
	static float GetMouseSensitivity();

	UFUNCTION(BlueprintCallable, Category = "Yosyp|Settings")
	static void SetMouseSensitivity(float Sensitivity);

	/** Записати налаштування на диск. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Settings")
	static void Save();

	virtual void SetToDefaults() override;

	static constexpr float MinMouseSensitivity = 0.2f;
	static constexpr float MaxMouseSensitivity = 3.f;

protected:
	UPROPERTY(Config)
	float MusicVolume = 1.f;

	UPROPERTY(Config)
	float SfxVolume = 1.f;

	UPROPERTY(Config)
	float AmbienceVolume = 1.f;

	UPROPERTY(Config)
	float VoiceVolume = 1.f;

	UPROPERTY(Config)
	float MouseSensitivity = 1.f;
};
