#include "Cat/CatPose.h"

namespace
{
	// All sizes in cm, angles in degrees. The body pivots at the middle of the spine.
	constexpr float StandingHeight = 20.f;
	constexpr float CrouchingHeight = 14.f;
	constexpr float LoafingHeight = 5.6f;
	constexpr float TailSegment = 6.f;

	const FVector LegJoint[4] = { { 10.f, -4.2f, -2.f }, { 10.f, 4.2f, -2.f }, { -12.f, -4.2f, -1.f }, { -12.f, 4.2f, -1.f } };

	/** When each leg starts its step, as a share of the cycle: front left, front right, back left, back right. */
	constexpr float WalkBeat[4] = { 0.25f, 0.75f, 0.f, 0.5f };
	constexpr float TrotBeat[4] = { 0.5f, 1.f, 0.f, 0.5f };
	constexpr float GallopBeat[4] = { 0.5f, 0.6f, 0.f, 0.1f };

	float Wave(float Radians) { return FMath::Sin(Radians); }

	/** Two rigid halves reaching from a joint to a paw. The knee points towards Pole. */
	void SolveLeg(const FVector& Joint, const FVector& Paw, const FVector& Pole, FTransform& Upper, FTransform& Lower)
	{
		constexpr float Half = CatPose::LegLength;
		const FVector Direction = (Paw - Joint).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
		const float Length = FMath::Clamp(float(FVector::Dist(Paw, Joint)), 1.f, 2.f * Half - 0.05f);
		const FVector Bend = FVector::VectorPlaneProject(Pole, Direction).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
		const FVector Knee = Joint + Direction * (Length / 2.f) + Bend * FMath::Sqrt(Half * Half - Length * Length / 4.f);
		const FVector End = Joint + Direction * Length;
		// Leg meshes hang down from their joint, so their up axis points back at it.
		Upper = FTransform(FRotationMatrix::MakeFromZX(Joint - Knee, FVector::ForwardVector).ToQuat(), Joint);
		Lower = FTransform(FRotationMatrix::MakeFromZX(Knee - End, FVector::ForwardVector).ToQuat(), Knee);
	}
}

float CatPose::StridesPerSecond(float Speed)
{
	static const FVector2f Table[] = { { 0.f, 0.f }, { 30.f, 1.f }, { 120.f, 2.2f }, { 300.f, 3.2f }, { 650.f, 4.f } };
	for (int32 Index = 1; Index < UE_ARRAY_COUNT(Table); ++Index)
	{
		if (Speed <= Table[Index].X)
		{
			return FMath::GetMappedRangeValueClamped(
				FVector2f(Table[Index - 1].X, Table[Index].X), FVector2f(Table[Index - 1].Y, Table[Index].Y), Speed);
		}
	}
	return Table[UE_ARRAY_COUNT(Table) - 1].Y;
}

