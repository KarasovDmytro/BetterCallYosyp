// Ефекти напоїв анімованого клієнта поза сценами «синьки» й перцівки (AYosypClient::TickDrinkFx):
// гопак — пил з-під ніг, коли викинута чи високо піднята нога тупає вниз, і кільцем — на приземленні після стрибка
// (ноти й вигуки — UYosypDrinkEffectComponent і GetSpeech);
// хрінівка — білки очей червоніють (параметр EyeRed матеріалу обличчя), сльози б'ють фонтанчиками з кісток
// eye_l/eye_r, а на SneezeTime клієнт чхає (Sneeze): бризки з носа, Йосипа в конусі відкидає й застилає йому очі сльозами.

#include "Orders/YosypClient.h"

#include "BetterCallYosyp.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Orders/YosypDrinkEffectComponent.h"
#include "Player/YosypHandsComponent.h"

namespace YosypClientDrinkFx
{
	const FName PelvisBone(TEXT("pelvis"));
	const FName FootBones[2] = {FName(TEXT("foot_l")), FName(TEXT("foot_r"))};
	const FName EyeBones[2] = {FName(TEXT("eye_l")), FName(TEXT("eye_r"))};
	const FLinearColor Dust(0.62f, 0.54f, 0.40f);
	const FLinearColor Tear(0.6f, 0.8f, 1.f);
	/** За скільки секунд білки червоніють на початку хрінівки й блідніють наприкінці. */
	constexpr float EyeRedRiseSeconds = 0.5f;
	constexpr float EyeRedFadeSeconds = 0.6f;
	/** Як часто бризкають сльози: фонтанчиками (поки очі на лобі) і краплями (набирає повітря, після чиху), с. */
	constexpr float FountainInterval = 0.05f;
	constexpr float DripInterval = 0.25f;
	const FLinearColor Spray(0.85f, 0.93f, 1.f);
	/** Сльози й бризки падають дугою, см/с². */
	constexpr float DropGravity = 520.f;
}

void AYosypClient::TickDrinkFx(float DeltaSeconds)
{
	using namespace YosypClientDrinkFx;
	const EYosypDrinkEffect Effect = DrinkEffect->GetEffect();

	EyeRedAmount = 0.f;
	if (Effect == EYosypDrinkEffect::RedEyes)
	{
		const float Elapsed = DrinkEffect->GetElapsed();
		const float Left = DrinkEffect->GetDuration() - Elapsed;
		EyeRedAmount = FMath::Clamp(FMath::Min(Elapsed / EyeRedRiseSeconds, Left / EyeRedFadeSeconds), 0.f, 1.f);
	}

	const bool bHopak = bHasCharacter && Effect == EYosypDrinkEffect::Hopak && CharacterMesh->GetBoneIndex(PelvisBone) != INDEX_NONE;
	if (!bHopak)
	{
		bHopakKick[0] = bHopakKick[1] = false;
		bHopakJump = false;
	}
	else
	{
		// Простір актора: +X — куди дивиться клієнт, Z = 0 — земля під ногами.
		const FTransform& ActorTransform = GetActorTransform();
		const FVector Pelvis = ActorTransform.InverseTransformPosition(CharacterMesh->GetSocketLocation(PelvisBone));
		const float Kick = HopakKickDistance * GetCharacterScale();
		float LowestFoot = TNumericLimits<float>::Max();
		float HighestFoot = -TNumericLimits<float>::Max();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (CharacterMesh->GetBoneIndex(FootBones[Side]) == INDEX_NONE)
			{
				continue;
			}
			const FVector Foot = ActorTransform.InverseTransformPosition(CharacterMesh->GetSocketLocation(FootBones[Side]));
			const float Forward = Foot.X - Pelvis.X;
			LowestFoot = FMath::Min(LowestFoot, Foot.Z);
			HighestFoot = FMath::Max(HighestFoot, Foot.Z);
			if (!bHopakKick[Side])
			{
				bHopakKick[Side] = Forward > Kick || Foot.Z > Kick;
				continue;
			}
			if (Forward > Kick * 0.5f || Foot.Z > Kick * 0.5f)
			{
				continue;
			}
			// Викинута чи піднята нога тупнула вниз: з-під каблука летить пил.
			bHopakKick[Side] = false;
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const FVector Out = FRotator(0.f, Index * 90.f + FMath::FRandRange(-25.f, 25.f), 0.f).Vector();
				DrinkEffect->SpawnPuff(FVector(Foot.X, Foot.Y, 4.f) + Out * 8.f, Out * 80.f + FVector(0.f, 0.f, 30.f), Dust, 0.7f, 0.06f, 0.2f);
			}
		}
		if (LowestFoot <= HighestFoot)
		{
			if (!bHopakJump)
			{
				bHopakJump = LowestFoot > Kick * 2.f;
			}
			else if (HighestFoot <= Kick * 0.5f)
			{
				// Приземлився після стрибка-розніжки: пил кільцем навколо.
				bHopakJump = false;
				for (int32 Index = 0; Index < 10; ++Index)
				{
					const FVector Out = FRotator(0.f, Index * 36.f + FMath::FRandRange(-12.f, 12.f), 0.f).Vector();
					DrinkEffect->SpawnPuff(FVector(Pelvis.X, Pelvis.Y, 4.f) + Out * 25.f, Out * 130.f + FVector(0.f, 0.f, 40.f), Dust, 0.9f, 0.08f, 0.25f);
				}
			}
		}
	}

	// Хрінівка (лише в клієнта з анімацією RedEyes — у нього є кістки очей).
	if (!bHasCharacter || Effect != EYosypDrinkEffect::RedEyes || !HasAnim(EYosypClientAnim::RedEyes))
	{
		TearAccumulator = 0.f;
		bSneezed = false;
		return;
	}
	const float Elapsed = DrinkEffect->GetElapsed();
	if (!bSneezed && Elapsed >= SneezeTime)
	{
		bSneezed = true;
		Sneeze();
	}
	// Поки очі на лобі — сльози б'ють фонтанчиками вперед і вбік; набираючи повітря й після чиху — лише капають.
	const bool bFountain = Elapsed > 0.3f && Elapsed < SneezeTime - SneezeWindupSeconds;
	const float Interval = bFountain ? FountainInterval : DripInterval;
	TearAccumulator += DeltaSeconds;
	int32 Bursts = 0;
	while (TearAccumulator >= Interval && Bursts++ < 6)
	{
		TearAccumulator -= Interval;
		for (const FName& EyeBone : EyeBones)
		{
			if (CharacterMesh->GetBoneIndex(EyeBone) == INDEX_NONE)
			{
				continue;
			}
			const FVector Eye = GetActorTransform().InverseTransformPosition(CharacterMesh->GetSocketLocation(EyeBone));
			const float Out = Eye.Y >= 0.f ? 1.f : -1.f;
			if (bFountain)
			{
				DrinkEffect->SpawnPuff(Eye + FVector(3.f, Out * 2.f, 0.f),
					FVector(FMath::FRandRange(40.f, 90.f), Out * FMath::FRandRange(90.f, 150.f), FMath::FRandRange(90.f, 170.f)),
					Tear, 0.9f, 0.03f, 0.02f, DropGravity);
			}
			else
			{
				DrinkEffect->SpawnPuff(Eye + FVector(2.f, Out * 2.f, -2.f),
					FVector(FMath::FRandRange(10.f, 30.f), Out * FMath::FRandRange(5.f, 20.f), -20.f), Tear, 0.7f, 0.025f, 0.015f, DropGravity);
			}
		}
	}
}

