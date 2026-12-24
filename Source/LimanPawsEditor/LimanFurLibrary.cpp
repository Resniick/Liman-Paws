#include "LimanFurLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomBlueprintLibrary.h"
#include "HairDescription.h"
#include "Misc/FileHelper.h"

namespace
{
	constexpr int32 NumbersBeforePoints = 3; // place on the texture, thickness
}

UGroomAsset* ULimanFurLibrary::MakeFur(const FString& File, const FString& Path, UMaterialInterface* Material, float Width)
{
	TArray64<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.Num() < 8)
	{
		UE_LOGF(LogTemp, Error, "Cannot read the hairs in %ls", *File);
		return nullptr;
	}
	const int32 Hairs = reinterpret_cast<const int32*>(Bytes.GetData())[0];
	const int32 PointsPerHair = reinterpret_cast<const int32*>(Bytes.GetData())[1];
	const int64 Stride = NumbersBeforePoints + 3 * int64(PointsPerHair);
	if (Hairs <= 0 || PointsPerHair < 2 || Bytes.Num() != 8 + Hairs * Stride * int64(sizeof(float)))
	{
		UE_LOGF(LogTemp, Error, "%ls does not hold the hairs it promises", *File);
		return nullptr;
	}
	const float* Numbers = reinterpret_cast<const float*>(Bytes.GetData() + 8);

	FHairDescription Description;
	Description.InitializeStrands(Hairs);
	Description.InitializeVertices(Hairs * PointsPerHair);
	for (int32 Hair = 0; Hair < Hairs; ++Hair)
	{
		const float* From = Numbers + Hair * Stride;
		const FStrandID Strand(Hair); // InitializeStrands made them all; AddStrand would add more after these.
		SetHairStrandAttribute(Description, Strand, HairAttribute::Strand::VertexCount, PointsPerHair);
		SetHairStrandAttribute(Description, Strand, HairAttribute::Strand::RootUV, FVector2f(From[0], From[1]));
		for (int32 Point = 0; Point < PointsPerHair; ++Point)
		{
			const float* At = From + NumbersBeforePoints + 3 * Point;
			SetHairVertexAttribute(Description, FVertexID(Hair * PointsPerHair + Point), HairAttribute::Vertex::Position, FVector3f(At[0], -At[1], At[2]));
			SetHairVertexAttribute(Description, FVertexID(Hair * PointsPerHair + Point), HairAttribute::Vertex::Width, From[2] * Width);
		}
	}

	UPackage* Package = CreatePackage(*Path);
	UGroomAsset* Fur = NewObject<UGroomAsset>(Package, *FPackageName::GetShortName(Path), RF_Public | RF_Standalone);
	Fur->SetNumGroup(1);
	Fur->GetHairGroupsRendering()[0].GeometrySettings.HairWidth_Override = true;
	Fur->GetHairGroupsRendering()[0].GeometrySettings.HairWidth = Width;
	Fur->GetHairGroupsRendering()[0].GeometrySettings.HairRootScale = 1.f;
	Fur->GetHairGroupsRendering()[0].GeometrySettings.HairTipScale = 0.2f;
	Fur->GetHairGroupsRendering()[0].ShadowSettings.HairShadowDensity = 0.3f; // Fur this thick is black in the shade otherwise.
	Fur->CommitHairDescription(MoveTemp(Description), EHairDescriptionType::Source);
	if (!Fur->CacheDerivedDatas())
	{
		UE_LOGF(LogTemp, Error, "Unreal could not build the fur from %ls", *File);
		return nullptr;
	}
	if (Fur->GetHairGroupsPlatformData()[0].Strands.BulkData.GetMaxLength() <= 0.f)
	{
		UE_LOGF(LogTemp, Error, "The hairs in %ls have no length", *File);
		return nullptr;
	}
	const FName Slot(TEXT("Fur"));
	FHairGroupsMaterial& Look = Fur->GetHairGroupsMaterials().AddDefaulted_GetRef();
	Look.Material = Material;
	Look.SlotName = Slot;
	Fur->GetHairGroupsRendering()[0].MaterialSlotName = Slot;
	FAssetRegistryModule::AssetCreated(Fur);
	Package->MarkPackageDirty();
	return Fur;
}

UGroomBindingAsset* ULimanFurLibrary::BindFur(UGroomAsset* Fur, USkeletalMesh* Mesh, const FString& Path)
{
	return UGroomBlueprintLibrary::CreateNewGroomBindingAssetWithPath(Path, Fur, Mesh);
}
