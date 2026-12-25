#include "Cat/CatClimbComponent.h"

#include "Cat/CatLeapComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"

namespace LimanClimb
{
	constexpr float Gap = 13.f;            // cm between the surface and the middle of the cat
	constexpr float Catches = 28.f;        // cm from the middle of the cat to what it can catch hold of
	constexpr float Sees = 58.f;           // the same for whether a jump is worth it
	constexpr float Towards = 0.45f;       // how straight at it the cat has to go, as a dot product
	constexpr float CatchBelow = 150.f;    // cm/s: until then it is still on its way up
	constexpr float Wait = 0.5f;           // seconds after letting go
	constexpr float PushOff = 190.f;       // cm/s
	constexpr float PushUp = 170.f;        // cm/s
	constexpr float Quickness = 14.f;      // 1/s, in changing speed
	constexpr float LooksOver = 110.f;     // cm below the top it begins to look for something to stand on
	constexpr float AtTheTop = 3.f;        // cm below the top that still count as the top
	constexpr float PullsUp = 45.f;        // cm above its feet that it reaches with its front paws
	constexpr float NearTheGround = 60.f;  // cm above the foot of the area
	constexpr float FurthestOut = 34.f;    // cm it goes round things that stick out
	constexpr float LooksUp = 120.f;       // cm of free way overhead that make it worth going there
	constexpr float LowerSeconds = 0.8f;   // over the edge, backwards
	constexpr float BelowTheEdge = 22.f;   // cm from the top of the area to where that ends
}

void UCatClimbComponent::BeginPlay()
{
	Super::BeginPlay();
	Movement = GetOwner()->FindComponentByClass<UCatMovementComponent>();
	Leap = GetOwner()->FindComponentByClass<UCatLeapComponent>();
	Stamina = GetOwner()->FindComponentByClass<UCatStaminaComponent>();
}

bool UCatClimbComponent::IsClimbing() const
{
	return Movement && Movement->MovementMode == MOVE_Custom;
}

const AClimbArea* UCatClimbComponent::FindAhead(const FVector& Way) const
{
	if (IsClimbing() || (Stamina && !Stamina->CanSprint()))
	{
		return nullptr;
	}
	const FVector Here = GetOwner()->GetActorLocation();
	const AClimbArea* Ahead = AClimbArea::FindNear(*GetWorld(), Here, LimanClimb::Sees);
	return Ahead && FVector::DotProduct(Way.GetSafeNormal2D(), -Ahead->At(Here).Normal) > LimanClimb::Towards ? Ahead : nullptr;
}

void UCatClimbComponent::Catch(const AClimbArea& On)
{
	Area = &On;
	Hold = On.At(GetOwner()->GetActorLocation());
	Started = Hold.Up;
	Lean = Bulge = SinceLook = Past = 0.f;
	Lowering = -1.f;
	Movement->Velocity = FVector::ZeroVector;
	Movement->SetMovementMode(MOVE_Custom);
}

void UCatClimbComponent::End(const FVector& Velocity)
{
	Area = nullptr;
	Lowering = -1.f;
	NotBefore = LimanClimb::Wait;
	Movement->SetMovementMode(MOVE_Falling); // Also on the ground, where it lands at once.
	Movement->Velocity = Velocity;
}

void UCatClimbComponent::LetGo()
{
	if (IsClimbing() && Lowering < 0.f)
	{
		End(Hold.Normal * LimanClimb::PushOff + FVector(0.f, 0.f, LimanClimb::PushUp));
	}
}

