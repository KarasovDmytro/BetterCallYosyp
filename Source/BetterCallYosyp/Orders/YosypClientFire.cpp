// Перцівка в анімованого клієнта (F-02): «самовар», вогонь з рота, біг із палаючою головою до діжки з водою.
// Частина AYosypClient (оголошення — у YosypClient.h), винесена окремо, щоб не роздувати YosypClient.cpp.
// Анімації: Art/Characters/Shared/fire_anims.py (частки кадрів нижче — звідти).

#include "Orders/YosypClient.h"

#include "BetterCallYosyp.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Orders/YosypDrinkEffectComponent.h"
#include "Police/YosypPolice.h"

namespace YosypClientFire
{
	const FName HeadBone(TEXT("head"));
	const FLinearColor Flame(1.f, 0.45f, 0.05f);
	const FLinearColor FlameYellow(1.f, 0.8f, 0.15f);
	const FLinearColor FlameRed(0.95f, 0.15f, 0.03f);
	const FLinearColor Steam(0.85f, 0.87f, 0.9f);
	const FLinearColor Smoke(0.3f, 0.3f, 0.32f);
	const FLinearColor Water(0.45f, 0.65f, 0.95f);

	/** Частки анімацій (кадр / усього кадрів у fire_anims.py). */
	constexpr float BoilCapOff = 20.f / 60.f;
	constexpr float BoilCapBack = 39.f / 60.f;
	constexpr float BreathJetStart = 27.f / 54.f;
	constexpr float BreathJetEnd = 44.f / 54.f;
	constexpr float DunkHeadIn = 24.f / 100.f;
	constexpr float DunkHeadOut = 66.f / 100.f;
	/** Під цю швидкість зроблено цикли (fire_anims.py: RUN_STRIDE, PANIC_FRAMES, WALK_STEP, WALK_FRAMES), см/с. */
	constexpr float PanicAnimSpeed = 187.5f;
	constexpr float WalkAnimSpeed = 64.f;
	/** Зріст, під який задано відступи від кістки голови (дід Михайло), см. */
	constexpr float ReferenceHeight = 165.f;

	constexpr float BurnCooldownSeconds = 1.5f;
	constexpr float ProbeRadius = 25.f;
	constexpr float ProbeHeight = 60.f;
	constexpr float FireTurnSpeed = 540.f;
	constexpr float FxInterval = 0.04f;
}

bool AYosypClient::HasFireAnims() const
{
	return HasAnim(EYosypClientAnim::Boil) && HasAnim(EYosypClientAnim::FireBreath) && HasAnim(EYosypClientAnim::PanicRun)
		&& HasAnim(EYosypClientAnim::Dunk) && HasAnim(EYosypClientAnim::Walk);
}

bool AYosypClient::StartFireSequence(int32 Quality)
{
	if (!bHasCharacter || !bPresent || IsBusyWithDrink() || !HasFireAnims())
	{
		return false;
	}
	CalmDown();
	OneShotLeft = 0.f;
	// Ефект тримаємо самі до кінця сцени: підпис над клієнтом і Blueprint-події лишаються, а кульки — наші.
	DrinkEffect->SetShowStubFire(false);
	DrinkEffect->PlayUntilStopped(EYosypDrinkEffect::FireBreath, Quality);
	WaterActor.Reset();
	BurnCooldowns.Reset();
	bWashed = false;
	bBreathBurned = false;
	PanicTime = 0.f;
	FxAccumulator = 0.f;
	UE_LOG(LogYosyp, Log, TEXT("%s: pertsivka, boiling"), *ClientId.ToString());
	SetFirePhase(EYosypFirePhase::Boil);
	return true;
}

float AYosypClient::GetCharacterScale() const
{
	const USkeletalMesh* SkeletalMesh = CharacterMesh->GetSkeletalMeshAsset();
	return SkeletalMesh ? FMath::Max(0.5f, SkeletalMesh->GetImportedBounds().BoxExtent.Z * 2.f / YosypClientFire::ReferenceHeight) : 1.f;
}

