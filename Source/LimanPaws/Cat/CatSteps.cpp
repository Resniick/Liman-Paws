#include "Cat/CatSteps.h"

namespace
{
	constexpr float SettleSeconds = 0.2f; // one small step while standing
	constexpr float SettleAt = 2.f;       // cm a paw may be away from its place under a standing cat

	constexpr float UnderTheJoint[2] = { 0.6f, 2.f }; // cm: legs swing around the shoulder and hip, a little ahead of where a standing paw is
	constexpr float LongestStep = 1.f / 60.f; // seconds: a sprinting cat has its paws down for less than one slow frame
	constexpr float MovedByForce = 60.f;            // cm the cat can only have come by being moved there

	/** From one point to another with a given pace at both ends. */
	FVector Swing(const FVector& From, const FVector& To, const FVector& Pace, float T)
	{
		return FMath::CubicInterp(From, Pace, To, Pace, T);
	}
}

void FCatSteps::Stand(const FTransform& Body)
{
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Paws[Index] = FCatPaw();
		Paws[Index].Place = Body.TransformPosition(CatPose::StandingPaw(Index));
	}
	Last = Body;
	bStanding = bLanding = true;
}

void FCatSteps::Advance(float DeltaTime, const FTransform& Body, const FVector& Velocity, float TurnRate, TFunctionRef<float(const FVector&)> GroundAt)
{
	const FTransform From = Last;
	if (!bStanding || FVector::Dist(From.GetLocation(), Body.GetLocation()) > Velocity.Size() * DeltaTime * 1.5f + MovedByForce)
	{
		Stand(Body);
		return;
	}
	if (bLanding)
	{
		for (FCatPaw& Paw : Paws) { Paw.Place.Z = GroundAt(Paw.Place); }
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

void FCatSteps::Step(float DeltaTime, const FTransform& Body, const FVector& Velocity, float TurnRate, TFunctionRef<float(const FVector&)> GroundAt)
{
	const FVector Along = Body.InverseTransformVectorNoScale(Velocity) * FVector(1.f, 1.f, 0.f);
	const float Speed = Along.Size();
	const bool bMoving = Speed > 12.f;
	const FCatGait Gait = CatPose::GaitAt(Speed);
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
		const float Off = FVector::Dist2D(Local, CatPose::StandingPaw(Index));
		if (bMoving)
		{
			// Its turn to step, or left too far behind by a sharp turn.
			const float Phase = FMath::Frac(Stride - Gait.Lands[Index]);
			if ((Phase >= Gait.Down && Phase < Gait.Down + Swinging * 0.5f) || Off > Reach.Size() + 7.f)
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
		const FVector Standing = CatPose::StandingPaw(Index);
		FVector Landing = Standing;
		Landing.Y = FMath::Sign(Standing.Y) * Gait.Width[Index / 2];
		Landing = Turning.RotateVector(Landing) + Reach + (bMoving ? Along / Speed * UnderTheJoint[Index / 2] : FVector::ZeroVector);
		// The ground passes backwards under the cat: a paw leaves it and meets it at about that pace.
		const FVector Pace = -Reach * (1.1f * FMath::Min(1.f, StepSeconds * Gait.Strides / FMath::Max(Gait.Down, 0.1f)));
		FVector Local = Swing(Paw.From, Landing, Pace, Paw.Air);
		Local.Z = 0.f;
		Paw.Place = Body.TransformPosition(Local);
		const float Ground = GroundAt(Paw.Place);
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

void FCatSteps::Tell(FCatPoseInput& Input, const FTransform& Body) const
{
	Input.Stride = Stride;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Input.Paws[Index] = Body.InverseTransformPosition(Paws[Index].Place);
		Input.PawAir[Index] = Paws[Index].bDown ? 0.f : Paws[Index].Air;
	}
}