bool UCatClimbComponent::ClimbDown(const FVector& Out)
{
	const FVector Here = GetOwner()->GetActorLocation();
	for (TActorIterator<AClimbArea> It(GetWorld()); It; ++It)
	{
		const FClimbHold Above = It->At(Here);
		const float Away = FVector::DotProduct(Here - Above.Point, Above.Normal), Over = Above.Up - It->Height;
		if (Away < -65.f || Away > 25.f || Over < -10.f || Over > 90.f || FMath::Abs(Above.Aside) > It->HalfWidth || FVector::DotProduct(Out, Above.Normal) < 0.6f)
		{
			continue;
		}
		const FClimbHold Below = It->At(Here - FVector(0.f, 0.f, Over + LimanClimb::BelowTheEdge));
		const FVector To = Below.Point + Below.Normal * LimanClimb::Gap;
		const FCollisionQueryParams Ignore(SCENE_QUERY_STAT(CatClimbDown), false, GetOwner());
		if (GetWorld()->OverlapAnyTestByObjectType(To, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(8.f), Ignore))
		{
			continue; // Something in the way, such as a lamp.
		}
		Catch(**It);
		Hold = Below;
		Lowering = 0.f;
		LoweredFrom = Here;
		LoweredTo = To;
		return true;
	}
	return false;
}

void UCatClimbComponent::Advance(float Seconds)
{
	NotBefore = FMath::Max(NotBefore - Seconds, 0.f);
	if (!Movement || !Movement->IsFalling() || NotBefore > 0.f || Movement->Velocity.Z > LimanClimb::CatchBelow || (Stamina && !Stamina->CanSprint()))
	{
		return;
	}
	if (Leap && Leap->IsLeaping() && Leap->HasTarget())
	{
		return; // It is on its way to somewhere else.
	}
	const FVector Here = GetOwner()->GetActorLocation(), Push = Movement->GetCurrentAcceleration();
	const FVector Way = !Push.IsNearlyZero() ? Push.GetSafeNormal2D() : Leap && Leap->IsLeaping() ? Leap->GetDirection() : FVector::ZeroVector;
	const AClimbArea* Near = AClimbArea::FindNear(*GetWorld(), Here, LimanClimb::Catches);
	if (Near && FVector::DotProduct(Way, -Near->At(Here).Normal) > LimanClimb::Towards)
	{
		Catch(*Near);
	}
}

