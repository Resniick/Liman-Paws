#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "LimanFurLibrary.generated.h"

class UGroomAsset;
class UGroomBindingAsset;
class UMaterialInterface;
class USkeletalMesh;

/** Turns the hair files that Tools/blender writes into fur that Unreal can draw. */
UCLASS()
class ULimanFurLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * The file holds the number of hairs and of points per hair, then for each hair its place on the texture (two
	 * numbers), how thick it is compared to Width (up to 1), and its points in cm with Y to the left.
	 */
	UFUNCTION(BlueprintCallable, Category = "Liman Paws")
	static UGroomAsset* MakeFur(const FString& File, const FString& Path, UMaterialInterface* Material, float Width);

	/** Ties the fur to the skin of a mesh, so it follows when the mesh moves. */
	UFUNCTION(BlueprintCallable, Category = "Liman Paws")
	static UGroomBindingAsset* BindFur(UGroomAsset* Fur, USkeletalMesh* Mesh, const FString& Path);
};