FVector AYosypClient::GetLocalHead() const
{
	if (CharacterMesh->GetBoneIndex(YosypClientFire::HeadBone) == INDEX_NONE)
	{
		return FVector(0.f, 0.f, 136.f * GetCharacterScale());
	}
	return GetActorTransform().InverseTransformPosition(CharacterMesh->GetSocketLocation(YosypClientFire::HeadBone));
}

bool AYosypClient::IsFaceSooty() const
{
	switch (FirePhase)
	{
	case EYosypFirePhase::Panic:
	case EYosypFirePhase::ToWater:
		return true;
	case EYosypFirePhase::Dunk:
	case EYosypFirePhase::Return:
		return !bWashed;
	default:
		return false;
	}
}

void AYosypClient::SetFirePhase(EYosypFirePhase Phase)
{
	FirePhase = Phase;
	FirePhaseTime = 0.f;
	FirePhaseLength = 0.f;
	StuckTime = 0.f;
	switch (Phase)
	{
	case EYosypFirePhase::None:
		HeatLevel = -1000.f;
		WaterActor.Reset();
		WaterStandRadius = 0.f;
		if (DrinkEffect->GetEffect() == EYosypDrinkEffect::FireBreath)
		{
			DrinkEffect->Stop();
		}
		DrinkEffect->SetShowStubFire(true);
		CurrentAnim = EYosypClientAnim::Idle;
		PlayClientAnim(EYosypClientAnim::Idle, true);
		break;
	case EYosypFirePhase::Boil:
		// Не обертається: закипає, дивлячись туди, куди дивився (часто — на Йосипа, що продав перцівку).
		FirePhaseLength = GetAnimLength(EYosypClientAnim::Boil, 2.f);
		CurrentAnim = EYosypClientAnim::Boil;
		PlayClientAnim(EYosypClientAnim::Boil, false);
		break;
	case EYosypFirePhase::Breath:
		FirePhaseLength = GetAnimLength(EYosypClientAnim::FireBreath, 1.8f);
		bBreathBurned = false;
		CurrentAnim = EYosypClientAnim::FireBreath;
		PlayClientAnim(EYosypClientAnim::FireBreath, false);
		break;
	case EYosypFirePhase::Panic:
	case EYosypFirePhase::ToWater:
		HeatLevel = -1000.f;
		if (Phase == EYosypFirePhase::Panic)
		{
			PickPanicTarget();
			NextWaterCheck = FMath::Max(NextWaterCheck, PanicMinSeconds);
		}
		if (CurrentAnim != EYosypClientAnim::PanicRun)
		{
			CurrentAnim = EYosypClientAnim::PanicRun;
			PlayClientAnim(EYosypClientAnim::PanicRun, true, PanicRunSpeed / YosypClientFire::PanicAnimSpeed);
		}
		break;
	case EYosypFirePhase::Dunk:
	{
		const FVector ToWater = WaterCenter - GetActorLocation();
		if (!ToWater.IsNearlyZero())
		{
			SetActorRotation(FRotator(0.f, ToWater.Rotation().Yaw, 0.f));
		}
		FirePhaseLength = GetAnimLength(EYosypClientAnim::Dunk, 3.3f);
		CurrentAnim = EYosypClientAnim::Dunk;
		PlayClientAnim(EYosypClientAnim::Dunk, false);
		break;
	}
	case EYosypFirePhase::Wet:
		bWashed = true;
		FirePhaseLength = WetSeconds;
		CurrentAnim = EYosypClientAnim::Idle;
		PlayClientAnim(EYosypClientAnim::Idle, true);
		break;
	case EYosypFirePhase::Return:
		HeatLevel = -1000.f;
		CurrentAnim = EYosypClientAnim::Walk;
		PlayClientAnim(EYosypClientAnim::Walk, true, FireWalkSpeed / YosypClientFire::WalkAnimSpeed);
		break;
	}
}

