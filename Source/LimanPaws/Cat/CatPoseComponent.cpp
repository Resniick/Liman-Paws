#include "Cat/CatPoseComponent.h"

#include "Cat/CatBalanceComponent.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatEdgeComponent.h"
#include "Cat/CatFightComponent.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatLeapComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatSwimComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PosedMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "World/FurTufts.h"

namespace
{
	constexpr float SwipeSeconds = 0.35f;
	constexpr float PounceSeconds = 0.55f;
	constexpr float ReelSeconds = 0.6f;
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
	Leap = GetOwner()->FindComponentByClass<UCatLeapComponent>();
	Edge = GetOwner()->FindComponentByClass<UCatEdgeComponent>();
	Balance = GetOwner()->FindComponentByClass<UCatBalanceComponent>();
	Climb = GetOwner()->FindComponentByClass<UCatClimbComponent>();
	Swim = GetOwner()->FindComponentByClass<UCatSwimComponent>();
	Fight = GetOwner()->FindComponentByClass<UCatFightComponent>();
	if (Behavior)
	{
		Behavior->OnSwipe.AddDynamic(this, &UCatPoseComponent::HandleSwipe);
	}
	Feet = GetRelativeLocation();
	LastYaw = GetOwner()->GetActorRotation().Yaw;
	LastHeight = GetOwner()->GetActorLocation().Z;
	Tail = FCatTail(GetTypeHash(GetOwner()->GetFName()));
	Input.Sit = bSits ? 1.f : 0.f;
	Input.bLeftEyeShut = bLeftEyeShut;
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
		Body->Grow(Fur, FurBinding, Looks.FindRef(TEXT("Fur")));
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

/** Its body as balls. Beside is from the joint, as modelled: spines run close under the fur of the back. */
struct FCatBall
{
	int32 Bone;
	FVector Beside;
	float Radius; // cm
};
static const FCatBall BodyBalls[UCatPoseComponent::Balls] = {
	{ CatBone::head, FVector(3.f, 0.f, 1.f), 5.2f }, { CatBone::neck1, FVector(1.f, 0.f, -1.f), 5.4f }, { CatBone::chest, FVector(0.f, 0.f, -2.5f), 6.4f },
	{ CatBone::spine2, FVector(0.f, 0.f, -2.5f), 6.4f }, { CatBone::pelvis, FVector(0.f, 0.f, -2.f), 6.2f },
	{ CatBone::tail3, FVector::ZeroVector, 2.4f }, { CatBone::tail6, FVector::ZeroVector, 2.4f }, { CatBone::tail8, FVector::ZeroVector, 2.6f }
};

TStaticArray<FVector4, UCatPoseComponent::Balls> UCatPoseComponent::GetBalls() const
{
	TStaticArray<FVector4, Balls> Made;
	for (int32 Index = 0; Index < Balls; ++Index)
	{
		Made[Index] = FVector4(GetComponentTransform().TransformPosition(Shown.Bones[BodyBalls[Index].Bone].TransformPosition(BodyBalls[Index].Beside)), BodyBalls[Index].Radius);
	}
	return Made;
}

void UCatPoseComponent::TurnHead(float DeltaTime)
{
	FRotator Wanted = FRotator::ZeroRotator;
	float Quickness = 5.f;
	if (Leap && (Leap->IsGathering() || Leap->IsLeaping()))
	{
		// Its eyes are on the place where it wants to land.
		const FVector To = Leap->HasTarget() ? GetComponentTransform().InverseTransformPosition(Leap->GetLanding()) - Shown.Bones[CatBone::head].GetLocation() : FVector(1.f, 0.f, 0.1f);
		Wanted = FRotator(FMath::Clamp(float(To.Rotation().Pitch), -35.f, 50.f), 0.f, 0.f);
		Quickness = 13.f;
	}
	else if (Edge && Edge->IsHesitating() && Leap && Leap->HasTarget())
	{
		const FVector To = GetComponentTransform().InverseTransformPosition(Leap->GetLanding()) - Shown.Bones[CatBone::head].GetLocation();
		Wanted.Pitch = FMath::Clamp(float(To.Rotation().Pitch), -35.f, 50.f);
	}
	else if (Edge && Edge->GetNerve() > 0.f)
	{
		Wanted.Pitch = -34.f + 24.f * FMath::Square(Edge->GetNerve()); // Down at the water, and up again when it dares.
	}
	else if (const AActor* Who = LookingAt.Get())
	{
		const FVector To = GetComponentTransform().InverseTransformPosition(Who->GetActorLocation()) - Shown.Bones[CatBone::head].GetLocation();
		Wanted = To.Rotation();
		Wanted.Pitch = FMath::Clamp(Wanted.Pitch, -30.f, 35.f);
		Wanted.Yaw = FMath::Clamp(Wanted.Yaw, -75.f, 75.f);
	}
	Input.Look = FMath::RInterpTo(Input.Look, Wanted, DeltaTime, Quickness);
}

void UCatPoseComponent::MoveTail(float DeltaTime)
{
	SinceMet += DeltaTime;
	if (Behavior && SinceMet > 0.4f)
	{
		SinceMet = 0.f;
		Near = Behavior->FindPurrTarget();
	}
	Tail.Advance(DeltaTime, Input.TurnRate, Near.IsValid());

	// The outer half of it goes round people, wherever they lean or put an arm.
	float Gap = TNumericLimits<float>::Max();
	FVector Out = FVector::ZeroVector;
	float Free = 0.f;
	if (const UCatInterestComponent* Someone = Near.IsValid() ? Near->FindComponentByClass<UCatInterestComponent>() : nullptr)
	{
		for (int32 Bone = CatBone::tail4; Bone <= CatBone::tail8; ++Bone)
		{
			const FTransform& At = Shown.Bones[Bone];
			const FVector End = At.TransformPosition(CatPose::Rest(Bone).End - CatPose::Rest(Bone).Joint);
			FVector Way;
			const float Here = UCatInterestComponent::GapTo(Someone->Body, GetComponentTransform().TransformPosition(End), Way);
			if (Here < Gap)
			{
				Gap = Here;
				Out = Way;
			}
		}
		Out = GetComponentTransform().InverseTransformVectorNoScale(Out);
		Free = FMath::Sign(-float(GetComponentTransform().InverseTransformPosition(Near->GetActorLocation()).Y));
	}
	Tail.Avoid(DeltaTime, Gap, Out, Free);
	Input.TailRaise = Tail.Raise;
	Input.TailSwing = Tail.Swing;
	Input.TailAside = Tail.Aside;
	Input.TailLower = Tail.Lower;
}

void UCatPoseComponent::KeepHeadOut(float DeltaTime)
{
	constexpr float Pressed = 1.f;     // cm that a cheek goes into the clothes
	constexpr float Back = 4.f;        // 1/s: how eagerly it comes back
	constexpr float Foresight = 0.3f;  // seconds: it sees the next leg coming
	constexpr float Fastest = 320.f;   // degrees a second
	constexpr int32 Moments = 6;
	constexpr int32 Choices = 9;
	constexpr float Between = 8.f;     // degrees from one choice to the next

	const UCatInterestComponent* Someone = Near.IsValid() ? Near->FindComponentByClass<UCatInterestComponent>() : nullptr;
	if (!Someone || Someone->Body.IsEmpty())
	{
		Input.HeadAside = FMath::FInterpTo(Input.HeadAside, 0.f, DeltaTime, Back);
		Input.HeadLower = FMath::FInterpTo(Input.HeadLower, 0.f, DeltaTime, Back);
		return;
	}
	// Where head and nose would be, turned further and further away from the person.
	const FTransform& Ground = GetComponentTransform();
	const float Side = Ground.InverseTransformPosition(Near->GetActorLocation()).Y > 0.f ? -1.f : 1.f;
	const FCatBoneRest& Rest = CatPose::Rest(CatBone::head);
	FVector Skull[Choices], Nose[Choices];
	FCatPoseInput Try = Input;
	for (int32 Choice = 0; Choice < Choices; ++Choice)
	{
		Try.HeadAside = Side * Choice * Between;
		const FTransform Head = CatPose::Compute(Try).Bones[CatBone::head];
		Skull[Choice] = Ground.TransformPosition(Head.TransformPosition(BodyBalls[0].Beside));
		Nose[Choice] = Ground.TransformPosition(Head.TransformPosition(Rest.End - Rest.Joint));
	}
	// How far it has to turn by when, to pass the legs with its cheek just against them.
	const float Now = Side * Input.HeadAside, Step = Foresight / Moments;
	const FVector Here = GetComponentLocation(), Going = Movement->Velocity * FVector(1.f, 1.f, 0.f);
	FVector There = Here, First;
	UCatInterestComponent::GapToLegs(*Near, Here, First);
	const FVector Along = FVector::UpVector * FMath::Sign(FVector::CrossProduct(First, Going).Z);
	float Speed = -Fastest, Most = 0.f, Under = 0.f;
	for (int32 Moment = 0; Moment <= Moments; ++Moment)
	{
		FQuat Turned = FQuat::Identity;
		if (Moment > 0 && Input.Purr > 0.5f) // It follows the legs round.
		{
			FVector Out;
			UCatInterestComponent::GapToLegs(*Near, There, Out);
			There += FVector::CrossProduct(Along, Out) * Going.Size() * Step;
			UCatInterestComponent::GapToLegs(*Near, There, Out);
			Turned = FQuat::FindBetweenNormals(First, Out);
		}
		else if (Moment > 0)
		{
			There += Going * Step;
		}
		const auto Room = [&](int32 Choice)
		{
			float Least = TNumericLimits<float>::Max();
			for (const FVector4& Part : { FVector4(Skull[Choice], BodyBalls[0].Radius), FVector4(Nose[Choice], 0.f) })
			{
				FVector Out;
				const float Apart = UCatInterestComponent::GapTo(Someone->Body, There + Turned.RotateVector(FVector(Part) - Here), Out) - float(Part.W) + Pressed;
				if (Out.Z > -0.6f)
				{
					Least = FMath::Min(Least, Apart);
				}
				else if (Moment <= Moments / 2)
				{
					Under = FMath::Max(Under, -Apart); // An arm above it: turning does not help.
				}
			}
			return Least;
		};
		float Needed = 0.f, Before = Room(0), Best = Before;
		for (int32 Choice = 1; Choice < Choices && Before < 0.f; ++Choice)
		{
			const float After = Room(Choice);
			if (After >= 0.f || After > Best)
			{
				Best = After;
				Needed = Between * (After >= 0.f ? Choice - After / FMath::Max(After - Before, 0.01f) : float(Choice));
			}
			Before = After;
		}
		Most = FMath::Max(Most, Needed);
		Speed = FMath::Max(Speed, (Needed - Now) / FMath::Max(Step * Moment, DeltaTime));
	}
	Speed = Now < Most ? FMath::Max(Speed, 0.f) : FMath::Max(Speed, (Most - Now) * Back);
	HeadSpeed = FMath::FInterpTo(HeadSpeed, Side * FMath::Min(Speed, Fastest), DeltaTime, 22.f); // No jerks.
	Input.HeadAside += HeadSpeed * DeltaTime;
	Input.HeadLower = Under > 0.f ? FMath::Min(Input.HeadLower + FMath::Min(Under * 60.f, 200.f) * DeltaTime, 34.f) : FMath::FInterpTo(Input.HeadLower, 0.f, DeltaTime, 1.5f);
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
	GroundPitch = FMath::FInterpTo(GroundPitch, Slope, DeltaTime, 10.f);
	SetRelativeLocationAndRotation(Feet + FVector(0.f, 0.f, LastHeight - Height - Gap), FRotator(GroundPitch, 0.f, 0.f));
}

void UCatPoseComponent::Carry(const FTransform& Change)
{
	LastYaw = FRotator::NormalizeAxis(LastYaw + Change.Rotator().Yaw);
	if (!Floor.IsValid()) // Or else the floor takes the paws along.
	{
		Steps.Carry(FTransform::Identity, Change);
		LastHeight = GetOwner()->GetActorLocation().Z;
	}
}

void UCatPoseComponent::FollowFloor()
{
	const ACharacter* Walker = Cast<ACharacter>(GetOwner());
	const USceneComponent* Under = Walker ? Walker->GetMovementBase() : nullptr;
	Under = Under && Under->Mobility == EComponentMobility::Movable ? Under : nullptr;
	if (Under && Under == Floor.Get())
	{
		const FTransform Now(Under->GetComponentQuat(), Under->GetComponentLocation());
		Steps.Carry(FloorWas, Now);
		LastHeight += Now.TransformPosition(FloorWas.InverseTransformPosition(Walker->GetActorLocation())).Z - Walker->GetActorLocation().Z;
		FloorWas = Now;
		return;
	}
	Floor = Under;
	FloorWas = Under ? FTransform(Under->GetComponentQuat(), Under->GetComponentLocation()) : FTransform::Identity;
}

void UCatPoseComponent::FollowWall(float DeltaTime)
{
	constexpr float TurnSeconds = 0.2f;
	const float Upright = Climb ? Climb->GetUpright() : 0.f;
	Input.Climb = FMath::FInterpConstantTo(Input.Climb, Upright, DeltaTime, 1.f / TurnSeconds);
	if (Upright > 0.f)
	{
		const FClimbHold& Hold = Climb->GetHold();
		const FQuat Wall = FRotationMatrix::MakeFromXZ(FVector::UpVector, Hold.Normal).ToQuat();
		Steps.SetFrame(Wall);
		OnTheWall = FTransform(Wall * FRotator(0.f, Climb->GetLean(), 0.f).Quaternion(), Hold.Point - GetOwner()->GetActorLocation());
	}
	if (Input.Climb > 0.f)
	{
		const FTransform& Ground = GetComponentTransform();
		const float Share = FMath::SmoothStep(0.f, 1.f, Input.Climb);
		SetWorldLocationAndRotation(FMath::Lerp(Ground.GetLocation(), GetOwner()->GetActorLocation() + OnTheWall.GetLocation(), Share),
			FQuat::Slerp(Ground.GetRotation(), OnTheWall.GetRotation(), Share));
	}
	else
	{
		Steps.SetFrame(FQuat::Identity);
	}
}

TOptional<float> UCatPoseComponent::GroundUnder(const FVector& Place) const
{
	const bool bNarrow = Balance && Balance->IsBalancing();
	const float Reach = bNarrow ? 6.f : 13.f; // cm above and below the cat
	const float Steepest = bNarrow ? 0.55f : 0.f; // On top of a beam, not against the side of it.
	constexpr float Different = 4.f; // cm
	const FTransform& Here = GetComponentTransform();
	FVector Flat = Here.InverseTransformPosition(Place);
	Flat.Z = 0.f;
	const FVector Expected = Here.TransformPosition(Flat);
	// What one sees, and what the cat bumps into. The first is finer, but it may have a leaf or a string in the way.
	const auto Trace = [&](bool bSeen) -> TOptional<float>
	{
		FHitResult Hit;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatPaw), bSeen, GetOwner());
		const bool bFound = GetWorld()->LineTraceSingleByObjectType(Hit, Expected + FVector(0.f, 0.f, Reach), Expected - FVector(0.f, 0.f, Reach), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
		return bFound && !Hit.bStartPenetrating && Hit.ImpactNormal.Z >= Steepest ? TOptional<float>(Hit.ImpactPoint.Z) : TOptional<float>();
	};
	const TOptional<float> Solid = Trace(false);
	if (!Solid)
	{
		return Solid;
	}
	// People do not like being stepped on.
	constexpr float HalfAPaw = 1.6f; // cm
	const UCatInterestComponent* Someone = Near.IsValid() ? Near->FindComponentByClass<UCatInterestComponent>() : nullptr;
	FVector Out;
	if (Someone && UCatInterestComponent::GapTo(Someone->Shoes, FVector(Place.X, Place.Y, *Solid + 3.f), Out) < HalfAPaw)
	{
		return TOptional<float>();
	}
	const TOptional<float> Seen = Trace(true);
	if (!Seen && bNarrow)
	{
		return Seen;
	}
	return Seen && FMath::Abs(*Seen - *Solid) < Different ? Seen : Solid;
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
	constexpr float FurSeen = 1200.f; // cm, where nobody sees the difference
	Body->ShowHairs(FurSeen);

