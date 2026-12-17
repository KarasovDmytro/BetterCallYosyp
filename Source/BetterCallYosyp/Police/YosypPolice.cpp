#include "Police/YosypPolice.h"

#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "BetterCallYosyp.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Player/YosypHealthComponent.h"
#include "Police/YosypPoliceSubsystem.h"
#include "Core/YosypArtSettings.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	float PoliceBalance(const TCHAR* Key, float Fallback)
	{
		return UYosypDataLibrary::GetBalanceValue(Key, Fallback);
	}

	/** Завантажити ассет, лише якщо його пакет існує: поки персонажа не імпортовано, без попереджень у лозі. */
	template <typename T>
	T* LoadPoliceAssetIfExists(const TSoftObjectPtr<T>& Asset)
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

	const FName PoliceHandBone(TEXT("hand_r"));
	const FName PoliceForearmBone(TEXT("lowerarm_r"));
}

AYosypPolice::AYosypPolice()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();

	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);
	BaseEyeHeight = 70.f;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetCapsuleComponent());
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
	// Людина-заглушка 180 см по центру капсули.
	Body->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.8f));

	// Анімований персонаж (якщо заданий у Yosyp Art): ступні на дні капсули; Skeletal Mesh дивиться в +Y,
	// тож поворот на -90° дає погляд уздовж +X.
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	CharacterMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.f, -90.f, 0.f));
	CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CharacterMesh->SetGenerateOverlapEvents(false);

	HandProp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandProp"));
	HandProp->SetupAttachment(CharacterMesh);
	HandProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HandProp->SetGenerateOverlapEvents(false);
	HandProp->SetVisibility(false);

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
	Movement->MaxWalkSpeed = 200.f;
}

bool AYosypPolice::ApplyArt()
{
	bool bTint = true;
	if (UYosypArtSettings::Apply(Body, {TEXT("Police")}, bTint))
	{
		// Тіло кріпиться до центру капсули; модель з півотом під ногами опускаємо на половину її висоти.
		Body->AddRelativeLocation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	}
	return bTint;
}

void AYosypPolice::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyArt();
	if (ApplyCharacterArt())
	{
		AttachHandProp();
	}
}

bool AYosypPolice::ApplyCharacterArt()
{
	const FYosypCharacterArtEntry* Entry = UYosypArtSettings::FindCharacter({TEXT("Police")});
	USkeletalMesh* SkeletalMesh = Entry ? LoadPoliceAssetIfExists(Entry->Mesh) : nullptr;
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (!SkeletalMesh || !CharacterMesh)
	{
		Body->SetVisibility(true);
		HandProp->SetVisibility(false);
		return false;
	}
	CharacterArt = *Entry;
	if (CharacterMesh->GetSkeletalMeshAsset() != SkeletalMesh)
	{
		CharacterMesh->SetSkeletalMeshAsset(SkeletalMesh);
	}
	// Статична модель чи циліндр лишаються в Body (їх перевіряє автотест арту), але не видно.
	Body->SetVisibility(false);
	UStaticMesh* PropMesh = LoadPoliceAssetIfExists(CharacterArt.HandProp);
	HandProp->SetStaticMesh(PropMesh);
	HandProp->SetVisibility(PropMesh != nullptr);
	return true;
}

void AYosypPolice::AttachHandProp()
{
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (!HandProp->GetStaticMesh() || CharacterMesh->GetBoneIndex(PoliceHandBone) == INDEX_NONE
		|| CharacterMesh->GetBoneIndex(PoliceForearmBone) == INDEX_NONE)
	{
		HandProp->SetVisibility(false);
		return;
	}
	// Положення рахуємо з пози кісток у просторі меша, тож воно не залежить від того, як орієнтовані осі кісток після імпорту.
	const FTransform Hand = CharacterMesh->GetSocketTransform(PoliceHandBone, RTS_Component);
	const FTransform Forearm = CharacterMesh->GetSocketTransform(PoliceForearmBone, RTS_Component);
	const FVector ArmDirection = (Hand.GetLocation() - Forearm.GetLocation()).GetSafeNormal();
	if (ArmDirection.IsNearlyZero())
	{
		return; // пози кісток ще не пораховано; BeginPlay спробує ще раз
	}
	// Хват посередині кулака (~10 см від зап'ястя); предмет продовжує руку.
	const FVector Grip = Hand.GetLocation() + ArmDirection * 10.f;
	const FTransform PropInMesh(FQuat::FindBetweenNormals(FVector::UpVector, ArmDirection), Grip);
	HandProp->AttachToComponent(CharacterMesh, FAttachmentTransformRules::KeepRelativeTransform, PoliceHandBone);
	HandProp->SetRelativeTransform(PropInMesh.GetRelativeTransform(Hand));
}

