#include "Core/PosedMeshComponent.h"

#include "Engine/SkeletalMesh.h"

UPosedMeshComponent::UPosedMeshComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // The pose is set from outside; there is nothing to play.
	SetCollisionProfileName(TEXT("NoCollision"));
	SetGenerateOverlapEvents(false);
	bComponentUseFixedSkelBounds = true;
	SetCanEverAffectNavigation(false);
}

void UPosedMeshComponent::SetPose(TConstArrayView<FName> Names, TConstArrayView<FTransform> Bones)
{
	USkeletalMesh* Asset = GetSkeletalMeshAsset();
	if (!Asset || !IsRegistered())
	{
		return;
	}
	if (KnownMesh != Asset)
	{
		const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
		KnownMesh = Asset;
		Known.Reset();
		TArray<FTransform> Rest;
		for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
		{
			const FTransform& Local = Skeleton.GetRefBonePose()[Index];
			const int32 Parent = Skeleton.GetParentIndex(Index);
			Rest.Add(Parent == INDEX_NONE ? Local : Local * Rest[Parent]);
			Known.Add({ Names.IndexOfByKey(Skeleton.GetBoneName(Index)), Parent, Rest[Index].GetRotation(), Local });
		}
	}

	TArray<FTransform>& Placed = GetEditableComponentSpaceTransforms();
	if (Placed.Num() != Known.Num())
	{
		return;
	}
	for (int32 Index = 0; Index < Known.Num(); ++Index)
	{
		const FBone& Bone = Known[Index];
		if (Bone.Given != INDEX_NONE)
		{
			const FTransform& To = Bones[Bone.Given];
			Placed[Index] = FTransform(To.GetRotation() * Bone.Rest, To.GetLocation());
		}
		else
		{
			Placed[Index] = Bone.Parent == INDEX_NONE ? Bone.Local : Bone.Local * Placed[Bone.Parent];
		}
	}
	ApplyEditedComponentSpaceTransforms();
}