	const auto Blend = [DeltaTime](float& Value, bool bOn, float Speed) { Value = FMath::FInterpTo(Value, bOn ? 1.f : 0.f, DeltaTime, Speed); };
	Blend(Input.Sit, bSits && Input.Speed < 15.f && Input.Air < 0.5f && ActArch + ActFlat + ActPaw <= 0.f && AttackLeft <= 0.f && HurtLeft <= 0.f, bSits ? 6.f : 3.f);
	SwipeLeft = FMath::Max(SwipeLeft - DeltaTime, 0.f);
	if (!Movement)
	{
		// Never walks.
		Input.Arch = FMath::FInterpTo(Input.Arch, ActArch, DeltaTime, 8.f);
		Input.Crouch = FMath::FInterpTo(Input.Crouch, ActFlat, DeltaTime, 8.f);
		Blend(Input.Loaf, bActLie, 3.f);
		Input.Swipe = FMath::Max(FMath::Sin(SwipeLeft / SwipeSeconds * UE_PI), FMath::FInterpTo(Input.Swipe, ActPaw, DeltaTime, 10.f));
		MoveFight(DeltaTime);
		Apply(CatPose::Compute(Input));
		return;
	}
	const ECatAction Action = Behavior ? Behavior->GetCurrentAction() : ECatAction::None;
	const bool bFalling = Movement->IsFalling();
	if (Input.Air > 0.5f && !bFalling)
	{
		Input.Squash = FMath::Clamp(-Input.VerticalSpeed / 450.f, 0.f, 1.f);
	}
	else
	{
		Blend(Input.Squash, false, 9.f);
	}
	Blend(Input.Air, bFalling, bFalling ? 12.f : 22.f);
	const bool bSwimming = Swim && Swim->IsSwimming();
	Blend(Input.Swim, bSwimming, 6.f);
	float Gather = 0.f;
	if (Leap && Leap->IsGathering())
	{
		Gather = Leap->IsOnTheRun() ? 0.35f : 0.55f + 0.45f * Leap->GetEffort();
	}
	else if (Edge && Edge->GetNerve() > 0.f)
	{
		Gather = (0.4f + 0.6f * Edge->GetNerve()) * Edge->GetRespect();
	}
	Input.Gather = FMath::FInterpTo(Input.Gather, Gather, DeltaTime, Gather > Input.Gather ? 11.f : 16.f);
	Blend(Input.Crouch, Movement->IsStalking(), 6.f);
	Blend(Input.Loaf, Action == ECatAction::Loaf, 2.5f);
	Blend(Input.Groom, Action == ECatAction::Groom, 4.f);
	Blend(Input.Purr, Action == ECatAction::Purr, 4.f);
	Blend(Input.Arch, Action == ECatAction::Arch, 9.f);
	Input.RubSide = FMath::FInterpTo(Input.RubSide, RubSide, DeltaTime, 6.f);
	Input.Swipe = FMath::Sin(SwipeLeft / SwipeSeconds * UE_PI);
	MoveFight(DeltaTime);