void AYosypClient::AbortFire()
{
	if (FirePhase == EYosypFirePhase::None)
	{
		return;
	}
	SetActorLocation(HomeLocation);
	SetActorRotation(FRotator(0.f, RestYaw, 0.f));
	SetFirePhase(EYosypFirePhase::None);
}

bool AYosypClient::IsPathFree(const FVector& From, const FVector& To, const AActor* IgnoreActor) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}
	const FVector Up(0.f, 0.f, YosypClientFire::ProbeHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypClientRun), false, this);
	if (IgnoreActor)
	{
		Params.AddIgnoredActor(IgnoreActor);
	}
	FHitResult Hit;
	if (!World->SweepSingleByObjectType(Hit, From + Up, To + Up, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeSphere(YosypClientFire::ProbeRadius), Params))
	{
		return true;
	}
	return Hit.bStartPenetrating; // уже впритул — дати вийти, а не застрягти назавжди
}

bool AYosypClient::RunToward(const FVector& Target, float Speed, float DeltaSeconds, bool& bBlocked, const AActor* IgnoreActor)
{
	bBlocked = false;
	const FVector Location = GetActorLocation();
	FVector ToTarget = Target - Location;
	ToTarget.Z = 0.f;
	const float Distance = ToTarget.Size();
	const float Step = Speed * DeltaSeconds;
	if (Distance <= FMath::Max(Step, 1.f))
	{
		SetActorLocation(FVector(Target.X, Target.Y, Location.Z));
		return true;
	}
	const FVector Direction = ToTarget / Distance;
	// Прямо, а якщо стіна — дедалі сильніше вбік.
	for (const float Angle : { 0.f, 35.f, -35.f, 70.f, -70.f, 105.f, -105.f })
	{
		const FVector Try = Direction.RotateAngleAxis(Angle, FVector::UpVector);
		const FVector Next = Location + Try * Step;
		if (IsPathFree(Location, Next, IgnoreActor))
		{
			SetActorLocation(Next);
			const FRotator Current = GetActorRotation();
			SetActorRotation(FRotator(0.f, FMath::FixedTurn(Current.Yaw, Try.Rotation().Yaw, YosypClientFire::FireTurnSpeed * DeltaSeconds), 0.f));
			return false;
		}
	}
	bBlocked = true;
	return false;
}

void AYosypClient::PickPanicTarget()
{
	const FVector Location = GetActorLocation();
	RunTarget = HomeLocation;
	for (int32 Attempt = 0; Attempt < 8; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Radius = FMath::FRandRange(FMath::Min(250.f, PanicLeash * 0.5f), PanicLeash);
		const FVector Candidate = HomeLocation + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;
		const FVector To = (Candidate - Location).GetSafeNormal2D();
		if (IsPathFree(Location, Location + To * FMath::Min(150.f, FVector::Dist2D(Candidate, Location))))
		{
			RunTarget = Candidate;
			break;
		}
	}
	PanicRetarget = FMath::FRandRange(1.5f, 3.f);
}

