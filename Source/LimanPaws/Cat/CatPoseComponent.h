#pragma once

#include "CoreMinimal.h"
#include "Cat/CatPose.h"
#include "Cat/CatSteps.h"
#include "Components/SceneComponent.h"
#include "CatPoseComponent.generated.h"

class UCatBehaviorComponent;
class UCatMovementComponent;
class UGroomAsset;
class UGroomBindingAsset;
class UGroomComponent;
class UPosedMeshComponent;
class USkeletalMesh;

/** Shows the cat, and moves its body from what the cat is doing. Stands on the ground under its owner. */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatPoseComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UCatPoseComponent();

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<USkeletalMesh> Mesh;

	/** Real hairs. On the lowest graphics quality only the painted coat under them shows. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<UGroomAsset> Fur;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<UGroomBindingAsset> FurBinding;

	void Apply(const FCatPose& Pose);

	UPosedMeshComponent* GetBody() const { return Body; }

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleSwipe(FGameplayTag Action, AActor* Target);

	/** Tilts with the ground, and evens out the jolt of a stair. */
	void FollowGround(float DeltaTime);

	/** How high the ground is under a paw. */
	float GroundUnder(const FVector& Place) const;

	UPROPERTY()
	TObjectPtr<UPosedMeshComponent> Body;

	UPROPERTY()
	TObjectPtr<UGroomComponent> Hairs;

	UPROPERTY()
	TObjectPtr<UCatMovementComponent> Movement;

	UPROPERTY()
	TObjectPtr<UCatBehaviorComponent> Behavior;

	FCatPoseInput Input;
	FCatSteps Steps;
	FVector Feet = FVector::ZeroVector; // relative to the owner
	float LastYaw = 0.f;
	float LastHeight = 0.f;
	float SwipeLeft = 0.f; // seconds
};
