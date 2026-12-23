#include "NPC/HumanPose.h"

#include "Core/Limb.h"

namespace
{
	const FVector ShoulderAt(0.f, 18.5f, 46.f); // from the hips

	// Bent down to a cat: hips low and back, so both feet can stay where they are.
	const FVector CrouchHips(-20.f, 0.f, 52.f);
	constexpr float CrouchLean = 60.f; // degrees
}

float HumanPose::TwistFor(const FVector& Cat)
{
	const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Cat.Y, Cat.X));
	return FMath::Clamp(Angle * 0.35f, -30.f, 30.f) * FMath::Clamp((165.f - FMath::Abs(Angle)) / 40.f, 0.f, 1.f);
}

int32 HumanPose::HandFor(const FVector& Cat, int32 InUse, float Twist)
{
	const FTransform Torso(FRotator(-CrouchLean, Twist, 0.f), CrouchHips);
	const auto Distance = [&](int32 Side) { return float(FVector::Dist(Torso.TransformPosition(ShoulderAt * FVector(1.f, Side == 0 ? -1.f : 1.f, 1.f)), Cat)); };
	constexpr float Longest = 2.f * ArmHalf - 1.5f;
	int32 Hand = Distance(0) < Distance(1) ? 0 : 1;
	if (InUse != INDEX_NONE && Distance(InUse) < Longest && Distance(InUse) < Distance(Hand) + 13.f)
	{
		Hand = InUse; // Changing hands takes a reason.
	}
	return Distance(Hand) < Longest ? Hand : INDEX_NONE;
}

FHumanPose HumanPose::Compute(const FHumanPoseInput& In)
{
	FHumanPose Pose;
	const float Moving = FMath::Clamp(In.Speed / 80.f, 0.f, 1.f) * (1.f - In.Pet);
	const float Cycle = In.Stride * UE_TWO_PI;

	// Body, turning at the hips.
	float HipHeight = 86.f - 4.f * Moving + FMath::Sin(Cycle * 2.f) * 1.2f * Moving;
	const FVector Hips = FMath::Lerp(FVector(0.f, 0.f, HipHeight), CrouchHips, In.Pet);
	const float Lean = CrouchLean * In.Pet + 3.f * Moving;
	const float Twist = In.Twist * In.Pet;
	const float Breath = FMath::Sin(In.Time * 1.5f) * 0.6f;
	const FTransform Torso(FRotator(-Lean + Breath, FMath::Sin(Cycle) * 5.f * Moving + Twist, 0.f), Hips);
	Pose.Parts[HumanPart::Torso] = Torso;

	const FRotator Head(Lean * 0.4f - 28.f * In.Look * (1.f - In.Pet), Twist * 0.8f, FMath::Sin(In.Time * 0.9f) * 2.f + 8.f * In.Pet);
	Pose.Parts[HumanPart::Head] = FTransform(Head, FVector(1.f, 0.f, 58.f)) * Torso;

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Out = Side == 0 ? -1.f : 1.f;

		// Arms: swinging against the legs, crossed in a huff, or down on the cat.
		const FVector Shoulder = Torso.TransformPosition(ShoulderAt * FVector(1.f, Out, 1.f));
		FVector Hand = Shoulder + FVector(FMath::Sin(Cycle) * -Out * 17.f * Moving + 2.f, 4.f * Out, -53.f);
		Hand = FMath::Lerp(Hand, Shoulder + FVector(16.f, -29.f * Out, -22.f + 5.f * Side), In.Huff);
		const FVector OnTheKnee(21.f, 13.f * Out, 46.f);
		Hand = FMath::Lerp(Hand, FMath::Lerp(OnTheKnee, In.Cat, In.Reach[Side]), In.Pet);
		const FVector Elbow = FMath::Lerp(FVector(-1.f, 0.5f * Out, -0.2f), FVector(0.3f, Out, -1.f), In.Huff);
		SolveLimb(Shoulder, Hand, Elbow, ArmHalf, Pose.Parts[HumanPart::UpperArm0 + Side], Pose.Parts[HumanPart::LowerArm0 + Side]);

		// Legs: a foot is down for a little over half of each cycle.
		constexpr float Down = 0.58f;
		const float Phase = FMath::Frac(In.Stride + 0.5f * Side);
		const float Reach = 26.f * Moving;
		FVector Foot(0.f, 10.f * Out, 0.f);
		if (Phase < Down)
		{
			Foot.X = FMath::Lerp(Reach, -Reach, Phase / Down);
		}
		else
		{
			const float Swing = (Phase - Down) / (1.f - Down);
			Foot.X = FMath::Lerp(-Reach, Reach, FMath::SmoothStep(0.f, 1.f, Swing));
			Foot.Z = FMath::Sin(Swing * UE_PI) * 10.f * Moving;
		}
		const FVector Hip = Torso.GetLocation() + FRotator(0.f, Torso.Rotator().Yaw - Twist, 0.f).RotateVector(FVector(0.f, 9.f * Out, 0.f));
		SolveLimb(Hip, Foot, FVector(1.f, 0.35f * Out * In.Pet, 0.f), LegHalf, Pose.Parts[HumanPart::UpperLeg0 + Side], Pose.Parts[HumanPart::LowerLeg0 + Side]);
	}
	return Pose;
}
