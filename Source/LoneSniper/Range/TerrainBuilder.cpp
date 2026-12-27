#include "Range/TerrainBuilder.h"

#include "Ballistics/BallisticPhysicalMaterial.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Editor.h"
#include "GameFramework/PlayerStart.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Range/ShootingRange.h"
#endif

UPhysicalMaterial* UTerrainBuilder::MakeDirt(const FString& Package)
{
#if WITH_EDITOR
	UPackage* Outer = CreatePackage(*Package);
	Outer->FullyLoad();
	const FName Name(FPackageName::GetShortName(Package));
	UBallisticPhysicalMaterial* Dirt = FindObject<UBallisticPhysicalMaterial>(Outer, *Name.ToString());
	if (!Dirt)
	{
		Dirt = NewObject<UBallisticPhysicalMaterial>(Outer, Name, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Dirt);
	}
	Dirt->BulletStrengthMPa = 20.0;
	Dirt->BulletDensity = 1600.0;
	Dirt->RicochetAngleDegrees = 5.0;
	Dirt->Surface = TEXT("dirt");
	Dirt->MarkPackageDirty();
	return Dirt;
#else
	return nullptr;
#endif
}

bool UTerrainBuilder::BuildLevel(const FString& HeightFile, UMaterialInterface* Material, UPhysicalMaterial* Dirt)
{
#if WITH_EDITOR
	// As written by Terrain/make_heightmap.py.
	constexpr int32 Size = 1009;
	constexpr int32 SectionQuads = 63;
	constexpr int32 SectionsPerComponent = 2;
	const FVector FirstPoint(-40000.0, -100800.0, 0.0);
	const FVector Scale(200.0, 200.0, 100.0);

	TArray<uint8> Bytes;
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World || !FFileHelper::LoadFileToArray(Bytes, *HeightFile) || Bytes.Num() != Size * Size * sizeof(uint16))
	{
		return false;
	}
	TArray<uint16> Heights;
	Heights.SetNumUninitialized(Size * Size);
	FMemory::Memcpy(Heights.GetData(), Bytes.GetData(), Bytes.Num());
	const int32 PlayerPoint = 504 * Size + 200; // the origin
	const double PlayerHeight = (Heights[PlayerPoint] - 32768) / 128.0 * Scale.Z;

	ALandscape* Landscape = World->SpawnActor<ALandscape>(FirstPoint, FRotator::ZeroRotator);
	Landscape->LandscapeMaterial = Material;
	Landscape->DefaultPhysMaterial = Dirt;
	Landscape->SetActorRelativeScale3D(Scale);
	TMap<FGuid, TArray<uint16>> HeightLayers;
	HeightLayers.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> PaintLayers;
	PaintLayers.Add(FGuid());
	Landscape->Import(FGuid::NewGuid(), 0, 0, Size - 1, Size - 1, SectionsPerComponent, SectionQuads, HeightLayers,
		TEXT(""), PaintLayers, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());
	Landscape->GetLandscapeInfo()->UpdateLayerInfoMap(Landscape);
	Landscape->SetActorLabel(TEXT("Landscape"));

	AShootingRange* Range = World->SpawnActor<AShootingRange>();
	Range->SetActorLabel(TEXT("ShootingRange"));
	APlayerStart* Start = World->SpawnActor<APlayerStart>(FVector(0.0, 0.0, PlayerHeight + 100.0), FRotator::ZeroRotator);
	Start->SetActorLabel(TEXT("PlayerStart"));
	return true;
#else
	return false;
#endif
}