	const float Yaw = GetOwner()->GetActorRotation().Yaw;
	Input.TurnRate = FMath::FInterpTo(Input.TurnRate, FRotator::NormalizeAxis(Yaw - LastYaw) / DeltaTime, DeltaTime, 8.f);
	LastYaw = Yaw;
	MoveTail(DeltaTime);
	KeepHeadOut(DeltaTime);
	const bool bClimbing = Climb && Climb->IsClimbing();
	Input.Speed = FMath::FInterpTo(Input.Speed, float(bClimbing ? Movement->Velocity.Size() : Movement->Velocity.Size2D()), DeltaTime, 12.f);
	Input.VerticalSpeed = bFalling ? Movement->Velocity.Z : 0.f;

	FollowFloor();
	FollowGround(DeltaTime);
	FollowWall(DeltaTime);
	const FTransform& Ground = GetComponentTransform();
	const bool bBalancing = Balance && Balance->IsBalancing();
	Blend(Input.Balance, bBalancing, 5.f);
	Steps.Widest = bBalancing ? FMath::Max(Balance->GetWidth() / 2.f - 1.4f, 0.4f) : 100.f;
	Steps.bClimbs = Input.Climb > 0.f;
	if (bSwimming || bFalling || (Input.Climb > 0.f && Input.Climb < 1.f))
	{
		Steps.Stand(Ground);
	}
	else if (Input.Climb > 0.f)
	{
		Steps.Advance(DeltaTime, Ground, Movement->Velocity, 0.f, [this](const FVector& Place)
		{
			const FQuat& Wall = Steps.GetFrame();
			return TOptional<float>(Wall.UnrotateVector(Climb->SurfaceUnder(Wall.RotateVector(Place))).Z);
		});
	}
	else
	{
		Steps.Advance(DeltaTime, Ground, Movement->Velocity, Input.TurnRate, [this](const FVector& Place) { return GroundUnder(Place); });
	}
	const float Bunch = Input.Bunch;
	const FVector2D Over = Input.Over;
	Steps.Tell(Input, Ground);
	Input.Bunch = FMath::FInterpTo(Bunch, Input.Bunch, DeltaTime, 7.f);
	Input.Over = FMath::Vector2DInterpTo(Over, Input.Over, DeltaTime, 7.f);
	Paddle(DeltaTime);
	Apply(CatPose::Compute(Input));
}

