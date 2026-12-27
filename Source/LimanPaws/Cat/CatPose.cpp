#include "Cat/CatPose.h"

using namespace CatBone;

// All sizes in cm, angles in degrees. Pitch raises the nose, yaw turns right, roll lowers the right side.

namespace
{
	const FCatBoneRest RestBones[] = {
#define LIMAN_BONE(Name, Parent, X, Y, Z, EndX, EndY, EndZ) { TEXT(#Name), Parent, FVector(X, Y, Z), FVector(EndX, EndY, EndZ) },
#include "Cat/CatSkeleton.inl"
#undef LIMAN_BONE
	};

	/** One leg, from the bone that hangs in the shoulder or hip to the toes. */
	struct FLeg
	{
		int32 Upper, Lower, Foot, Toes;
		float Bend;   // which way the elbow or knee points: backwards or forwards
		float Follow; // how much the foot leans with the leg

		/** From shoulder or hip to the ball of the foot when stretched. */
		float Length() const
		{
			return FVector::Dist(RestBones[Upper].Joint, RestBones[Lower].Joint) + FVector::Dist(RestBones[Lower].Joint, RestBones[Foot].Joint) + FVector::Dist(RestBones[Foot].Joint, RestBones[Toes].Joint);
		}
	};
	const FLeg CatLegs[4] = {
		{ upperarm_l, forearm_l, hand_l, fingers_l, -1.f, 0.9f }, { upperarm_r, forearm_r, hand_r, fingers_r, -1.f, 0.9f },
		{ thigh_l, shin_l, foot_l, toes_l, 1.f, 1.1f }, { thigh_r, shin_r, foot_r, toes_r, 1.f, 1.1f }
	};

	struct FGaitRow { float Speed; float Values[12]; };
	const FGaitRow GaitTable[] = {
		// Speed   strides down   lands: FL    FR     BL    BR     lift  width front, back  walk trot gallop
		{ 0.f,   { 0.6f,  0.76f,        0.25f, 0.75f, 0.f,  0.5f,  2.0f, 2.8f, 3.2f,        0.f, 0.f, 0.f } },
		{ 30.f,  { 1.2f,  0.74f,        0.25f, 0.75f, 0.f,  0.5f,  2.2f, 1.7f, 2.0f,        1.f, 0.f, 0.f } },
		{ 60.f,  { 1.85f, 0.68f,        0.25f, 0.75f, 0.f,  0.5f,  2.4f, 1.3f, 1.5f,        1.f, 0.f, 0.f } },
		{ 100.f, { 2.5f,  0.575f,       0.25f, 0.75f, 0.f,  0.5f,  2.6f, 1.1f, 1.3f,        1.f, 0.f, 0.f } },
		{ 165.f, { 3.15f, 0.47f,        0.29f, 0.79f, 0.f,  0.5f,  3.0f, 1.2f, 1.4f,        0.85f, 0.15f, 0.f } }, // a brisk walk
		{ 220.f, { 3.3f,  0.37f,        0.5f,  1.0f,  0.f,  0.5f,  3.2f, 2.1f, 2.3f,        0.f, 1.f, 0.f } },
		{ 250.f, { 3.4f,  0.34f,        0.5f,  1.0f,  0.f,  0.5f,  3.4f, 2.1f, 2.3f,        0.f, 1.f, 0.f } },
		// From here on every stride is a leap: both hind paws push off together, then the front paws catch the cat.
		{ 330.f, { 2.5f,  0.19f,        0.52f, 0.62f, 0.f,  0.05f, 5.5f, 2.2f, 2.8f,        0.f, 0.f, 1.f } },
		{ 420.f, { 2.5f,  0.152f,       0.52f, 0.62f, 0.f,  0.05f, 6.5f, 2.2f, 2.8f,        0.f, 0.f, 1.f } }
	};

	/** A wave that is highest at a moment of the cycle. */
	float Crest(float Stride, float Moment, float PerCycle = 1.f)
	{
		return FMath::Cos((Stride - Moment) * PerCycle * UE_TWO_PI);
	}

	float Wave(float Radians) { return FMath::Sin(Radians); }
	FQuat Turn(float Pitch, float Yaw = 0.f, float Roll = 0.f) { return FRotator(Pitch, Yaw, Roll).Quaternion(); }

	/** A direction with one end lifted so that a bone starting at Height ends no lower than Floor. */
	FVector AboveFloor(const FVector& Direction, float Height, float Length, float Floor)
	{
		const float Lowest = FMath::Clamp((Floor - Height) / Length, -1.f, 0.98f);
		if (Direction.Z >= Lowest)
		{
			return Direction;
		}
		const FVector Flat = FVector(Direction.X, Direction.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, FVector::BackwardVector);
		return Flat * FMath::Sqrt(1.f - Lowest * Lowest) + FVector(0.f, 0.f, Lowest);
	}

	/** Follows how a skeleton hangs together while bones are placed one by one. */
	struct FBody
	{
		FCatPose Pose;

		void Place(int32 Bone, const FVector& Joint, const FQuat& Turned) { Pose.Bones[Bone] = FTransform(Turned, Joint); }

