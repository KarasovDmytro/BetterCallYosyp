#include "Core/YosypArtSettings.h"

#include "BetterCallYosyp.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

const FYosypArtEntry* UYosypArtSettings::Find(std::initializer_list<FName> Keys)
{
	const UYosypArtSettings* Settings = GetDefault<UYosypArtSettings>();
	for (const FName Key : Keys)
	{
		const FYosypArtEntry* Entry = Key.IsNone() ? nullptr : Settings->Art.Find(Key);
		if (Entry && !Entry->Mesh.IsNull())
		{
			return Entry;
		}
	}
	return nullptr;
}

bool UYosypArtSettings::Apply(UStaticMeshComponent* Component, std::initializer_list<FName> Keys, bool& bOutTint)
{
	bOutTint = true;
	const FYosypArtEntry* Entry = Component ? Find(Keys) : nullptr;
	if (!Entry)
	{
		return false;
	}
	UStaticMesh* Mesh = Entry->Mesh.LoadSynchronous();
	if (!Mesh)
	{
		UE_LOG(LogYosyp, Warning, TEXT("Yosyp Art: mesh '%s' not found, keeping the placeholder"), *Entry->Mesh.ToString());
		return false;
	}
	Component->SetStaticMesh(Mesh);
	// Скинути матеріали заглушки, щоб модель узяла свої.
	Component->EmptyOverrideMaterials();
	if (UMaterialInterface* Material = Entry->Material.LoadSynchronous())
	{
		for (int32 Index = 0; Index < Component->GetNumMaterials(); ++Index)
		{
			Component->SetMaterial(Index, Material);
		}
	}
	Component->SetRelativeScale3D(Entry->Scale);
	// Компонент-корінь (предмети, прилавок) — це сам актор: його положення задає карта, а не арт.
	const AActor* Owner = Component->GetOwner();
	if (!Owner || Owner->GetRootComponent() != Component)
	{
		Component->SetRelativeLocationAndRotation(Entry->Offset, Entry->Rotation);
	}
	bOutTint = Entry->bTintByState;
	return true;
}

const FYosypCharacterArtEntry* UYosypArtSettings::FindCharacter(std::initializer_list<FName> Keys)
{
	const UYosypArtSettings* Settings = GetDefault<UYosypArtSettings>();
	for (const FName Key : Keys)
	{
		if (Key.IsNone())
		{
			continue;
		}
		for (const FYosypCharacterArtEntry& Entry : Settings->Characters)
		{
			if (Entry.Key == Key && !Entry.Mesh.IsNull())
			{
				return &Entry;
			}
		}
	}
	return nullptr;
}

FName UYosypArtSettings::Key(const TCHAR* Prefix, FName Id)
{
	return Id.IsNone() ? NAME_None : FName(FString::Printf(TEXT("%s.%s"), Prefix, *Id.ToString()));
}
