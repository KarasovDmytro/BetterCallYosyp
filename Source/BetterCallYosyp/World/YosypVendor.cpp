#include "World/YosypVendor.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "BetterCallYosyp.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Людина-заглушка й капсула: продавчиня 155 см. */
	constexpr float VendorHeight = 155.f;
	constexpr float VendorRadius = 30.f;
	const FName FaceTintParam(TEXT("FaceTint"));

	/** Завантажити ассет, лише якщо його пакет існує: поки персонажа не імпортовано, без попереджень у лозі. */
	template <typename T>
	T* LoadVendorAssetIfExists(const TSoftObjectPtr<T>& Asset)
	{
		if (Asset.IsNull())
		{
			return nullptr;
		}
		if (T* Loaded = Asset.Get())
		{
			return Loaded;
		}
		if (!FPackageName::DoesPackageExist(Asset.ToSoftObjectPath().GetLongPackageName()))
		{
			return nullptr;
		}
		return Asset.LoadSynchronous();
	}
}

AYosypVendor::AYosypVendor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->SetupAttachment(Root);
	Capsule->InitCapsuleSize(VendorRadius, VendorHeight * 0.5f);
	Capsule->SetRelativeLocation(FVector(0.f, 0.f, VendorHeight * 0.5f));
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	Capsule->SetGenerateOverlapEvents(false);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CylinderMesh.Succeeded())
	{
		Body->SetStaticMesh(CylinderMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Body->SetMaterial(0, ShapeMaterial.Object);
	}
	// Циліндр 100 см заввишки з центром у точці компонента: піднімаємо на половину висоти людини.
	Body->SetRelativeScale3D(FVector(0.6f, 0.6f, VendorHeight / 100.f));
	Body->SetRelativeLocation(FVector(0.f, 0.f, VendorHeight * 0.5f));

	// Анімований персонаж: ступні в точці актора (на підлозі); Skeletal Mesh дивиться в +Y, тож -90° дає погляд уздовж +X.
	CharacterMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterMesh"));
	CharacterMesh->SetupAttachment(Root);
	CharacterMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CharacterMesh->SetGenerateOverlapEvents(false);
	CharacterMesh->SetVisibility(false);
}

void AYosypVendor::ApplyArt()
{
	bool bTint = false;
	// Apply ставить статичну модель на Offset від точки актора (на підлозі), тож модель з півотом «під ногами»
	// стоїть із нульовим зсувом, а не в центрі циліндра.
	UYosypArtSettings::Apply(Body, {UYosypArtSettings::Key(TEXT("Vendor"), VendorId), TEXT("Vendor")}, bTint);
}

bool AYosypVendor::ApplyCharacterArt()
{
	const FYosypCharacterArtEntry* Entry = UYosypArtSettings::FindCharacter({UYosypArtSettings::Key(TEXT("Vendor"), VendorId), TEXT("Vendor")});
	USkeletalMesh* SkeletalMesh = Entry ? LoadVendorAssetIfExists(Entry->Mesh) : nullptr;
	if (!SkeletalMesh)
	{
		Body->SetVisibility(true);
		CharacterMesh->SetVisibility(false);
		return false;
	}
	CharacterArt = *Entry;
	if (CharacterMesh->GetSkeletalMeshAsset() != SkeletalMesh)
	{
		CharacterMesh->SetSkeletalMeshAsset(SkeletalMesh);
	}
	CharacterMesh->SetVisibility(true);
	Body->SetVisibility(false);
	return true;
}

void AYosypVendor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	ApplyCharacterArt();
}

void AYosypVendor::LoadAnimations()
{
	const TSoftObjectPtr<UAnimSequence>* Sources[] = {&CharacterArt.IdleAnim, &CharacterArt.TalkAnim, &CharacterArt.AngryAnim};
	static_assert(UE_ARRAY_COUNT(Sources) == static_cast<int32>(EYosypVendorReaction::Angry) + 1, "one entry per EYosypVendorReaction");

	const USkeletalMesh* SkeletalMesh = CharacterMesh->GetSkeletalMeshAsset();
	const USkeleton* Skeleton = SkeletalMesh ? SkeletalMesh->GetSkeleton() : nullptr;
	Anims.Reset();
	for (const TSoftObjectPtr<UAnimSequence>* Source : Sources)
	{
		UAnimSequence* Anim = LoadVendorAssetIfExists(*Source);
		if (Anim && Anim->GetSkeleton() != Skeleton)
		{
			UE_LOG(LogYosyp, Warning, TEXT("%s: %s uses another skeleton, skipped"), *GetName(), *Anim->GetName());
			Anim = nullptr;
		}
		Anims.Add(Anim);
	}
}

