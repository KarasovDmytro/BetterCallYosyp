#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypClubRadio.generated.h"

class UAudioComponent;
class USoundBase;

/**
 * Радіо клубу: грає пісні з Yosyp Audio -> ClubPlaylist по черзі, по колу. Яка пісня й секунда грає зараз, рахується
 * з часу світу, тож радіо «грає», навіть коли Йосипа поруч немає: поза чутністю звук зупинено, а коли Йосип
 * повертається — пісня стартує з того місця, де мала б бути (а не з початку, як звичайний ембієнт на карті).
 * Карту не змінює: UYosypClubRadioSubsystem ставить радіо на місце ембієнт-звуку ClubRadioReplacesSound і вимикає його.
 * Приглушення в приміщенні — UYosypIndoorAudioSubsystem.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypClubRadio : public AActor
{
	GENERATED_BODY()

public:
	AYosypClubRadio();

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

/** Ставить радіо клубу на місце ембієнт-звуку ClubRadioReplacesSound, якщо на карті ще немає AYosypClubRadio. */
UCLASS()
class BETTERCALLYOSYP_API UYosypClubRadioSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypClubRadioSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	AYosypClubRadio* GetRadio() const { return Radio.Get(); }

private:
	TWeakObjectPtr<AYosypClubRadio> Radio;
};
