// Ефекти напоїв анімованого клієнта поза сценами «синьки» й перцівки (AYosypClient::TickDrinkFx):
// гопак — пил з-під ніг, коли викинута чи високо піднята нога тупає вниз, і кільцем — на приземленні після стрибка
// (ноти й вигуки — UYosypDrinkEffectComponent і GetSpeech);
// хрінівка — білки очей червоніють (параметр EyeRed матеріалу обличчя) і течуть сльози з кісток eye_l/eye_r.

#include "Orders/YosypClient.h"

#include "Components/SkeletalMeshComponent.h"
#include "Orders/YosypDrinkEffectComponent.h"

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
	constexpr float TearInterval = 0.2f;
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

	// Сльози з вирячених очей (лише в клієнта з анімацією RedEyes — у нього є кістки очей).
	if (!bHasCharacter || Effect != EYosypDrinkEffect::RedEyes || !HasAnim(EYosypClientAnim::RedEyes))
	{
		TearAccumulator = 0.f;
		return;
	}
	TearAccumulator += DeltaSeconds;
	int32 Bursts = 0;
	while (TearAccumulator >= TearInterval && Bursts++ < 4)
	{
		TearAccumulator -= TearInterval;
		for (const FName& EyeBone : EyeBones)
		{
			if (CharacterMesh->GetBoneIndex(EyeBone) == INDEX_NONE)
			{
				continue;
			}
			const FVector Eye = GetActorTransform().InverseTransformPosition(CharacterMesh->GetSocketLocation(EyeBone));
			const float Out = Eye.Y >= 0.f ? 1.f : -1.f;
			DrinkEffect->SpawnPuff(Eye + FVector(2.f, Out * 2.f, -2.f),
				FVector(FMath::FRandRange(20.f, 45.f), Out * FMath::FRandRange(15.f, 40.f), FMath::FRandRange(-120.f, -60.f)),
				Tear, 0.6f, 0.025f, 0.015f);
		}
	}
}
