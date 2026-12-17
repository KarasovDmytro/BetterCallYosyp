#pragma once

#include "CoreMinimal.h"
#include "Core/YosypUserSettings.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypVolumeSubsystem.generated.h"

/**
 * Гучність за каналами з налаштувань гравця (UYosypUserSettings): музика, звуки, фон.
 * Кожен звук гри грає з класом звуку свого каналу (Yosyp Audio -> MusicSoundClass / SfxSoundClass / AmbienceSoundClass):
 * звуки з UYosypAudioSettings — Sfx, радіо клубу — Music, AAmbientSound на карті — Ambience (призначається тут на старті,
 * карту не змінює). Гучність каналу — перевизначення класу в міксі VolumeMix, тож повзунок діє одразу й на те, що вже грає.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypVolumeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypVolumeSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Застосувати гучності з налаштувань гравця до міксу цього світу. */
	void ApplyVolumes();

	/** Призначити клас каналу Ambience звукам AAmbientSound на карті (ті, що вже грають, перезапускаються). */
	void TagAmbientSounds();

private:
	bool bMixPushed = false;
};