FCatPose CatPose::Compute(const FCatPoseInput& In)
{
	FCatPose Pose;
	const float Gallop = FMath::SmoothStep(350.f, 600.f, In.Speed);
	const float Trot = FMath::SmoothStep(130.f, 250.f, In.Speed);
	const float Moving = FMath::Clamp(In.Speed / 60.f, 0.f, 1.f);
	const float Cycle = In.Stride * UE_TWO_PI;

	// Body: height, bounce, and the flex of the spine.
	float Height = FMath::Lerp(StandingHeight, CrouchingHeight, In.Crouch);
	Height = FMath::Lerp(Height, StandingHeight - 3.f, In.Groom);
	Height = FMath::Lerp(Height, LoafingHeight, In.Loaf);
	Height += Wave(Cycle * 2.f) * 0.7f * Moving * (1.f - In.Loaf);
	Height += Wave(In.Time * 1.8f) * 0.2f; // breathing

	const float Rise = FMath::Clamp(In.VerticalSpeed / 570.f, -1.f, 1.f);
	const float BodyPitch = Rise * 22.f * In.Air + 20.f * In.Groom * (1.f - In.Loaf);
	const float Arch = Gallop * Wave(Cycle) * 16.f * (1.f - In.Air);
	const float Bend = FMath::Clamp(In.TurnRate / 400.f, -1.f, 1.f) * 16.f;

	const FTransform Body(FRotator(BodyPitch, 0.f, 0.f), FVector(0.f, 0.f, Height));
	const FTransform Front = FTransform(FRotator(-Arch, Bend, 0.f)) * Body;
	const FTransform Back = FTransform(FRotator(Arch, -Bend, 0.f)) * Body;
	Pose.Parts[CatPart::Front] = Front;
	Pose.Parts[CatPart::Back] = Back;

	// Head: stays level while the body moves, looks into turns.
	FRotator Head(-BodyPitch * 0.7f + Arch * 0.8f, Bend, 0.f);
	Head += FRotator(-5.f, 0.f, 12.f * Wave(In.Time * 2.2f)) * In.Purr;
	Head += FRotator(-30.f + 8.f * Wave(In.Time * 9.f), 18.f, 0.f) * In.Groom;
	Pose.Parts[CatPart::Head] = FTransform(Head, FVector(13.f, 0.f, 4.f)) * Front;

	// Legs.
	const float OnGround = FMath::Lerp(FMath::Lerp(0.65f, 0.5f, Trot), 0.35f, Gallop); // share of the cycle a paw is down
	const float Rate = StridesPerSecond(In.Speed);
	const float Reach = Rate > 0.f ? FMath::Min(In.Speed * OnGround / (2.f * Rate), 9.f + 3.f * Gallop) : 0.f;
	const float Lift = (3.5f + 3.f * Gallop) * Moving;

	for (int32 Leg = 0; Leg < 4; ++Leg)
	{
		const bool bFront = Leg < 2;
		const float Side = LegJoint[Leg].Y;
		const FVector Joint = (bFront ? Front : Back).TransformPosition(LegJoint[Leg]);

		// Stepping: the paw slides back while down, then swings forward through the air.
		const float Beat = FMath::Lerp(FMath::Lerp(WalkBeat[Leg], TrotBeat[Leg], Trot), GallopBeat[Leg], Gallop);
		const float Phase = FMath::Frac(In.Stride + Beat);
		FVector Paw(LegJoint[Leg].X + (bFront ? 1.f : -1.f), Side, 0.f);
		if (Phase < OnGround)
		{
			Paw.X += FMath::Lerp(Reach, -Reach, Phase / OnGround);
		}
		else
		{
			const float Swing = (Phase - OnGround) / (1.f - OnGround);
			Paw.X += FMath::Lerp(-Reach, Reach, FMath::SmoothStep(0.f, 1.f, Swing));
			Paw.Z += Wave(Swing * UE_PI) * Lift;
		}

		// In the air: stretched out on the way up, reaching for the ground on the way down.
		const FVector Stretch = bFront ? FVector(9.f, 0.f, -12.f) : FVector(-10.f, 0.f, -12.f);
		const FVector Landing = bFront ? FVector(5.f, 0.f, -17.f) : FVector(3.f, 0.f, -14.f);
		Paw = FMath::Lerp(Paw, Joint + FMath::Lerp(Landing, Stretch, (Rise + 1.f) / 2.f), In.Air);

		if (Leg == 1) // The front right paw does the fine work.
		{
			Paw = FMath::Lerp(Paw, Joint + FVector(10.f, -3.f, 5.f + Wave(In.Time * 9.f) * 1.5f), In.Groom);
			Paw = FMath::Lerp(Paw, Joint + FVector(17.f, -4.f, 5.f), In.Swipe);
		}

		// Folded flat along the body: the paw right under its joint, the knee pointing inwards.
		Paw = FMath::Lerp(Paw, Joint + FVector(0.5f, 0.f, -3.f), In.Loaf);
		const FVector Pole = bFront ? FVector::BackwardVector : FVector::ForwardVector;
		if (In.Air < 1.f)
		{
			Paw.Z = FMath::Max(Paw.Z, 0.f);
		}
		SolveLeg(Joint, Paw, Pole, Pose.Parts[CatPart::UpperLeg0 + Leg], Pose.Parts[CatPart::LowerLeg0 + Leg]);
	}

	// Tail: up when content, low when stalking, streaming behind when running, wrapped round when loafing.
	float Raise = FMath::Lerp(40.f, 8.f, FMath::Max(Gallop, In.Crouch));
	Raise = FMath::Lerp(Raise, 78.f, In.Purr);
	Raise = FMath::Lerp(Raise, -8.f, FMath::Max(In.Loaf, In.Groom));
	FTransform Previous = FTransform(FRotator(-Raise, 40.f * In.Loaf, 0.f), FVector(-18.f, 0.f, FMath::Lerp(4.f, -1.f, In.Loaf))) * Back;
	Pose.Parts[CatPart::Tail0] = Previous;
	for (int32 Segment = 1; Segment < 5; ++Segment)
	{
		const float Sway = Wave(In.Time * 1.7f - Segment * 0.7f) * FMath::Lerp(7.f, 3.f, In.Crouch) + Bend * 0.5f + 34.f * In.Loaf;
		const float Curl = FMath::Lerp(FMath::Lerp(8.f, -6.f, In.Purr), -2.f, In.Loaf);
		Previous = FTransform(FRotator(Curl, Sway, 0.f), FVector(-TailSegment, 0.f, 0.f)) * Previous;
		Pose.Parts[CatPart::Tail0 + Segment] = Previous;
	}
	return Pose;
}
