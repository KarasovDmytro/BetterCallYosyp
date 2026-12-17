#include "Orders/YosypClient.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "BetterCallYosyp.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Core/YosypDataLibrary.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypDrinkEffectComponent.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypHealthComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "Core/YosypArtSettings.h"
#include "UObject/ConstructorHelpers.h"
#include "World/YosypTimeSubsystem.h"
#include "World/YosypPrologueSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypClient"

namespace
{
	const FName ClientHandBone(TEXT("hand_r"));
	const FName ClientForearmBone(TEXT("lowerarm_r"));
	const FName ClientFaceTintParam(TEXT("FaceTint"));
	const FName ClientHeatLevelParam(TEXT("HeatLevel"));
	const FName ClientHeatTintParam(TEXT("HeatTint"));
	const FName ClientSootParam(TEXT("Soot"));
	const FName ClientEyeRedParam(TEXT("EyeRed"));
	/** Швидкість, під яку зроблено цикл ходьби клієнтів (Walk, Art/Characters/Shared/fire_anims.py), см/с:
	 *  play rate = швидкість / це, щоб ступні не ковзали (те саме, що YosypClientFire::WalkAnimSpeed). */
	constexpr float ClientWalkAnimSpeed = 64.f;

	/** Завантажити ассет, лише якщо його пакет існує: поки персонажа не імпортовано, без попереджень у лозі. */
	template <typename T>
	T* LoadClientAssetIfExists(const TSoftObjectPtr<T>& Asset)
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

AYosypClient::AYosypClient()
{
	// Тік потрібен лише анімованому персонажу (вибір анімації, поворот до Йосипа); вмикається в BeginPlay.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}
	// Людина-заглушка: 60 см у діаметрі, 180 см заввишки, стоїть на підлозі.
	Mesh->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.8f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 90.f));

	DrinkEffect = CreateDefaultSubobject<UYosypDrinkEffectComponent>(TEXT("DrinkEffect"));

	// Анімований персонаж: ступні в точці актора (на підлозі); Skeletal Mesh дивиться в +Y, тож -90° дає погляд уздовж +X.
	CharacterMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterMesh"));
	CharacterMesh->SetupAttachment(Root);
	CharacterMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CharacterMesh->SetGenerateOverlapEvents(false);
	CharacterMesh->SetVisibility(false);

	HandProp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandProp"));
	HandProp->SetupAttachment(CharacterMesh);
	HandProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HandProp->SetGenerateOverlapEvents(false);
	HandProp->SetVisibility(false);

	DrunkSpeech = LOCTEXT("DrunkSpeech", "Фух, щось мені поганенько стало…");
	TripSpeech = LOCTEXT("TripSpeech", "Ой-ой-ой… БАБАХ!");
	TripSitSpeech = LOCTEXT("TripSitSpeech", "Хто тут поставив цю сходинку…");
	BoilSpeech = LOCTEXT("BoilSpeech", "О-ох… пече… ПЕЧЕ-Е-Е!");
	PanicSpeech = LOCTEXT("PanicSpeech", "Води! Води-и-и!");
	WetSpeech = LOCTEXT("WetSpeech", "Фу-ух… Оце пробрало!");
	WallSpeech = LOCTEXT("WallSpeech", "Фух… піду я перепочину");
	HopakSpeech = {LOCTEXT("HopakSpeech1", "Гоп! Гоп! Гоп!"), LOCTEXT("HopakSpeech2", "Ех, розгуляйся, душа!"),
		LOCTEXT("HopakSpeech3", "А ну, розступись!"), LOCTEXT("HopakSpeech4", "Іх-ха-а!")};
	RedEyesSpeech = LOCTEXT("RedEyesSpeech", "Ох… аж очі на лоба полізли!");
	SneezeWindupSpeech = LOCTEXT("SneezeWindupSpeech", "А… а-а… а-а-а…");
	SneezeSpeech = LOCTEXT("SneezeSpeech", "А-А-АПЧХИ-И-И!");
	KettleHeatSpeech = LOCTEXT("KettleHeatSpeech", "Ух… пече-е-е…");
	KettleWhistleSpeech = LOCTEXT("KettleWhistleSpeech", "Ф'Ю-Ю-Ю-Ю-Ю!");
	KettleExhaleSpeech = LOCTEXT("KettleExhaleSpeech", "Фу-у-ух… аж пара з вух пішла!");
}

bool AYosypClient::ApplyCharacterArt()
{
	const FYosypCharacterArtEntry* Entry = UYosypArtSettings::FindCharacter({UYosypArtSettings::Key(TEXT("Client"), ClientId), TEXT("Client")});
	USkeletalMesh* SkeletalMesh = Entry ? LoadClientAssetIfExists(Entry->Mesh) : nullptr;
	if (!SkeletalMesh)
	{
		Mesh->SetVisibility(true);
		CharacterMesh->SetVisibility(false);
		HandProp->SetVisibility(false);
		return false;
	}
	CharacterArt = *Entry;
	if (CharacterMesh->GetSkeletalMeshAsset() != SkeletalMesh)
	{
		CharacterMesh->SetSkeletalMeshAsset(SkeletalMesh);
	}
	CharacterMesh->SetVisibility(true);
	// Заглушку не видно, але її колізія лишається: по ній Йосип наводиться на клієнта (E, ЛКМ).
	Mesh->SetVisibility(false);
	UStaticMesh* PropMesh = LoadClientAssetIfExists(CharacterArt.HandProp);
	HandProp->SetStaticMesh(PropMesh);
	HandProp->SetVisibility(PropMesh != nullptr);
	return true;
}

void AYosypClient::AttachHandProp()
{
	if (!HandProp->GetStaticMesh() || CharacterMesh->GetBoneIndex(ClientHandBone) == INDEX_NONE
		|| CharacterMesh->GetBoneIndex(ClientForearmBone) == INDEX_NONE)
	{
		HandProp->SetVisibility(false);
		return;
	}
	// Як у AYosypPolice: положення з пози кісток у просторі меша, тож не залежить від осей кісток після імпорту.
	const FTransform Hand = CharacterMesh->GetSocketTransform(ClientHandBone, RTS_Component);
	const FTransform Forearm = CharacterMesh->GetSocketTransform(ClientForearmBone, RTS_Component);
	const FVector ArmDirection = (Hand.GetLocation() - Forearm.GetLocation()).GetSafeNormal();
	if (ArmDirection.IsNearlyZero())
	{
		return;
	}
	// Хват посередині кулака (~10 см від зап'ястя); ціпок продовжує передпліччя (анімації ставлять кінчик на підлогу).
	const FVector Grip = Hand.GetLocation() + ArmDirection * 10.f;
	const FTransform PropInMesh(FQuat::FindBetweenNormals(FVector::UpVector, ArmDirection), Grip);
	HandProp->AttachToComponent(CharacterMesh, FAttachmentTransformRules::KeepRelativeTransform, ClientHandBone);
	HandProp->SetRelativeTransform(PropInMesh.GetRelativeTransform(Hand));
}