void UCatClimbComponent::Move(float Seconds)
{
	if (!Area.IsValid())
	{
		End(FVector::ZeroVector);
		return;
	}
	const FVector Here = GetOwner()->GetActorLocation();
	if (Lowering >= 0.f)
	{
		Lowering += Seconds;
		const float Done = FMath::SmoothStep(0.f, 1.f, Lowering / LimanClimb::LowerSeconds);
		const FVector Corner(LoweredTo.X, LoweredTo.Y, LoweredFrom.Z + 3.f);
		const FVector To = FMath::Lerp(FMath::Lerp(LoweredFrom, Corner, Done), FMath::Lerp(Corner, LoweredTo, Done), Done);
		GetOwner()->SetActorLocation(To);
		Movement->Velocity = (To - Here) / Seconds;
		Lowering = Done >= 1.f ? -1.f : Lowering;
		return;
	}

	Hold = Area->At(Here);
	const FVector In = -Hold.Normal, Right = FVector::CrossProduct(FVector::UpVector, In);
	const FVector Push = (Movement->GetCurrentAcceleration() / Movement->GetMaxAcceleration()).GetClampedToMaxSize(1.f);
	float Up = FVector::DotProduct(Push, In), Aside = FVector::DotProduct(Push, Right);
	// A push that is nearly straight is straight.
	Aside = FMath::Abs(Aside) < 0.3f * FMath::Abs(Up) ? 0.f : Aside;
	Up = FMath::Abs(Up) < 0.3f * FMath::Abs(Aside) ? 0.f : Up;
	const bool bTired = Stamina && !Stamina->CanSprint();
	const float Overhead = FMath::Min(LimanClimb::LooksUp, Area->Height - Hold.Up);
	if (Past != 0.f && (Up <= 0.f || Aside != 0.f || bTired || IsFree(Here, Here + FVector(0.f, 0.f, Overhead))))
	{
		Past = 0.f;
	}
	if (Past != 0.f) // Along under a balcony, until there is a way up beside it.
	{
		Aside = Past;
		Up = 0.f;
	}
	if (Stamina)
	{
		Stamina->Spend(FMath::Lerp(HangCost, Cost, FMath::Min(FMath::Abs(Up) + FMath::Abs(Aside), 1.f)) * Seconds);
	}

	SinceLook += Seconds;
	// A plant that leads nowhere may have a window sill behind it, which is no reason to stop on the way.
	const float Below = Area->bLeadsUp ? LimanClimb::LooksOver : LimanClimb::AtTheTop;
	if (!bTired && Up > 0.3f && Hold.Up > Area->Height - Below && SinceLook > 0.07f)
	{
		SinceLook = 0.f;
		if (GoOver())
		{
			return;
		}
	}

	FVector Wanted = Right * Aside * SideSpeed + FVector(0.f, 0.f, bTired ? -SlideSpeed : Up * (Up > 0.f ? UpSpeed : DownSpeed));
	const FVector Along = Movement->Velocity - Hold.Normal * FVector::DotProduct(Movement->Velocity, Hold.Normal);
	Wanted = FMath::VInterpTo(Along, Wanted, Seconds, LimanClimb::Quickness);
	// Not past the edges of what claws hold on to.
	Wanted.Z = FMath::Clamp(float(Wanted.Z), (Area->Lowest - 200.f - Hold.Up) / Seconds, FMath::Max(Area->Height - Hold.Up, 0.f) / Seconds);
	if (!Area->IsRound())
	{
		const float AsideNow = FVector::DotProduct(Wanted, Right), Across = FVector::DotProduct(Area->GetActorRightVector(), Right);
		const float Least = (-Area->HalfWidth - Hold.Aside * Across) / Seconds, Most = (Area->HalfWidth - Hold.Aside * Across) / Seconds;
		Wanted += Right * (FMath::Clamp(AsideNow, FMath::Min(Least, 0.f), FMath::Max(Most, 0.f)) - AsideNow);
	}
	Lean = FMath::FInterpTo(Lean, Aside == 0.f || bTired ? 0.f : FMath::RadiansToDegrees(FMath::Atan2(Aside, FMath::Max(Up, 0.f) + 0.6f)), Seconds, 6.f);

	const float Away = FVector::DotProduct(Here - Hold.Point, Hold.Normal);
	const FVector Closer = Hold.Normal * (LimanClimb::Gap + Bulge - Away) * FMath::Min(Seconds * 12.f, 1.f);
	const FRotator Facing = GetOwner()->GetActorRotation();
	FHitResult Hit;
	Movement->SafeMoveUpdatedComponent(Wanted * Seconds, Facing, true, Hit);
	bool bBlocked = Hit.IsValidBlockingHit();
	if (bBlocked && Wanted.Z < 0.f && Hold.Up < Area->Lowest + LimanClimb::NearTheGround && Hit.ImpactNormal.Z >= Movement->GetWalkableFloorZ())
	{
		End(FVector::ZeroVector);
		return;
	}
	if (bBlocked)
	{
		Movement->SafeMoveUpdatedComponent(FVector::VectorPlaneProject(Wanted * Seconds * (1.f - Hit.Time), Hit.ImpactNormal), Facing, true, Hit);
	}
	Movement->SafeMoveUpdatedComponent(Closer, Facing, true, Hit);
	if (bBlocked && Up > 0.f && Bulge >= LimanClimb::FurthestOut)
	{
		Past = FindWayPast(Right);
	}
	else if (bBlocked && Past != 0.f && FMath::Abs(FVector::DotProduct(GetOwner()->GetActorLocation() - Here, Right)) < 0.1f)
	{
		Past = 0.f; // Not this way.
	}
	Bulge = FMath::Clamp(Bulge + (bBlocked ? 110.f : Past != 0.f ? 0.f : -45.f) * Seconds, 0.f, LimanClimb::FurthestOut); // Round what sticks out, and back.

	const FVector There = GetOwner()->GetActorLocation();
	Movement->Velocity = (There - Here) / Seconds;
	Hold = Area->At(There);
	if (!Area->Holds(Hold, 30.f))
	{
		End(FVector::ZeroVector); // Below the plant, where it does not reach the ground.
	}
}