		/** Where a spot of the modelled cat goes when it moves along with a bone. */
		FVector Carry(int32 Bone, const FVector& Spot) const { return Pose.Bones[Bone].TransformPosition(Spot - RestBones[Bone].Joint); }

		void Hang(int32 Bone, int32 From, const FQuat& Turned) { Place(Bone, Carry(From, RestBones[Bone].Joint), Turned); }
		FQuat Turned(int32 Bone) const { return Pose.Bones[Bone].GetRotation(); }

		/** Lowers a paw that is lifted so high that the knee would come up beside the back. */
		void KeepKneeDown(const FLeg& Leg, FVector& Ball, const FVector& Foot, const FQuat& Toes, float Floor, float Below, float Share)
		{
			const auto KneeIsHigh = [&](float Lower)
			{
				Reach(Leg, Ball - FVector(0.f, 0.f, Lower), Foot, Toes, Floor);
				return Pose.Bones[Leg.Lower].GetLocation().Z > Pose.Bones[Leg.Upper].GetLocation().Z - Below;
			};
			if (Share <= 0.f || !KneeIsHigh(0.f))
			{
				return;
			}
			float Little = 0.f, Enough = 9.f;
			for (int32 Try = 0; Try < 10; ++Try)
			{
				const float Half = (Little + Enough) / 2.f;
				(KneeIsHigh(Half) ? Little : Enough) = Half;
			}
			Ball.Z -= Enough * Share;
		}

		/** Bends a leg so the ball of the foot reaches a spot. Foot is the direction from wrist or heel to the ball. */
		void Reach(const FLeg& Leg, const FVector& Ball, const FVector& Wanted, const FQuat& Toes, float Floor)
		{
			const FVector Joint = Pose.Bones[Leg.Upper].GetLocation();
			const FVector& R0 = RestBones[Leg.Upper].Joint;
			const FVector& R1 = RestBones[Leg.Lower].Joint;
			const FVector& R2 = RestBones[Leg.Foot].Joint;
			const FVector& R3 = RestBones[Leg.Toes].Joint;
			const float Upper = FVector::Dist(R0, R1), Lower = FVector::Dist(R1, R2), Last = FVector::Dist(R2, R3);
			const float Longest = Upper + Lower - 0.03f, Shortest = FMath::Abs(Upper - Lower) + 1.f;

			// A foot that cannot reach otherwise straightens out towards the ball first.
			const FVector Straight = (Ball - Joint).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
			FVector Foot = Wanted;
			for (const float Share : { 0.f, 0.25f, 0.5f, 0.75f, 1.f })
			{
				Foot = FMath::Lerp(Wanted, Straight, Share).GetSafeNormal(UE_SMALL_NUMBER, Straight);
				if (FVector::Dist(Joint, Ball - Foot * Last) <= Longest)
				{
					break;
				}
			}
			FVector Ankle = Ball - Foot * Last;
			Ankle.Z = FMath::Max(Ankle.Z, Floor + 0.9f);
			const FVector Line = (Ankle - Joint).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
			const float Length = FMath::Clamp(float(FVector::Dist(Ankle, Joint)), Shortest, Longest);
			Ankle = Joint + Line * Length;
			if ((Ball - Ankle).SizeSquared() > UE_KINDA_SMALL_NUMBER)
			{
				Foot = (Ball - Ankle).GetSafeNormal();
			}
			Foot = AboveFloor(Foot, Ankle.Z, Last, Floor + 0.6f);

			const float Side = FMath::Sign(R0.Y);
			const float Near = (Upper * Upper - Lower * Lower + Length * Length) / (2.f * Length);
			const float Out = FMath::Sqrt(FMath::Max(Upper * Upper - Near * Near, 0.f));
			FVector Middle;
			for (const float Up : { 0.f, 0.8f, 2.5f, 20.f }) // An elbow that would dig into the ground points up instead.
			{
				const FVector Bend = FVector::VectorPlaneProject(FVector(Leg.Bend, 0.12f * Side, Up), Line).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
				Middle = Joint + Line * Near + Bend * Out;
				if (Middle.Z >= Floor + 0.9f)
				{
					break;
				}
			}
			const auto Sideways = [](const FVector& A, const FVector& B, const FVector& C)
			{
				const FVector Normal = FVector::CrossProduct(B - A, C - A).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
				return Normal.Y < 0.f ? -Normal : Normal;
			};
			const FVector RestSide = Sideways(R0, R1, R2), NewSide = Sideways(Joint, Middle, Ankle);
			const auto Aim = [&](const FVector& RestAlong, const FVector& Along)
			{
				return FRotationMatrix::MakeFromXY(Along, NewSide).ToQuat() * FRotationMatrix::MakeFromXY(RestAlong, RestSide).ToQuat().Inverse();
			};
			Place(Leg.Upper, Joint, Aim(R1 - R0, Middle - Joint));
			Place(Leg.Lower, Middle, Aim(R2 - R1, Ankle - Middle));
			Place(Leg.Foot, Ankle, Aim(R3 - R2, Foot));
			Place(Leg.Toes, Ankle + Foot * Last, Toes);
		}
	};
}

const FCatBoneRest& CatPose::Rest(int32 Bone)
{
	return RestBones[Bone];
}