void AYosypClient::LoadCharacterAnimations()
{
	// Порядок — як у EYosypClientAnim. Hit — HitAnim, а в старих записах без нього — StunnedAnim.
	const TSoftObjectPtr<UAnimSequence>& HitSource = CharacterArt.HitAnim.IsNull() ? CharacterArt.StunnedAnim : CharacterArt.HitAnim;
	const TSoftObjectPtr<UAnimSequence>* Sources[] = {
		&CharacterArt.IdleAnim, &CharacterArt.TalkAnim, &CharacterArt.AngryAnim,
		&CharacterArt.AttackAnim, &HitSource, &CharacterArt.HopakAnim,
		&CharacterArt.WoozyAnim, &CharacterArt.SitDownAnim, &CharacterArt.SitAnim,
		&CharacterArt.LieDownAnim, &CharacterArt.SleepAnim, &CharacterArt.GetUpAnim, &CharacterArt.ShuffleAnim,
		&CharacterArt.BoilAnim, &CharacterArt.FireBreathAnim, &CharacterArt.PanicRunAnim, &CharacterArt.DunkAnim, &CharacterArt.WalkAnim,
		&CharacterArt.WallSitDownAnim, &CharacterArt.WallSitAnim, &CharacterArt.WallLieDownAnim, &CharacterArt.WallSleepAnim,
		&CharacterArt.WallGetUpAnim, &CharacterArt.RedEyesAnim,
		&CharacterArt.CounterSitDownAnim, &CharacterArt.CounterSitAnim, &CharacterArt.CounterLieDownAnim, &CharacterArt.CounterSleepAnim,
		&CharacterArt.CounterGetUpAnim, &CharacterArt.EarSmokeAnim,
		&CharacterArt.TripFallAnim, &CharacterArt.TripSitAnim, &CharacterArt.TripLieDownAnim, &CharacterArt.TripSleepAnim,
		&CharacterArt.TripGetUpAnim };
	static_assert(UE_ARRAY_COUNT(Sources) == static_cast<int32>(EYosypClientAnim::Count), "one entry per EYosypClientAnim");

	const USkeletalMesh* SkeletalMesh = CharacterMesh->GetSkeletalMeshAsset();
	const USkeleton* Skeleton = SkeletalMesh ? SkeletalMesh->GetSkeleton() : nullptr;
	Anims.Reset();
	for (const TSoftObjectPtr<UAnimSequence>* Source : Sources)
	{
		UAnimSequence* Anim = LoadClientAssetIfExists(*Source);
		if (Anim && Anim->GetSkeleton() != Skeleton)
		{
			UE_LOG(LogYosyp, Warning, TEXT("%s: %s uses another skeleton, skipped"), *GetName(), *Anim->GetName());
			Anim = nullptr;
		}
		Anims.Add(Anim);
	}
}

bool AYosypClient::PlayClientAnim(EYosypClientAnim Anim, bool bLoop, float PlayRate)
{
	const int32 Index = static_cast<int32>(Anim);
	UAnimSequence* Sequence = Anims.IsValidIndex(Index) ? Anims[Index].Get() : nullptr;
	if (!bHasCharacter || !Sequence)
	{
		return false;
	}
	CharacterMesh->PlayAnimation(Sequence, bLoop);
	CharacterMesh->SetPlayRate(PlayRate);
	if (PlayRate < 0.f && !bLoop)
	{
		CharacterMesh->SetPosition(Sequence->GetPlayLength(), false); // задом наперед — з кінця
	}
	return true;
}

bool AYosypClient::IsTalkingWithPlayer() const
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UYosypBargainComponent* Bargain = Player ? Player->FindComponentByClass<UYosypBargainComponent>() : nullptr;
	return Bargain && Bargain->GetClient() == this;
}

void AYosypClient::PlayOneShot(EYosypClientAnim Anim)
{
	const int32 Index = static_cast<int32>(Anim);
	const UAnimSequence* Sequence = Anims.IsValidIndex(Index) ? Anims[Index].Get() : nullptr;
	CurrentAnim = Anim;
	OneShotLeft = Sequence ? Sequence->GetPlayLength() : 1.f;
	PlayClientAnim(Anim, false);
}

void AYosypClient::UpdateAnimState(float DeltaSeconds)
{
	if (IsBusyWithDrink())
	{
		return; // анімації «синьки» й перцівки вибирають TickDrunk і TickFire
	}
	if (OneShotLeft > 0.f)
	{
		OneShotLeft -= DeltaSeconds;
		if (OneShotLeft > 0.f)
		{
			return; // удар чи реакцію на удар догравати до кінця
		}
	}
	EYosypClientAnim Wanted = EYosypClientAnim::Idle;
	if (DrinkEffect->GetEffect() == EYosypDrinkEffect::Hopak)
	{
		Wanted = EYosypClientAnim::Hopak;
	}
	else if (DrinkEffect->GetEffect() == EYosypDrinkEffect::RedEyes && HasAnim(EYosypClientAnim::RedEyes))
	{
		Wanted = EYosypClientAnim::RedEyes;
	}
	else if (DrinkEffect->GetEffect() == EYosypDrinkEffect::EarSmoke && HasAnim(EYosypClientAnim::EarSmoke))
	{
		Wanted = EYosypClientAnim::EarSmoke;
	}
	else if (bAggressive)
	{
		Wanted = EYosypClientAnim::Angry;
	}
	else if (IsTalkingWithPlayer())
	{
		Wanted = EYosypClientAnim::Talk;
	}
	// Після Attack/Hit CurrentAnim завжди відрізняється від циклічної, тож цикл перезапуститься.
	if (Wanted != CurrentAnim)
	{
		CurrentAnim = Wanted;
		// Хрінівка й «чайник» — одна анімація на весь ефект (чих на SneezeTime, пара з вух), не цикл.
		PlayClientAnim(Wanted, Wanted != EYosypClientAnim::RedEyes && Wanted != EYosypClientAnim::EarSmoke);
	}
	OneShotLeft = 0.f;
}

FLinearColor AYosypClient::GetFaceTint() const
{
	if (HitFlashLeft > 0.f)
	{
		return HitFlashTint;
	}
	if (FirePhase != EYosypFirePhase::None)
	{
		return IsFaceSooty() ? SootFaceTint : FLinearColor::White; // «самовар» показує HeatLevel
	}
	if (DrunkPhase != EYosypDrunkPhase::None)
	{
		return FMath::Lerp(FLinearColor::White, BlueFaceTint, BlueAmount);
	}
	if (DrinkEffect && DrinkEffect->GetEffect() == EYosypDrinkEffect::BlueFace)
	{
		return BlueFaceTint;
	}
	if (DrinkEffect && DrinkEffect->GetEffect() == EYosypDrinkEffect::Hopak)
	{
		return HopakFaceTint; // розчервонівся від танцю
	}
	return bAggressive ? AngryFaceTint : FLinearColor::White;
}

void AYosypClient::UpdateFaceTint()
{
	// Щокадру, а не лише між анімаціями: у бійці удари й «отримав удар» грають майже без перерви.
	if (FaceMaterial)
	{
		FaceMaterial->SetVectorParameterValue(ClientFaceTintParam, GetFaceTint());
		FaceMaterial->SetScalarParameterValue(ClientHeatLevelParam, HeatLevel);
		FaceMaterial->SetVectorParameterValue(ClientHeatTintParam, HeatTint);
		FaceMaterial->SetScalarParameterValue(ClientEyeRedParam, EyeRedAmount);
	}
	if (HairMaterial)
	{
		HairMaterial->SetScalarParameterValue(ClientSootParam, SootAmount);
	}
}

bool AYosypClient::IsInteractingWithPlayer() const
{
	return bPresent && !IsBusyWithDrink() && (bAggressive || OneShotLeft > 0.f || IsTalkingWithPlayer());
}

void AYosypClient::UpdateFacing(float DeltaSeconds)
{
	if (!bPresent || DrinkEffect->GetEffect() == EYosypDrinkEffect::Hopak || FirePhase != EYosypFirePhase::None
		|| (DrunkPhase != EYosypDrunkPhase::None && DrunkPhase != EYosypDrunkPhase::Woozy))
	{
		return; // на лавці й дорогою до неї поворотом керує TickDrunk
	}
	// Без взаємодії — назад туди, куди клієнта поставили на карті.
	float TargetYaw = RestYaw;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player && IsInteractingWithPlayer())
	{
		const FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
		if (ToPlayer.SizeSquared2D() <= FMath::Square(FaceRadius) && !ToPlayer.IsNearlyZero())
		{
			TargetYaw = ToPlayer.Rotation().Yaw;
		}
	}
	const FRotator Current = GetActorRotation();
	const float NewYaw = FMath::FixedTurn(Current.Yaw, TargetYaw, TurnSpeed * DeltaSeconds);
	if (!FMath::IsNearlyEqual(FRotator::NormalizeAxis(NewYaw - Current.Yaw), 0.f, 0.01f))
	{
		SetActorRotation(FRotator(Current.Pitch, NewYaw, Current.Roll));
	}
}

void AYosypClient::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickDrunk(DeltaSeconds);
	TickFire(DeltaSeconds);
	UpdateAnimState(DeltaSeconds);
	TickDrinkFx(DeltaSeconds);
	HitFlashLeft = FMath::Max(0.f, HitFlashLeft - DeltaSeconds);
	UpdateFaceTint();
	if (bHasCharacter)
	{
		UpdateFacing(DeltaSeconds);
	}
}

