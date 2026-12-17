#include "Player/YosypHandsComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypArtSettings.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Player/YosypHealthComponent.h"

namespace YosypHands
{
	// Тривалість випаду: кулак летить уперед, потім повертається в стійку.
	constexpr float PunchOutSeconds = 0.08f;
	constexpr float PunchBackSeconds = 0.2f;
	constexpr float HurtSeconds = 0.6f;
	constexpr float HandScale = 0.75f;
	// Предмет «у руці»: внизу праворуч, трохи менший, ніж на підлозі.
	const FVector HeldItemOffset(30.f, 2.f, 2.f);
	constexpr float HeldItemScale = 0.33f;
	// Сльози застилають очі одразу (бризки в обличчя), а наприкінці розвиднюється за стільки секунд.
	constexpr float TearsOutSeconds = 1.5f;
}

UYosypHandsComponent::UYosypHandsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

UStaticMeshComponent* UYosypHandsComponent::MakeHandPart(const TCHAR* Name, USceneComponent* Parent)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner(), Name);
	Part->SetupAttachment(Parent);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(false);
	Part->bOnlyOwnerSee = true;
	Part->RegisterComponent();
	return Part;
}

void UYosypHandsComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();
	Camera = Owner ? Owner->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		return;
	}
	RightHand = MakeHandPart(TEXT("RightHand"), Camera);
	LeftHand = MakeHandPart(TEXT("LeftHand"), Camera);
	HeldItem = MakeHandPart(TEXT("HeldItem"), RightHand);
	HeldItem->SetVisibility(false);

	const FYosypArtEntry* Art = UYosypArtSettings::Find({TEXT("Hands")});
	SetHandMesh(Art ? Art->Mesh.LoadSynchronous() : nullptr);
	// Руки трохи менші за справжні, щоб не затуляли пів екрана; ліва — дзеркальна копія правої.
	RightHand->SetRelativeScale3D(FVector(YosypHands::HandScale));
	LeftHand->SetRelativeScale3D(FVector(YosypHands::HandScale, -YosypHands::HandScale, YosypHands::HandScale));

	if (UYosypHealthComponent* Health = Owner->FindComponentByClass<UYosypHealthComponent>())
	{
		Health->OnHealthChanged.AddDynamic(this, &UYosypHandsComponent::HandleHealthChanged);
	}
}

void UYosypHandsComponent::SetHandMesh(UStaticMesh* Mesh)
{
	if (RightHand && LeftHand)
	{
		RightHand->SetStaticMesh(Mesh);
		LeftHand->SetStaticMesh(Mesh);
	}
}

void UYosypHandsComponent::PlayPunch(bool bHit)
{
	PunchStartTime = GetWorld()->GetTimeSeconds();
	bPunchHit = bHit;
}

void UYosypHandsComponent::PlayHurt(int32 Damage)
{
	HurtTime = GetWorld()->GetTimeSeconds();
	HurtStrength = FMath::Clamp(Damage / 25.f, 0.4f, 1.f);
	HurtRollSign = FMath::RandBool() ? 1.f : -1.f;
}

void UYosypHandsComponent::HandleHealthChanged(int32 NewHealth, int32 Delta)
{
	if (Delta < 0)
	{
		PlayHurt(-Delta);
	}
}

float UYosypHandsComponent::GetSwingAlpha() const
{
	const float Elapsed = GetWorld() ? float(GetWorld()->GetTimeSeconds() - PunchStartTime) : 1000.f;
	return Elapsed >= 0.f && Elapsed < 0.22f ? 1.f - Elapsed / 0.22f : 0.f;
}

float UYosypHandsComponent::GetHitMarkerAlpha() const
{
	const float Elapsed = GetWorld() ? float(GetWorld()->GetTimeSeconds() - PunchStartTime) : 1000.f;
	return bPunchHit && Elapsed >= 0.f && Elapsed < 0.3f ? 1.f - Elapsed / 0.3f : 0.f;
}

