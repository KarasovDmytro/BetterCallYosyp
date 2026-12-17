#include "World/YosypPrologueCutscene.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypArtSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const std::initializer_list<FName> MamaKeys = {TEXT("Cutscene.Mama"), TEXT("Vendor.Paraska")};
	const std::initializer_list<FName> TatoKeys = {TEXT("Cutscene.Tato"), TEXT("Client.Kolyan")};

	// Хата: фасад — площина X = 0, дивиться в +X; дверний проріз Y −50…50, поріг на висоті ґанку 45 см.
	const FVector DoorHinge(0.f, 50.f, 45.f);
	const FVector MamaSpot(75.f, -95.f, 45.f);
	const FVector TatoSpot(30.f, 5.f, 45.f);

	template <typename T>
	T* LoadIfExists(const TSoftObjectPtr<T>& Ptr)
	{
		return Ptr.IsNull() ? nullptr : Ptr.LoadSynchronous();
	}

	float EaseInOut(float Alpha)
	{
		return FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(Alpha, 0.f, 1.f), 2.f);
	}
}

AYosypPrologueCutscene::AYosypPrologueCutscene()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakeMesh = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Root);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		return Comp;
	};
	House = MakeMesh(TEXT("House"));
	Door = MakeMesh(TEXT("Door"));
	Door->SetRelativeLocation(DoorHinge);
	SugarA = MakeMesh(TEXT("SugarA"));
	SugarB = MakeMesh(TEXT("SugarB"));
	Pillow = MakeMesh(TEXT("Pillow"));

	auto MakeCharacter = [this](const TCHAR* Name, const FVector& Spot, float Yaw)
	{
		USkeletalMeshComponent* Comp = CreateDefaultSubobject<USkeletalMeshComponent>(Name);
		Comp->SetupAttachment(Root);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetRelativeLocationAndRotation(Spot, FRotator(0.f, Yaw, 0.f)); // модель дивиться в +Y, yaw −90 — до камери (+X)
		return Comp;
	};
	Mama = MakeCharacter(TEXT("Mama"), MamaSpot, -75.f);
	Tato = MakeCharacter(TEXT("Tato"), TatoSpot, -95.f);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetFieldOfView(60.f);
	Camera->SetConstraintAspectRatio(false);

	PorchLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PorchLight"));
	PorchLight->SetupAttachment(Root);
	PorchLight->SetRelativeLocation(FVector(260.f, -20.f, 230.f));
	PorchLight->SetIntensityUnits(ELightUnits::Lumens);
	PorchLight->SetIntensity(300.f);
	PorchLight->SetAttenuationRadius(700.f);
	PorchLight->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
	PorchLight->SetCastShadows(false);

	HouseMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Models/ParentsHouse/SM_ParentsHouse.SM_ParentsHouse")));
	DoorMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Models/ParentsDoor/SM_ParentsDoor.SM_ParentsDoor")));
	SugarMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Models/Sugar/SM_Sugar.SM_Sugar")));
	PillowMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Models/Pillow/SM_Pillow.SM_Pillow")));
}

void AYosypPrologueCutscene::BeginPlay()
{
	Super::BeginPlay();
	House->SetStaticMesh(LoadIfExists(HouseMesh));
	Door->SetStaticMesh(LoadIfExists(DoorMesh));
	SugarA->SetStaticMesh(LoadIfExists(SugarMesh));
	SugarB->SetStaticMesh(LoadIfExists(SugarMesh));
	Pillow->SetStaticMesh(LoadIfExists(PillowMesh));
	PlaceOnPorch(SugarA, FVector(95.f, 70.f, 45.f), 20.f);
	PlaceOnPorch(SugarB, FVector(110.f, 125.f, 45.f), -35.f);
	PlaceOnPorch(Pillow, FVector(95.f, 70.f, 45.f + (SugarA->GetStaticMesh() ? SugarA->GetStaticMesh()->GetBounds().BoxExtent.Z * 2.f : 0.f)), 10.f);
	SetupCharacter(Mama, MamaKeys, TEXT("/Game/Cutscene/T_CutsceneMama_BaseColor.T_CutsceneMama_BaseColor"), nullptr);
	SetupCharacter(Tato, TatoKeys, TEXT("/Game/Cutscene/T_CutsceneTato_BaseColor.T_CutsceneTato_BaseColor"),
		TEXT("/Game/Cutscene/T_CutsceneTatoHair.T_CutsceneTatoHair"));
}

void AYosypPrologueCutscene::PlaceOnPorch(UStaticMeshComponent* Prop, const FVector& Spot, float Yaw)
{
	const UStaticMesh* Mesh = Prop->GetStaticMesh();
	const FBox Box = Mesh ? Mesh->GetBoundingBox() : FBox(FVector::ZeroVector, FVector::ZeroVector);
	const FVector Center = Box.GetCenter();
	// Півот предмета буває в центрі (як у кубика-заглушки): ставимо дном на ґанок, центром у точку.
	const FVector Offset = FRotator(0.f, Yaw, 0.f).RotateVector(FVector(Center.X, Center.Y, 0.f));
	Prop->SetRelativeLocationAndRotation(Spot - Offset - FVector(0.f, 0.f, Box.Min.Z), FRotator(0.f, Yaw, 0.f));
}