void AYosypClient::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	bool bTint = true;
	UYosypArtSettings::Apply(Mesh, {UYosypArtSettings::Key(TEXT("Client"), ClientId), TEXT("Client")}, bTint);
	if (ApplyCharacterArt())
	{
		AttachHandProp();
	}
}

void AYosypClient::BeginPlay()
{
	Super::BeginPlay();
	UE_CLOG(!UYosypDataLibrary::FindClient(ClientId), LogYosyp, Error, TEXT("%s: unknown ClientId '%s' (not in Data/Clients.csv)"),
		*GetName(), *ClientId.ToString());
	bool bTint = true;
	UYosypArtSettings::Apply(Mesh, {UYosypArtSettings::Key(TEXT("Client"), ClientId), TEXT("Client")}, bTint);
	// Справжня модель — у своїх кольорах, якщо художник не попросив підфарбовувати станом.
	DynamicMaterial = bTint ? Mesh->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
	RestYaw = GetActorRotation().Yaw;
	HomeLocation = GetActorLocation();
	CharacterMeshBaseZ = CharacterMesh->GetRelativeLocation().Z;
	bHasCharacter = ApplyCharacterArt();
	if (bHasCharacter)
	{
		const int32 FaceSlot = CharacterArt.FaceSlot.IsNone() ? INDEX_NONE : CharacterMesh->GetMaterialIndex(CharacterArt.FaceSlot);
		if (FaceSlot != INDEX_NONE && CharacterMesh->GetMaterial(FaceSlot))
		{
			FaceMaterial = CharacterMesh->CreateAndSetMaterialInstanceDynamic(FaceSlot);
		}
		const int32 HairSlot = CharacterArt.HairSlot.IsNone() ? INDEX_NONE : CharacterMesh->GetMaterialIndex(CharacterArt.HairSlot);
		if (HairSlot != INDEX_NONE && CharacterMesh->GetMaterial(HairSlot))
		{
			HairMaterial = CharacterMesh->CreateAndSetMaterialInstanceDynamic(HairSlot);
		}
		UE_CLOG(!FaceMaterial, LogYosyp, Warning, TEXT("%s: face slot '%s' not found on %s, FaceTint disabled"),
			*GetName(), *CharacterArt.FaceSlot.ToString(), *GetNameSafe(CharacterMesh->GetSkeletalMeshAsset()));
		LoadCharacterAnimations();
		AttachHandProp();
		PlayClientAnim(EYosypClientAnim::Idle, true);
		SetActorTickEnabled(true);
	}
	// Гопак заглушки — підскоки й оберти циліндра; анімований персонаж танцює анімацією HopakAnim.
	DrinkEffect->SetBody(bHasCharacter ? nullptr : Mesh.Get());
	// Ноти гопака й дим з вух — над головою справжнього зросту; хрінівку з RedEyesAnim показують власні очі.
	if (const USkeletalMesh* SkeletalMesh = bHasCharacter ? CharacterMesh->GetSkeletalMeshAsset() : nullptr)
	{
		DrinkEffect->SetHeadHeight(SkeletalMesh->GetImportedBounds().BoxExtent.Z * 2.f);
	}
	DrinkEffect->SetShowStubEyes(!HasAnim(EYosypClientAnim::RedEyes));
	DrinkEffect->SetShowStubSmoke(!HasAnim(EYosypClientAnim::EarSmoke));
	// Синя куля над головою — лише для заглушки; персонаж синіє обличчям (FaceTint).
	DrinkEffect->SetShowBlueHead(!bHasCharacter);
	UpdateColor();

	if (UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		Time->OnPeriodChanged.AddDynamic(this, &AYosypClient::HandlePeriodChanged);
		HandlePeriodChanged(Time->GetPeriod());
	}
	if (UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this))
	{
		Orders->OnOrdersChanged.AddDynamic(this, &AYosypClient::HandleOrdersChanged);
	}
	if (UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		Reputation->OnReputationChanged.AddDynamic(this, &AYosypClient::HandleReputationChanged);
	}
}

void AYosypClient::HandlePeriodChanged(EYosypDayPeriod NewPeriod)
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	// Клієнт, якого чекає замовлення навчання, не йде додому, хоч би котра була година (F-08).
	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	const bool bPrologueGuest = UYosypPrologueSubsystem::IsRunning(this) && Prologue && Prologue->IsTradeAllowed(ClientId);
	SetPresent(!Row || Row->Period == NewPeriod || bPrologueGuest);
	if (!bPresent)
	{
		CalmDown(); // пішов додому — бійку закінчено
	}
}

void AYosypClient::SetPresent(bool bInPresent)
{
	bPresent = bInPresent;
	if (!bPresent)
	{
		DrinkEffect->Stop();
		AbortDrunk();
		AbortFire();
		SootAmount = 0.f; // за ніч вуса відросли (новий день — чисте обличчя)
	}
	// Прихований актор без колізії не потрапляє під приціл, тож взаємодія неможлива.
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);
}

void AYosypClient::UpdateColor()
{
	if (!DynamicMaterial)
	{
		return;
	}
	const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	FLinearColor Color(0.15f, 0.55f, 0.2f); // зелений — готовий купити
	if (bAggressive)
	{
		Color = FLinearColor(0.85f, 0.1f, 0.05f); // червоний — лізе битися
	}
	else if (!IsUnlocked())
	{
		Color = FLinearColor(0.08f, 0.08f, 0.1f); // темний — ще не знає Йосипа
	}
	else if (Orders && Orders->FindActiveOrder(ClientId))
	{
		Color = FLinearColor(0.9f, 0.7f, 0.1f); // жовтий — чекає замовлення
	}
	else if (!IsReadyToBuy())
	{
		Color = FLinearColor(0.35f, 0.35f, 0.35f); // сірий — щойно купив
	}
	DynamicMaterial->SetVectorParameterValue(TEXT("Color"), Color);
}

void AYosypClient::HandleOrdersChanged()
{
	if (const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		HandlePeriodChanged(Time->GetPeriod());
	}
	UpdateColor();
}

void AYosypClient::HandleReputationChanged(int32 NewReputation, int32 Delta)
{
	UpdateColor();
}

FText AYosypClient::GetClientName() const
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	return Row ? Row->DisplayName : FText::FromName(ClientId);
}

int32 AYosypClient::GetMinReputation() const
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	return Row ? Row->MinReputation : 0;
}

bool AYosypClient::IsUnlocked() const
{
	const UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this);
	return !Reputation || Reputation->GetReputation() >= GetMinReputation();
}

bool AYosypClient::IsReadyToBuy() const
{
	return !GetWorldTimerManager().IsTimerActive(CooldownTimer);
}

