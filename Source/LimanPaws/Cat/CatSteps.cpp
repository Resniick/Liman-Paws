#include "Cat/CatSteps.h"

namespace
{
	constexpr float SettleSeconds = 0.2f; // one small step while standing
	constexpr float SettleAt = 2.f;       // cm a paw may be away from its place under a standing cat

	constexpr float UnderTheJoint[2] = { 0.6f, 2.f }; // cm: legs swing around the shoulder and hip, a little ahead of where a standing paw is
	constexpr float LongestStep = 1.f / 60.f; // seconds: a sprinting cat has its paws down for less than one slow frame
	constexpr float MovedByForce = 60.f;            // cm the cat can only have come by being moved there
	constexpr float FurthestHold = 16.f;            // cm a paw is put beside its place to find something to stand on
	constexpr float PawInside = 2.f;                // cm between an edge and the middle of a paw, if there is that much

	/** From one point to another with a given pace at both ends. */
	FVector Swing(const FVector& From, const FVector& To, const FVector& Pace, float T)
	{
		return FMath::CubicInterp(From, Pace, To, Pace, T);
	}
}

FVector FCatSteps::Stance(int32 Index) const
{
	FVector Place = CatPose::StandingPaw(Index);
	Place.Y = FMath::Clamp(Place.Y, -Widest, Widest);
	return Place;
}

FVector FCatSteps::FindHold(FCatPaw& Paw, const FVector& Place, FCatGroundAt GroundAt)
{
	if (const TOptional<float> Height = GroundAt(Place))
	{
		return FVector(Place.X, Place.Y, *Height);
	}
	if (FVector::DistSquared(Place, Paw.Sought) < 1.f && (Paw.Hold == Paw.Sought || GroundAt(Paw.Hold))) // Someone may have put a foot there since.
	{
		return Paw.Hold;
	}
	Paw.Sought = Place;
	Paw.Hold = Place; // Nothing anywhere near: it hangs.
	for (float Away = 1.f; Away <= FurthestHold; Away += 1.5f)
	{
		const int32 Turns = Away < 4.f ? 12 : 20;
		for (int32 Turn = 0; Turn < Turns; ++Turn)
		{
			const FVector Way = FVector::ForwardVector.RotateAngleAxis(360.f * Turn / Turns, FVector::UpVector);
			FVector Found = Place + Way * Away;
			TOptional<float> Height = GroundAt(Found);
			if (!Height)
			{
				continue;
			}
			for (float Further = 0.4f; Further <= PawInside; Further += 0.4f) // Not on the very edge.
			{
				const TOptional<float> There = GroundAt(Place + Way * (Away + Further));
				if (!There)
				{
					break;
				}
				Found = Place + Way * (Away + Further);
				Height = There;
			}
			Paw.Hold = FVector(Found.X, Found.Y, *Height);
			return Paw.Hold;
		}
	}
	return Paw.Hold;
}

void FCatSteps::SetFrame(const FQuat& Turn)
{
	if (Turn.Equals(Frame, 1.e-6f))
	{
		return;
	}
	const FQuat Change = Turn.Inverse() * Frame;
	for (FCatPaw& Paw : Paws)
	{
		Paw.Place = Change.RotateVector(Paw.Place);
		Paw.Shift = Change.RotateVector(Paw.Shift);
		Paw.Sought = FVector(UE_BIG_NUMBER);
	}
	Last = FTransform(Change * Last.GetRotation(), Change.RotateVector(Last.GetLocation()));
	Frame = Turn;
}

void FCatSteps::Carry(const FTransform& From, const FTransform& To)
{
	if (!Frame.Equals(FQuat::Identity, 1.e-6f))
	{
		return; // Walls stand still.
	}
	const FTransform Moved = From.Inverse() * To;
	for (FCatPaw& Paw : Paws)
	{
		Paw.Place = Moved.TransformPosition(Paw.Place);
		Paw.Shift = Moved.TransformVector(Paw.Shift);
		Paw.Sought = FVector(UE_BIG_NUMBER);
	}
	Last = Last * Moved;
}

void FCatSteps::Stand(const FTransform& World)
{
	const FTransform Body = Turned(World);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Paws[Index] = FCatPaw();
		Paws[Index].Place = Body.TransformPosition(Stance(Index));
	}
	Last = Body;
	bStanding = bLanding = true;
}

void FCatSteps::Advance(float DeltaTime, const FTransform& World, const FVector& WorldVelocity, float TurnRate, FCatGroundAt GroundAt)
{
	const FTransform Body = Turned(World);
	const FVector Velocity = Frame.UnrotateVector(WorldVelocity);
	const FTransform From = Last;
	if (!bStanding || FVector::Dist(From.GetLocation(), Body.GetLocation()) > Velocity.Size() * DeltaTime * 1.5f + MovedByForce)
	{
		Stand(World);
		return;
	}
	if (bLanding)
	{
		for (FCatPaw& Paw : Paws)
		{
			const FVector Hold = FindHold(Paw, Paw.Place, GroundAt);
			Paw.Shift = (Hold - Paw.Place) * FVector(1.f, 1.f, 0.f);
			Paw.Place = Hold;
		}
		bLanding = false;
	}
	const int32 Parts = FMath::Clamp(FMath::CeilToInt(DeltaTime / LongestStep - 0.01f), 1, 60);
	for (int32 Part = 1; Part <= Parts; ++Part)
	{
		FTransform Here;
		Here.Blend(From, Body, float(Part) / Parts);
		Step(DeltaTime / Parts, Here, Velocity, TurnRate, GroundAt);
	}
	Last = Body;
}