float UYosypHandsComponent::GetPunchPhase() const
{
	const float Elapsed = GetWorld() ? float(GetWorld()->GetTimeSeconds() - PunchStartTime) : 1000.f;
	if (Elapsed < 0.f || Elapsed > YosypHands::PunchOutSeconds + YosypHands::PunchBackSeconds)
	{
		return 0.f;
	}
	if (Elapsed < YosypHands::PunchOutSeconds)
	{
		return FMath::InterpEaseOut(0.f, 1.f, Elapsed / YosypHands::PunchOutSeconds, 2.f);
	}
	return 1.f - FMath::InterpEaseInOut(0.f, 1.f, (Elapsed - YosypHands::PunchOutSeconds) / YosypHands::PunchBackSeconds, 2.f);
}

float UYosypHandsComponent::GetHurtAlpha() const
{
	const float Elapsed = GetWorld() ? float(GetWorld()->GetTimeSeconds() - HurtTime) : 1000.f;
	const float Fresh = Elapsed < YosypHands::HurtSeconds ? HurtStrength * (1.f - Elapsed / YosypHands::HurtSeconds) : 0.f;
	float LowHealth = 0.f;
	if (const UYosypHealthComponent* Health = GetOwner() ? GetOwner()->FindComponentByClass<UYosypHealthComponent>() : nullptr)
	{
		// Менше третини здоров'я — віньєтка не зникає й пульсує.
		const float Ratio = Health->GetMaxHealth() > 0 ? float(Health->GetHealth()) / Health->GetMaxHealth() : 1.f;
		if (Ratio < 0.34f && Ratio > 0.f)
		{
			const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 4.f);
			LowHealth = (0.34f - Ratio) / 0.34f * (0.35f + 0.25f * Pulse);
		}
	}
	return FMath::Clamp(FMath::Max(Fresh, LowHealth), 0.f, 1.f);
}

void UYosypHandsComponent::PlayTears(float Seconds)
{
	TearsTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	TearsSeconds = FMath::Max(0.5f, Seconds);
}

float UYosypHandsComponent::GetTearsAlpha() const
{
	const float Elapsed = GetWorld() ? float(GetWorld()->GetTimeSeconds() - TearsTime) : 1000.f;
	if (Elapsed < 0.f || Elapsed >= TearsSeconds)
	{
		return 0.f;
	}
	return FMath::Clamp((TearsSeconds - Elapsed) / YosypHands::TearsOutSeconds, 0.f, 1.f);
}

void UYosypHandsComponent::UpdateHeldItem()
{
	const UYosypInventoryComponent* Inventory = GetOwner()->FindComponentByClass<UYosypInventoryComponent>();
	const FName Wanted = Inventory && !Inventory->GetSelectedStack().IsEmpty() ? Inventory->GetSelectedStack().ItemId : NAME_None;
	if (Wanted == HeldItemId)
	{
		return;
	}
	HeldItemId = Wanted;
	const FYosypArtEntry* Art = Wanted.IsNone() ? nullptr : UYosypArtSettings::Find({UYosypArtSettings::Key(TEXT("Item"), Wanted)});
	UStaticMesh* Mesh = Art ? Art->Mesh.LoadSynchronous() : nullptr;
	HeldItem->SetStaticMesh(Mesh);
	HeldItem->SetVisibility(Mesh != nullptr);
	if (Mesh)
	{
		HeldItem->SetRelativeLocation(YosypHands::HeldItemOffset);
		HeldItem->SetRelativeRotation(Art->Rotation);
		HeldItem->SetRelativeScale3D(Art->Scale * YosypHands::HeldItemScale);
	}
}

void UYosypHandsComponent::ApplyCameraKick()
{
	const float Elapsed = GetWorld()->GetTimeSeconds() - HurtTime;
	Camera->ClearAdditiveOffset();
	if (Elapsed >= 0.f && Elapsed < YosypHands::HurtSeconds * 0.5f)
	{
		// Короткий поштовх: голова смикається вгору й убік, потім повертається.
		const float Kick = HurtStrength * FMath::Sin(PI * Elapsed / (YosypHands::HurtSeconds * 0.5f));
		Camera->AddAdditiveOffset(FTransform(FRotator(4.f * Kick, 0.f, 6.f * Kick * HurtRollSign)), 0.f);
	}
}

void UYosypHandsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Camera || !RightHand)
	{
		return;
	}

	// Похитування при ходьбі: що швидше, то сильніше.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const float Speed = Pawn ? FMath::Clamp(Pawn->GetVelocity().Size2D() / 550.f, 0.f, 1.f) : 0.f;
	BobTime += DeltaTime * (2.f + 8.f * Speed);
	const FVector Bob(0.f, 1.2f * Speed * FMath::Sin(BobTime * 0.5f), 1.f * FMath::Sin(BobTime) * (0.25f + Speed));

	const float Punch = GetPunchPhase();
	UpdateHeldItem();

	// Руки не висять на екрані весь час: з'являються лише для удару або коли в руці предмет.
	const bool bHolding = HeldItem && HeldItem->GetStaticMesh() != nullptr;
	const bool bPunching = PunchStartTime >= 0.f && Punch > 0.f;
	RightRaise = FMath::FInterpConstantTo(RightRaise, (bHolding || bPunching) ? 1.f : 0.f, DeltaTime, 6.f);
	LeftRaise = FMath::FInterpConstantTo(LeftRaise, bPunching ? 1.f : 0.f, DeltaTime, bPunching ? 12.f : 4.f);
	if (bPunching)
	{
		// Удар має бути видно одразу, без «виїзду» знизу.
		RightRaise = 1.f;
	}
	const auto Lowered = [](float Raise) { return FVector(0.f, 0.f, -35.f * (1.f - FMath::InterpEaseOut(0.f, 1.f, Raise, 2.f))); };
	RightHand->SetVisibility(RightRaise > 0.01f, /*bPropagateToChildren*/ true);
	LeftHand->SetVisibility(LeftRaise > 0.01f);
	if (!bHolding)
	{
		HeldItem->SetVisibility(false);
	}

	// У випаді кулак летить уперед і трохи до центру екрана, де приціл.
	const FVector PunchOffset(PunchReach * Punch, -4.f * Punch, 3.f * Punch);
	const FRotator PunchRotation(-12.f * Punch, 9.f * Punch, 0.f);
	RightHand->SetRelativeLocation(RightHandOffset + Bob + PunchOffset + Lowered(RightRaise));
	RightHand->SetRelativeRotation(RightHandRotation + PunchRotation);
	// Ліва рука в дзеркальній стійці, гойдається у протифазі.
	LeftHand->SetRelativeLocation(FVector(RightHandOffset.X - 3.f, -RightHandOffset.Y, RightHandOffset.Z) + FVector(0.f, -Bob.Y, -Bob.Z) + Lowered(LeftRaise));
	LeftHand->SetRelativeRotation(FRotator(RightHandRotation.Pitch, -RightHandRotation.Yaw, 0.f));

	ApplyCameraKick();
	// Сльози: усе розпливається (кінематографічна глибина різкості з фокусом під носом), блакитнуватий відтінок, голова хитається.
	const float Tears = GetTearsAlpha();
	Camera->PostProcessBlendWeight = Tears;
	if (Tears > 0.f)
	{
		FPostProcessSettings& Settings = Camera->PostProcessSettings;
		Settings.bOverride_DepthOfFieldFocalDistance = true;
		Settings.DepthOfFieldFocalDistance = 2.f;
		Settings.bOverride_DepthOfFieldFstop = true;
		Settings.DepthOfFieldFstop = 0.7f;
		Settings.bOverride_DepthOfFieldMinFstop = true;
		Settings.DepthOfFieldMinFstop = 0.7f;
		Settings.bOverride_SceneColorTint = true;
		Settings.SceneColorTint = FLinearColor(0.82f, 0.9f, 1.f);
		const float Time = GetWorld()->GetTimeSeconds();
		Camera->AddAdditiveOffset(FTransform(FRotator(1.2f * Tears * FMath::Sin(Time * 2.3f), 0.f, 2.5f * Tears * FMath::Sin(Time * 1.7f))), 0.f);
	}
	// Удар відчувається: камера смикається вперед за кулаком, а при влучанні ще й «відскакує».
	Camera->AddAdditiveOffset(FTransform(FRotator(bPunchHit ? 1.5f * Punch : 0.f, 0.f, 0.f), FVector(6.f * Punch, 0.f, 0.f)), 0.f);
}