bool AYosypVendor::PlayVendorAnim(EYosypVendorReaction Anim, bool bLoop)
{
	const int32 Index = static_cast<int32>(Anim);
	UAnimSequence* Sequence = Anims.IsValidIndex(Index) ? Anims[Index].Get() : nullptr;
	if (!bHasCharacter || !Sequence)
	{
		return false;
	}
	CharacterMesh->PlayAnimation(Sequence, bLoop);
	return true;
}

void AYosypVendor::SetFaceTint(const FLinearColor& Tint)
{
	if (FaceMaterial)
	{
		FaceMaterial->SetVectorParameterValue(FaceTintParam, Tint);
	}
}

void AYosypVendor::BeginPlay()
{
	Super::BeginPlay();
	BaseYaw = GetActorRotation().Yaw;
	ApplyArt();
	bHasCharacter = ApplyCharacterArt();
	if (bHasCharacter)
	{
		const int32 FaceSlot = CharacterArt.FaceSlot.IsNone() ? INDEX_NONE : CharacterMesh->GetMaterialIndex(CharacterArt.FaceSlot);
		// Слот без матеріалу (зламаний імпорт) лишаємо як є: MID з порожнього слоту не створюється.
		if (FaceSlot != INDEX_NONE && CharacterMesh->GetMaterial(FaceSlot))
		{
			FaceMaterial = CharacterMesh->CreateAndSetMaterialInstanceDynamic(FaceSlot);
		}
		LoadAnimations();
		PlayVendorAnim(EYosypVendorReaction::None, true);
	}
}

void AYosypVendor::React(EYosypVendorReaction NewReaction)
{
	if (NewReaction == EYosypVendorReaction::None)
	{
		Reaction = EYosypVendorReaction::None;
		ReactionLeft = 0.f;
		SetFaceTint(FLinearColor::White);
		PlayVendorAnim(EYosypVendorReaction::None, true);
		return;
	}
	if (NewReaction == EYosypVendorReaction::Talk && Reaction == EYosypVendorReaction::Angry)
	{
		return; // спершу хай догорить обурення
	}
	if (NewReaction == EYosypVendorReaction::Talk && Reaction == EYosypVendorReaction::Talk)
	{
		ReactionLeft = TalkDuration; // ще одна покупка — розмова триває, анімацію не перезапускаємо
		return;
	}

	Reaction = NewReaction;
	if (NewReaction == EYosypVendorReaction::Angry)
	{
		const int32 Index = static_cast<int32>(NewReaction);
		const UAnimSequence* Sequence = Anims.IsValidIndex(Index) ? Anims[Index].Get() : nullptr;
		ReactionLeft = Sequence ? Sequence->GetPlayLength() : 1.8f;
		SetFaceTint(AngryFaceTint);
		PlayVendorAnim(NewReaction, false);
	}
	else
	{
		ReactionLeft = TalkDuration;
		SetFaceTint(FLinearColor::White);
		PlayVendorAnim(NewReaction, true);
	}
	OnReaction(NewReaction);
}

void AYosypVendor::NotifyNearby(const AActor* Source, EYosypVendorReaction NewReaction)
{
	UWorld* World = Source ? Source->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	const FVector At = Source->GetActorLocation();
	for (TActorIterator<AYosypVendor> It(World); It; ++It)
	{
		if (FVector::DistSquared2D(It->GetActorLocation(), At) <= FMath::Square(It->ReactRadius))
		{
			It->React(NewReaction);
		}
	}
}

void AYosypVendor::UpdateFacing(float DeltaSeconds)
{
	float WantedYaw = BaseYaw;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player)
	{
		const FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
		if (ToPlayer.SizeSquared2D() <= FMath::Square(FaceRadius) && !ToPlayer.IsNearlyZero())
		{
			const float LookYaw = ToPlayer.Rotation().Yaw;
			const float Delta = FMath::Clamp(FRotator::NormalizeAxis(LookYaw - BaseYaw), -MaxTurnYaw, MaxTurnYaw);
			WantedYaw = BaseYaw + Delta;
		}
	}
	const FRotator Current = GetActorRotation();
	const float NewYaw = FMath::FixedTurn(Current.Yaw, WantedYaw, TurnSpeed * DeltaSeconds);
	if (!FMath::IsNearlyEqual(FRotator::NormalizeAxis(NewYaw - Current.Yaw), 0.f, 0.01f))
	{
		SetActorRotation(FRotator(Current.Pitch, NewYaw, Current.Roll));
	}
}

void AYosypVendor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Reaction != EYosypVendorReaction::None)
	{
		ReactionLeft -= DeltaSeconds;
		if (ReactionLeft <= 0.f)
		{
			React(EYosypVendorReaction::None);
		}
	}
	UpdateFacing(DeltaSeconds);
}
