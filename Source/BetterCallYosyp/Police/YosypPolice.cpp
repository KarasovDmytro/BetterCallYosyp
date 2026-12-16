#include "Police/YosypPolice.h"

#include "AIController.h"
#include "BetterCallYosyp.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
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
}

void AYosypPolice::BeginPlay()
{
	Super::BeginPlay();
	SpawnTransform = GetActorTransform();
	DynamicMaterial = ApplyArt() ? Body->CreateAndSetMaterialInstanceDynamic(0) : nullptr;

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
}

void AYosypPolice::UpdateColor()
{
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
		UE_LOG(LogYosyp, Log, TEXT("%s stunned"), *GetName());
	}

	// Бити поліцію — завжди привід для погоні.
	if (UYosypPoliceSubsystem* Police = UYosypPoliceSubsystem::Get(this))
	{
		Police->ReportAssault(this, Attacker);
	}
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
	return true;
}

void AYosypPolice::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AttackCooldownLeft = FMath::Max(0.f, AttackCooldownLeft - DeltaSeconds);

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
	if (FVector::Dist2D(Point->GetActorLocation(), GetActorLocation()) < 80.f)
	{
		PatrolIndex = (PatrolIndex + 1) % PatrolPoints.Num();
		PatrolWaitLeft = PoliceBalance(TEXT("PolicePatrolWaitSeconds"), 2.f);
		bMovingWithNav = false;
		return;
	}
	MoveTowards(Point->GetActorLocation(), DeltaSeconds);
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

void AYosypPolice::MoveTowards(const FVector& Destination, float DeltaSeconds)
{
	if (bUseNavigation)
	{
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			// Ціль рухається, тож шлях оновлюємо щокадру; для кількох патрульних це дешево.
			AI->MoveToLocation(Destination, 50.f, /*bStopOnOverlap*/ true, /*bUsePathfinding*/ true);
			bMovingWithNav = true;
			return;
		}
	}
	const FVector Direction = (Destination - GetActorLocation()).GetSafeNormal2D();
	AddMovementInput(Direction, 1.f);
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