void AYosypPrologueCutscene::SetupCharacter(USkeletalMeshComponent* Mesh, std::initializer_list<FName> Keys,
	const TCHAR* BodyTexture, const TCHAR* HairTexture)
{
	const FYosypCharacterArtEntry* Entry = UYosypArtSettings::FindCharacter(Keys);
	USkeletalMesh* Asset = Entry ? LoadIfExists(Entry->Mesh) : nullptr;
	Mesh->SetSkeletalMeshAsset(Asset);
	Mesh->SetVisibility(Asset != nullptr);
	if (!Asset || Entry->Key == *Keys.begin())
	{
		return; // власна модель батьків (Cutscene.*) — фарбувати не треба
	}
	// Позичена модель (Параска / Колян): інші кольори одягу, щоб гравець не сплутав батьків із ними.
	const TArray<FName> Slots = Mesh->GetMaterialSlotNames();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const FString Slot = Slots[Index].ToString();
		const TCHAR* Path = Slot.EndsWith(TEXT("_Body")) ? BodyTexture : (Slot.EndsWith(TEXT("_Hair")) ? HairTexture : nullptr);
		UTexture2D* Texture = Path ? LoadObject<UTexture2D>(nullptr, Path) : nullptr;
		if (Texture)
		{
			Mesh->CreateDynamicMaterialInstance(Index)->SetTextureParameterValue(TEXT("BaseColor"), Texture);
		}
	}
}

void AYosypPrologueCutscene::PlayCharacterAnim(USkeletalMeshComponent* Mesh, std::initializer_list<FName> Keys, bool bTalking)
{
	const FYosypCharacterArtEntry* Entry = UYosypArtSettings::FindCharacter(Keys);
	if (!Entry || !Mesh->GetSkeletalMeshAsset())
	{
		return;
	}
	UAnimSequence* Anim = bTalking ? LoadIfExists(Entry->AngryAnim) : nullptr;
	Anim = Anim ? Anim : (bTalking ? LoadIfExists(Entry->TalkAnim) : nullptr);
	Anim = Anim ? Anim : LoadIfExists(Entry->IdleAnim);
	if (Anim && Anim->GetSkeleton() == Mesh->GetSkeletalMeshAsset()->GetSkeleton())
	{
		Mesh->PlayAnimation(Anim, /*bLooping*/ true);
	}
}

AYosypPrologueCutscene::FShot AYosypPrologueCutscene::GetShot(int32 InCard)
{
	switch (InCard)
	{
	case 0: // мама: очима Йосипа з-під ґанку, повільний наїзд
		return {FVector(470.f, 60.f, 168.f), FVector(360.f, 25.f, 162.f), MamaSpot + FVector(0.f, 0.f, 120.f), MamaSpot + FVector(0.f, 10.f, 135.f)};
	case 1: // тато в дверях
		return {FVector(380.f, -60.f, 165.f), FVector(320.f, -35.f, 162.f), TatoSpot + FVector(0.f, 0.f, 135.f), TatoSpot + FVector(0.f, 0.f, 145.f)};
	case 2: // двері зачинилися, на ґанку цукор і подушка
		return {FVector(470.f, -60.f, 150.f), FVector(380.f, -20.f, 130.f), FVector(0.f, 0.f, 150.f), FVector(60.f, 60.f, 90.f)};
	default: // халупа на карті (світові координати): камера пливе над городами
		return {FVector(-600.f, 900.f, 520.f), FVector(-150.f, 520.f, 330.f), FVector(1000.f, 0.f, 220.f), FVector(1000.f, 0.f, 180.f), true};
	}
}

void AYosypPrologueCutscene::ShowCard(int32 InCard)
{
	Card = InCard;
	CardTime = 0.f;
	const bool bParents = Card <= 1;
	Mama->SetVisibility(bParents && Mama->GetSkeletalMeshAsset());
	Tato->SetVisibility(bParents && Tato->GetSkeletalMeshAsset());
	if (bParents)
	{
		PlayCharacterAnim(Mama, MamaKeys, Card == 0);
		PlayCharacterAnim(Tato, TatoKeys, Card == 1);
	}
	SugarA->SetVisibility(Card >= 2);
	SugarB->SetVisibility(Card >= 2);
	Pillow->SetVisibility(Card >= 2);
	PorchLight->SetVisibility(Card <= 2);
	DoorFromYaw = Card <= 2 ? DoorOpenYaw : 0.f; // на картці 3 двері грюкають
	DoorToYaw = Card < 2 ? DoorOpenYaw : 0.f;
	Door->SetRelativeRotation(FRotator(0.f, DoorFromYaw, 0.f));
	UpdateCamera();
}

bool AYosypPrologueCutscene::AreParentsVisible() const
{
	return Mama->IsVisible() || Tato->IsVisible();
}

bool AYosypPrologueCutscene::IsDoorClosed() const
{
	return FMath::IsNearlyZero(Door->GetRelativeRotation().Yaw, 1.f);
}

void AYosypPrologueCutscene::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Card == INDEX_NONE)
	{
		return;
	}
	CardTime += DeltaSeconds;
	const float DoorAlpha = DoorSlamSeconds > 0.f ? FMath::Clamp(CardTime / DoorSlamSeconds, 0.f, 1.f) : 1.f;
	Door->SetRelativeRotation(FRotator(0.f, FMath::Lerp(DoorFromYaw, DoorToYaw, DoorAlpha * DoorAlpha), 0.f)); // грюк — з прискоренням
	UpdateCamera();
}

void AYosypPrologueCutscene::UpdateCamera()
{
	const FShot Shot = GetShot(Card);
	const float Alpha = EaseInOut(ShotSeconds > 0.f ? CardTime / ShotSeconds : 1.f);
	const FVector Location = FMath::Lerp(Shot.From, Shot.To, Alpha);
	const FVector LookAt = FMath::Lerp(Shot.LookFrom, Shot.LookTo, Alpha);
	const FRotator Rotation = (LookAt - Location).Rotation();
	if (Shot.bWorld)
	{
		Camera->SetWorldLocationAndRotation(Location, Rotation);
	}
	else
	{
		Camera->SetRelativeLocationAndRotation(Location, Rotation);
	}
}