bool AYosypClient::FindWater()
{
	UWorld* World = GetWorld();
	if (!World || WaterTag.IsNone())
	{
		return false;
	}
	const FVector Location = GetActorLocation();
	AActor* Best = nullptr;
	float BestDistance = WaterSearchRadius;
	FVector BestOrigin = FVector::ZeroVector;
	FVector BestExtent = FVector::ZeroVector;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Candidate = *It;
		if (Candidate == this || !Candidate->ActorHasTag(WaterTag))
		{
			continue;
		}
		FVector Origin;
		FVector Extent;
		Candidate->GetActorBounds(false, Origin, Extent);
		const float Distance = FVector::Dist(Origin, Location); // у 3D: вода на іншій висоті (дах, підвал) — не поруч
		if (Distance <= BestDistance)
		{
			Best = Candidate;
			BestDistance = Distance;
			BestOrigin = Origin;
			BestExtent = Extent;
		}
	}
	if (!Best)
	{
		return false;
	}
	WaterActor = Best;
	WaterCenter = FVector(BestOrigin.X, BestOrigin.Y, Location.Z);
	FVector FromWater = (Location - WaterCenter).GetSafeNormal2D();
	if (FromWater.IsNearlyZero())
	{
		FromWater = -GetActorForwardVector().GetSafeNormal2D();
	}
	WaterStandRadius = FMath::Max(BestExtent.X, BestExtent.Y) + DunkStandGap;
	WaterStandPoint = WaterCenter + FromWater * WaterStandRadius;
	// Колодязь може бути за кілька будинків: шлях по NavMesh (як у патруля), без нього — навпростець з обходом стін.
	WaterPath.Reset();
	WaterPathIndex = 0;
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		const FVector NavGoal = WaterCenter + FromWater * (WaterStandRadius + 40.f);
		const UNavigationPath* Path = Nav->GetDefaultNavDataInstance()
			? UNavigationSystemV1::FindPathToLocationSynchronously(World, Location, NavGoal, this) : nullptr;
		if (Path && Path->IsValid() && Path->PathPoints.Num() > 1
			&& (!Path->IsPartial() || FVector::Dist2D(Path->PathPoints.Last(), WaterCenter) <= WaterStandRadius + 120.f))
		{
			WaterPath.Append(Path->PathPoints.GetData() + 1, Path->PathPoints.Num() - 1);
		}
	}
	if (WaterPath.IsEmpty() || FVector::Dist2D(WaterPath.Last(), WaterStandPoint) > 1.f)
	{
		WaterPath.Add(WaterStandPoint);
	}
	UE_LOG(LogYosyp, Log, TEXT("%s: runs to water %s, %.0f cm away, %d waypoints"), *ClientId.ToString(), *Best->GetName(),
		BestDistance, WaterPath.Num());
	return true;
}

FVector AYosypClient::GetWaterWaypoint() const
{
	return WaterPath.IsValidIndex(WaterPathIndex) ? WaterPath[WaterPathIndex] : WaterStandPoint;
}

void AYosypClient::BurnAround(const FVector& Forward, float Range, float HalfAngle)
{
	UWorld* World = GetWorld();
	if (!World || Range <= 0.f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	const FVector Origin = GetActorLocation();
	const FVector Facing = Forward.GetSafeNormal2D();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(HalfAngle, 0.f, 180.f)));
	auto Reaches = [&](const AActor* Target)
	{
		FVector To = Target->GetActorLocation() - Origin;
		To.Z = 0.f;
		const float Distance = To.Size();
		if (Distance > Range)
		{
			return false;
		}
		if (HalfAngle < 180.f && Distance > 1.f && FVector::DotProduct(To / Distance, Facing) < MinDot)
		{
			return false;
		}
		// Крізь стіну не пече.
		FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypClientFire), false, this);
		Params.AddIgnoredActor(Target);
		FHitResult Hit;
		return !World->LineTraceSingleByChannel(Hit, Origin + FVector(0.f, 0.f, 120.f), Target->GetActorLocation(), ECC_Visibility, Params);
	};
	auto Ready = [&](AActor* Target)
	{
		const float* Next = BurnCooldowns.Find(Target);
		if (Next && *Next > Now)
		{
			return false;
		}
		BurnCooldowns.Add(Target, Now + YosypClientFire::BurnCooldownSeconds);
		return true;
	};

	const float ScorchSeconds = UYosypDataLibrary::GetBalanceValue(TEXT("PertsivkaScorchSeconds"), 4.f);
	for (TActorIterator<AYosypPolice> It(World); It; ++It)
	{
		AYosypPolice* Police = *It;
		if (Reaches(Police) && Ready(Police))
		{
			Police->Scorch(ScorchSeconds);
		}
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player && Reaches(Player) && Ready(Player))
	{
		FVector Away = (Player->GetActorLocation() - Origin).GetSafeNormal2D();
		if (Away.IsNearlyZero())
		{
			Away = Facing;
		}
		const float Knockback = UYosypDataLibrary::GetBalanceValue(TEXT("PertsivkaKnockback"), 900.f);
		if (ACharacter* PlayerCharacter = Cast<ACharacter>(Player))
		{
			PlayerCharacter->LaunchCharacter(Away * Knockback + FVector(0.f, 0.f, Knockback * 0.35f), true, true);
		}
		++PlayerKnockbacks;
		UE_LOG(LogYosyp, Log, TEXT("%s: pertsivka fire knocks the player back"), *ClientId.ToString());
	}
}