void AYosypPolice::LoadAnimations()
{
	const TSoftObjectPtr<UAnimSequence>* Sources[] = {
		&CharacterArt.IdleAnim, &CharacterArt.WalkAnim, &CharacterArt.RunAnim,
		&CharacterArt.AttackAnim, &CharacterArt.StunnedAnim, &CharacterArt.SuspiciousAnim, &CharacterArt.HitAnim };
	static_assert(UE_ARRAY_COUNT(Sources) == static_cast<int32>(EYosypPoliceAnim::Count), "one entry per EYosypPoliceAnim");

	const USkeletalMesh* SkeletalMesh = GetMesh()->GetSkeletalMeshAsset();
	const USkeleton* Skeleton = SkeletalMesh ? SkeletalMesh->GetSkeleton() : nullptr;
	Anims.Reset();
	for (const TSoftObjectPtr<UAnimSequence>* Source : Sources)
	{
		UAnimSequence* Anim = LoadPoliceAssetIfExists(*Source);
		if (Anim && Anim->GetSkeleton() != Skeleton)
		{
			UE_LOG(LogYosyp, Warning, TEXT("%s: %s uses another skeleton, skipped"), *GetName(), *Anim->GetName());
			Anim = nullptr;
		}
		Anims.Add(Anim);
	}
	CurrentAnim = EYosypPoliceAnim::Count;
}

bool AYosypPolice::PlayPoliceAnim(EYosypPoliceAnim Anim, bool bLoop)
{
	const int32 Index = static_cast<int32>(Anim);
	UAnimSequence* Sequence = Anims.IsValidIndex(Index) ? Anims[Index].Get() : nullptr;
	if (!Sequence)
	{
		return false;
	}
	GetMesh()->PlayAnimation(Sequence, bLoop);
	CurrentAnim = Anim;
	return true;
}

void AYosypPolice::UpdateAnimation(float DeltaSeconds)
{
	if (!bHasCharacter || Anims.Num() == 0)
	{
		return;
	}
	if (OneShotLeft > 0.f)
	{
		OneShotLeft -= DeltaSeconds;
		if (OneShotLeft > 0.f && State == EYosypPoliceState::Chase)
		{
			return; // удар чи «отримав удар» догравається; оглушення перериває його одразу
		}
	}

	const float Speed = GetVelocity().Size2D();
	EYosypPoliceAnim Wanted = EYosypPoliceAnim::Idle;
	float Rate = 1.f;
	if (State == EYosypPoliceState::Stunned)
	{
		Wanted = EYosypPoliceAnim::Stunned;
	}
	else if (bWatching)
	{
		Wanted = EYosypPoliceAnim::Suspicious;
	}
	else if (Speed > 20.f)
	{
		// Біг — з середини між швидкостями циклів; play rate підганяє крок під реальну швидкість.
		const float WalkSpeed = FMath::Max(1.f, CharacterArt.WalkAnimSpeed);
		const float RunSpeed = FMath::Max(1.f, CharacterArt.RunAnimSpeed);
		const bool bRun = Speed >= 0.5f * (WalkSpeed + RunSpeed);
		Wanted = bRun ? EYosypPoliceAnim::Run : EYosypPoliceAnim::Walk;
		Rate = FMath::Clamp(Speed / (bRun ? RunSpeed : WalkSpeed), 0.5f, 2.f);
	}

	if (Wanted != CurrentAnim && !PlayPoliceAnim(Wanted, true) && CurrentAnim != EYosypPoliceAnim::Idle)
	{
		PlayPoliceAnim(EYosypPoliceAnim::Idle, true); // потрібної анімації немає — хоча б idle
	}
	GetMesh()->SetPlayRate(Rate);
}

void AYosypPolice::BeginPlay()
{
	Super::BeginPlay();
	SpawnTransform = GetActorTransform();
	DynamicMaterial = ApplyArt() ? Body->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
	bHasCharacter = ApplyCharacterArt();
	if (bHasCharacter)
	{
		AttachHandProp();
		const int32 FaceSlot = CharacterArt.FaceSlot.IsNone() ? INDEX_NONE : GetMesh()->GetMaterialIndex(CharacterArt.FaceSlot);
		// Слот без матеріалу (зламаний імпорт) лишаємо як є: MID з порожнього слоту не створюється.
		if (FaceSlot != INDEX_NONE && GetMesh()->GetMaterial(FaceSlot))
		{
			FaceMaterial = GetMesh()->CreateAndSetMaterialInstanceDynamic(FaceSlot);
		}
		LoadAnimations();
	}

	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	bUseNavigation = Nav && Nav->GetDefaultNavDataInstance() != nullptr;
	UE_CLOG(!bUseNavigation, LogYosyp, Log, TEXT("%s: no NavMesh on the level, moving directly"), *GetName());
	SetState(EYosypPoliceState::Patrol);
}

