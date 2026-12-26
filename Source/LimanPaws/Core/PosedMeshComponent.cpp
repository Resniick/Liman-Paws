#include "Core/PosedMeshComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Core/LimanSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"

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
	// The engine has one function for this, but only in the editor.
	bNeedToFlipSpaceBaseBuffers = true;
	bHasValidBoneTransform = false;
	FlipEditableSpaceBases();
	bHasValidBoneTransform = true;
	InvalidateCachedBounds();
	UpdateBounds();
	MarkRenderTransformDirty();
	MarkRenderDynamicDataDirty();
}

void UPosedMeshComponent::Grow(UGroomAsset* Hair, UGroomBindingAsset* Binding, UMaterialInterface* Color)
{
	if (Hair && !Hairs)
	{
		Hairs = NewObject<UGroomComponent>(GetOwner());
		Hairs->SetGroomAsset(Hair, Binding);
		Hairs->SetupAttachment(this);
		Hairs->RegisterComponent();
		if (Color)
		{
			Hairs->SetMaterial(0, Color);
		}
	}
}

void UPosedMeshComponent::ShowHairs(float Closer)
{
	if (Hairs)
	{
		const APlayerController* Player = GetWorld()->GetFirstPlayerController();
		const bool bNear = !Player || !Player->PlayerCameraManager || FVector::Dist(Player->PlayerCameraManager->GetCameraLocation(), GetComponentLocation()) < Closer;
		Hairs->SetVisibility(bNear && ULimanSettings::Get().GetQuality() > 0); // Does nothing when it is already so.
	}
}
