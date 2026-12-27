#pragma once

#include "CoreMinimal.h"
#include "Cat/CatPose.h"
#include "Cat/CatSteps.h"
#include "Cat/CatTail.h"
#include "Components/SceneComponent.h"
#include "CatPoseComponent.generated.h"

class UCatBalanceComponent;
class UCatBehaviorComponent;
class UCatClimbComponent;
class UCatEdgeComponent;
class UCatFightComponent;
class UCatLeapComponent;
class UCatMovementComponent;
class UCatSwimComponent;
class UGroomAsset;
class UGroomBindingAsset;
class UPosedMeshComponent;
class USkeletalMesh;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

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

	/** Another cat's coat and eyes, by the name of the part. Left out, the mesh keeps its own. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	TMap<FName, TObjectPtr<UMaterialInterface>> Looks;

	/** For a cat whose left eye is shut for good, as its material in Looks shows it. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	bool bLeftEyeShut = false;

	/** Worn around the neck. Modelled around the joint of the bone neck1. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<UStaticMesh> Collar;

	void Apply(const FCatPose& Pose);

	/** Leans against someone on the left (-1) or right (1), or nobody (0). */
	void SetRubSide(float Side) { RubSide = Side; }

	/** Keeps the head turned to someone, as far as a neck goes. Null looks around again. */
	void LookAt(const AActor* Who) { LookingAt = Who; }

	/** For a cat that never walks: how far its back is up, its ears flat, its right paw raised and its front off the ground, and whether it lies down. */
	void Act(float Arch, float Flat, float Paw, bool bLie, float Rear = 0.f);

	/** Pounces at the cat in front of it. */
	void Attack();

	/** Is hit, so many seconds from now: 1 is a full blow, which takes fur with it, less one that was blocked. */
	void Hurt(float Strength, float After);

	bool IsAttacking() const { return AttackLeft > 0.f; }
	bool IsHurt() const { return HurtLeft > 0.f && HurtIn <= 0.f; }

	/** Seconds from the start of a pounce until the paw lands. */
	static float TimeToContact();

	/** The colour of the fur that flies when it is hit. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	FLinearColor Tufts = FLinearColor(0.36f, 0.17f, 0.05f);

	/** Sits down when not walking. */
	UPROPERTY(EditAnywhere, Category = "Cat")
	bool bSits = false;

	const FCatPose& GetPose() const { return Shown; }
	const FCatPoseInput& GetInput() const { return Input; }

	/** Where the paws are, or are going. */
	const FCatSteps& GetSteps() const { return Steps; }

	/** Half the width of the body, fur pressed flat, in cm. */
	static constexpr float Flank = 6.f;

	/** A place on top of the back, in the world: 0 is at the neck, 1 at the root of the tail. */
	FVector GetBackSpot(float Along) const;

	/** The room it takes up: balls along the body and the tail, in the world, each with its radius in cm. */
	static constexpr int32 Balls = 8;
	TStaticArray<FVector4, Balls> GetBalls() const;

	UPosedMeshComponent* GetBody() const { return Body; }

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The cat has been taken to another place, and nobody is to notice: the paws go along as they are. */
	void Carry(const FTransform& Change);

private:
	UFUNCTION()
	void HandleSwipe(FGameplayTag Action, AActor* Target);

	/** Where it is in a pounce, and how hard it is still reeling. */
	void MoveFight(float DeltaTime);

	/** Turns the head towards whoever it should look at. */
	void TurnHead(float DeltaTime);

	/** Swings the tail, and raises it for people close by. */
	void MoveTail(float DeltaTime);

	/** Its cheek goes against legs, but its head not into them. */
	void KeepHeadOut(float DeltaTime);

	/** Tilts with the ground, and evens out the jolt of a stair. */
	void FollowGround(float DeltaTime);

	/** Turns its belly towards what it climbs, and back again. */
	void FollowWall(float DeltaTime);

	/** How high the ground is under a paw, if there is any. */
	TOptional<float> GroundUnder(const FVector& Place) const;

	UPROPERTY()
	TObjectPtr<UPosedMeshComponent> Body;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Worn;

	UPROPERTY()
	TObjectPtr<UCatMovementComponent> Movement;

	UPROPERTY()
	TObjectPtr<UCatBehaviorComponent> Behavior;

	UPROPERTY()
	TObjectPtr<UCatLeapComponent> Leap;

	UPROPERTY()
	TObjectPtr<UCatEdgeComponent> Edge;

	UPROPERTY()
	TObjectPtr<UCatBalanceComponent> Balance;

	UPROPERTY()
	TObjectPtr<UCatClimbComponent> Climb;

	UPROPERTY()
	TObjectPtr<UCatFightComponent> Fight;

	UPROPERTY()
	TObjectPtr<UCatSwimComponent> Swim;

	/** Strokes instead of steps, and how the body lies in the water. */
	void Paddle(float DeltaTime);

	TWeakObjectPtr<const AActor> LookingAt;
	FCatPose Shown;
	FCatPoseInput Input;
	FCatSteps Steps;
	FCatTail Tail;
	float SinceMet = 0.f; // seconds since it looked for someone to greet
	float HeadSpeed = 0.f; // degrees a second to the right, out of the way of a leg
	TWeakObjectPtr<AActor> Near; // someone close enough to greet, and to keep tail and paws out of
	/** Keeps the paws on a floor that moves. */
	void FollowFloor();

	FVector Feet = FVector::ZeroVector; // relative to the owner
	TWeakObjectPtr<const USceneComponent> Floor; // what it stands on, if that can move
	FTransform FloorWas = FTransform::Identity;
	float LastYaw = 0.f;
	float LastHeight = 0.f;
	float GroundPitch = 0.f;
	FTransform OnTheWall = FTransform::Identity; // the wall as it stands on that, seen from the middle of the cat
	float SwipeLeft = 0.f; // seconds
	float ActArch = 0.f, ActFlat = 0.f, ActPaw = 0.f, ActRear = 0.f;
	float AttackLeft = 0.f;                              // seconds
	float HurtIn = 0.f, HurtLeft = 0.f, HurtHard = 0.f; // seconds, seconds, 0 to 1
	bool bActLie = false;
	float RubSide = 0.f;
};