bool AYosypPolice::CanSee(const AActor* Target) const
{
	if (!Target || State == EYosypPoliceState::Stunned)
	{
		return false;
	}

	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, BaseEyeHeight);
	const FVector TargetLocation = Target->GetActorLocation();
	const ACharacter* TargetCharacter = Cast<ACharacter>(Target);
	const bool bCrouched = TargetCharacter && TargetCharacter->bIsCrouched;

	const float Range = PoliceBalance(TEXT("PoliceSightRange"), 1500.f) * (bCrouched ? PoliceBalance(TEXT("PoliceCrouchSightMult"), 0.5f) : 1.f);
	if (FVector::DistSquared(Eye, TargetLocation) > FMath::Square(Range))
	{
		return false;
	}

	const FVector ToTarget = (TargetLocation - Eye).GetSafeNormal2D();
	const float HalfAngle = PoliceBalance(TEXT("PoliceSightHalfAngle"), 60.f);
	if (FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), ToTarget) < FMath::Cos(FMath::DegreesToRadians(HalfAngle)))
	{
		return false;
	}

	// Стіни, паркани й будь-що між ними закривають огляд.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypPoliceSight), false, this);
	Params.AddIgnoredActor(Target);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, TargetLocation, ECC_Visibility, Params);
}

void AYosypPolice::SetState(EYosypPoliceState NewState)
{
	State = NewState;
	GetCharacterMovement()->MaxWalkSpeed = NewState == EYosypPoliceState::Chase
		? PoliceBalance(TEXT("PoliceChaseSpeed"), 480.f) : PoliceBalance(TEXT("PolicePatrolSpeed"), 200.f);
	if (NewState == EYosypPoliceState::Stunned)
	{
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			AI->StopMovement();
		}
	}
	bMovingWithNav = false;
	UpdateColor();
	SirenAudio = UYosypAudioSettings::SyncLoop(this, SirenAudio, TEXT("PoliceSirenLoop"), State == EYosypPoliceState::Chase);
}

void AYosypPolice::UpdateColor()
{
	if (FaceMaterial)
	{
		FLinearColor Face = FLinearColor::White; // патруль — звичайне обличчя
		if (HitFlashLeft > 0.f)
		{
			Face = FLinearColor(1.f, 0.25f, 0.2f); // щойно отримав удар
		}
		else if (State == EYosypPoliceState::Chase)
		{
			Face = FLinearColor(1.f, 0.45f, 0.4f); // почервонів від злості
		}
		else if (State == EYosypPoliceState::Stunned)
		{
			Face = FLinearColor(0.65f, 0.68f, 0.75f);
		}
		FaceMaterial->SetVectorParameterValue(TEXT("FaceTint"), Face);
	}
	if (!DynamicMaterial)
	{
		return;
	}
	FLinearColor Color(0.1f, 0.2f, 0.7f); // синій — патруль
	if (State == EYosypPoliceState::Chase)
	{
		Color = FLinearColor(0.8f, 0.1f, 0.1f);
	}
	else if (State == EYosypPoliceState::Stunned)
	{
		Color = FLinearColor(0.45f, 0.45f, 0.5f);
	}
	DynamicMaterial->SetVectorParameterValue(TEXT("Color"), Color);
}

void AYosypPolice::StartChase(APawn* Target)
{
	if (!Target)
	{
		return;
	}
	ChaseTarget = Target;
	if (State == EYosypPoliceState::Stunned)
	{
		bChaseAfterStun = true;
		return;
	}
	if (State != EYosypPoliceState::Chase)
	{
		UE_LOG(LogYosyp, Log, TEXT("%s starts a chase"), *GetName());
		SetState(EYosypPoliceState::Chase);
		UYosypAudioSettings::PlayAtLocation(this, TEXT("PoliceWhistle"), GetActorLocation());
	}
}

void AYosypPolice::ReturnToPatrol()
{
	ChaseTarget = nullptr;
	bChaseAfterStun = false;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	if (State == EYosypPoliceState::Chase)
	{
		SetState(EYosypPoliceState::Patrol);
	}
}

