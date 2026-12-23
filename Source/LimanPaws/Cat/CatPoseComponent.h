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

	/** Leans against someone on the left (-1) or right (1), or nobody (0). */
	void SetRubSide(float Side) { RubSide = Side; }

	const FCatPose& GetPose() const { return Shown; }

	/** Half the width of the body, fur pressed flat, in cm. */
	static constexpr float Flank = 6.f;

	/** A place on top of the back, in the world: 0 is at the neck, 1 at the root of the tail. */
	FVector GetBackSpot(float Along) const;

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

	FCatPose Shown;
	FCatPoseInput Input;
	FCatSteps Steps;
	FVector Feet = FVector::ZeroVector; // relative to the owner
	float LastYaw = 0.f;
	float LastHeight = 0.f;
	float SwipeLeft = 0.f; // seconds
	float RubSide = 0.f;
};
