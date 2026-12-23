#include "Cat/CatPoseComponent.h"

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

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
	LastYaw = GetOwner()->GetActorRotation().Yaw;
	Apply(CatPose::Compute(Input));
}

void UCatPoseComponent::Apply(const FCatPose& Pose)
{
	if (Parts.IsEmpty())
	{
		for (int32 Part = 0; Part < CatPart::Count; ++Part)
		{
			UStaticMesh* Mesh = Part == CatPart::Front ? FrontMesh : Part == CatPart::Back ? BackMesh : Part == CatPart::Head ? HeadMesh
				: Part < CatPart::LowerLeg0 ? UpperLegMesh : Part < CatPart::Tail0 ? LowerLegMesh : TailMesh;
			UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(GetOwner());
			Component->SetStaticMesh(Mesh);
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Component->SetGenerateOverlapEvents(false);
			Component->SetupAttachment(this);
			Component->RegisterComponent();
			Parts.Add(Component);
		}
	}
	for (int32 Part = 0; Part < CatPart::Count; ++Part)
	{
		Parts[Part]->SetRelativeTransform(Pose.Parts[Part]);
	}
}

void UCatPoseComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Movement || DeltaTime <= 0.f)
	{
		return;
	}

	const auto Blend = [DeltaTime](float& Value, bool bOn, float Speed) { Value = FMath::FInterpTo(Value, bOn ? 1.f : 0.f, DeltaTime, Speed); };
	const ECatAction Action = Behavior ? Behavior->GetCurrentAction() : ECatAction::None;
	Blend(Input.Air, Movement->IsFalling(), 14.f);
	Blend(Input.Crouch, Movement->IsStalking(), 8.f);
	Blend(Input.Loaf, Action == ECatAction::Loaf, 3.f);
	Blend(Input.Groom, Action == ECatAction::Groom, 6.f);
	Blend(Input.Purr, Action == ECatAction::Purr, 6.f);
	SwipeLeft = FMath::Max(SwipeLeft - DeltaTime, 0.f);
	Input.Swipe = FMath::Sin(SwipeLeft / SwipeSeconds * UE_PI);

	const float Yaw = GetOwner()->GetActorRotation().Yaw;
	Input.TurnRate = FMath::FInterpTo(Input.TurnRate, FRotator::NormalizeAxis(Yaw - LastYaw) / DeltaTime, DeltaTime, 8.f);
	LastYaw = Yaw;
	Input.Speed = FMath::FInterpTo(Input.Speed, float(Movement->Velocity.Size2D()), DeltaTime, 12.f);
	Input.VerticalSpeed = Movement->Velocity.Z;
	Input.Stride = FMath::Frac(Input.Stride + CatPose::StridesPerSecond(Input.Speed) * DeltaTime);
	Input.Time += DeltaTime;

	// Lean with the ground.
	float Slope = 0.f;
	if (Movement->IsMovingOnGround() && Movement->CurrentFloor.IsWalkableFloor())
	{
		const FVector& Up = Movement->CurrentFloor.HitResult.ImpactNormal;
		Slope = -FMath::RadiansToDegrees(FMath::Asin(FVector::DotProduct(GetOwner()->GetActorForwardVector(), Up)));
	}
	SetRelativeRotation(FRotator(FMath::FInterpTo(GetRelativeRotation().Pitch, Slope, DeltaTime, 10.f), 0.f, 0.f));

	Apply(CatPose::Compute(Input));
}

void UCatPoseComponent::HandleSwipe(FGameplayTag Action, AActor* Target)
{
	SwipeLeft = SwipeSeconds;
}