bool UCatClimbComponent::IsFree(const FVector& From, const FVector& To) const
{
	const UCapsuleComponent* Cat = CastChecked<ACharacter>(GetOwner())->GetCapsuleComponent();
	return !GetWorld()->SweepTestByChannel(From, To, FQuat::Identity, Cat->GetCollisionObjectType(), Cat->GetCollisionShape(-0.5f),
		FCollisionQueryParams(SCENE_QUERY_STAT(CatClimbPast), false, GetOwner()), FCollisionResponseParams(Cat->GetCollisionResponseToChannels()));
}

float UCatClimbComponent::FindWayPast(const FVector& Right) const
{
	constexpr float Step = 12.f; // cm
	const FVector Here = GetOwner()->GetActorLocation() - FVector(0.f, 0.f, 2.f), Up(0.f, 0.f, FMath::Min(LimanClimb::LooksUp, Area->Height - Hold.Up));
	bool bOpen[] = { true, true };
	for (float Away = Step; Away <= Area->HalfWidth * 2.f; Away += Step)
	{
		for (const int32 Side : { 0, 1 })
		{
			const float Sign = Side ? 1.f : -1.f;
			const FVector There = Here + Right * Sign * Away;
			bOpen[Side] = bOpen[Side] && Area->Holds(Area->At(There), 0.f) && IsFree(There - Right * Sign * Step, There);
			if (bOpen[Side] && IsFree(There, There + Up))
			{
				return Sign;
			}
		}
	}
	return 0.f;
}

bool UCatClimbComponent::GoOver()
{
	if (!Leap)
	{
		return false;
	}
	Leap->Consider(-Hold.Normal);
	const float Rise = Leap->HasTarget() ? Leap->GetLanding().Z - (GetOwner()->GetActorLocation().Z - GetOwner()->GetSimpleCollisionHalfHeight()) : 0.f;
	const bool bBehind = Leap->HasTarget() && FVector::DotProduct(Leap->GetLanding() - Hold.Point, Hold.Normal) < 0.f;
	if (!bBehind || (Rise > LimanClimb::PullsUp && Hold.Up < Area->Height - LimanClimb::AtTheTop))
	{
		return false;
	}
	AnnounceTop();
	Area = nullptr;
	NotBefore = LimanClimb::Wait;
	Leap->Spring(FVector::ZeroVector, 0.f, 0.f);
	return true;
}

void UCatClimbComponent::AnnounceTop() const
{
	const UGameInstance* Game = GetWorld()->GetGameInstance();
	if (UGameEventSubsystem* Events = Game ? Game->GetSubsystem<UGameEventSubsystem>() : nullptr)
	{
		FLimanGameEvent Event;
		Event.Tag = LimanTags::Cat_Action_Climb;
		Event.Instigator = GetOwner();
		Event.Location = GetOwner()->GetActorLocation();
		Event.Magnitude = FMath::Max(Hold.Up - Started, 0.f) / 100.f; // meters
		Events->Broadcast(Event);
	}
}

float UCatClimbComponent::GetUpright() const
{
	return !IsClimbing() ? 0.f : Lowering < 0.f ? 1.f : FMath::SmoothStep(0.35f, 0.95f, Lowering / LimanClimb::LowerSeconds);
}

FVector UCatClimbComponent::SurfaceUnder(const FVector& Place) const
{
	FVector Found = Place;
	for (int32 Try = 0; Try < 4 && Area.IsValid(); ++Try) // Round a trunk the closest place is not straight ahead.
	{
		Found += Hold.Normal * FVector::DotProduct(Area->At(Found).Point - Found, Hold.Normal);
	}
	return Found;
}