FText AYosypClient::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	const FText Name = GetClientName();
	if (bAggressive)
	{
		return FText::Format(LOCTEXT("Aggressive", "{0} лізе битися! [ЛКМ] - дати здачі"), Name);
	}
	switch (FirePhase)
	{
	case EYosypFirePhase::None:
		break;
	case EYosypFirePhase::Boil:
	case EYosypFirePhase::Breath:
		return FText::Format(LOCTEXT("FireBoil", "{0} закипає - відійди!"), Name);
	case EYosypFirePhase::Panic:
	case EYosypFirePhase::ToWater:
		return FText::Format(LOCTEXT("FirePanic", "{0} палає! Не підходь"), Name);
	default:
		return FText::Format(LOCTEXT("FireWet", "{0} відходить після перцівки"), Name);
	}
	switch (DrunkPhase)
	{
	case EYosypDrunkPhase::None:
		break;
	case EYosypDrunkPhase::Sit:
		return FText::Format(bCounterSeat ? LOCTEXT("DrunkSitCounter", "{0} куняє на прилавку")
			: bTripSeat ? LOCTEXT("DrunkSitTrip", "{0} куняє там, де впав")
			: bWallSeat ? LOCTEXT("DrunkSitWall", "{0} куняє під стіною")
			: LOCTEXT("DrunkSit", "{0} куняє на лавці"), Name);
	case EYosypDrunkPhase::LieDown:
	case EYosypDrunkPhase::Sleep:
		return FText::Format(bCounterSeat ? LOCTEXT("DrunkSleepCounter", "{0} спить на прилавку. Хай проспиться")
			: bTripSeat ? LOCTEXT("DrunkSleepTrip", "{0} спить там, де впав. Хай проспиться")
			: bSleepSitting ? LOCTEXT("DrunkSleepSitting", "{0} спить сидячи під стіною. Хай проспиться")
			: bWallSeat ? LOCTEXT("DrunkSleepWall", "{0} спить просто на землі. Хай проспиться")
			: LOCTEXT("DrunkSleep", "{0} спить на лавці. Хай проспиться"), Name);
	case EYosypDrunkPhase::GetUp:
	case EYosypDrunkPhase::Return:
		return FText::Format(LOCTEXT("DrunkWake", "{0} ще не оговтався"), Name);
	default:
		return FText::Format(LOCTEXT("DrunkWoozy", "{0} посинів - йому зараз не до торгу"), Name);
	}
	if (const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this); Prologue && !Prologue->IsTradeAllowed(ClientId))
	{
		const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
		return FText::Format(LOCTEXT("PrologueBusy", "{0}: «{1}»"), Name,
			Row && !Row->BusySpeech.IsEmpty() ? Row->BusySpeech : LOCTEXT("PrologueBusyLine", "Не зараз."));
	}
	if (!IsUnlocked())
	{
		return FText::Format(LOCTEXT("Locked", "{0} тебе ще не знає (потрібна репутація {1})"), Name, GetMinReputation());
	}

	const UYosypBargainComponent* Bargain = Interactor ? Interactor->FindComponentByClass<UYosypBargainComponent>() : nullptr;
	if (Bargain && Bargain->IsOpen())
	{
		return LOCTEXT("CloseTalk", "Закінчити розмову");
	}

	const UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	const FYosypItemStack Held = Inventory ? Inventory->GetSelectedStack() : FYosypItemStack();
	const FYosypItemRow* HeldRow = Held.IsEmpty() ? nullptr : UYosypDataLibrary::FindItemRow(Held.ItemId);
	const bool bHoldsDrink = HeldRow && HeldRow->Category == EYosypItemCategory::Product;

	const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	if (const FYosypOrder* Order = Orders ? Orders->FindActiveOrder(ClientId) : nullptr)
	{
		const FText Ordered = UYosypDataLibrary::GetItemDisplayName(Order->Product);
		if (!bHoldsDrink)
		{
			return FText::Format(LOCTEXT("WaitsOrder", "{0} чекає замовлення: {1}"), Name, Ordered);
		}
		if (Held.ItemId != Order->Product)
		{
			return FText::Format(LOCTEXT("WrongOrder", "Віддати {0} замість {1} - {2} (не те, що замовив!)"),
				UYosypDataLibrary::GetItemDisplayName(Held.ItemId), Ordered, Name);
		}
		return FText::Format(LOCTEXT("DeliverOrder", "Віддати замовлення - {0}: {1}"), Name, Ordered);
	}

	if (!IsReadyToBuy())
	{
		const int32 Seconds = FMath::CeilToInt(GetWorldTimerManager().GetTimerRemaining(CooldownTimer));
		return FText::Format(LOCTEXT("Cooldown", "{0}: поки нічого не треба, приходь за {1} с"), Name, Seconds);
	}
	if (!bHoldsDrink)
	{
		return FText::Format(LOCTEXT("NeedDrink", "{0}: візьми напій у руку, щоб продати"), Name);
	}
	return FText::Format(LOCTEXT("Sell", "Запропонувати {0} - {1}"), UYosypDataLibrary::GetItemDisplayName(Held.ItemId), Name);
}

void AYosypClient::Interact_Implementation(APawn* Interactor)
{
	UYosypBargainComponent* Bargain = Interactor ? Interactor->FindComponentByClass<UYosypBargainComponent>() : nullptr;
	if (!Bargain || !bPresent || bAggressive || IsBusyWithDrink())
	{
		return;
	}
	if (const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this); Prologue && !Prologue->IsTradeAllowed(ClientId))
	{
		return;
	}
	if (Bargain->IsOpen())
	{
		Bargain->Cancel();
		return;
	}
	Bargain->StartBargain(this);
}

void AYosypClient::StartCooldown()
{
	const float Cooldown = UYosypDataLibrary::GetBalanceValue(TEXT("ClientCooldownSeconds"), 60.f);
	GetWorldTimerManager().SetTimer(CooldownTimer, this, &AYosypClient::UpdateColor, FMath::Max(0.1f, Cooldown));
	UpdateColor();
}

void AYosypClient::NotifyBought(FName Product, int32 Price, int32 Quality)
{
	UE_LOG(LogYosyp, Log, TEXT("%s bought %s (quality %d) for %d"), *ClientId.ToString(), *Product.ToString(), Quality, Price);
	if (const FYosypRecipeRow* Recipe = UYosypDataLibrary::FindRecipeForProduct(Product))
	{
		// Інший напій перебиває «синьку» чи перцівку (у грі зайнятому клієнту нічого не продаси, але Blueprint/тести можуть).
		if (Recipe->Effect != EYosypDrinkEffect::BlueFace)
		{
			AbortDrunk();
		}
		AbortFire();
		if (Recipe->Effect == EYosypDrinkEffect::FireBreath && StartFireSequence(Quality))
		{
			// сцена перцівки сама тримає ефект, поки не скінчиться
		}
		else
		{
			DrinkEffect->Play(Recipe->Effect, Quality);
		}
		if (Recipe->Effect == EYosypDrinkEffect::BlueFace)
		{
			StartDrunkSequence();
		}
	}
	UpdateColor();
	OnBought.Broadcast(this, Product, Price);
}

void AYosypClient::ResetCooldown()
{
	GetWorldTimerManager().ClearTimer(CooldownTimer);
	UpdateColor();
}

bool AYosypClient::TryBecomeAggressive(APawn* Target, float Chance, float Roll)
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	if (!Target || !bPresent || !Row || Row->Temper != EYosypTemper::HotTempered || IsBusyWithDrink())
	{
		return false;
	}
	if ((Roll < 0.f ? FMath::FRand() : Roll) >= Chance)
	{
		return false;
	}
	BecomeAggressive(Target);
	return true;
}

void AYosypClient::BecomeAggressive(APawn* Target)
{
	if (!Target || bAggressive || IsBusyWithDrink() || UYosypPrologueSubsystem::IsRunning(this))
	{
		return;
	}
	bAggressive = true;
	AggressionTarget = Target;
	PunchesTaken = 0;
	UE_LOG(LogYosyp, Log, TEXT("%s gets aggressive"), *ClientId.ToString());
	const float Interval = FMath::Max(0.1f, UYosypDataLibrary::GetBalanceValue(TEXT("ClientAttackInterval"), 1.5f));
	GetWorldTimerManager().SetTimer(AttackTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { TryAttack(); }), Interval, true);
	GetWorldTimerManager().SetTimer(CalmTimer, this, &AYosypClient::CalmDown,
		FMath::Max(1.f, UYosypDataLibrary::GetBalanceValue(TEXT("ClientAggressionSeconds"), 20.f)));
	UpdateColor();
}

bool AYosypClient::TryAttack()
{
	if (!bAggressive || !AggressionTarget)
	{
		return false;
	}
	if (FVector::Dist2D(AggressionTarget->GetActorLocation(), GetActorLocation()) > UYosypDataLibrary::GetBalanceValue(TEXT("ClientAttackRange"), 200.f))
	{
		return false; // відійшов — не дістати
	}
	UYosypHealthComponent* Health = AggressionTarget->FindComponentByClass<UYosypHealthComponent>();
	if (!Health || Health->IsDepleted())
	{
		return false;
	}
	Health->ApplyDamage(FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("ClientHitDamage"), 15.f)), EYosypDamageSource::Client);
	PlayOneShot(EYosypClientAnim::Attack);
	return true;
}

