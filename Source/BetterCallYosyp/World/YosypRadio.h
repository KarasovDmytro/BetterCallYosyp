#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/YosypAudioSettings.h"
#include "YosypRadio.generated.h"

class UAudioComponent;
class USoundBase;

/**
 * Радіо однієї станції (Yosyp Audio -> RadioStations: клуб, ринок): пісні по черзі, по колу. Яка пісня й секунда грає
 * зараз, рахується з часу світу, тож радіо «грає», навіть коли Йосипа поруч немає: поза чутністю звук зупинено, а коли
 * Йосип повертається — пісня стартує з того місця, де мала б бути (а не з початку, як звичайний ембієнт на карті).
 * Карту не змінює: UYosypRadioSubsystem ставить радіо кожної станції на місце її ембієнт-звуку й вимикає його.
 * Приглушення в приміщенні — UYosypIndoorAudioSubsystem (для станцій з bMuffledIndoors).
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypRadio : public AActor
{
	GENERATED_BODY()

public:
	AYosypRadio();

	/** Станція, яку грає радіо. Задати до BeginPlay (так робить UYosypRadioSubsystem). */
	void SetStation(const FYosypRadioStation& InStation);
	const FYosypRadioStation& GetStation() const { return Station; }
	FName GetStationName() const { return Station.Name; }

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Яка пісня й секунда грає в момент InTime (секунди від початку ефіру), якщо пісні йдуть по колу з тривалостями
	 * InDurations. false — плейлист порожній.
	 */
	static bool ComputePosition(const TArray<float>& InDurations, double InTime, int32& OutIndex, float& OutOffset);

	/** Оновити радіо на момент InRadioTime для слухача в InListener: зупинити поза чутністю, запустити потрібну пісню. */
	void UpdateRadio(double InRadioTime, const FVector& InListener);

	/** Час ефіру зараз (секунди світу; зупиняється на паузі разом зі звуком). */
	double GetRadioTime() const;

	/** Дистанція, далі якої радіо не чути (0 — чути всюди). */
	float GetAudibleDistance() const;

	/** Перейняти гучність і затухання ембієнт-звуку, замість якого грає радіо. */
	void CopySettingsFrom(const UAudioComponent* InSource);

	UAudioComponent* GetAudio() const { return Audio; }
	int32 GetSongCount() const { return Songs.Num(); }
	USoundBase* GetSong(int32 InIndex) const { return Songs.IsValidIndex(InIndex) ? Songs[InIndex].Get() : nullptr; }
	float GetSongDuration(int32 InIndex) const { return Durations.IsValidIndex(InIndex) ? Durations[InIndex] : 0.f; }
	bool IsListenerInRange() const { return bInRange; }
	/** Яку пісню й з якої секунди радіо запустило востаннє (тести; -1 — ще не запускало). */
	int32 GetLastStartIndex() const { return LastStartIndex; }
	float GetLastStartOffset() const { return LastStartOffset; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp|Radio")
	TObjectPtr<UAudioComponent> Audio;

	/** Запас до дистанції чутності, щоб на межі звук не вмикався-вимикався. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Radio", meta = (ClampMin = "0"))
	float RangeHysteresis = 300.f;

private:
	void LoadPlaylist();
	void SilenceReplacedAmbient();
	void StartSong(int32 InIndex, float InOffset, double InRadioTime);
	void StopSong();

	UPROPERTY(Transient)
	FYosypRadioStation Station;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> Songs;
	TArray<float> Durations;

	int32 PlayingIndex = INDEX_NONE;
	double LastStartRadioTime = -1.0e9;
	int32 LastStartIndex = INDEX_NONE;
	float LastStartOffset = 0.f;
	bool bInRange = false;
	bool bPlaylistLoaded = false;
	bool bSettingsFromAmbient = false;
};

/** Ставить радіо кожної станції з RadioStations на місце її ембієнт-звуку ReplacesSound. */
UCLASS()
class BETTERCALLYOSYP_API UYosypRadioSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypRadioSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Радіо станції InStation (nullptr — станції немає або на карті немає її звуку). */
	AYosypRadio* GetRadio(FName InStation) const;

private:
	TArray<TWeakObjectPtr<AYosypRadio>> Radios;
};