TConstArrayView<FName> CatPose::Names()
{
	static const TArray<FName> All = []
	{
		TArray<FName> Made;
		for (const FCatBoneRest& Bone : RestBones) { Made.Add(Bone.Name); }
		return Made;
	}();
	return All;
}

FVector CatPose::StandingPaw(int32 Paw)
{
	const FVector& Ball = RestBones[CatLegs[Paw].Toes].Joint;
	return FVector(Ball.X, Ball.Y * 0.85f, 0.f);
}

FCatPoseInput::FCatPoseInput()
{
	for (int32 Paw = 0; Paw < 4; ++Paw)
	{
		Paws[Paw] = CatPose::StandingPaw(Paw);
	}
}

FCatGait CatPose::GaitAt(float Speed)
{
	int32 Row = 1;
	while (Row < UE_ARRAY_COUNT(GaitTable) - 1 && Speed > GaitTable[Row].Speed)
	{
		++Row;
	}
	const FGaitRow& A = GaitTable[Row - 1];
	const FGaitRow& B = GaitTable[Row];
	const float Share = FMath::Clamp((Speed - A.Speed) / (B.Speed - A.Speed), 0.f, 1.f);
	float V[12];
	for (int32 Index = 0; Index < 12; ++Index)
	{
		V[Index] = FMath::Lerp(A.Values[Index], B.Values[Index], Share);
	}
	return { V[0], V[1], { V[2], V[3], V[4], V[5] }, V[6], { V[7], V[8] }, V[9], V[10], V[11] };
}

FCatGait CatPose::ClimbGait(float Speed)
{
	constexpr float Bound = 26.f; // cm that the cat gets on in one cycle
	return { FMath::Clamp(Speed / Bound, 1.2f, 4.5f), 0.6f, { 0.5f, 0.57f, 0.f, 0.07f }, 3.2f, { 4.6f, 5.f }, 0.f, 0.f, 0.f };
}

void CatPose::Strike(FCatPoseInput& In, float Share)
{
	constexpr float Back = 0.2f, Held = 0.65f; // shares: drawn back by then, and the paw stays on the face until then
	constexpr float Far = 25.f, Drawn = 4.f;   // cm
	const float Out = Share < Contact ? FMath::SmoothStep(Back, Contact, Share) : 1.f - FMath::SmoothStep(Held, 1.f, Share);
	const float Wind = Share < Back ? FMath::Sin(Share / Back * UE_HALF_PI) : 1.f - FMath::SmoothStep(Back, Contact, Share);
	In.Lunge = Far * Out - Drawn * Wind * (Share > 0.f && Share < 1.f ? 1.f : 0.f);
	In.Rear = Out;
	In.Swipe = Out;
}

float CatPose::LidsAt(const FCatPoseInput& In)
{
	/** Closed for a moment every so many seconds: 0 to 1 and back. */
	const auto Blink = [&](float Every, float Shift, float Seconds)
	{
		const float Now = FMath::Fmod(In.Time + Shift, Every);
		return Now < Seconds ? FMath::Min(FMath::Sin(Now / Seconds * UE_PI) * 1.5f, 1.f) : 0.f;
	};
	const float Busy = FMath::Max3(In.Gather, In.Crouch, In.Air); // It needs its eyes.
	const float Content = FMath::Max3(In.Purr, In.Loaf * 0.8f, In.Groom * 0.8f) * (1.f - Busy);
	const float Half = 0.56f + 0.07f * Wave(In.Time * 0.8f);
	const float Slow = FMath::Max(Blink(6.1f, 0.f, 1.5f), Blink(13.7f, 5.f, 2.2f));
	const float Quick = FMath::Max(Blink(5.9f, 1.f, 0.2f), Blink(8.3f, 3.f, 0.2f)) * (1.f - Busy);
	return FMath::Max(Content * FMath::Lerp(Half, 1.f, Slow), Quick);
}