void AYosypClient::ReceivePunch(APawn* Attacker)
{
	if (!bPresent || !Attacker || IsBusyWithDrink() || UYosypPrologueSubsystem::IsRunning(this))
	{
		return; // сплячого на лавці й палаючого не чіпаємо
	}
	PlayOneShot(EYosypClientAnim::Hit);
	HitFlashLeft = HitFlashSeconds;
	UpdateFaceTint();
	if (!bAggressive)
	{
		// Ні з того ні з сього вдарив клієнта: той дає здачі, а смт це запам'ятає.
		if (UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
		{
			Reputation->AddFromBalance(TEXT("RepPunchClient"), TEXT("punched calm client ") + ClientId.ToString());
		}
		BecomeAggressive(Attacker);
		return;
	}
	if (++PunchesTaken >= FMath::Max(1, FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("ClientHitsToCalm"), 3.f))))
	{
		CalmDown();
	}
}

void AYosypClient::CalmDown()
{
	if (!bAggressive)
	{
		return;
	}
	bAggressive = false;
	AggressionTarget = nullptr;
	PunchesTaken = 0;
	GetWorldTimerManager().ClearTimer(AttackTimer);
	GetWorldTimerManager().ClearTimer(CalmTimer);
	UE_LOG(LogYosyp, Log, TEXT("%s calmed down"), *ClientId.ToString());
	StartCooldown(); // ображений — якийсь час нічого не купує
}

// ------------------------------------------------------------------ «синька» від самогону

bool AYosypClient::HasAnim(EYosypClientAnim Anim) const
{
	const int32 Index = static_cast<int32>(Anim);
	return Anims.IsValidIndex(Index) && Anims[Index] != nullptr;
}

float AYosypClient::GetAnimLength(EYosypClientAnim Anim, float Fallback) const
{
	const int32 Index = static_cast<int32>(Anim);
	const UAnimSequence* Sequence = Anims.IsValidIndex(Index) ? Anims[Index].Get() : nullptr;
	return Sequence ? Sequence->GetPlayLength() : Fallback;
}

FText AYosypClient::GetSpeech() const
{
	if (DrinkEffect && DrinkEffect->GetEffect() == EYosypDrinkEffect::Hopak && !HopakSpeech.IsEmpty())
	{
		const int32 Line = FMath::FloorToInt(DrinkEffect->GetElapsed() / FMath::Max(0.2f, HopakSpeechSeconds));
		return HopakSpeech[Line % HopakSpeech.Num()];
	}
	if (DrinkEffect && DrinkEffect->GetEffect() == EYosypDrinkEffect::RedEyes)
	{
		if (!bHasCharacter || !HasAnim(EYosypClientAnim::RedEyes))
		{
			return RedEyesSpeech; // заглушка не чхає
		}
		const float Elapsed = DrinkEffect->GetElapsed();
		if (Elapsed >= SneezeTime)
		{
			return SneezeSpeech;
		}
		return Elapsed >= SneezeTime - SneezeWindupSeconds ? SneezeWindupSpeech : RedEyesSpeech;
	}
	if (DrinkEffect && DrinkEffect->GetEffect() == EYosypDrinkEffect::EarSmoke && bHasCharacter && HasAnim(EYosypClientAnim::EarSmoke))
	{
		const float Elapsed = DrinkEffect->GetElapsed();
		return Elapsed >= KettleExhaleTime ? KettleExhaleSpeech : Elapsed >= KettleJetStart ? KettleWhistleSpeech : KettleHeatSpeech;
	}
	switch (FirePhase)
	{
	case EYosypFirePhase::Boil:
		return BoilSpeech;
	case EYosypFirePhase::Panic:
	case EYosypFirePhase::ToWater:
		return PanicSpeech;
	case EYosypFirePhase::Wet:
		return WetSpeech;
	default:
		break;
	}
	// Свої репліки клієнта з Data/Clients.csv (порожні — загальні: «внучку» каже лише дід зі своєї колонки).
	const FYosypClientRow* Row = DrunkPhase != EYosypDrunkPhase::None ? UYosypDataLibrary::FindClient(ClientId) : nullptr;
	const FText& Drunk = Row && !Row->DrunkSpeech.IsEmpty() ? Row->DrunkSpeech : DrunkSpeech;
	const FText& Rest = Row && !Row->RestSpeech.IsEmpty() ? Row->RestSpeech : bWallSeat ? WallSpeech : Drunk;
	switch (DrunkPhase)
	{
	case EYosypDrunkPhase::Woozy:
		return Drunk;
	case EYosypDrunkPhase::ToBench:
		return Rest;
	case EYosypDrunkPhase::SitDown:
		return bTripSeat ? TripSpeech : FText::GetEmpty();
	case EYosypDrunkPhase::Sit:
		return bTripSeat ? TripSitSpeech : FText::GetEmpty();
	case EYosypDrunkPhase::Sleep:
		return LOCTEXT("Snore", "Хр-р-р… пс-с-с…");
	default:
		return FText::GetEmpty();
	}
}

bool AYosypClient::StartDrunkSequence()
{
	if (!bHasCharacter || !bPresent || IsBusyWithDrink() || !HasAnim(EYosypClientAnim::Woozy))
	{
		return false;
	}
	CalmDown();
	OneShotLeft = 0.f;
	const bool bCanSit = HasAnim(EYosypClientAnim::SitDown) && HasAnim(EYosypClientAnim::Sit) && HasAnim(EYosypClientAnim::LieDown)
		&& HasAnim(EYosypClientAnim::Sleep) && HasAnim(EYosypClientAnim::GetUp);
	bool bCanSitByWall = HasAnim(EYosypClientAnim::WallSitDown) && HasAnim(EYosypClientAnim::WallSit)
		&& HasAnim(EYosypClientAnim::WallLieDown) && HasAnim(EYosypClientAnim::WallSleep) && HasAnim(EYosypClientAnim::WallGetUp);
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	const bool bGroundOnly = Row && Row->RestSpot == EYosypRestSpot::Ground;
	bWallSeat = false;
	bCounterSeat = false;
	bTripSeat = false;
	bSleepSitting = false;
	bWalkToSeat = false;
	SeatYaw = RestYaw;
	bBenchFound = bCanSit && !bGroundOnly && FindBench();
	// Задкуючи до лавки (чи просто назад), чіпляється за виступ, що трапився раніше — і гепається на нього.
	const bool bCanTrip = HasAnim(EYosypClientAnim::TripFall) && HasAnim(EYosypClientAnim::TripSit)
		&& HasAnim(EYosypClientAnim::TripLieDown) && HasAnim(EYosypClientAnim::TripSleep) && HasAnim(EYosypClientAnim::TripGetUp);
	if (bCanTrip && !bGroundOnly && !bCounterSeat)
	{
		const float MaxDistance = bBenchFound ? FVector::Dist2D(HomeLocation, SitPoint) - 30.f : BenchSearchDistance;
		const FVector BenchSit = SitPoint;
		const FVector BenchStand = StandPoint;
		const float BenchOffset = BenchSeatOffset;
		if (FindTripLedge(MaxDistance))
		{
			bTripSeat = true;
			bBenchFound = true;
		}
		else
		{
			SitPoint = BenchSit;
			StandPoint = BenchStand;
			BenchSeatOffset = BenchOffset;
		}
	}
	// До прилавка — обличчям уперед, звичайним кроком; біля нього розвертається спиною й вилазить.
	bWalkToSeat = bCounterSeat && HasAnim(EYosypClientAnim::Walk);
	if (!bBenchFound && bCanSitByWall)
	{
		if (!FindWall())
		{
			if (!bGroundOnly)
			{
				bCanSitByWall = false;
			}
			else
			{
				SetupGroundRest(); // стіни немає — сідає просто на землю
			}
		}
		if (bCanSitByWall)
		{
			bWallSeat = true;
			bBenchFound = true; // далі — ті самі етапи, лише анімації на землі
			bSleepSitting = !bGroundOnly; // під стіною (Дімон біля клубу) не лягає — спить сидячи; Колян лягає
		}
	}
	UE_LOG(LogYosyp, Log, TEXT("%s: samohon, %s"), *ClientId.ToString(),
		bSleepSitting ? TEXT("going to sleep sitting by a wall")
		: bWallSeat ? TEXT("going to rest on the ground")
		: bTripSeat ? TEXT("backing up, will trip over a ledge and sleep on it")
		: bCounterSeat ? TEXT("climbing onto a counter to sleep")
		: (bBenchFound ? TEXT("going to sleep on a bench") : TEXT("nowhere to sit, sways in place")));
	BlueAmount = 0.f;
	SetDrunkPhase(EYosypDrunkPhase::Woozy);
	return true;
}