void UCatPoseComponent::Paddle(float DeltaTime)
{
	const bool bDives = Swim && Swim->IsUnder();
	Input.Dive = FMath::FInterpTo(Input.Dive, bDives ? 1.f : 0.f, DeltaTime, 4.f);
	if (Input.Swim <= 0.01f)
	{
		return;
	}
	const FVector Going = Movement->Velocity;
	const float Speed = bDives ? Going.Size() : Going.Size2D();
	Input.Effort = FMath::FInterpTo(Input.Effort, FMath::Min(Speed / (bDives ? UCatSwimComponent::DiveSpeed : UCatSwimComponent::SwimSpeed), 1.5f), DeltaTime, 5.f);
	Input.Stroke = FMath::Fmod(Input.Stroke + DeltaTime * FMath::Lerp(FMath::Lerp(3.2f, 7.2f, Input.Effort), FMath::Lerp(2.f, 6.4f, Input.Effort), Input.Dive), 2.f * UE_TWO_PI);

	const FVector2D Lean = bDives || !Swim ? FVector2D::ZeroVector : Swim->GetLean();
	// At the surface its shoulders are out and its rump is not. Under water its nose points where it swims, and it leans into turns.
	const float Steep = Speed > 40.f ? FMath::RadiansToDegrees(FMath::Atan2(Going.Z, Going.Size2D())) : 0.f;
	Input.Tilt = FMath::FInterpTo(Input.Tilt, bDives ? FMath::Clamp(Steep, -75.f, 75.f) : 13.f + Lean.X, DeltaTime, 4.5f);
	Input.Bank = FMath::FInterpTo(Input.Bank, FMath::Clamp(Input.TurnRate / 170.f, -1.f, 1.f) * (bDives ? 38.f : 13.f) + Lean.Y, DeltaTime, 5.f);
}