void FCatSteps::Step(float DeltaTime, const FTransform& Body, const FVector& Velocity, float TurnRate, FCatGroundAt GroundAt)
{
	const FVector Along = Body.InverseTransformVectorNoScale(Velocity) * FVector(1.f, 1.f, 0.f);
	const float Speed = Along.Size();
	const bool bMoving = Speed > 12.f;
	const FCatGait Gait = bClimbs ? CatPose::ClimbGait(Speed) : CatPose::GaitAt(Speed);
	Stride = FMath::Frac(Stride + Gait.Strides * DeltaTime);

	const float Swinging = 1.f - Gait.Down;
	const float StepSeconds = bMoving ? FMath::Min(Swinging / FMath::Max(Gait.Strides, 0.1f), 0.45f) : SettleSeconds;
	const FVector Reach = bMoving ? Along * (Gait.Down / (2.f * Gait.Strides)) : FVector::ZeroVector;
	const FRotator Turning(0.f, bMoving ? FMath::Clamp(TurnRate * Gait.Down / (2.f * Gait.Strides), -25.f, 25.f) : 0.f, 0.f);

	int32 InTheAir = 0;
	float FurthestOff = SettleAt;
	int32 Restless = INDEX_NONE;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		FCatPaw& Paw = Paws[Index];
		InTheAir += !Paw.bDown;
		if (!Paw.bDown)
		{
			continue;
		}
		const FVector Local = Body.InverseTransformPosition(Paw.Place);
		const float Off = bMoving ? FVector::Dist2D(Local, Stance(Index)) : FVector::Dist(Paw.Place, FindHold(Paw, Body.TransformPosition(Stance(Index)), GroundAt));
		if (bMoving)
		{
			// Its turn to step, or left too far behind by a sharp turn.
			const float Phase = FMath::Frac(Stride - Gait.Lands[Index]);
			if ((Phase >= Gait.Down && Phase < Gait.Down + Swinging * 0.5f) || Off > Reach.Size() + Paw.Shift.Size2D() + 7.f)
			{
				Paw.bDown = false;
				Paw.Air = 0.f;
				Paw.From = Local;
			}
		}
		else if (Off > FurthestOff)
		{
			FurthestOff = Off;
			Restless = Index;
		}
	}
	if (Restless != INDEX_NONE && InTheAir == 0)
	{
		FCatPaw& Paw = Paws[Restless];
		Paw.bDown = false;
		Paw.Air = 0.f;
		Paw.From = Body.InverseTransformPosition(Paw.Place);
	}

	for (int32 Index = 0; Index < 4; ++Index)
	{
		FCatPaw& Paw = Paws[Index];
		if (Paw.bDown)
		{
			continue;
		}
		Paw.Air = FMath::Min(Paw.Air + DeltaTime / StepSeconds, 1.f);
		FVector Landing = Stance(Index);
		Landing.Y = FMath::Sign(CatPose::StandingPaw(Index).Y) * FMath::Min(Gait.Width[Index / 2], Widest);
		Landing = Turning.RotateVector(Landing) + Reach + (bMoving ? Along / Speed * UnderTheJoint[Index / 2] : FVector::ZeroVector);
		// Where that will be once the cat has got there. Without ground, the paw goes to the closest place that has some.
		const float Left = (1.f - Paw.Air) * StepSeconds;
		const FVector Touch = Body.TransformPosition(Landing) + Velocity * FVector(Left, Left, 0.f);
		const FVector Hold = FindHold(Paw, Touch, GroundAt);
		Paw.Shift += ((Hold - Touch) * FVector(1.f, 1.f, 0.f) - Paw.Shift) * FMath::Min(DeltaTime / FMath::Max(Left, DeltaTime), 1.f);
		Landing += Body.InverseTransformVectorNoScale(Paw.Shift);
		Landing.Z = 0.f;
		// The ground passes backwards under the cat: a paw leaves it and meets it at about that pace.
		const FVector Pace = -Reach * (1.1f * FMath::Min(1.f, StepSeconds * Gait.Strides / FMath::Max(Gait.Down, 0.1f)));
		FVector Local = Swing(Paw.From, Landing, Pace, Paw.Air);
		Local.Z = 0.f;
		Paw.Place = Body.TransformPosition(Local);
		const float Ground = GroundAt(Paw.Place).Get(Hold.Z);
		const float Lift = bMoving ? Gait.Lift : 1.2f;
		if (Paw.Air >= 1.f)
		{
			Paw.bDown = true;
			Paw.Air = 0.f;
			Paw.Place.Z = Ground;
		}
		else
		{
			Paw.Place.Z = FMath::Max(Ground, FMath::Lerp(Body.TransformPosition(Paw.From).Z, double(Ground), double(Paw.Air))) + FMath::Sin(FMath::Pow(Paw.Air, 0.8f) * UE_PI) * Lift;
		}
	}
}

void FCatSteps::Tell(FCatPoseInput& Input, const FTransform& World) const
{
	const FTransform Body = Turned(World);
	Input.Stride = Stride;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Input.Paws[Index] = Body.InverseTransformPosition(Paws[Index].Place);
		Input.PawAir[Index] = Paws[Index].bDown ? 0.f : Paws[Index].Air;
	}
	FVector Fronts = FVector::ZeroVector, Hinds = FVector::ZeroVector;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		(Index < 2 ? Fronts : Hinds) += Body.InverseTransformVectorNoScale(Paws[Index].Shift) / 2.f;
	}
	Input.Bunch = FMath::Clamp(float(Hinds.X - Fronts.X) / 20.f, 0.f, 1.f);
	Input.Over = FVector2D(Fronts + Hinds).GetClampedToMaxSize(16.f) * 0.4f;
}