bool AYosypClient::FindBench()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	// Шукаємо від місця на карті й повороту з карти: клієнт міг повернутися до Йосипа під час торгу.
	const FRotator Rest(0.f, RestYaw, 0.f);
	const FVector Forward = Rest.Vector();
	const FVector Left = -FRotationMatrix(Rest).GetUnitAxis(EAxis::Y); // актор дивиться по +X, ліва рука — у -Y
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypBench), false, this);
	if (APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Params.AddIgnoredActor(Player);
	}
	const float FloorZ = HomeLocation.Z;
	// Прилавок (вищий за лавку) бере лише персонаж з анімаціями Counter*.
	const bool bCanClimb = HasAnim(EYosypClientAnim::CounterSitDown) && HasAnim(EYosypClientAnim::CounterSit)
		&& HasAnim(EYosypClientAnim::CounterLieDown) && HasAnim(EYosypClientAnim::CounterSleep) && HasAnim(EYosypClientAnim::CounterGetUp);
	const float TopLimit = bCanClimb ? CounterMaxHeight : BenchMaxHeight;
	auto Usable = [&](float Height)
	{
		return (Height >= BenchMinHeight && Height <= BenchMaxHeight) || (bCanClimb && Height >= CounterMinHeight && Height <= CounterMaxHeight);
	};
	auto SeatAt = [&](const FVector& Point, float& OutHeight)
	{
		FHitResult Hit;
		const FVector Start(Point.X, Point.Y, FloorZ + TopLimit + 30.f);
		const FVector End(Point.X, Point.Y, FloorZ + 5.f);
		if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) || Hit.ImpactNormal.Z < 0.7f)
		{
			return false;
		}
		OutHeight = Hit.ImpactPoint.Z - FloorZ;
		return Usable(OutHeight);
	};

	float Front = -1.f;
	float SeatHeight = 0.f;
	for (float Distance = 30.f; Distance <= BenchSearchDistance; Distance += 10.f)
	{
		if (SeatAt(HomeLocation - Forward * Distance, SeatHeight))
		{
			Front = Distance;
			break;
		}
	}
	if (Front < 0.f)
	{
		return false;
	}
	// Уточнюємо передній край до сантиметра: крок 10 см міг лишити його аж на 9 см ближче, ніж насправді.
	for (float Distance = Front - 1.f; Distance > Front - 10.f && SeatAt(HomeLocation - Forward * Distance, SeatHeight); Distance -= 1.f)
	{
		Front = Distance;
	}
	SeatAt(HomeLocation - Forward * Front, SeatHeight);
	const bool bCounter = SeatHeight > BenchMaxHeight;
	float Back = Front;
	float Unused = 0.f;
	for (float Distance = Front + 10.f; Distance <= Front + 100.f && SeatAt(HomeLocation - Forward * Distance, Unused); Distance += 10.f)
	{
		Back = Distance;
	}
	// Чи є куди сісти спиною: цоколь під стіною (вузький виступ, над яким одразу стіна) — не лавка.
	float Room = Back - Front + 10.f;
	if (!bCounter)
	{
		FHitResult Wall;
		const FVector From = HomeLocation - Forward * (Front - 5.f) + FVector(0.f, 0.f, SeatHeight + 40.f);
		if (World->LineTraceSingleByChannel(Wall, From, From - Forward * 45.f, ECC_Visibility, Params))
		{
			Room = FMath::Min(Room, Wall.Distance - 5.f);
		}
		if (Room < BenchMinDepth)
		{
			return false;
		}
	}
	// Таз — на ~22 см за переднім краєм сидіння (як у анімаціях), але не далі за середину глибокої лавки й не в стіну.
	// На прилавку — ближче до краю на CounterEdgeGap: скатертина звисає поза колізією, і ноги в неї не впираються.
	const float SeatDepth = FMath::Min3(Front + 22.f, (Front + Back) * 0.5f + 5.f, Front + Room - 12.f) - (bCounter ? CounterEdgeGap : 0.f);
	const FVector Seat = HomeLocation - Forward * SeatDepth;
	float LeftRoom = 0.f;
	float RightRoom = 0.f;
	for (float Offset = 10.f; Offset <= 150.f && SeatAt(Seat + Left * Offset, Unused); Offset += 10.f)
	{
		LeftRoom = Offset;
	}
	for (float Offset = 10.f; Offset <= 150.f && SeatAt(Seat - Left * Offset, Unused); Offset += 10.f)
	{
		RightRoom = Offset;
	}
	// Лягає головою вліво: зсуваємося вздовж лавки, щоб і голова, і ноги вмістилися.
	const float MinLateral = LieFeetRoom - RightRoom;
	const float MaxLateral = LeftRoom - LieHeadRoom;
	const float Lateral = MinLateral <= MaxLateral ? FMath::Clamp(0.f, MinLateral, MaxLateral) : (MinLateral + MaxLateral) * 0.5f;
	SitPoint = Seat + Left * Lateral;
	SitPoint.Z = FloorZ;
	StandPoint = SitPoint + Forward * SitStepForward;
	bCounterSeat = bCounter;
	BenchSeatOffset = SeatHeight - (bCounter ? AnimCounterHeight : AnimSeatHeight);
	return true;
}

bool AYosypClient::FindTripLedge(float MaxDistance)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const FRotator Rest(0.f, RestYaw, 0.f);
	const FVector Forward = Rest.Vector();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypTripLedge), false, this);
	if (APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Params.AddIgnoredActor(Player);
	}
	const float FloorZ = HomeLocation.Z;
	// Висота горизонтальної поверхні на Distance позаду (над підлогою), або false, якщо там нічого рівного.
	auto GroundAt = [&](float Distance, float& OutHeight)
	{
		FHitResult Hit;
		const FVector Point = HomeLocation - Forward * Distance;
		if (!World->LineTraceSingleByChannel(Hit, FVector(Point.X, Point.Y, FloorZ + TripMaxStep + 40.f),
				FVector(Point.X, Point.Y, FloorZ - 20.f), ECC_Visibility, Params) || Hit.ImpactNormal.Z < 0.7f)
		{
			return false;
		}
		OutHeight = Hit.ImpactPoint.Z - FloorZ;
		return true;
	};
	for (float Distance = TripHeelGap + 10.f; Distance <= MaxDistance; Distance += 2.5f)
	{
		float Height = 0.f;
		if (!GroundAt(Distance, Height) || Height < TripMinStep)
		{
			continue;
		}
		if (Height > TripMaxStep)
		{
			return false; // спершу щось вище за сходинку — не перечепиться
		}
		// За краєм має бути рівне місце, щоб лягти на спину (не лавка, не ще одна сходинка).
		for (float Behind = 10.f; Behind <= TripLieRoom; Behind += 10.f)
		{
			float Next = 0.f;
			if (!GroundAt(Distance + Behind, Next) || FMath::Abs(Next - Height) > 4.f)
			{
				return false;
			}
		}
		TripLedgeHeight = Height;
		SitPoint = HomeLocation - Forward * (Distance - TripHeelGap);
		SitPoint.Z = FloorZ;
		StandPoint = SitPoint; // підводиться над тим самим місцем, звідки впав
		BenchSeatOffset = Height - AnimTripLedgeHeight;
		return true;
	}
	return false;
}