void UCatPoseComponent::Act(float Arch, float Flat, float Paw, bool bLie, float Rear)
{
	ActArch = Arch;
	ActFlat = Flat;
	ActPaw = Paw;
	ActRear = Rear;
	bActLie = bLie;
}

float UCatPoseComponent::TimeToContact()
{
	return PounceSeconds * CatPose::Contact;
}

void UCatPoseComponent::Attack()
{
	AttackLeft = PounceSeconds;
}

void UCatPoseComponent::Hurt(float Strength, float After)
{
	HurtHard = Strength;
	HurtIn = After;
	HurtLeft = ReelSeconds;
}

void UCatPoseComponent::MoveFight(float DeltaTime)
{
	Input.Rear = FMath::FInterpTo(Input.Rear, ActRear, DeltaTime, 8.f);
	Input.Lunge = 0.f;
	if (AttackLeft > 0.f)
	{
		AttackLeft = FMath::Max(AttackLeft - DeltaTime, 0.f);
		CatPose::Strike(Input, 1.f - AttackLeft / PounceSeconds);
	}

	Input.Recoil = 0.f;
	if (HurtIn > 0.f)
	{
		HurtIn -= DeltaTime;
		if (HurtIn <= 0.f && HurtHard >= 1.f)
		{
			// The fur comes off the side of the face that the paw found.
			const FVector Head = GetComponentTransform().TransformPosition(Shown.Bones[CatBone::head].GetLocation());
			AFurTufts::Burst(*GetWorld(), Head, GetForwardVector(), Tufts);
		}
	}
	else if (HurtLeft > 0.f)
	{
		HurtLeft = FMath::Max(HurtLeft - DeltaTime, 0.f);
		const float Past = 1.f - HurtLeft / ReelSeconds;
		Input.Recoil = HurtHard * FMath::Min(Past / 0.12f, 1.f) * (1.f - FMath::SmoothStep(0.35f, 1.f, Past)); // thrown at once, slow to recover
	}
}

void UCatPoseComponent::HandleSwipe(FGameplayTag Action, AActor* Target)
{
	if (Fight && Fight->IsFighting())
	{
		Attack();
	}
	else
	{
		SwipeLeft = SwipeSeconds;
	}
}