void AYosypPolice::ResetForNewDay()
{
	ReturnToPatrol();
	StunLeft = 0.f;
	PunchesTaken = 0;
	AttackCooldownLeft = 0.f;
	PatrolIndex = 0;
	PatrolWaitLeft = 0.f;
	OneShotLeft = 0.f;
	HitFlashLeft = 0.f;
	TeleportTo(SpawnTransform.GetLocation(), SpawnTransform.Rotator());
	SetState(EYosypPoliceState::Patrol);
}

void AYosypPolice::ReceivePunch(APawn* Attacker)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastPunchTime > PoliceBalance(TEXT("PolicePunchMemorySeconds"), 3.f))
	{
		PunchesTaken = 0;
	}
	LastPunchTime = Now;
	++PunchesTaken;

	if (PunchesTaken >= FMath::Max(1, FMath::RoundToInt(PoliceBalance(TEXT("PoliceHitsToStun"), 2.f))))
	{
		PunchesTaken = 0;
		StunLeft = PoliceBalance(TEXT("PoliceStunSeconds"), 3.f);
		const bool bWasChasing = State == EYosypPoliceState::Chase;
		SetState(EYosypPoliceState::Stunned);
		bChaseAfterStun = bWasChasing || bChaseAfterStun;
		UYosypAudioSettings::PlayAtLocation(this, TEXT("PoliceStun"), GetActorLocation());
		UE_LOG(LogYosyp, Log, TEXT("%s stunned"), *GetName());
	}
	else if (State != EYosypPoliceState::Stunned && PlayPoliceAnim(EYosypPoliceAnim::Hit, /*bLoop*/ false))
	{
		// Удар, що ще не оглушив: коротка реакція, потім погоня (ReportAssault нижче).
		GetMesh()->SetPlayRate(1.f);
		OneShotLeft = Anims[static_cast<int32>(EYosypPoliceAnim::Hit)]->GetPlayLength();
	}
	HitFlashLeft = 0.35f;
	UpdateColor();

	// Бити поліцію — завжди привід для погоні.
	if (UYosypPoliceSubsystem* Police = UYosypPoliceSubsystem::Get(this))
	{
		Police->ReportAssault(this, Attacker);
	}
}

void AYosypPolice::Scorch(float Seconds)
{
	if (Seconds <= 0.f)
	{
		return;
	}
	if (State != EYosypPoliceState::Stunned)
	{
		const bool bWasChasing = State == EYosypPoliceState::Chase;
		SetState(EYosypPoliceState::Stunned);
		bChaseAfterStun = bWasChasing || bChaseAfterStun;
	}
	StunLeft = FMath::Max(StunLeft, Seconds);
	PunchesTaken = 0;
	HitFlashLeft = 0.35f;
	UpdateColor();
	UE_LOG(LogYosyp, Log, TEXT("%s scorched by pertsivka fire for %.1f s"), *GetName(), Seconds);
}

bool AYosypPolice::TryAttack()
{
	if (State != EYosypPoliceState::Chase || !ChaseTarget || AttackCooldownLeft > 0.f)
	{
		return false;
	}
	if (FVector::Dist2D(ChaseTarget->GetActorLocation(), GetActorLocation()) > PoliceBalance(TEXT("PoliceAttackRange"), 170.f))
	{
		return false;
	}
	UYosypHealthComponent* Health = ChaseTarget->FindComponentByClass<UYosypHealthComponent>();
	if (!Health || Health->IsDepleted())
	{
		return false;
	}
	AttackCooldownLeft = PoliceBalance(TEXT("PoliceAttackInterval"), 1.f);
	Health->ApplyDamage(FMath::RoundToInt(PoliceBalance(TEXT("PoliceHitDamage"), 25.f)), EYosypDamageSource::Police);
	UYosypAudioSettings::PlayAtLocation(this, TEXT("PunchHit"), ChaseTarget->GetActorLocation());
	if (PlayPoliceAnim(EYosypPoliceAnim::Attack, /*bLoop*/ false))
	{
		GetMesh()->SetPlayRate(1.f);
		OneShotLeft = Anims[static_cast<int32>(EYosypPoliceAnim::Attack)]->GetPlayLength();
	}
	return true;
}