bool AYosypClient::FindWall()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypWall), false, this);
	if (APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Params.AddIgnoredActor(Player);
	}
	const FVector Floor = HomeLocation;
	const FCollisionShape Body = FCollisionShape::MakeSphere(25.f);
	// Чи вільно по прямій на висоті колін (щоб дійти й лягти, не влізши в паркан чи бочку).
	auto Free = [&](const FVector& From, const FVector& To)
	{
		FHitResult Hit;
		return !World->SweepSingleByChannel(Hit, From + FVector(0.f, 0.f, 45.f), To + FVector(0.f, 0.f, 45.f), FQuat::Identity,
			ECC_Visibility, Body, Params);
	};
	// Стіна — вертикальна поверхня, що стоїть і на 50 см, і на 150 см від землі (не лавка, не бордюр).
	auto WallAt = [&](const FVector& Direction, FHitResult& OutHit)
	{
		FHitResult High;
		const FVector Low(0.f, 0.f, 50.f);
		const FVector Top(0.f, 0.f, 150.f);
		return World->LineTraceSingleByChannel(OutHit, Floor + Low, Floor + Low + Direction * WallSearchDistance, ECC_Visibility, Params)
			&& FMath::Abs(OutHit.ImpactNormal.Z) < 0.3f
			&& World->LineTraceSingleByChannel(High, Floor + Top, Floor + Top + Direction * WallSearchDistance, ECC_Visibility, Params)
			&& FVector::Dist2D(High.ImpactPoint, OutHit.ImpactPoint) < 30.f;
	};
	const FRotator Rest(0.f, RestYaw, 0.f);
	float BestDistance = TNumericLimits<float>::Max();
	bool bFound = false;
	for (float Angle = 0.f; Angle < 360.f; Angle += 30.f)
	{
		const FVector Direction = Rest.RotateVector(FVector(-1.f, 0.f, 0.f)).RotateAngleAxis(Angle, FVector::UpVector);
		FHitResult Hit;
		if (!WallAt(Direction, Hit))
		{
			continue;
		}
		const FVector Out = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).GetSafeNormal();
		const FVector Sit = FVector(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, Floor.Z) + Out * WallSitGap;
		const FVector Stand = Sit + Out * WallStepForward;
		const float Distance = FVector::Dist2D(Stand, Floor);
		if (Out.IsNearlyZero() || Distance >= BestDistance)
		{
			continue;
		}
		// Лягає вздовж стіни головою вліво: Along — права рука того, хто сидить спиною до стіни (дивиться по Out).
		const FVector Along = FVector::CrossProduct(FVector::UpVector, Out);
		if (!Free(Floor, Stand) || !Free(Sit, Stand) || !Free(Sit, Sit - Along * LieHeadRoom) || !Free(Sit, Sit + Along * LieFeetRoom))
		{
			continue;
		}
		// Стіна має тягнутися вздовж усього тіла, а не закінчуватися за спиною (ріг, кінець паркану).
		auto Backed = [&](float Offset)
		{
			FHitResult Back;
			const FVector From = Sit + Along * Offset + FVector(0.f, 0.f, 50.f);
			return World->LineTraceSingleByChannel(Back, From, From - Out * (WallSitGap + 15.f), ECC_Visibility, Params);
		};
		if (!Backed(-LieHeadRoom * 0.8f) || !Backed(0.f) || !Backed(LieFeetRoom * 0.8f))
		{
			continue;
		}
		BestDistance = Distance;
		SitPoint = Sit;
		StandPoint = Stand;
		SeatYaw = Out.Rotation().Yaw;
		bFound = true;
	}
	BenchSeatOffset = 0.f; // земля
	return bFound;
}

void AYosypClient::SetupGroundRest()
{
	const FRotator Rest(0.f, RestYaw, 0.f);
	StandPoint = HomeLocation;
	SitPoint = HomeLocation - Rest.Vector() * WallStepForward;
	SeatYaw = RestYaw;
	BenchSeatOffset = 0.f;
}

EYosypClientAnim AYosypClient::SeatAnim(EYosypClientAnim BenchAnim) const
{
	if (bTripSeat)
	{
		switch (BenchAnim)
		{
		case EYosypClientAnim::SitDown:
			return EYosypClientAnim::TripFall;
		case EYosypClientAnim::Sit:
			return EYosypClientAnim::TripSit;
		case EYosypClientAnim::LieDown:
			return EYosypClientAnim::TripLieDown;
		case EYosypClientAnim::Sleep:
			return EYosypClientAnim::TripSleep;
		case EYosypClientAnim::GetUp:
			return EYosypClientAnim::TripGetUp;
		default:
			return BenchAnim;
		}
	}
	if (bCounterSeat)
	{
		switch (BenchAnim)
		{
		case EYosypClientAnim::SitDown:
			return EYosypClientAnim::CounterSitDown;
		case EYosypClientAnim::Sit:
			return EYosypClientAnim::CounterSit;
		case EYosypClientAnim::LieDown:
			return EYosypClientAnim::CounterLieDown;
		case EYosypClientAnim::Sleep:
			return EYosypClientAnim::CounterSleep;
		case EYosypClientAnim::GetUp:
			return EYosypClientAnim::CounterGetUp;
		default:
			return BenchAnim;
		}
	}
	if (!bWallSeat)
	{
		return BenchAnim;
	}
	switch (BenchAnim)
	{
	case EYosypClientAnim::SitDown:
		return EYosypClientAnim::WallSitDown;
	case EYosypClientAnim::Sit:
		return EYosypClientAnim::WallSit;
	case EYosypClientAnim::LieDown:
		return EYosypClientAnim::WallLieDown;
	case EYosypClientAnim::Sleep:
		return EYosypClientAnim::WallSleep;
	case EYosypClientAnim::GetUp:
		return EYosypClientAnim::WallGetUp;
	default:
		return BenchAnim;
	}
}

void AYosypClient::SetSeatOffset(float Alpha)
{
	const FVector Relative = CharacterMesh->GetRelativeLocation();
	CharacterMesh->SetRelativeLocation(FVector(Relative.X, Relative.Y, CharacterMeshBaseZ + BenchSeatOffset * FMath::Clamp(Alpha, 0.f, 1.f)));
}

bool AYosypClient::MoveToward(const FVector& Target, float DeltaSeconds)
{
	const FVector Location = GetActorLocation();
	FVector ToTarget = Target - Location;
	ToTarget.Z = 0.f;
	const float Step = DrunkWalkSpeed * DeltaSeconds;
	if (ToTarget.Size() <= Step)
	{
		SetActorLocation(FVector(Target.X, Target.Y, Location.Z));
		return true;
	}
	SetActorLocation(Location + ToTarget.GetSafeNormal() * Step);
	return false;
}

