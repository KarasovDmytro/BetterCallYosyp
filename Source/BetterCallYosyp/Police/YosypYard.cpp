#include "Police/YosypYard.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AYosypYard::AYosypYard()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	RootComponent = Area;
	Area->SetBoxExtent(FVector(400.f, 400.f, 200.f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->ShapeColor = FColor(60, 200, 90);
	SetActorHiddenInGame(true);
}

bool AYosypYard::ContainsPoint(const FVector& Point) const
{
	const FVector Local = Area->GetComponentTransform().InverseTransformPosition(Point);
	const FVector Extent = Area->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

bool AYosypYard::IsInAnyYard(const AActor* Actor)
{
	if (!Actor || !Actor->GetWorld())
	{
		return false;
	}
	for (TActorIterator<AYosypYard> It(Actor->GetWorld()); It; ++It)
	{
		if (It->ContainsPoint(Actor->GetActorLocation()))
		{
			return true;
		}
	}
	return false;
}

void AYosypYard::SetExtent(const FVector& HalfExtent)
{
	Area->SetBoxExtent(HalfExtent);
}
