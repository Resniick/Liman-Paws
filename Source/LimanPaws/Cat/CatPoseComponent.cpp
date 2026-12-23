#include "Cat/CatPoseComponent.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Core/LimanSettings.h"
#include "Core/PosedMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"

namespace
{
	constexpr float SwipeSeconds = 0.35f;
}

UCatPoseComponent::UCatPoseComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // After the cat has moved this frame.
}

void UCatPoseComponent::BeginPlay()
{
	Super::BeginPlay();
	Movement = GetOwner()->FindComponentByClass<UCatMovementComponent>();
	Behavior = GetOwner()->FindComponentByClass<UCatBehaviorComponent>();
	if (Behavior)
	{
		Behavior->OnSwipe.AddDynamic(this, &UCatPoseComponent::HandleSwipe);
	}
	Feet = GetRelativeLocation();
	LastYaw = GetOwner()->GetActorRotation().Yaw;
	LastHeight = GetOwner()->GetActorLocation().Z;
	Input.Sit = bSits ? 1.f : 0.f;
	Input.Time = FMath::Fmod(LastHeight * 0.37f + GetOwner()->GetActorLocation().X * 0.013f, 7.f); // Two cats must not breathe as one.
	Apply(CatPose::Compute(Input));
}

void UCatPoseComponent::Apply(const FCatPose& Pose)
{
	if (!Body)
	{
		Body = NewObject<UPosedMeshComponent>(GetOwner());
		Body->SetSkeletalMesh(Mesh);
		Body->SetupAttachment(this);
		Body->RegisterComponent();
		for (const TPair<FName, TObjectPtr<UMaterialInterface>>& Look : Looks)
		{
			Body->SetMaterialByName(Look.Key, Look.Value);
		}
		if (Collar)
		{
			Worn = NewObject<UStaticMeshComponent>(GetOwner());
			Worn->SetStaticMesh(Collar);
			Worn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Worn->SetupAttachment(this);
			Worn->RegisterComponent();
		}
		if (Fur)
		{
			Hairs = NewObject<UGroomComponent>(GetOwner());
			Hairs->SetGroomAsset(Fur, FurBinding);
			Hairs->SetupAttachment(Body);
			Hairs->RegisterComponent();
		}
	}
	Body->SetPose(CatPose::Names(), Pose.Bones);
	if (Worn)
	{
		Worn->SetRelativeTransform(Pose.Bones[CatBone::neck1]);
	}
	Shown = Pose;
}

FVector UCatPoseComponent::GetBackSpot(float Along) const
{
	constexpr float Skin = 5.f; // cm from the spine to the fur on top
	const FVector Shoulders = Shown.Bones[CatBone::neck1].GetLocation(), Rump = Shown.Bones[CatBone::pelvis].GetLocation();
	return GetComponentTransform().TransformPosition(FMath::Lerp(Shoulders, Rump, Along) + FVector(0.f, 0.f, Skin));
}

void UCatPoseComponent::TurnHead(float DeltaTime)
{
	FRotator Wanted = FRotator::ZeroRotator;
	if (const AActor* Who = LookingAt.Get())
	{
		const FVector To = GetComponentTransform().InverseTransformPosition(Who->GetActorLocation()) - Shown.Bones[CatBone::head].GetLocation();
		Wanted = To.Rotation();
		Wanted.Pitch = FMath::Clamp(Wanted.Pitch, -30.f, 35.f);
		Wanted.Yaw = FMath::Clamp(Wanted.Yaw, -75.f, 75.f);
	}
	Input.Look = FMath::RInterpTo(Input.Look, Wanted, DeltaTime, 5.f);
}

void UCatPoseComponent::ShowHairs()
{
	if (!Hairs)
	{
		return;
	}
	constexpr float Far = 1200.f; // cm, where nobody sees the difference
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const bool bNear = !Player || !Player->PlayerCameraManager || FVector::Dist(Player->PlayerCameraManager->GetCameraLocation(), GetComponentLocation()) < Far;
	Hairs->SetVisibility(bNear && ULimanSettings::Get().GetQuality() > 0); // Does nothing when it is already so.
}

