#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypIndoorAudioSubsystem.generated.h"

class UAudioComponent;

/**
 * Глушить ембієнт-звуки з карти (Yosyp Audio -> IndoorMuffledSounds) і радіо станцій з bMuffledIndoors (AYosypRadio, клуб), коли Йосип у приміщенні:
 * ноги гравця всередині зони будь-якого AYosypProperty (халупа, підвал, сарай). Тоді звук тихішає й стає «за стіною»
 * (фільтр низьких частот); надворі плавно повертається. Карту не змінює — працює з AAmbientSound, які вже стоять на ній.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypIndoorAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypIndoorAudioSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Чи стоїть гравець зараз у приміщенні. */
	bool IsPlayerIndoors() const { return bIndoors; }
	/** 0 — надворі, 1 — повністю приглушено. */
	float GetIndoorAlpha() const { return IndoorAlpha; }

	/** Приглушені компоненти (тести). */
	TArray<UAudioComponent*> GetMuffledComponents() const;

	/** Негайно застосувати стан без плавного переходу (тести). */
	void ApplyNow();

private:
	void CollectComponents();
	bool ComputeIndoors() const;
	void Apply();

	struct FTracked
	{
		TWeakObjectPtr<UAudioComponent> Component;
		float BaseVolume = 1.f;
	};
	TArray<FTracked> Tracked;
	bool bCollected = false;
	bool bIndoors = false;
	float IndoorAlpha = 0.f;
};
