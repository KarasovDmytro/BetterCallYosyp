#include "Orders/YosypDrinkEffectComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "YosypDrinkEffect"

namespace YosypDrinkEffect
{
	const FLinearColor Blue(0.1f, 0.25f, 0.95f);
	const FLinearColor Smoke(0.55f, 0.55f, 0.6f);
	const FLinearColor Fire(1.f, 0.45f, 0.05f);
	const FLinearColor Red(0.95f, 0.05f, 0.05f);
	const FLinearColor Dust(0.62f, 0.54f, 0.40f);
	/** Кольори нот гопака: червоний, жовтий, синій, зелений. */
	const FLinearColor NoteColors[] = {FLinearColor(0.85f, 0.08f, 0.06f), FLinearColor(1.f, 0.78f, 0.08f),
		FLinearColor(0.08f, 0.28f, 0.9f), FLinearColor(0.1f, 0.55f, 0.15f)};
	/** Нова нота гопака кожні стільки секунд. */
	constexpr float NoteInterval = 0.4f;
	/** Частота підскоків заглушки під час гопака (рад/с у |sin|). */
	constexpr float StubHopakRate = 9.f;
}

UYosypDrinkEffectComponent::UYosypDrinkEffectComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

FText UYosypDrinkEffectComponent::GetEffectLabel(EYosypDrinkEffect InEffect)
{
	switch (InEffect)
	{
	case EYosypDrinkEffect::BlueFace:   return LOCTEXT("BlueFace", "Синька!");
	case EYosypDrinkEffect::FireBreath: return LOCTEXT("FireBreath", "Вогонь з рота!");
	case EYosypDrinkEffect::Hopak:      return LOCTEXT("Hopak", "Гопак!");
	case EYosypDrinkEffect::EarSmoke:   return LOCTEXT("EarSmoke", "Дим з вух!");
	case EYosypDrinkEffect::RedEyes:    return LOCTEXT("RedEyes", "Очі на лоба!");
	default:                            return FText::GetEmpty();
	}
}

FText UYosypDrinkEffectComponent::GetLabel() const
{
	return GetEffectLabel(Effect);
}

float UYosypDrinkEffectComponent::GetHeadHeight() const
{
	return HeadHeight;
}