void AYosypClient::SetDrunkPhase(EYosypDrunkPhase Phase)
{
	DrunkPhase = Phase;
	DrunkPhaseTime = 0.f;
	DrunkPhaseLength = 0.f;
	switch (Phase)
	{
	case EYosypDrunkPhase::None:
		SetSeatOffset(0.f);
		BlueAmount = 0.f;
		CurrentAnim = EYosypClientAnim::Idle;
		PlayClientAnim(EYosypClientAnim::Idle, true);
		break;
	case EYosypDrunkPhase::Woozy:
		// Без лавки просто довше хитається на місці.
		DrunkPhaseLength = bBenchFound ? WoozySeconds : WoozySeconds + SitSeconds;
		CurrentAnim = EYosypClientAnim::Woozy;
		PlayClientAnim(EYosypClientAnim::Woozy, true);
		break;
	case EYosypDrunkPhase::ToBench:
		if (!bWallSeat && !bWalkToSeat)
		{
			SetActorRotation(FRotator(0.f, RestYaw, 0.f));
		}
		if (bWalkToSeat)
		{
			// до прилавка — звичайним кроком (розвертається в TickDrunk)
			CurrentAnim = EYosypClientAnim::Walk;
			PlayClientAnim(EYosypClientAnim::Walk, true, DrunkWalkSpeed / ClientWalkAnimSpeed);
		}
		else if (HasAnim(EYosypClientAnim::Shuffle))
		{
			// дрібними кроками назад (без ShuffleAnim — хитаючись, як стояв); до стіни — обличчям уперед, задом наперед
			CurrentAnim = EYosypClientAnim::Shuffle;
			PlayClientAnim(EYosypClientAnim::Shuffle, true, bWallSeat ? -1.f : 1.f);
		}
		break;
	case EYosypDrunkPhase::Return:
	{
		// від лавки — уперед, як стояв; від стіни — обличчям додому
		const FVector ToHome = HomeLocation - StandPoint;
		SetActorRotation(FRotator(0.f, bWallSeat && !ToHome.IsNearlyZero(1.f) ? ToHome.Rotation().Yaw : RestYaw, 0.f));
		break;
	}
	case EYosypDrunkPhase::SitDown:
		// Анімація починається тілом на SitStepForward (біля стіни — WallStepForward) попереду точки актора:
		// ставимо актора над місцем, тіло лишається де було. Перечіпується — над самим місцем (SitPoint = StandPoint).
		SetActorLocation(FVector(SitPoint.X, SitPoint.Y, GetActorLocation().Z));
		SetActorRotation(FRotator(0.f, SeatYaw, 0.f));
		CurrentAnim = SeatAnim(EYosypClientAnim::SitDown);
		DrunkPhaseLength = GetAnimLength(CurrentAnim, 1.3f);
		PlayClientAnim(CurrentAnim, false);
		break;
	case EYosypDrunkPhase::Sit:
		DrunkPhaseLength = SitSeconds;
		CurrentAnim = SeatAnim(EYosypClientAnim::Sit);
		PlayClientAnim(CurrentAnim, true);
		break;
	case EYosypDrunkPhase::LieDown:
		CurrentAnim = SeatAnim(EYosypClientAnim::LieDown);
		DrunkPhaseLength = GetAnimLength(CurrentAnim, 1.5f);
		PlayClientAnim(CurrentAnim, false);
		break;
	case EYosypDrunkPhase::Sleep:
		DrunkPhaseLength = FMath::Max(1.f, UYosypDataLibrary::GetBalanceValue(TEXT("SamogonSleepSeconds"), 120.f));
		if (bSleepSitting)
		{
			// спить, як сидів: та сама дрімота, лише повільніша
			CurrentAnim = EYosypClientAnim::WallSit;
			PlayClientAnim(CurrentAnim, true, SittingSleepRate);
			break;
		}
		CurrentAnim = SeatAnim(EYosypClientAnim::Sleep);
		PlayClientAnim(CurrentAnim, true);
		break;
	case EYosypDrunkPhase::GetUp:
		if (bSleepSitting)
		{
			// встає з сидіння — сідання задом наперед, закінчується стоячи над стопами, як WallGetUp
			CurrentAnim = EYosypClientAnim::WallSitDown;
			DrunkPhaseLength = GetAnimLength(CurrentAnim, 1.3f);
			PlayClientAnim(CurrentAnim, false, -1.f);
			break;
		}
		CurrentAnim = SeatAnim(EYosypClientAnim::GetUp);
		DrunkPhaseLength = GetAnimLength(CurrentAnim, 1.7f);
		PlayClientAnim(CurrentAnim, false);
		break;
	}
	if (Phase == EYosypDrunkPhase::Return)
	{
		// GetUp закінчується стоячи на SitStepForward попереду: переносимо актора туди, тіло лишається де було.
		SetActorLocation(FVector(StandPoint.X, StandPoint.Y, GetActorLocation().Z));
		SetSeatOffset(0.f);
		if (bWalkToSeat)
		{
			// від прилавка — звичайним кроком, обличчям додому
			CurrentAnim = EYosypClientAnim::Walk;
			PlayClientAnim(EYosypClientAnim::Walk, true, DrunkWalkSpeed / ClientWalkAnimSpeed);
		}
		else
		{
			// ті самі дрібні кроки, задом наперед — уперед, на своє місце
			const bool bShuffle = HasAnim(EYosypClientAnim::Shuffle);
			CurrentAnim = bShuffle ? EYosypClientAnim::Shuffle : EYosypClientAnim::Woozy;
			PlayClientAnim(CurrentAnim, true, bShuffle ? -1.f : 1.f);
		}
	}
}

void AYosypClient::TickDrunk(float DeltaSeconds)
{
	if (DrunkPhase == EYosypDrunkPhase::None)
	{
		return;
	}
	DrunkPhaseTime += DeltaSeconds;
	const float Alpha = DrunkPhaseLength > 0.f ? FMath::Clamp(DrunkPhaseTime / DrunkPhaseLength, 0.f, 1.f) : 1.f;
	const bool bDone = DrunkPhaseTime >= DrunkPhaseLength;

	// Синіє повністю одразу, як випив, а відходить, поки спить.
	if (DrunkPhase == EYosypDrunkPhase::Sleep)
	{
		BlueAmount = FMath::Min(BlueAmount, 1.f - Alpha);
	}
	else if (DrunkPhase == EYosypDrunkPhase::GetUp || DrunkPhase == EYosypDrunkPhase::Return)
	{
		BlueAmount = FMath::Max(0.f, BlueAmount - DeltaSeconds / BlueRampSeconds);
	}
	else
	{
		// нікуди сісти — під кінець хитання відходить
		const float Target = !bBenchFound && Alpha >= 0.8f ? 0.f : 1.f;
		BlueAmount = FMath::FInterpConstantTo(BlueAmount, Target, DeltaSeconds, 1.f / BlueRampSeconds);
	}

	switch (DrunkPhase)
	{
	case EYosypDrunkPhase::Woozy:
		if (bDone)
		{
			SetDrunkPhase(bBenchFound ? EYosypDrunkPhase::ToBench : EYosypDrunkPhase::None);
		}
		break;
	case EYosypDrunkPhase::ToBench:
		if ((bWallSeat || bWalkToSeat) && FVector::Dist2D(GetActorLocation(), StandPoint) < 1.f)
		{
			// дійшов до стіни чи прилавка: розвертається до нього спиною, тоді сідає
			const float Yaw = FMath::FixedTurn(GetActorRotation().Yaw, SeatYaw, DrunkTurnSpeed * DeltaSeconds);
			SetActorRotation(FRotator(0.f, Yaw, 0.f));
			if (FMath::Abs(FRotator::NormalizeAxis(Yaw - SeatYaw)) < 1.f)
			{
				SetDrunkPhase(EYosypDrunkPhase::SitDown);
			}
		}
		else if (bWallSeat || bWalkToSeat)
		{
			// спершу розвертається обличчям до місця, тоді йде
			const FVector To = StandPoint - GetActorLocation();
			const float Want = To.Rotation().Yaw;
			const float Yaw = FMath::FixedTurn(GetActorRotation().Yaw, Want, DrunkTurnSpeed * DeltaSeconds);
			SetActorRotation(FRotator(0.f, Yaw, 0.f));
			if (FMath::Abs(FRotator::NormalizeAxis(Yaw - Want)) < 10.f)
			{
				MoveToward(StandPoint, DeltaSeconds);
			}
		}
		else if (MoveToward(StandPoint, DeltaSeconds)) // до лавки чи виступу задкує, не обертаючись
		{
			SetDrunkPhase(EYosypDrunkPhase::SitDown);
		}
		break;
	case EYosypDrunkPhase::SitDown:
		SetSeatOffset(Alpha);
		if (bDone)
		{
			SetDrunkPhase(EYosypDrunkPhase::Sit);
		}
		break;
	case EYosypDrunkPhase::Sit:
		if (bDone)
		{
			SetDrunkPhase(bSleepSitting ? EYosypDrunkPhase::Sleep : EYosypDrunkPhase::LieDown);
		}
		break;
	case EYosypDrunkPhase::LieDown:
		if (bDone)
		{
			SetDrunkPhase(EYosypDrunkPhase::Sleep);
		}
		break;
	case EYosypDrunkPhase::Sleep:
		if (bDone)
		{
			SetDrunkPhase(EYosypDrunkPhase::GetUp);
		}
		break;
	case EYosypDrunkPhase::GetUp:
		SetSeatOffset(1.f - Alpha);
		if (bDone)
		{
			SetDrunkPhase(EYosypDrunkPhase::Return);
		}
		break;
	case EYosypDrunkPhase::Return:
		if (MoveToward(HomeLocation, DeltaSeconds))
		{
			SetDrunkPhase(EYosypDrunkPhase::None);
		}
		break;
	default:
		break;
	}
}

void AYosypClient::AbortDrunk()
{
	if (DrunkPhase == EYosypDrunkPhase::None)
	{
		return;
	}
	SetActorLocation(HomeLocation);
	SetActorRotation(FRotator(0.f, RestYaw, 0.f));
	SetDrunkPhase(EYosypDrunkPhase::None);
}

#undef LOCTEXT_NAMESPACE