void AYosypClient::TickFire(float DeltaSeconds)
{
	if (FirePhase == EYosypFirePhase::None)
	{
		return;
	}
	FirePhaseTime += DeltaSeconds;
	const float Alpha = FirePhaseLength > 0.f ? FMath::Clamp(FirePhaseTime / FirePhaseLength, 0.f, 1.f) : 1.f;
	const bool bDone = FirePhaseTime >= FirePhaseLength;
	const float Height = GetCharacterScale() * YosypClientFire::ReferenceHeight;
	const EYosypFirePhase PhaseThisTick = FirePhase;

	switch (FirePhase)
	{
	case EYosypFirePhase::Boil:
		// «Термометр»: червоне піднімається від шиї до маківки.
		HeatLevel = FMath::Lerp(Height * 0.8f, Height + 5.f, FMath::SmoothStep(0.f, 0.85f, Alpha));
		if (bDone)
		{
			SetFirePhase(EYosypFirePhase::Breath);
		}
		break;
	case EYosypFirePhase::Breath:
		HeatLevel = Height + 5.f;
		if (Alpha >= YosypClientFire::BreathJetStart && Alpha <= YosypClientFire::BreathJetEnd)
		{
			BurnAround(GetActorForwardVector(), FireBreathRange, FireBreathHalfAngle);
			bBreathBurned = true;
		}
		else if (bBreathBurned)
		{
			SootAmount = 1.f; // вогонь пройшов крізь вуса
		}
		if (bDone)
		{
			SootAmount = 1.f;
			SetFirePhase(EYosypFirePhase::Panic);
		}
		break;
	case EYosypFirePhase::Panic:
	case EYosypFirePhase::ToWater:
	{
		PanicTime += DeltaSeconds;
		BurnAround(GetActorForwardVector(), FireTouchRadius, 180.f);
		bool bBlocked = false;
		if (FirePhase == EYosypFirePhase::Panic && PanicTime >= PanicMaxSeconds)
		{
			// Вода так і не трапилася — погасло само, лише димить.
			const FVector Top = GetLocalHead() + FVector(0.f, 0.f, 27.f * GetCharacterScale());
			for (int32 Index = 0; Index < 8; ++Index)
			{
				DrinkEffect->SpawnPuff(Top, FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), 90.f),
					YosypClientFire::Smoke, 1.2f, 0.12f, 0.4f);
			}
			UE_LOG(LogYosyp, Log, TEXT("%s: no water found, the fire went out"), *ClientId.ToString());
			SetFirePhase(EYosypFirePhase::Return);
		}
		else if (FirePhase == EYosypFirePhase::Panic)
		{
			const bool bReached = RunToward(RunTarget, PanicRunSpeed, DeltaSeconds, bBlocked);
			PanicRetarget -= DeltaSeconds;
			if (bReached || bBlocked || PanicRetarget <= 0.f)
			{
				PickPanicTarget();
			}
			if (PanicTime >= NextWaterCheck)
			{
				NextWaterCheck = PanicTime + 0.5f;
				if (FindWater())
				{
					SetFirePhase(EYosypFirePhase::ToWater);
				}
			}
		}
		else if (!WaterActor.IsValid())
		{
			SetFirePhase(EYosypFirePhase::Panic); // діжку прибрали з карти
		}
		else
		{
			const FVector Location = GetActorLocation();
			const float DistToWater = FVector::Dist2D(Location, WaterCenter);
			const bool bNearRim = WaterStandRadius > 0.f && DistToWater <= WaterStandRadius + 40.f
				&& IsPathFree(Location, WaterCenter, WaterActor.Get());
			if (bNearRim)
			{
				FVector FromWater = (Location - WaterCenter).GetSafeNormal2D();
				if (FromWater.IsNearlyZero())
				{
					FromWater = -GetActorForwardVector().GetSafeNormal2D();
				}
				WaterStandPoint = WaterCenter + FromWater * WaterStandRadius;
				WaterPathIndex = FMath::Max(0, WaterPath.Num() - 1);
			}
			else
			{
				while (WaterPathIndex + 1 < WaterPath.Num()
					&& FVector::Dist2D(Location, WaterPath[WaterPathIndex]) <= 35.f)
				{
					++WaterPathIndex;
				}
			}
			const bool bReached = RunToward(bNearRim ? WaterStandPoint : GetWaterWaypoint(),
				PanicRunSpeed, DeltaSeconds, bBlocked, bNearRim ? WaterActor.Get() : nullptr);
			StuckTime = bBlocked ? StuckTime + DeltaSeconds : 0.f;
			const bool bAtLastWaypoint = bNearRim || WaterPathIndex + 1 >= WaterPath.Num();
			const bool bAtRim = bNearRim && FVector::Dist2D(GetActorLocation(), WaterCenter) <= WaterStandRadius + 2.f;
			if (bReached && !bAtLastWaypoint)
			{
				++WaterPathIndex;
			}
			else if ((bReached && bAtLastWaypoint) || bAtRim)
			{
				SetActorLocation(FVector(WaterStandPoint.X, WaterStandPoint.Y, GetActorLocation().Z));
				SetFirePhase(EYosypFirePhase::Dunk);
			}
			else if (StuckTime > 2.f)
			{
				NextWaterCheck = PanicTime + 3.f; // не пробитися — ще побігає й гляне знову
				SetFirePhase(EYosypFirePhase::Panic);
			}
		}
		break;
	}
	case EYosypFirePhase::Dunk:
		if (Alpha >= YosypClientFire::DunkHeadOut)
		{
			bWashed = true; // виринув — кіптява змита (вуса — ні)
		}
		if (bDone)
		{
			SetFirePhase(EYosypFirePhase::Wet);
		}
		break;
	case EYosypFirePhase::Wet:
		if (bDone)
		{
			SetFirePhase(EYosypFirePhase::Return);
		}
		break;
	case EYosypFirePhase::Return:
	{
		bool bBlocked = false;
		const bool bReached = RunToward(HomeLocation, FireWalkSpeed, DeltaSeconds, bBlocked);
		StuckTime = bBlocked ? StuckTime + DeltaSeconds : 0.f;
		if (bReached || StuckTime > 4.f)
		{
			SetActorLocation(HomeLocation);
			SetFirePhase(EYosypFirePhase::None); // до свого повороту на карті повертає UpdateFacing
		}
		break;
	}
	default:
		break;
	}
	if (FirePhase == PhaseThisTick)
	{
		EmitFireEffects(DeltaSeconds, Alpha);
	}
}

