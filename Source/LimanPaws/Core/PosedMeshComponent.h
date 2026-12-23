#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "PosedMeshComponent.generated.h"

/** A skinned mesh that code poses bone by bone, without animation files. */
UCLASS()
class LIMANPAWS_API UPosedMeshComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UPosedMeshComponent();

	/**
	 * Puts bones where a pose says: where each joint is, and how far the bone is turned from how it was modelled.
	 * Names tells which bone each one is, and stays the same from call to call. Other bones follow their parent.
	 */
	void SetPose(TConstArrayView<FName> Names, TConstArrayView<FTransform> Bones);

private:
	struct FBone
	{
		int32 Given;      // in the pose, or INDEX_NONE
		int32 Parent;
		FQuat Rest;       // as modelled, relative to the mesh
		FTransform Local; // as modelled, relative to the parent
	};
	TArray<FBone> Known;

	UPROPERTY()
	TObjectPtr<USkeletalMesh> KnownMesh;
};
