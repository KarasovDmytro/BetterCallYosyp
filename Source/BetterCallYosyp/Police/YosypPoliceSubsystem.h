#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypPoliceSubsystem.generated.h"

class AYosypPolice;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FYosypChaseSignature);

/**
 * Увага поліції (F-05.6) і погоня (F-05.2–F-05.3). Рішення команди 16.12.2026 — «підозра + погоня»:
 *  - поліцейський бачить Йосипа з напоєм у руці — увага повільно росте до PoliceSuspicionCap, погоні ще немає;
 *    поза зором спадає; висока підозра змушує патрульного зупинитися й придивитися;
 *  - поліцейський бачить продаж (або удар по колезі) — увага на максимум, погоня;
 *  - у погоні: хтось бачить Йосипа — увага на максимумі й інші, хто бачить, приєднуються;
 *    ніхто не бачить — спадає (PoliceChaseDecayPerSecond); до нуля — втеча;
 *    у дворі (AYosypYard) поза зором — втеча одразу.
 * HUD показує шкалу, лише коли увага > 0.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypPoliceSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypPoliceSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** 0..PoliceAttentionMax. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Police")
	float GetAttention() const { return Attention; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Police")
	float GetMaxAttention() const;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Police")
	bool IsChaseActive() const { return bChase; }

	/** Коли востаннє вдалося втекти (реальний час світу) — для повідомлення на HUD. */
	float GetLastEscapeTime() const { return LastEscapeTime; }

	/** Йосип щойно продав напій: кожен, хто це бачить, починає погоню. Повертає, чи хтось бачив. */
	bool ReportSale(APawn* Seller);

	/** Йосип ударив поліцейського: той (і всі, хто бачить) у погоню. */
	void ReportAssault(AYosypPolice* Victim, APawn* Attacker);

	/** Чи бачить Йосипа хоч один поліцейський. */
	bool IsSeenByAnyPolice(const APawn* Player) const;

	/** Погоню закінчено втечею: усі повертаються до патрулювання. */
	void Escape();

	/** Новий день, арешт: увага на нуль, патрульні на своїх місцях. */
	void ResetForNewDay();

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Police")
	FYosypChaseSignature OnChaseStarted;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Police")
	FYosypChaseSignature OnEscaped;

private:
	void BeginChase(APawn* Player, const TArray<AYosypPolice*>& Witnesses);

	float Attention = 0.f;
	bool bChase = false;
	float LastEscapeTime = -1000.f;
};