void UCatPoseComponent::FollowGround(float DeltaTime)
{
	float Slope = 0.f, Gap = 0.f;
	const bool bWalking = Movement->IsMovingOnGround();
	if (bWalking && Movement->CurrentFloor.IsWalkableFloor())
	{
		const FVector& Up = Movement->CurrentFloor.HitResult.ImpactNormal;
		Gap = Movement->CurrentFloor.GetDistanceToFloor(); // Unreal keeps a walking capsule a little above the ground.
		Slope = -FMath::RadiansToDegrees(FMath::Asin(FVector::DotProduct(GetOwner()->GetActorForwardVector(), Up)));
	}
	const float Height = GetOwner()->GetActorLocation().Z;
	LastHeight = bWalking ? FMath::Clamp(FMath::FInterpTo(LastHeight, Height, DeltaTime, 14.f), Height - 9.f, Height + 9.f) : Height;
	SetRelativeLocationAndRotation(Feet + FVector(0.f, 0.f, LastHeight - Height - Gap), FRotator(FMath::FInterpTo(GetRelativeRotation().Pitch, Slope, DeltaTime, 10.f), 0.f, 0.f));
}

float UCatPoseComponent::GroundUnder(const FVector& Place) const
{
	const FTransform& Here = GetComponentTransform();
	FVector Flat = Here.InverseTransformPosition(Place);
	Flat.Z = 0.f;
	const FVector Expected = Here.TransformPosition(Flat);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CatPaw), false, GetOwner());
	const bool bFound = GetWorld()->LineTraceSingleByObjectType(Hit, Expected + FVector(0.f, 0.f, 13.f), Expected - FVector(0.f, 0.f, 13.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
	return bFound && !Hit.bStartPenetrating ? Hit.ImpactPoint.Z : Expected.Z;
}

void UCatPoseComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (DeltaTime <= 0.f)
	{
		return;
	}
	Input.Time += DeltaTime;
	TurnHead(DeltaTime);
	ShowHairs();

	const auto Blend = [DeltaTime](float& Value, bool bOn, float Speed) { Value = FMath::FInterpTo(Value, bOn ? 1.f : 0.f, DeltaTime, Speed); };
	Blend(Input.Sit, bSits && Input.Speed < 15.f && Input.Air < 0.5f, 3.f);
	if (!Movement)
	{
		Apply(CatPose::Compute(Input)); // Never walks.
		return;
	}
	const ECatAction Action = Behavior ? Behavior->GetCurrentAction() : ECatAction::None;
	const bool bFalling = Movement->IsFalling();
	if (Input.Air > 0.5f && !bFalling)
	{
		Input.Squash = FMath::Clamp(-Input.VerticalSpeed / 600.f, 0.f, 1.f);
	}
	else
	{
		Blend(Input.Squash, false, 9.f);
	}
	Blend(Input.Air, bFalling, bFalling ? 12.f : 22.f);
	Blend(Input.Crouch, Movement->IsStalking(), 6.f);
	Blend(Input.Loaf, Action == ECatAction::Loaf, 2.5f);
	Blend(Input.Groom, Action == ECatAction::Groom, 4.f);
	Blend(Input.Purr, Action == ECatAction::Purr, 4.f);
	Input.RubSide = FMath::FInterpTo(Input.RubSide, RubSide, DeltaTime, 6.f);
	SwipeLeft = FMath::Max(SwipeLeft - DeltaTime, 0.f);
	Input.Swipe = FMath::Sin(SwipeLeft / SwipeSeconds * UE_PI);

	const float Yaw = GetOwner()->GetActorRotation().Yaw;
	Input.TurnRate = FMath::FInterpTo(Input.TurnRate, FRotator::NormalizeAxis(Yaw - LastYaw) / DeltaTime, DeltaTime, 8.f);
	LastYaw = Yaw;
	Input.Speed = FMath::FInterpTo(Input.Speed, float(Movement->Velocity.Size2D()), DeltaTime, 12.f);
	Input.VerticalSpeed = bFalling ? Movement->Velocity.Z : 0.f;

	FollowGround(DeltaTime);
	const FTransform& Ground = GetComponentTransform();
	if (bFalling)
	{
		Steps.Stand(Ground);
	}
	else
	{
		Steps.Advance(DeltaTime, Ground, Movement->Velocity, Input.TurnRate, [this](const FVector& Place) { return GroundUnder(Place); });
	}
	Steps.Tell(Input, Ground);
	Apply(CatPose::Compute(Input));
}

void UCatPoseComponent::HandleSwipe(FGameplayTag Action, AActor* Target)
{
	SwipeLeft = SwipeSeconds;
}