void AYosypPolice::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AttackCooldownLeft = FMath::Max(0.f, AttackCooldownLeft - DeltaSeconds);
	if (HitFlashLeft > 0.f)
	{
		HitFlashLeft -= DeltaSeconds;
		if (HitFlashLeft <= 0.f)
		{
			UpdateColor(); // спалах від удару згас — колір за станом
		}
	}
	bWatching = false; // TickPatrol поставить знову, якщо патрульний придивляється

	switch (State)
	{
	case EYosypPoliceState::Stunned:
		StunLeft -= DeltaSeconds;
		if (StunLeft <= 0.f)
		{
			SetState(bChaseAfterStun && ChaseTarget ? EYosypPoliceState::Chase : EYosypPoliceState::Patrol);
			bChaseAfterStun = false;
		}
		break;
	case EYosypPoliceState::Chase:
		TickChase(DeltaSeconds);
		break;
	default:
		TickPatrol(DeltaSeconds);
		break;
	}
	UpdateAnimation(DeltaSeconds);
}

void AYosypPolice::TickPatrol(float DeltaSeconds)
{
	// Висока підозра: поліцейський зупиняється й придивляється до Йосипа.
	const UYosypPoliceSubsystem* Police = UYosypPoliceSubsystem::Get(this);
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Police && Player && Police->GetAttention() >= PoliceBalance(TEXT("PoliceWatchAttention"), 30.f) && CanSee(Player))
	{
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			AI->StopMovement();
			bMovingWithNav = false;
		}
		FaceTowards(Player->GetActorLocation(), DeltaSeconds);
		bWatching = true;
		return;
	}

	if (PatrolPoints.Num() == 0)
	{
		return; // пост: стоїть і дивиться вперед
	}
	if (PatrolWaitLeft > 0.f)
	{
		PatrolWaitLeft -= DeltaSeconds;
		return;
	}
	const AActor* Point = PatrolPoints[PatrolIndex % PatrolPoints.Num()];
	if (!Point)
	{
		PatrolIndex = (PatrolIndex + 1) % PatrolPoints.Num();
		return;
	}
	// Дійшов: NavMesh зупиняє за радіус прийняття + радіус капсули (≈ 85 см) від точки, тож довіряємо його
	// «вже на місці», а не лише власній відстані (раніше патрульний ставав за 87 см і чекав < 80 см вічно).
	const bool bReached = FVector::Dist2D(Point->GetActorLocation(), GetActorLocation()) < PatrolArriveRadius
		|| MoveTowards(Point->GetActorLocation(), DeltaSeconds);
	if (bReached)
	{
		PatrolIndex = (PatrolIndex + 1) % PatrolPoints.Num();
		PatrolWaitLeft = PoliceBalance(TEXT("PolicePatrolWaitSeconds"), 2.f);
		bMovingWithNav = false;
	}
}

void AYosypPolice::TickChase(float DeltaSeconds)
{
	if (!ChaseTarget)
	{
		ReturnToPatrol();
		return;
	}
	if (!TryAttack())
	{
		if (FVector::Dist2D(ChaseTarget->GetActorLocation(), GetActorLocation()) > PoliceBalance(TEXT("PoliceAttackRange"), 170.f) * 0.7f)
		{
			MoveTowards(ChaseTarget->GetActorLocation(), DeltaSeconds);
		}
		else
		{
			FaceTowards(ChaseTarget->GetActorLocation(), DeltaSeconds);
		}
	}
}

bool AYosypPolice::MoveTowards(const FVector& Destination, float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (bUseNavigation && Now >= DirectMoveUntil)
	{
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			// Ціль рухається, тож шлях оновлюємо щокадру; для кількох патрульних це дешево.
			const EPathFollowingRequestResult::Type Result =
				AI->MoveToLocation(Destination, 50.f, /*bStopOnOverlap*/ true, /*bUsePathfinding*/ true);
			if (Result == EPathFollowingRequestResult::AlreadyAtGoal)
			{
				bMovingWithNav = false;
				return true;
			}
			if (Result == EPathFollowingRequestResult::RequestSuccessful)
			{
				bMovingWithNav = true;
				return false;
			}
			// Шляху немає (точка поза NavMesh, сітку ще не добудовано) — якийсь час іти напряму, а не стояти.
			// Повторний невдалий запит щокадру гасить швидкість, тож NavMesh питаємо знову лише за секунду.
			UE_LOG(LogYosyp, Verbose, TEXT("%s: no path to %s, moving directly"), *GetName(), *Destination.ToCompactString());
			bMovingWithNav = false;
			DirectMoveUntil = Now + 1.f;
		}
	}
	const FVector Direction = (Destination - GetActorLocation()).GetSafeNormal2D();
	AddMovementInput(Direction, 1.f);
	return false;
}

void AYosypPolice::FaceTowards(const FVector& Location, float DeltaSeconds)
{
	const FVector Direction = (Location - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		const FRotator Target = Direction.Rotation();
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Target, DeltaSeconds, 360.f));
	}
}