FCatPose CatPose::Compute(const FCatPoseInput& In)
{
	FBody Body;
	Body.Pose.Lids = LidsAt(In);
	const FCatGait Gait = In.Climb > 0.f ? ClimbGait(In.Speed) : GaitAt(In.Speed);
	const float Pull = In.Climb * FMath::Min(In.Speed / 60.f, 1.f); // up a wall, and not only hanging there
	const float Swim = In.Swim, Dive = In.Swim * In.Dive;
	const float Ground = (1.f - In.Air) * (1.f - Swim);
	const float Seated = FMath::Max(In.Groom, In.Sit);
	const float Still = FMath::Max(In.Loaf, Seated);
	const FVector2D Over = In.Over * Ground * (1.f - Seated * (1.f - In.Loaf)) * (1.f - In.Purr); // Against a leg, the leg decides.
	const float Walk = Gait.Walk * Ground * (1.f - Still), Trot = Gait.Trot * Ground * (1.f - Still), Gallop = Gait.Gallop * Ground * (1.f - Still);
	const float S = In.Stride;
	const float Rise = FMath::Clamp(In.VerticalSpeed / 420.f, -1.f, 1.f) * In.Air;
	const float Climb = FMath::RadiansToDegrees(FMath::Atan2(In.VerticalSpeed, In.Speed + 150.f)) * In.Air; // the body follows the way it flies
	const float Gather = In.Gather * Ground * (1.f - Still) * (1.f - 0.6f * Gallop) * (1.f - 0.6f * In.Squash) * (1.f - 0.5f * In.Crouch);
	const float Wiggle = FMath::Square(Gather) * Wave(In.Time * 24.f); // the rump, just before a high jump
	const float Bend = FMath::Clamp(In.TurnRate / 300.f, -1.f, 1.f) * (20.f + 22.f * Swim) * (1.f - Still);
	const float Effort = 0.35f + 0.65f * In.Effort; // Even one that drifts keeps moving a little.
	const float Breath = Wave(In.Time * 1.9f);

	// The middle of the back: height, sway and tilt.
	float Lift = FMath::Lerp(0.f, -5.2f, In.Crouch);
	Lift -= In.Squash * 4.f * (1.f - In.Crouch * 0.6f);
	Lift -= Gather * 5.6f * (1.f - In.Crouch);
	Lift -= 1.1f * Walk + 1.3f * Trot + 0.9f * Gallop;
	const float Bunch = In.Bunch * Ground * (1.f - Still), Balance = In.Balance * Ground * (1.f - Still);
	Lift -= Bunch * 2.2f + Balance * 1.2f;
	Lift -= In.Climb * 4.2f - Pull * 1.4f * Crest(S, 0.8f); // close to the wall
	const float Bristle = In.Arch * Ground * (1.f - Still);
	Lift += Bristle * 8.5f; // up on stiff legs
	Lift = FMath::Lerp(Lift, -8.6f, Seated);
	Lift = FMath::Lerp(Lift, -10.2f, In.Loaf);
	Lift += Walk * 0.35f * Crest(S, 0.05f, 2.f) + Trot * -0.9f * Crest(S, 0.16f, 2.f) + Gallop * (2.9f * Crest(S, 0.36f) + 0.7f * Crest(S, 0.36f, 2.f));
	float Pitch = Walk * 1.3f * Crest(S, 0.05f, 2.f) + Gallop * 8.f * Crest(S, 0.25f) + FMath::Clamp(Climb * 0.72f, -20.f, 52.f) + Gather * 8.f;
	Pitch = FMath::Lerp(Pitch, 28.f + 8.f * (1.f - In.Groom), Seated * (1.f - In.Loaf));
	Pitch += Dive * Effort * 6.f * Wave(In.Stroke);
	const float Lean = In.Purr * In.RubSide;
	const float Sway = -Walk * 0.9f * Crest(S, 0.3f) * (1.f - 0.6f * Balance) + Lean * 1.6f + float(Over.Y);
	const float Waver = Balance * (1.6f * Wave(In.Time * 3.1f) + 1.1f * Wave(In.Time * 5.3f)); // never quite still up there
	const FQuat Middle = Turn(Pitch, 0.f, Waver + Lean * 9.f + FMath::Clamp(In.TurnRate / 300.f, -1.f, 1.f) * 7.f * (Trot + Gallop));

	// The spine: arched when the paws gather under the cat, hollow when they stretch out.
	float Arch = Gallop * (31.f * Crest(S, 0.86f) + 5.f) + In.Squash * 10.f + Gather * 12.f + In.Purr * 5.f * (1.f - Still) - Rise * 10.f - In.Crouch * 4.f + Bunch * 24.f + In.Climb * 3.f + Pull * 15.f * Crest(S, 0.95f);
	Arch += FMath::Max(In.Groom * 24.f, In.Sit * 14.f) * (1.f - In.Loaf) + In.Loaf * 6.f;
	Arch += Bristle * 74.f;
	Arch += Dive * Effort * 21.f * Wave(In.Stroke + 1.1f) + (Swim - Dive) * 3.f * Wave(In.Stroke);
	const float Paddling = (Swim - Dive) * Wave(In.Stroke); // it rolls into every stroke
	const float ChestYaw = Bend * 0.6f + Walk * 5.f * Crest(S, 0.25f) + Paddling * 4.f;
	const float ChestRoll = Walk * 3.5f * Crest(S, 0.55f) + Paddling * 5.f;
	const float HipYaw = -Bend * 0.6f + Walk * 7.f * Crest(S, 0.f) + Wiggle * 7.f - Paddling * 6.f;
	const float HipRoll = Walk * 5.5f * Crest(S, 0.3f) + Trot * 1.5f * Crest(S, 0.16f);

	const FVector& Pivot = RestBones[spine2].Joint;
	Body.Place(root, FVector::ZeroVector, FQuat::Identity);
	Body.Place(spine2, Pivot + FVector(-2.6f * Gather + float(Over.X), Sway + Wiggle * 0.5f, Lift), Middle * Turn(-Arch * 0.2f, ChestYaw * 0.35f, ChestRoll * 0.35f));
	Body.Hang(chest, spine2, Middle * Turn(-Arch * 0.62f + Breath * 0.5f, ChestYaw, ChestRoll));
	const FQuat Loins = Middle * Turn(Arch * 0.35f, HipYaw * 0.4f, HipRoll * 0.4f);
	const FVector LoinsAt = Body.Pose.Bones[spine2].GetLocation() - Loins.RotateVector(Pivot - RestBones[spine1].Joint);
	Body.Place(spine1, LoinsAt, Loins);
	Body.Place(pelvis, LoinsAt, Middle * Turn(Arch * 0.95f, HipYaw, HipRoll));

	// Neck and head: carried low while prowling and running, and steady while the body works.
	float Carry = -9.f * Walk - 12.f * Trot - 30.f * Gallop + 3.f * Breath * 0.3f;
	Carry = FMath::Lerp(Carry, -40.f, In.Crouch * (1.f - Still));
	Carry = FMath::Lerp(Carry, -14.f, In.Squash);
	Carry -= 9.f * Balance; // It watches where it puts its paws.
	Carry += Gather * (6.f + FMath::Min(float(In.Look.Pitch), 0.f) * 1.1f); // stretches down to look over an edge
	Carry += -14.f * In.Groom * (1.f - In.Loaf) - 4.f * In.Loaf + 8.f * In.Purr * (1.f - Still);
	Carry -= 8.f * In.Climb; // Along the wall, not out from it.
	Carry = FMath::Lerp(Carry, FMath::Lerp(-10.f, -34.f - 7.f * Effort * Wave(In.Stroke - 0.5f), In.Dive), Swim); // stretched forward, and further under water
	Carry -= In.HeadLower + 24.f * Bristle * (1.f - In.Rear); // head down, eyes up
	const FQuat Level = Turn(0.f, In.HeadAside * 0.75f) * FQuat::Slerp(Body.Turned(chest), Turn(0.f, Bend * 0.9f), 0.65f);
	const FRotator Glance(4.f * Wave(In.Time * 0.37f), 9.f * Wave(In.Time * 0.53f) * Wave(In.Time * 0.21f), 0.f); // looks around a little
	FQuat Face = Turn(Rise * 8.f, Bend * 1.5f) * (In.Look + Glance * (1.f - FMath::Max(FMath::Max3(Gallop, In.Crouch, In.Groom), Gather))).Quaternion();
	Face *= Turn(Walk * 1.6f * Crest(S, 0.1f, 2.f) - 3.f * In.Crouch, 0.f, 0.f);
	Face *= Turn(-7.f * In.Purr, Lean * 10.f, Lean * 24.f + In.Purr * 5.f * Wave(In.Time * 1.6f));
	Face = Turn(-In.Tilt * 0.75f * (Swim - Dive) + Dive * (4.f - 5.f * Effort * Wave(In.Stroke))) * Face; // level, whatever the body does
	Face = Turn(0.f, In.HeadAside) * Face;
	Face = Turn(14.f * In.Recoil, 55.f * In.Recoil, 25.f * In.Recoil) * Face; // knocked round
	Face = FQuat::Slerp(Face, Turn(-42.f + 7.f * Wave(In.Time * 7.f), 14.f, 12.f), In.Groom * (1.f - In.Loaf));
	Body.Hang(neck1, chest, Level * Turn(Carry));
	Body.Hang(neck2, neck1, FQuat::Slerp(Level * Turn(Carry * 0.8f), Face, 0.4f));
	Body.Hang(head, neck2, Face);
	Body.Hang(jaw, head, Face * Turn(-6.f * In.Groom * (0.5f + 0.5f * Wave(In.Time * 7.f))));
	// The lids turn around the eyeball until the rims meet, a little below the middle. The lower one leads: a cat that only
	// lowers the upper one looks cross.
	for (const int32 Lid : { lid_up_l, lid_low_l, lid_up_r, lid_low_r })
	{
		const bool bLeft = Lid == lid_up_l || Lid == lid_low_l, bUpper = Lid == lid_up_l || Lid == lid_up_r;
		const FVector Opening = (RestBones[Lid].End - RestBones[Lid].Joint).GetSafeNormal();
		const float Closing = (bUpper ? -31.f * FMath::Pow(Body.Pose.Lids, 1.5f) : 22.f * FMath::Pow(Body.Pose.Lids, 0.7f)) * (bLeft ? 1.f : -1.f) * (bLeft && In.bLeftEyeShut ? 0.f : 1.f);
		Body.Hang(Lid, head, Face * FQuat(Opening, FMath::DegreesToRadians(Closing)));
	}
	for (const int32 Ear : { ear_l, ear_r })
	{
		const float Side = FMath::Sign(RestBones[Ear].Joint.Y);
		const float Flick = FMath::Pow(FMath::Max(Wave(In.Time * 0.9f + Side * 1.7f), 0.f), 60.f) * Wave(In.Time * 38.f);
		Body.Hang(Ear, head, Face * Turn(26.f * Gallop + 10.f * Swim + 18.f * Dive + 12.f * In.Crouch + 5.f * In.Purr + 14.f * Flick + 30.f * In.Recoil, 0.f, Side * (10.f * In.Crouch + 8.f * In.Purr) + Side * 24.f * FMath::Max(In.Arch, In.Recoil)));
	}

	// Legs.
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FLeg& Leg = CatLegs[Index];
		const bool bFront = Index < 2;
		const float Side = FMath::Sign(RestBones[Leg.Upper].Joint.Y);
		const float Swing = FMath::Sin(FMath::Pow(In.PawAir[Index], 0.7f) * UE_PI) * (In.PawAir[Index] > 0.f ? 1.f : 0.f);
		const FVector& RestBall = RestBones[Leg.Toes].Joint;
		FVector Ball = In.Paws[Index] + FVector(0.f, 0.f, RestBall.Z);

		// Shoulder blades swing with the leg, and stand out above the back when they carry weight.
		if (bFront)
		{
			const int32 Blade = Index == 0 ? scapula_l : scapula_r;
			const float Forward = FMath::Clamp((float(Ball.X) - 10.4f) / 15.f, -1.2f, 1.2f) * (1.f - In.Loaf) * Ground;
			const float Poke = (1.f - Swing) * (0.9f * Walk + 0.5f * Trot + 1.0f * In.Crouch) * (1.f - Still);
			Body.Place(Blade, Body.Carry(chest, RestBones[Blade].Joint + FVector(Forward * 1.1f, 0.f, Poke)), Body.Turned(chest) * Turn(Forward * 15.f));
			Body.Hang(Leg.Upper, Blade, FQuat::Identity);

			// A cat's shoulder blade hangs in muscle only, so it slides along with a paw that is far away.
			const FVector Toward = Ball - Body.Pose.Bones[Leg.Upper].GetLocation();
			const float TooFar = Toward.Size() - Leg.Length() * 0.97f;
			if (TooFar > 0.f && Ground > 0.f)
			{
				const FVector Slide = Toward.GetSafeNormal() * FMath::Min(TooFar, 3.5f) * Ground * (1.f - Still);
				Body.Pose.Bones[Blade].AddToTranslation(Slide);
				Body.Pose.Bones[Leg.Upper].AddToTranslation(Slide);
			}
		}
		else
		{
			Body.Hang(Leg.Upper, pelvis, FQuat::Identity);
		}
		const FVector Joint = Body.Pose.Bones[Leg.Upper].GetLocation();

		// In the air: stretched on the way up, tucked in at the top, reaching for the ground on the way down.
		const float Up = (Rise + 1.f) / 2.f;
		const FVector Rising = bFront ? FVector(10.f, 0.f, -8.f) : FVector(-13.f, 0.f, -15.f);
		const FVector Top = bFront ? FVector(10.f, 0.f, -10.f) : FVector(-1.f, 0.f, -10.f);
		const FVector Falling = bFront ? FVector(8.f, 0.f, -15.f) : FVector(5.f, 0.f, -12.f);
		const FVector Leaping = FMath::Lerp(Top, Rise > 0.f ? Rising : Falling, FMath::Abs(Rise));
		Ball = FMath::Lerp(Ball, Joint + Middle.RotateVector(Leaping), In.Air);

		// In water: at the surface the front paws take turns, reaching out ahead and pulling down and back, and the hind paws kick
		// behind. Under water they do so in pairs, with the wave that goes through the body, and lie along it in between.
		if (Swim > 0.f)
		{
			const float Left = Index % 2 == 0 ? 0.f : UE_PI;
			const float Turnwise = In.Stroke + (bFront ? 0.f : 2.1f) + Left, Together = In.Stroke + (bFront ? 0.f : 2.4f) + 0.12f * Left;
			const float Wide = FMath::Lerp(0.55f, 1.f, FMath::Min(In.Effort, 1.f));
			const FVector Paddle = bFront ? FVector(3.5f + 8.5f * Wide * FMath::Cos(Turnwise), 0.5f * Side, -10.5f + 4.5f * Wide * FMath::Sin(Turnwise))
				: FVector(-9.f + 8.f * Wide * FMath::Cos(Turnwise), 0.8f * Side, -11.f + 4.f * Wide * FMath::Sin(Turnwise));
			const FVector Kick = bFront ? FVector(-0.5f + 12.f * Wide * FMath::Cos(Together), (1.5f + 2.f * Wide * FMath::Max(-FMath::Sin(Together), 0.f)) * Side, -6.5f + 5.f * Wide * FMath::Sin(Together))
				: FVector(-14.5f + 3.5f * Wide * FMath::Cos(Together), 0.8f * Side, -5.f + 7.f * Wide * FMath::Sin(Together));
			Ball = FMath::Lerp(Ball, Joint + Middle.RotateVector(FMath::Lerp(Paddle, Kick, In.Dive)), Swim);
		}

		// Sitting: hind paws forward beside the belly. Loafing: everything folded away under the fur.
		const FVector Sitting = bFront ? FVector(Joint.X + 0.5f, 2.f * Side, RestBall.Z) : FVector(-5.2f, 4.6f * Side, 1.f);
		Ball = FMath::Lerp(Ball, Sitting, Seated * Ground);
		// On something narrow there is no room for that: then they lie where they stood, one behind the other.
		const float Along = (bFront ? 11.f : -8.4f) * (1.f - 0.6f * In.Bunch) + Over.X;
		const float Aside = (bFront ? 2.2f : 4.4f) * Side + Over.Y;
		const FVector Folded(Along, FMath::Lerp(Aside, float(In.Paws[Index].Y), In.Balance), bFront ? 1.3f : 1.f);
		const FVector Mouth = Body.Carry(head, FVector(24.2f, 0.8f, 23.2f)) + FVector(0.4f, 0.3f, -1.f + 0.7f * Wave(In.Time * 7.f + 1.f));
		if (Index == 1) // The right front paw does the fine work.
		{
			Ball = FMath::Lerp(Ball, Mouth, In.Groom * (1.f - In.Loaf));
			Ball = FMath::Lerp(Ball, Joint + FVector(15.f, -2.f, -1.f - 11.f * In.Rear), In.Swipe * (1.f - In.Loaf)); // down at a face, when reared
		}
		Ball = FMath::Lerp(Ball, Folded, In.Loaf);
		const float Floor = In.Air >= 1.f || Swim > 0.5f ? -200.f : FMath::Min(float(In.Paws[Index].Z), 0.f) * (1.f - Still); // lower than the cat on a step down
		Ball.Z = FMath::Max(Ball.Z, Floor + 0.7);

		// The foot leans with the leg: heel up behind the cat, toes up in front. It folds while it swings.
		const FVector RestFoot = RestBall - RestBones[Leg.Foot].Joint;
		const FVector RestLine = RestBall - RestBones[Leg.Upper].Joint, Line = Ball - Joint;
		const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Line.X, -Line.Z) - FMath::Atan2(RestLine.X, -RestLine.Z));
		float Fold = -Swing * (bFront ? 75.f : 24.f) * FMath::Max(Walk * 0.75f + Trot + Gallop, 0.6f);
		Fold -= bFront ? 45.f * Up * In.Air + (Index == 1 ? 50.f * In.Groom - 70.f * In.Swipe : 0.f) : 0.f;
		FVector Foot = Turn(FMath::Clamp(Angle, -80.f, 80.f) * Leg.Follow + Fold).RotateVector(RestFoot).GetSafeNormal();
		const FVector Flat = bFront ? FVector(-0.96f, 0.f, -0.1f) : FVector(1.f, 0.f, -0.04f);
		Foot = FMath::Lerp(Foot, Flat, bFront ? In.Loaf : FMath::Max(In.Loaf, Seated * Ground)).GetSafeNormal(UE_SMALL_NUMBER, Flat);
		const FQuat Toes = Turn((Fold * 0.8f) * FMath::Max(Swing, In.Air) - 20.f * Swing + (Index == 1 ? 35.f * In.Swipe : 0.f));
		if (!bFront)
		{
			Body.KeepKneeDown(Leg, Ball, Foot, Toes, Floor, 3.f, FMath::Min(Swing * 10.f, 1.f) * Ground * (1.f - Still) * (1.f - In.Crouch));
			Ball.Z = FMath::Max(Ball.Z, Floor + 0.7);
		}
		Body.Reach(Leg, Ball, Foot, Toes, Floor);
	}

	// Tail: low with the tip up when out for a walk, or straight up to greet someone. Streaming behind in a gallop, low when
	// prowling, wrapped round when resting.
	struct FTail { float Base, Curl, Hook, Wrap; };
	const auto Blend = [](FTail& Tail, const FTail& To, float Share)
	{
		Tail = { FMath::Lerp(Tail.Base, To.Base, Share), FMath::Lerp(Tail.Curl, To.Curl, Share), FMath::Lerp(Tail.Hook, To.Hook, Share), FMath::Lerp(Tail.Wrap, To.Wrap, Share) };
	};
	const auto Between = [&](const FTail& Low, const FTail& High)
	{
		FTail Made = Low;
		Blend(Made, High, In.TailRaise);
		return Made;
	};
	FTail Tail = Between({ 10.f, -10.f, 15.f, 0.f }, { 66.f, 4.f, 14.f, 0.f });
	Blend(Tail, Between({ 4.f, -5.f, 15.f, 0.f }, { 62.f, 5.f, 17.f, 0.f }), Walk);
	Blend(Tail, Between({ 14.f, -3.f, 8.f, 0.f }, { 40.f, 2.f, 9.f, 0.f }), Trot);
	Blend(Tail, { 6.f, 3.f, 5.f, 0.f }, Gallop);
	Blend(Tail, { 22.f, -4.f, 7.f, 0.f }, Balance * 0.8f);
	Blend(Tail, { -22.f, 2.f, 9.f, 0.f }, In.Crouch);
	Blend(Tail, { -6.f, 3.f, 8.f, 0.f }, Gather);
	Blend(Tail, { 7.f, 1.f, 5.f, 0.f }, In.Climb);
	Blend(Tail, { 20.f - 30.f * Rise, 2.f, 6.f, 0.f }, In.Air);
	Blend(Tail, { 80.f, 2.f, 20.f, 0.f }, In.Purr * (1.f - Still));
	Blend(Tail, { FMath::Lerp(2.f, 0.f, In.Dive), 0.f, 0.f, 0.f }, Swim);
	Blend(Tail, { -32.f, 4.f, 2.f, 25.f }, Still);
	Blend(Tail, { 74.f, -9.f, -14.f, 0.f }, Bristle); // up and over
	const FQuat Seat = FQuat::Slerp(FQuat::Identity, Body.Turned(pelvis), 0.45f * (1.f - Still));
	const float Swing = In.TailSwing * (1.f - Still), Loose = (1.f - 0.8f * Gallop) * (1.f - 0.85f * Still);
	const float Weight = Balance * (1.1f * Waver + 9.f * Wave(In.Time * 2.3f + 1.f)); // swings against the way the body tips
	const float Aside = In.TailAside * (1.f - Still), Lower = (In.TailLower + 0.5f * FMath::Abs(In.TailAside)) * (1.f - Still);
	const float Round = Lean * 9.f * FMath::Max(1.f - FMath::Abs(Aside) / 15.f, 0.f); // the tip curls round the leg, if there is room
	float Height = Tail.Base - Lower, Sideways = Tail.Wrap * 0.6f - Swing * 0.5f + Weight * 1.6f + Aside * 0.7f;
	FVector Before = Body.Turned(pelvis).RotateVector(RestBones[tail1].End - RestBones[tail1].Joint).GetSafeNormal();
	FQuat Twist = Body.Turned(pelvis);
	for (int32 Segment = 0; Segment < 8; ++Segment)
	{
		const int32 Bone = tail1 + Segment;
		const float Tip = Segment / 7.f;
		if (Segment > 0)
		{
			Height += Segment < 5 ? Tail.Curl : Tail.Hook;
			Height += Gallop * 9.f * Wave(S * UE_TWO_PI - Segment * 0.7f) + Dive * Effort * 10.f * Wave(In.Stroke - 1.2f - Segment * 0.62f);
			Sideways += (Swim - Dive) * Effort * 9.f * Wave(In.Stroke * 0.5f - Segment * 0.6f) - Swim * FMath::Clamp(In.TurnRate / 300.f, -1.f, 1.f) * 7.f;
			Sideways += Weight * 0.5f + Tail.Wrap - Swing * 0.28f + Round * Tip + Aside * 0.05f;
		}
		// Waves run down the tail: a slow one of its own, sometimes more and sometimes less, and one from the hips with every step.
		const float Lazy = Wave(In.Time * 1.5f - Segment * 0.55f) * (4.f + 20.f * Tip) * (0.7f + 0.3f * Wave(In.Time * 0.31f)) * Loose;
		const float Flick = 26.f * Tip * Tip * FMath::Pow(FMath::Max(Wave(In.Time * 0.83f), 0.f), 12.f) * Wave(In.Time * 7.f) * (1.f - Gallop); // the tip, now and then
		const float Twitch = FMath::Max(In.Crouch, Gather) * Tip * Tip * 22.f * Wave(In.Time * 6.f) + In.Purr * (1.f - Still) * 3.f * Wave(In.Time * 34.f + Segment);
		const float Hips = (Walk * -(6.f + 11.f * Tip) + Trot * -5.f) * Crest(S, 0.1f + Segment * 0.07f);
		const float Bob = (Walk * 3.f + Trot * 4.f) * Crest(S, 0.1f + Segment * 0.05f, 2.f) + 7.f * Tip * Wave(In.Time * 0.9f - Segment * 0.45f) * Loose;
		const float A = FMath::DegreesToRadians(Height + Bob), B = FMath::DegreesToRadians(Sideways + Lazy + Flick + Twitch + Hips);
		FVector Along = Seat.RotateVector(FVector(-FMath::Cos(A) * FMath::Cos(B), FMath::Cos(A) * FMath::Sin(B) + FMath::Sin(A) * FMath::Sin(B) * 0.6f, FMath::Sin(A))).GetSafeNormal();
		const FVector At = Segment == 0 ? Body.Carry(pelvis, RestBones[tail1].Joint) : Body.Carry(Bone - 1, RestBones[Bone].Joint);
		if (In.Air < 1.f && Swim < 0.5f)
		{
			Along = AboveFloor(Along, At.Z, 3.4f, 1.5f);
		}
		Twist = FQuat::FindBetweenNormals(Before, Along) * Twist;
		Before = Along;
		Body.Place(Bone, At, Twist);
	}

	// In water it turns as a whole, about its middle.
	if (Swim > 0.f)
	{
		const FQuat Lies = Turn(In.Tilt * Swim, 0.f, In.Bank * Swim);
		for (FTransform& Bone : Body.Pose.Bones)
		{
			Bone.SetLocation(Pivot + Lies.RotateVector(Bone.GetLocation() - Pivot));
			Bone.SetRotation(Lies * Bone.GetRotation());
		}
	}

	// A pounce or a blow moves the cat as a whole, about its hind paws.
	if (In.Rear != 0.f || In.Lunge != 0.f || In.Recoil != 0.f)
	{
		constexpr float Reared = 24.f, Reeled = 16.f, Spring = 0.25f, Thrown = 11.f; // degrees, degrees, cm up per cm on, cm back
		const FVector Hind(StandingPaw(2).X, 0.f, 0.f);
		const FQuat Tip = Turn(Reared * In.Rear + Reeled * In.Recoil);
		const FVector Move(In.Lunge - Thrown * In.Recoil, 0.f, FMath::Max(In.Lunge, 0.f) * Spring);
		for (FTransform& Bone : Body.Pose.Bones)
		{
			Bone.SetLocation(Hind + Tip.RotateVector(Bone.GetLocation() - Hind) + Move);
			Bone.SetRotation(Tip * Bone.GetRotation());
		}
	}
	return Body.Pose;
}