void AYosypClient::EmitFireEffects(float DeltaSeconds, float Alpha)
{
	using namespace YosypClientFire;
	FxAccumulator += DeltaSeconds;
	const float Scale = GetCharacterScale();
	const FVector Head = GetLocalHead();
	const FVector Top = Head + FVector(0.f, 0.f, 27.f * Scale);
	const FVector Mouth = Head + FVector(11.f * Scale, 0.f, 3.f * Scale);
	auto RandomFlame = []()
	{
		const float Pick = FMath::FRand();
		return Pick < 0.45f ? Flame : (Pick < 0.8f ? FlameYellow : FlameRed);
	};
	int32 Ticks = 0;
	while (FxAccumulator >= FxInterval && Ticks < 6)
	{
		FxAccumulator -= FxInterval;
		++Ticks;
		switch (FirePhase)
		{
		case EYosypFirePhase::Boil:
			if (Alpha > 0.15f)
			{
				// пара з-під кашкета, а коли кашкет злетів — стовпом з маківки
				for (const float Side : { -1.f, 1.f })
				{
					DrinkEffect->SpawnPuff(Head + FVector(0.f, Side * 10.f * Scale, 20.f * Scale),
						FVector(FMath::FRandRange(-15.f, 15.f), Side * 45.f, 90.f), Steam, 0.7f, 0.05f, 0.18f);
				}
			}
			if (Alpha >= BoilCapOff && Alpha <= BoilCapBack)
			{
				DrinkEffect->SpawnPuff(Top, FVector(FMath::FRandRange(-15.f, 15.f), FMath::FRandRange(-15.f, 15.f), 230.f),
					Steam, 0.8f, 0.12f, 0.35f);
			}
			break;
		case EYosypFirePhase::Breath:
			if (Alpha >= BreathJetStart && Alpha <= BreathJetEnd)
			{
				for (int32 Index = 0; Index < 2; ++Index)
				{
					DrinkEffect->SpawnPuff(Mouth, FVector(620.f, FMath::FRandRange(-70.f, 70.f), FMath::FRandRange(-45.f, 25.f)),
						RandomFlame(), 0.55f, 0.08f, 0.5f);
				}
			}
			else if (Alpha > BreathJetEnd)
			{
				DrinkEffect->SpawnPuff(Mouth, FVector(FMath::FRandRange(-10.f, 10.f), FMath::FRandRange(-10.f, 10.f), 60.f),
					Smoke, 0.9f, 0.05f, 0.2f); // димлять обсмалені вуса
			}
			break;
		case EYosypFirePhase::Panic:
		case EYosypFirePhase::ToWater:
			for (int32 Index = 0; Index < 2; ++Index)
			{
				// голова горить; полум'я відстає назад, бо клієнт біжить уперед
				const FVector Jitter(FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-4.f, 4.f));
				DrinkEffect->SpawnPuff(Top + Jitter * Scale,
					FVector(-PanicRunSpeed * 0.5f + FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(140.f, 220.f)),
					RandomFlame(), 0.35f, 0.16f, 0.03f);
			}
			if (Ticks == 1 && FMath::FRand() < 0.3f)
			{
				DrinkEffect->SpawnPuff(Top + FVector(0.f, 0.f, 25.f), FVector(-PanicRunSpeed * 0.4f, 0.f, 90.f), Smoke, 1.f, 0.1f, 0.35f);
			}
			break;
		case EYosypFirePhase::Dunk:
			if (Alpha < DunkHeadIn)
			{
				DrinkEffect->SpawnPuff(Top, FVector(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f), 160.f),
					RandomFlame(), 0.3f, 0.14f, 0.03f);
			}
			else if (Alpha < DunkHeadOut)
			{
				// бульбашки й шипіння пари над водою
				const FVector Surface(DunkStandGap + 20.f, FMath::FRandRange(-12.f, 12.f), 82.f);
				DrinkEffect->SpawnPuff(Surface, FVector(0.f, 0.f, 70.f), FMath::FRand() < 0.5f ? Water : Steam, 0.6f, 0.04f, 0.14f);
			}
			else if (Alpha < DunkHeadOut + 0.06f)
			{
				for (int32 Index = 0; Index < 3; ++Index)
				{
					const FVector Out = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * 260.f;
					DrinkEffect->SpawnPuff(Top - FVector(0.f, 0.f, 10.f), Out + FVector(0.f, 0.f, 150.f), Water, 0.5f, 0.07f, 0.02f);
				}
			}
			else
			{
				DrinkEffect->SpawnPuff(Top, FVector(FMath::FRandRange(-10.f, 10.f), FMath::FRandRange(-10.f, 10.f), 80.f), Steam, 1.f, 0.06f, 0.22f);
			}
			break;
		case EYosypFirePhase::Wet:
			if (FMath::FRand() < 0.35f)
			{
				const FVector Body(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(60.f, 160.f) * Scale);
				DrinkEffect->SpawnPuff(Body, FVector(0.f, 0.f, 50.f), Steam, 1.4f, 0.06f, 0.25f);
			}
			break;
		default:
			break;
		}
	}
}