UStaticMeshComponent* UYosypDrinkEffectComponent::MakeShape(const FLinearColor& Color, float Scale, UStaticMesh* ShapeMesh)
{
	AActor* Owner = GetOwner();
	if (!SphereMesh)
	{
		SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		ShapeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(Owner);
	Shape->SetStaticMesh(ShapeMesh ? ShapeMesh : SphereMesh.Get());
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shape->SetCastShadow(false);
	Shape->SetupAttachment(Owner->GetRootComponent());
	Shape->RegisterComponent();
	if (ShapeMaterial)
	{
		Shape->SetMaterial(0, ShapeMaterial);
		if (UMaterialInstanceDynamic* Material = Shape->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
	Shape->SetRelativeScale3D(FVector(Scale));
	Shapes.Add(Shape);
	return Shape;
}

UYosypDrinkEffectComponent::FParticle& UYosypDrinkEffectComponent::SpawnParticle(const FVector& LocalPos, const FVector& LocalVelocity,
	const FLinearColor& Color, float Life, float StartScale, float EndScale, bool bNote)
{
	// Вільна частинка того самого виду (нота з паличкою чи кулька).
	FParticle* Free = Particles.FindByPredicate([bNote](const FParticle& P) { return P.Age >= P.Life && (P.Stem != nullptr) == bNote; });
	if (!Free)
	{
		Free = &Particles.AddDefaulted_GetRef();
		Free->Mesh = MakeShape(Color, StartScale);
		if (bNote)
		{
			if (!CylinderMesh)
			{
				CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			}
			Free->Stem = MakeShape(Color, StartScale, CylinderMesh);
		}
	}
	else
	{
		for (UStaticMeshComponent* Part : {Free->Mesh.Get(), Free->Stem.Get()})
		{
			if (UMaterialInstanceDynamic* Material = Part ? Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)) : nullptr)
			{
				Material->SetVectorParameterValue(TEXT("Color"), Color);
			}
		}
	}
	Free->Velocity = LocalVelocity;
	Free->Gravity = 0.f;
	Free->Age = 0.f;
	Free->Life = Life;
	Free->StartScale = StartScale;
	Free->EndScale = EndScale;
	Free->Mesh->SetRelativeLocation(LocalPos);
	Free->Mesh->SetRelativeScale3D(bNote ? FVector(StartScale * 0.6f, StartScale * 1.1f, StartScale * 0.8f) : FVector(StartScale));
	Free->Mesh->SetVisibility(true);
	if (Free->Stem)
	{
		Free->Stem->SetVisibility(true);
		PlaceStem(*Free);
	}
	return *Free;
}

void UYosypDrinkEffectComponent::SpawnNote(const FVector& LocalPos, const FVector& LocalVelocity, const FLinearColor& Color, float Life, float Size)
{
	SpawnParticle(LocalPos, LocalVelocity, Color, Life, Size, Size * 0.7f, true);
}

void UYosypDrinkEffectComponent::PlaceStem(const FParticle& Particle)
{
	// Голівка — сплюснута куля (діаметр 100 см × масштаб), паличка — тонкий циліндр (висота 100 см × масштаб) праворуч угору.
	const float Size = Particle.Mesh->GetRelativeScale3D().Y / 1.1f;
	Particle.Stem->SetRelativeScale3D(FVector(Size * 0.12f, Size * 0.12f, Size * 1.7f));
	Particle.Stem->SetRelativeLocation(Particle.Mesh->GetRelativeLocation() + FVector(0.f, 45.f * Size, 85.f * Size));
}

void UYosypDrinkEffectComponent::ClearShapes()
{
	for (UStaticMeshComponent* Shape : Shapes)
	{
		if (Shape)
		{
			Shape->DestroyComponent();
		}
	}
	Shapes.Reset();
	Particles.Reset();
	HopakLandings = 0;
	NoteAccumulator = 0.f;
	if (USceneComponent* BodyComponent = Body.Get())
	{
		BodyComponent->SetRelativeLocation(BodyLocation);
		BodyComponent->SetRelativeRotation(BodyRotation);
	}
	Body.Reset();
}

void UYosypDrinkEffectComponent::Play(EYosypDrinkEffect InEffect, int32 InQuality)
{
	Stop();
	if (InEffect == EYosypDrinkEffect::None || !GetOwner() || !GetOwner()->GetRootComponent())
	{
		return;
	}
	Effect = InEffect;
	Quality = InQuality;
	bUntilStopped = false;
	Elapsed = 0.f;
	EmitAccumulator = 0.f;
	Duration = FMath::Max(0.5f, UYosypDataLibrary::GetBalanceValue(TEXT("DrinkEffectSeconds"), 6.f));
	const float Head = GetHeadHeight();

	switch (Effect)
	{
	case EYosypDrinkEffect::BlueFace:
		// Синя «голова» поверх заглушки (анімований клієнт натомість синіє обличчям).
		if (bShowBlueHead)
		{
			MakeShape(YosypDrinkEffect::Blue, 0.55f)->SetRelativeLocation(FVector(0.f, 0.f, Head - 15.f));
		}
		break;
	case EYosypDrinkEffect::RedEyes:
		if (!bShowStubEyes)
		{
			break; // анімований клієнт вирячує власні очі
		}
		// Два великих червоних ока спереду (+X).
		MakeShape(YosypDrinkEffect::Red, 0.22f)->SetRelativeLocation(FVector(32.f, -12.f, Head - 25.f));
		MakeShape(YosypDrinkEffect::Red, 0.22f)->SetRelativeLocation(FVector(32.f, 12.f, Head - 25.f));
		break;
	case EYosypDrinkEffect::Hopak:
		if (USceneComponent* Target = BodyTarget.Get())
		{
			Body = Target;
			BodyLocation = Target->GetRelativeLocation();
			BodyRotation = Target->GetRelativeRotation();
		}
		break;
	default:
		break;
	}
	SetComponentTickEnabled(true);
	OnEffectStarted.Broadcast(Effect, Quality);
}

void UYosypDrinkEffectComponent::PlayUntilStopped(EYosypDrinkEffect InEffect, int32 InQuality)
{
	Play(InEffect, InQuality);
	bUntilStopped = IsPlaying();
}

void UYosypDrinkEffectComponent::Stop()
{
	if (Effect == EYosypDrinkEffect::None)
	{
		return;
	}
	const EYosypDrinkEffect Ended = Effect;
	Effect = EYosypDrinkEffect::None;
	ClearShapes();
	SetComponentTickEnabled(false);
	OnEffectEnded.Broadcast(Ended, Quality);
}

int32 UYosypDrinkEffectComponent::GetVisibleParticles() const
{
	int32 Count = 0;
	for (const FParticle& Particle : Particles)
	{
		Count += Particle.Age < Particle.Life ? 1 : 0;
	}
	return Count;
}

int32 UYosypDrinkEffectComponent::GetVisibleNotes() const
{
	int32 Count = 0;
	for (const FParticle& Particle : Particles)
	{
		Count += Particle.Stem && Particle.Age < Particle.Life ? 1 : 0;
	}
	return Count;
}

void UYosypDrinkEffectComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Effect == EYosypDrinkEffect::None)
	{
		return;
	}
	Elapsed += DeltaTime;
	if (Elapsed >= Duration && !bUntilStopped)
	{
		Stop();
		return;
	}
	const float Head = GetHeadHeight();

	// Випускаємо нові частинки.
	EmitAccumulator += DeltaTime;
	const float EmitInterval = 0.12f;
	while (EmitAccumulator >= EmitInterval)
	{
		EmitAccumulator -= EmitInterval;
		if (Effect == EYosypDrinkEffect::EarSmoke && bShowStubSmoke)
		{
			for (const float Side : { -1.f, 1.f })
			{
				SpawnParticle(FVector(0.f, Side * 32.f, Head - 25.f),
					FVector(FMath::FRandRange(-10.f, 10.f), Side * 25.f, 70.f), YosypDrinkEffect::Smoke, 1.2f, 0.08f, 0.3f);
			}
		}
		else if (Effect == EYosypDrinkEffect::FireBreath && bShowStubFire)
		{
			SpawnParticle(FVector(35.f, 0.f, Head - 40.f),
				FVector(260.f, FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-10.f, 30.f)), YosypDrinkEffect::Fire, 0.6f, 0.15f, 0.03f);
		}
	}

	if (Effect == EYosypDrinkEffect::Hopak)
	{
		// Кольорові ноти злітають над головою й погойдуються вбік.
		NoteAccumulator += DeltaTime;
		while (NoteAccumulator >= YosypDrinkEffect::NoteInterval)
		{
			NoteAccumulator -= YosypDrinkEffect::NoteInterval;
			const FLinearColor& Color = YosypDrinkEffect::NoteColors[FMath::RandRange(0, UE_ARRAY_COUNT(YosypDrinkEffect::NoteColors) - 1)];
			SpawnNote(FVector(FMath::FRandRange(-10.f, 10.f), FMath::FRandRange(-30.f, 30.f), Head + 15.f),
				FVector(FMath::FRandRange(-10.f, 10.f), FMath::FRandRange(-35.f, 35.f), FMath::FRandRange(55.f, 80.f)), Color, 1.6f, 0.09f);
		}
		// Заглушка приземляється двічі за період |sin| — щоразу з-під неї летить пил.
		if (Body.IsValid())
		{
			const int32 Landings = FMath::FloorToInt(Elapsed * YosypDrinkEffect::StubHopakRate / PI);
			for (; HopakLandings < Landings; ++HopakLandings)
			{
				for (int32 Index = 0; Index < 4; ++Index)
				{
					const FVector Out = FRotator(0.f, Index * 90.f + FMath::FRandRange(-20.f, 20.f), 0.f).Vector();
					SpawnParticle(Out * 30.f + FVector(0.f, 0.f, 4.f), Out * 90.f + FVector(0.f, 0.f, 25.f), YosypDrinkEffect::Dust, 0.7f, 0.08f, 0.22f);
				}
			}
		}
	}

	// Рухаємо живі.
	for (FParticle& Particle : Particles)
	{
		if (Particle.Age >= Particle.Life)
		{
			continue;
		}
		Particle.Age += DeltaTime;
		if (Particle.Age >= Particle.Life)
		{
			Particle.Mesh->SetVisibility(false);
			if (Particle.Stem)
			{
				Particle.Stem->SetVisibility(false);
			}
			continue;
		}
		const float Alpha = Particle.Age / Particle.Life;
		Particle.Velocity.Z -= Particle.Gravity * DeltaTime;
		Particle.Mesh->SetRelativeLocation(Particle.Mesh->GetRelativeLocation() + Particle.Velocity * DeltaTime);
		const float Size = FMath::Lerp(Particle.StartScale, Particle.EndScale, Alpha);
		if (Particle.Stem)
		{
			Particle.Mesh->SetRelativeScale3D(FVector(Size * 0.6f, Size * 1.1f, Size * 0.8f));
			PlaceStem(Particle);
		}
		else
		{
			Particle.Mesh->SetRelativeScale3D(FVector(Size));
		}
	}

	// Гопак: підстрибує й крутиться.
	if (USceneComponent* BodyComponent = Body.Get())
	{
		const float Jump = FMath::Abs(FMath::Sin(Elapsed * YosypDrinkEffect::StubHopakRate)) * 35.f;
		BodyComponent->SetRelativeLocation(BodyLocation + FVector(0.f, 0.f, Jump));
		BodyComponent->SetRelativeRotation(BodyRotation + FRotator(0.f, Elapsed * 360.f, 0.f));
	}
}

#undef LOCTEXT_NAMESPACE