void AYosypClient::Sneeze()
{
	using namespace YosypClientDrinkFx;
	const float Scale = GetCharacterScale();
	// Кістка head — біля основи черепа; ніс — попереду й трохи вище.
	const FVector Nose = GetLocalHead() + FVector(12.f, 0.f, 9.f) * Scale;
	for (int32 Index = 0; Index < 36; ++Index)
	{
		const FRotator Spread(FMath::FRandRange(-18.f, 8.f), FMath::FRandRange(-SneezeHalfAngle, SneezeHalfAngle) * 0.7f, 0.f);
		DrinkEffect->SpawnPuff(Nose, Spread.Vector() * FMath::FRandRange(320.f, 620.f), Spray, FMath::FRandRange(0.5f, 0.9f), 0.035f, 0.05f, DropGravity);
	}
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const FRotator Spread(FMath::FRandRange(-8.f, 6.f), FMath::FRandRange(-25.f, 25.f), 0.f);
		DrinkEffect->SpawnPuff(Nose + FVector(5.f, 0.f, 0.f), Spread.Vector() * FMath::FRandRange(120.f, 220.f), Spray, 0.8f, 0.07f, 0.28f);
	}

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const FVector Facing = GetActorForwardVector().GetSafeNormal2D();
	FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
	ToPlayer.Z = 0.f;
	const float Distance = ToPlayer.Size();
	const bool bInCone = Distance < 1.f || FVector::DotProduct(ToPlayer / Distance, Facing) >= FMath::Cos(FMath::DegreesToRadians(SneezeHalfAngle));
	if (Distance > SneezeRange || !bInCone)
	{
		return;
	}
	const FVector Away = Distance < 1.f ? Facing : ToPlayer / Distance;
	const float Knockback = UYosypDataLibrary::GetBalanceValue(TEXT("KhrinivkaKnockback"), 450.f);
	if (ACharacter* PlayerCharacter = Cast<ACharacter>(Player))
	{
		PlayerCharacter->LaunchCharacter(Away * Knockback + FVector(0.f, 0.f, Knockback * 0.3f), true, true);
	}
	if (UYosypHandsComponent* Hands = Player->FindComponentByClass<UYosypHandsComponent>())
	{
		Hands->PlayTears(UYosypDataLibrary::GetBalanceValue(TEXT("KhrinivkaTearsSeconds"), 5.f));
	}
	++SneezeHits;
	UE_LOG(LogYosyp, Log, TEXT("%s: khrinivka sneeze hits the player"), *ClientId.ToString());
}
