#include "NPC/HumanPose.h"

// All sizes in cm, angles in degrees. Pitch raises the nose, yaw turns right, roll lowers the right side.

namespace
{
	const FHumanBoneRest HumanRest[] = {
#define LIMAN_BONE(Name, Parent, X, Y, Z, EndX, EndY, EndZ) { TEXT(#Name), Parent, FVector(X, Y, Z), FVector(EndX, EndY, EndZ) },
#include "NPC/HumanSkeleton.inl"
#undef LIMAN_BONE
	};

	/** The bones a person has two of. */
	struct FHumanSide
	{
		int32 Clavicle, UpperArm, Forearm, Hand, Thigh, Shin, Foot, Toes, Eye, Lid, Brow, Mouth;
		int32 Fingers[5]; // first bone of each; the second comes right after
		float Out;        // which way is away from the body
	};
#define LIMAN_SIDE(S, Out) { HumanBone::clavicle_##S, HumanBone::upperarm_##S, HumanBone::forearm_##S, HumanBone::hand_##S, \
	HumanBone::thigh_##S, HumanBone::shin_##S, HumanBone::foot_##S, HumanBone::toes_##S, \
	HumanBone::eye_##S, HumanBone::lid_##S, HumanBone::brow_##S, HumanBone::mouth_##S, \
	{ HumanBone::index1_##S, HumanBone::middle1_##S, HumanBone::ring1_##S, HumanBone::little1_##S, HumanBone::thumb1_##S }, Out }
	const FHumanSide Sides[2] = { LIMAN_SIDE(l, -1.f), LIMAN_SIDE(r, 1.f) };
#undef LIMAN_SIDE

	constexpr float SoleDown = 0.6f; // share of a cycle a foot is on the ground
	constexpr float CrouchPitch = 62.f;
	const FVector SitAt(-22.f, 0.f, 54.f);
	const FVector CrouchAt(-21.f, 0.f, 48.f); // Bent down to a cat: hips low and back, so both feet can stay where they are.
	const FVector Backwards(-1.f, 0.f, 0.f);

	FQuat Bent(float Pitch, float Yaw = 0.f, float Roll = 0.f) { return FRotator(Pitch, Yaw, Roll).Quaternion(); }

	/** The turn that takes one direction to another, and keeps a second direction as close as it can. */
	FQuat Aim(const FVector& From, const FVector& FromSide, const FVector& To, const FVector& ToSide)
	{
		return FRotationMatrix::MakeFromXY(To, ToSide).ToQuat() * FRotationMatrix::MakeFromXY(From, FromSide).ToQuat().Inverse();
	}

	FVector AlongHand(int32 Side) { return (HumanRest[Sides[Side].Hand].End - HumanRest[Sides[Side].Hand].Joint).GetSafeNormal(); }

	/** How the hand is turned when its fingers point one way and its back faces another. */
	FQuat HandTurned(int32 Side, const FVector& Along, const FVector& Back)
	{
		return Aim(AlongHand(Side), HumanPose::BackOfHand(Side), Along, Back);
	}

	/** Follows how a skeleton hangs together while bones are placed one by one. */
	struct FPerson
	{
		FHumanPose Pose;

		FVector Spot(int32 Bone) const { return Pose.Bones[Bone].GetLocation(); }
		FQuat Turned(int32 Bone) const { return Pose.Bones[Bone].GetRotation(); }
		void Place(int32 Bone, const FVector& Joint, const FQuat& Turn) { Pose.Bones[Bone] = FTransform(Turn, Joint); }

		/** Where a spot of the modelled person goes when it moves along with a bone. */
		FVector Carry(int32 Bone, const FVector& Where) const { return Pose.Bones[Bone].TransformPosition(Where - HumanRest[Bone].Joint); }
		void Hang(int32 Bone, const FQuat& Turn) { Place(Bone, Carry(HumanRest[Bone].Parent, HumanRest[Bone].Joint), Turn); }

		/** Bends an arm or a leg so its end comes to a spot, or as close as it can. RestBend and Bend are where the middle points. */
		void Reach(int32 Upper, int32 Lower, int32 End, const FVector& To, const FVector& RestBend, const FVector& Bend)
		{
			const FVector& R0 = HumanRest[Upper].Joint;
			const FVector& R1 = HumanRest[Lower].Joint;
			const FVector& R2 = HumanRest[End].Joint;
			const FVector Joint = Spot(Upper);
			const float First = FVector::Dist(R0, R1), Second = FVector::Dist(R1, R2);
			const FVector Line = (To - Joint).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
			const float Length = FMath::Clamp(float(FVector::Dist(To, Joint)), FMath::Abs(First - Second) + 1.f, First + Second - 0.02f);
			const FVector Side = FVector::VectorPlaneProject(Bend, Line).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			const float Near = (First * First - Second * Second + Length * Length) / (2.f * Length);
			const FVector Middle = Joint + Line * Near + Side * FMath::Sqrt(FMath::Max(First * First - Near * Near, 0.f));
			const FVector Ends = Joint + Line * Length;
			Place(Upper, Joint, Aim(R1 - R0, RestBend, Middle - Joint, Side));
			Place(Lower, Middle, Aim(R2 - R1, RestBend, Ends - Middle, Side));
			Place(End, Ends, Turned(Lower));
		}
	};

	float Walking(const FHumanPoseInput& In) { return FMath::Clamp(In.Speed / 35.f, 0.f, 1.f) * (1.f - In.Pet); }

	/** From the hips to the neck. HipHeight is how high the hips can be with both feet where they are. */
	void PlaceTorso(FPerson& Body, const FHumanPoseInput& In, float HipHeight)
	{
		const float Moving = Walking(In), Idle = (1.f - Moving) * (1.f - In.Pet), Cycle = In.Stride * UE_TWO_PI;
		const float Step = FMath::Cos(Cycle), Weight = FMath::Sin(Cycle), Shift = FMath::Sin(In.Time * 0.45f) * Idle;
		const FVector Standing(0.f, -1.8f * Weight * Moving + 1.4f * Shift, HipHeight);
		const float Lean = CrouchPitch * In.Pet + 2.5f * Moving, Twist = In.Twist * In.Pet;
		const float Breath = FMath::Sin(In.Time * 1.5f) * 0.5f;

		const FVector Hips = FMath::Lerp(FMath::Lerp(Standing, CrouchAt, In.Pet), SitAt, In.Sit);
		Body.Place(HumanBone::root, FVector::ZeroVector, FQuat::Identity);
		Body.Place(HumanBone::pelvis, Hips, Bent(-Lean * 0.35f, 5.f * Step * Moving + Twist * 0.15f, 2.5f * Weight * Moving - 1.4f * Shift));
		Body.Place(HumanBone::spine1, Hips, Bent(-Lean * 0.6f, Twist * 0.4f, -1.f * Weight * Moving + 0.8f * Shift));
		Body.Hang(HumanBone::spine2, Bent(-Lean * 0.85f, -2.f * Step * Moving + Twist * 0.7f, 0.f));
		Body.Hang(HumanBone::chest, Bent(-Lean + Breath + 3.f * In.Huff, -5.f * Step * Moving + Twist, 0.f));
	}

	FVector ShoulderOf(const FPerson& Body, int32 Side)
	{
		return Body.Carry(HumanBone::chest, HumanRest[Sides[Side].UpperArm].Joint);
	}

	/** A palm flat on something, fingers pointing away from the shoulder. */
	FQuat FlatHand(int32 Side, const FVector& Shoulder, const FVector& Palm)
	{
		const FVector Away = FVector(Palm.X - Shoulder.X + 9.f, Palm.Y - Shoulder.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		return HandTurned(Side, Away + FVector(0.f, 0.f, -0.2f), FVector(0.f, 0.f, 1.f) + Away * 0.2f);
	}

	FVector WristFor(int32 Side, const FVector& Palm, const FQuat& Turn)
	{
		return Palm - Turn.RotateVector(HumanPose::PalmAt(Side) - HumanRest[Sides[Side].Hand].Joint);
	}

	/** Where a foot is while walking or standing. */
	struct FSole
	{
		FVector Ankle;
		float Pitch; // toes up
		float Flat;  // how much the toes lie flat while the heel is up
	};

	FSole SoleAt(const FHumanPoseInput& In, int32 Side)
	{
		const float Out = Sides[Side].Out;
		const FVector& Ankle = HumanRest[Sides[Side].Foot].Joint;
		const FVector ToToes = HumanRest[Sides[Side].Toes].Joint - Ankle, Toes = HumanRest[Sides[Side].Toes].End - HumanRest[Sides[Side].Toes].Joint;
		constexpr float ToHeel = -4.5f;
		const FSole Still = { FVector(Ankle.X, FMath::Lerp(9.8f, 11.5f, In.Pet) * Out, Ankle.Z), 0.f, 0.f };
		const float Moving = Walking(In);
		if (Moving <= 0.f)
		{
			return Still;
		}

		// Rolls over the heel, then over the joint of the toes. Whatever touches the ground stays where it is.
		const float Travel = HumanPose::CmPerCycle(In.Speed) * SoleDown;
		const float Big = FMath::GetMappedRangeValueClamped(FVector2f(50.f, 125.f), FVector2f(0.7f, 1.f), HumanPose::CmPerCycle(In.Speed));
		const float Strike = 17.f * Big, Push = 42.f * Big;
		const auto Rolled = [&](float Ref, float Pitch)
		{
			const FVector Pivot = Pitch > 0.f ? FVector(ToHeel, 0.f, -Ankle.Z) : FVector(ToToes.X, 0.f, ToToes.Z);
			return FVector(Ref, 6.5f * Out, Ankle.Z) + Pivot - Bent(Pitch).RotateVector(Pivot);
		};
		const auto Lowest = [&](float Pitch, float Flat)
		{
			const FQuat Turn = Bent(Pitch), ToesTurn = FQuat::Slerp(Turn, Bent(FMath::Max(Pitch, 0.f)), Flat);
			const float Heel = Turn.RotateVector(FVector(ToHeel, 0.f, -Ankle.Z)).Z, Ball = Turn.RotateVector(FVector(ToToes.X, 0.f, -Ankle.Z)).Z;
			const float Tip = Turn.RotateVector(FVector(ToToes.X, 0.f, ToToes.Z)).Z + ToesTurn.RotateVector(FVector(Toes.X, 0.f, -ToToes.Z - Ankle.Z)).Z;
			return FMath::Min3(Heel, Ball, Tip);
		};
		const float Phase = FMath::Frac(In.Stride + 0.5f * Side);
		const float First = Ankle.X + 0.42f * Travel, Last = Ankle.X - 0.58f * Travel;
		FSole Step;
		if (Phase < SoleDown)
		{
			const float Share = Phase / SoleDown;
			Step.Pitch = Strike * (1.f - FMath::SmoothStep(0.f, 0.16f, Share)) - Push * FMath::SmoothStep(0.6f, 1.f, Share);
			Step.Ankle = Rolled(FMath::Lerp(First, Last, Share), Step.Pitch);
			Step.Flat = 1.f;
		}
		else
		{
			const float Share = (Phase - SoleDown) / (1.f - SoleDown);
			Step.Pitch = FMath::Lerp(-Push, Strike, FMath::SmoothStep(0.f, 0.8f, Share));
			// Leaves the ground and comes back to it at the speed the ground goes by, so no toe drags.
			const FVector Along(-HumanPose::CmPerCycle(In.Speed) * (1.f - SoleDown), 0.f, 0.f);
			Step.Ankle = FMath::CubicInterp(Rolled(Last, -Push), Along, Rolled(First, Strike), Along, Share);
			Step.Flat = 1.f - FMath::SmoothStep(0.f, 0.35f, Share);
			Step.Ankle.Z = FMath::Max(float(Step.Ankle.Z), -Lowest(Step.Pitch, Step.Flat)) + FMath::Sqrt(FMath::Sin(Share * UE_PI)) * 1.6f;
		}
		Step.Ankle = FMath::Lerp(Still.Ankle, Step.Ankle, Moving);
		Step.Pitch *= Moving;
		Step.Ankle.Z = FMath::Max(float(Step.Ankle.Z), -Lowest(Step.Pitch, Step.Flat));
		return Step;
	}

	void PlaceHead(FPerson& Body, const FHumanPoseInput& In)
	{
		const float Lean = CrouchPitch * In.Pet, Twist = In.Twist * In.Pet;
		const FQuat Chest = Body.Turned(HumanBone::chest);
		const FRotator Easy(-Lean * 0.55f, Twist * 0.8f, FMath::Sin(In.Time * 0.6f) * 1.5f);

		// The head does most of the turning, the eyes the rest.
		Body.Hang(HumanBone::neck, Chest);
		const FVector Eyes = Body.Carry(HumanBone::neck, HumanRest[HumanBone::head].Joint) + Bent(Easy.Pitch, Easy.Yaw).RotateVector(FVector(6.7f, 0.f, 8.8f));
		const FRotator Wanted = (In.Seen - Eyes).Rotation();
		const float Watching = In.Look * FMath::Clamp((150.f - FMath::Abs(Wanted.Yaw)) / 45.f, 0.f, 1.f);
		const FRotator Towards(FMath::Clamp(Wanted.Pitch * 0.62f, -42.f - Lean * 0.3f, 20.f), FMath::Clamp(Wanted.Yaw * 0.78f, -66.f, 66.f), 5.f * In.Pet);
		const FQuat Head = FQuat::Slerp(Easy.Quaternion(), Towards.Quaternion(), Watching) * Bent(-3.f * In.Huff);
		Body.Hang(HumanBone::neck, FQuat::Slerp(Chest, Head, 0.45f));
		Body.Hang(HumanBone::head, Head);

		for (const FHumanSide& Side : Sides)
		{
			const FVector Ball = Body.Carry(HumanBone::head, HumanRest[Side.Eye].Joint);
			FRotator Look = Head.UnrotateVector(In.Seen - Ball).Rotation();
			Look = FRotator(FMath::Clamp(Look.Pitch, -26.f, 20.f), FMath::Clamp(Look.Yaw, -30.f, 30.f), 0.f) * Watching;
			Body.Place(Side.Eye, Ball, Head * Look.Quaternion());

			// Upper lids follow the eyes. Brows and the corners of the mouth slide.
			const float Open = FMath::Clamp(Look.Pitch * 0.6f, -14.f, 8.f) + 5.f * FMath::Min(In.Brows, 0.f) - 4.f * FMath::Max(In.Smile, 0.f);
			Body.Place(Side.Lid, Ball, Head * Bent(FMath::Lerp(Open, -45.f, In.Blink)));
			const float Cross = FMath::Max(-In.Brows, 0.f), Kind = FMath::Max(In.Brows, 0.f);
			Body.Place(Side.Brow, Body.Carry(HumanBone::head, HumanRest[Side.Brow].Joint + FVector(0.f, -0.35f * Side.Out * Cross, In.Brows * (In.Brows > 0.f ? 0.6f : 0.45f))), Head * Bent(0.f, 0.f, (12.f * FMath::Min(Kind, 0.6f) - 9.f * Cross) * Side.Out));
			const float Glad = FMath::Max(In.Smile, 0.f), Cold = FMath::Max(-In.Smile, 0.f);
			Body.Place(Side.Mouth, Body.Carry(HumanBone::head, HumanRest[Side.Mouth].Joint + FVector(-0.3f * Glad, 0.42f * Side.Out * Glad, 0.55f * Glad - 0.4f * Cold)), Head);
		}
	}

	void PlaceArm(FPerson& Body, const FHumanPoseInput& In, int32 Side)
	{
		const FHumanSide& S = Sides[Side];
		const float Moving = Walking(In), Out = S.Out;
		const FQuat Chest = Body.Turned(HumanBone::chest);
		const float Sunk = 7.f * (1.f - In.Huff) * (1.f - In.Pet); // Shoulders drop with the arms, which were modelled held out.
		Body.Hang(S.Clavicle, Chest * Bent(0.f, -4.f * Out * In.Huff, Out * (Sunk - 3.f * In.Huff)));
		Body.Hang(S.UpperArm, Chest);
		const FVector Shoulder = Body.Spot(S.UpperArm);
		const float Upper = FVector::Dist(HumanRest[S.UpperArm].Joint, HumanRest[S.Forearm].Joint), Lower = FVector::Dist(HumanRest[S.Forearm].Joint, HumanRest[S.Hand].Joint);

		// Hanging, and swinging against the legs.
		const float Swing = FMath::Cos(In.Stride * UE_TWO_PI) * Out * Moving;
		const float First = FMath::DegreesToRadians(17.f * Swing - 2.f * Moving - 1.f), Second = First + FMath::DegreesToRadians(13.f + 9.f * Moving + 9.f * Swing);
		const float Beside = 0.17f + 0.012f * In.Front;
		FVector Wrist = Shoulder + FVector(FMath::Sin(First), Beside * Out, -FMath::Cos(First)).GetSafeNormal() * Upper + FVector(FMath::Sin(Second), 0.05f * Out, -FMath::Cos(Second)).GetSafeNormal() * Lower;
		FVector Elbow(-1.f, 0.35f * Out, -0.1f);

		// Crossed in front of the chest, the left over the right, each hand on the other arm.
		const FVector Across = Body.Carry(HumanBone::chest, Side == 0 ? FVector(20.5f + In.Front, 2.5f, 121.5f) : FVector(16.5f + In.Front, -1.5f, 117.f));
		Wrist = FMath::Lerp(Wrist, Across, In.Huff);
		Elbow = FMath::Lerp(Elbow, FVector(0.1f, Out, -0.9f), In.Huff);
		const FQuat Tucked = Chest * HandTurned(Side, FVector(Side == 0 ? -0.12f : -0.3f, -Out, 0.22f), FVector(1.f, -0.2f * Out, 0.25f));

		// Down on the cat, or resting on the knee.
		const FVector Knee = Body.Spot(S.Shin);
		const FVector OnKnee = Knee + FVector(-5.f, 0.5f * Out, 9.f);
		const float OnCat = In.Reach[Side];
		const FQuat Flat = FQuat::Slerp(HandTurned(Side, FVector(1.f, -0.15f * Out, -0.35f), FVector(0.3f, 0.15f * Out, 1.f)), FlatHand(Side, Shoulder, In.Cat), OnCat);
		Wrist = FMath::Lerp(Wrist, WristFor(Side, FMath::Lerp(OnKnee, In.Cat, OnCat), Flat), In.Pet);
		Elbow = FMath::Lerp(Elbow, FVector(-0.4f, Out, 0.1f), In.Pet);

		// Seated, the hands rest on the thighs.
		const FQuat Resting = HandTurned(Side, FVector(1.f, -0.2f * Out, -0.15f), FVector(0.f, 0.f, 1.f));
		Wrist = FMath::Lerp(Wrist, WristFor(Side, Knee + FVector(-11.f, 0.f, 7.f), Resting), In.Sit);
		Elbow = FMath::Lerp(Elbow, FVector(-1.f, 0.5f * Out, -0.2f), In.Sit);

		// Holding something out in the right hand, thumb up.
		const float Holding = Side == 1 ? In.Hold : 0.f;
		const FQuat Grip = HandTurned(Side, FVector(1.f, -0.2f * Out, 0.f), FVector(0.f, Out, 0.2f));
		Wrist = FMath::Lerp(Wrist, WristFor(Side, In.Held, Grip), Holding);
		Elbow = FMath::Lerp(Elbow, FVector(-0.6f, Out, -0.7f), Holding);

		Body.Reach(S.UpperArm, S.Forearm, S.Hand, Wrist, Backwards, Elbow);
		const FQuat Loose = Body.Turned(S.Forearm);
		const FQuat Down = FQuat::Slerp(FQuat::Slerp(Loose, Tucked, In.Huff), Resting, In.Sit);
		const FQuat Hand = FQuat::Slerp(FQuat::Slerp(Down, Grip, Holding), Flat, In.Pet);

		// Half of a turn of the hand happens in the forearm, as it does in real arms.
		const FVector Line = (Body.Spot(S.Hand) - Body.Spot(S.Forearm)).GetSafeNormal();
		const FQuat Apart = Hand * Loose.Inverse();
		const FVector Around = Line * FVector::DotProduct(FVector(Apart.X, Apart.Y, Apart.Z), Line);
		const FQuat Roll = FQuat(Around.X, Around.Y, Around.Z, Apart.W).GetNormalized();
		Body.Place(S.Forearm, Body.Spot(S.Forearm), FQuat::Slerp(FQuat::Identity, Roll, 0.5f) * Loose);
		Body.Place(S.Hand, Body.Spot(S.Hand), Hand);

		const FVector Hinge = FVector::CrossProduct(AlongHand(Side), -HumanPose::BackOfHand(Side));
		const float Curl = FMath::Lerp(FMath::Lerp(FMath::Lerp(20.f, 14.f, In.Huff), 45.f, Holding), FMath::Lerp(16.f, 6.f, OnCat), In.Pet);
		for (int32 Finger = 0; Finger < 5; ++Finger)
		{
			const bool bThumb = Finger == 4;
			const float Bend = bThumb ? Curl * 0.4f : Curl + Finger * 2.5f * (1.f - In.Pet);
			const FQuat Once(Hinge, FMath::DegreesToRadians(Bend)), Twice(Hinge, FMath::DegreesToRadians(Bend * (bThumb ? 1.8f : 2.4f)));
			Body.Hang(S.Fingers[Finger], Hand * Once);
			Body.Hang(S.Fingers[Finger] + 1, Hand * Twice);
		}
	}
}

const FHumanBoneRest& HumanPose::Rest(int32 Bone)
{
	return HumanRest[Bone];
}

TConstArrayView<FName> HumanPose::Names()
{
	static const TArray<FName> All = []
	{
		TArray<FName> Made;
		for (const FHumanBoneRest& Bone : HumanRest) { Made.Add(Bone.Name); }
		return Made;
	}();
	return All;
}

float HumanPose::CmPerCycle(float Speed)
{
	return FMath::GetMappedRangeValueClamped(FVector2f(20.f, 110.f), FVector2f(55.f, 125.f), Speed);
}

FVector HumanPose::BackOfHand(int32 Side)
{
	return FVector::VectorPlaneProject(FVector(0.25f, 0.68f * Sides[Side].Out, 0.68f), AlongHand(Side)).GetSafeNormal();
}

FVector HumanPose::PalmAt(int32 Side)
{
	return HumanRest[Sides[Side].Hand].Joint + AlongHand(Side) * 5.8f - BackOfHand(Side) * 1.6f;
}

FVector HumanPose::Palm(const FHumanPose& Pose, int32 Side)
{
	const int32 Hand = Sides[Side].Hand;
	return Pose.Bones[Hand].TransformPosition(PalmAt(Side) - HumanRest[Hand].Joint);
}

float HumanPose::TwistFor(const FVector& Cat)
{
	const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Cat.Y, Cat.X));
	return FMath::Clamp(Angle * 0.35f, -30.f, 30.f) * FMath::Clamp((165.f - FMath::Abs(Angle)) / 40.f, 0.f, 1.f);
}

int32 HumanPose::HandFor(const FVector& Cat, int32 InUse, float Twist)
{
	FHumanPoseInput Crouched;
	Crouched.Pet = 1.f;
	Crouched.Twist = Twist;
	FPerson Body;
	PlaceTorso(Body, Crouched, 0.f);
	const auto Distance = [&](int32 Side)
	{
		const FVector Shoulder = ShoulderOf(Body, Side);
		return float(FVector::Dist(Shoulder, WristFor(Side, Cat, FlatHand(Side, Shoulder, Cat))));
	};
	constexpr float Longest = 52.5f;
	int32 Hand = Distance(0) < Distance(1) ? 0 : 1;
	if (InUse != INDEX_NONE && Distance(InUse) < Longest && Distance(InUse) < Distance(Hand) + 13.f)
	{
		Hand = InUse; // Changing hands takes a reason.
	}
	return Distance(Hand) < Longest ? Hand : INDEX_NONE;
}

FHumanPose HumanPose::Compute(const FHumanPoseInput& In)
{
	FPerson Body;
	FSole Soles[2] = { SoleAt(In, 0), SoleAt(In, 1) };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// Seated, the shins stand in front of the chair.
		Soles[Side].Ankle.X = FMath::Lerp(Soles[Side].Ankle.X, 20.0, In.Sit);
		Soles[Side].Ankle.Y = FMath::Lerp(Soles[Side].Ankle.Y, 12.0 * Sides[Side].Out, In.Sit);
	}

	// The hips are highest when one leg stands straight under them, and never higher than both legs reach.
	const float Moving = Walking(In);
	const float Rest0 = HumanRest[HumanBone::pelvis].Joint.Z;
	float HipHeight = Rest0 - 0.4f - Moving * (2.2f + 1.5f * FMath::Cos((In.Stride - 0.04f) * 2.f * UE_TWO_PI));
	PlaceTorso(Body, In, HipHeight);
	float TooHigh = 0.f;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FHumanSide& S = Sides[Side];
		const FVector Hip = Body.Carry(HumanBone::pelvis, HumanRest[S.Thigh].Joint);
		const float Leg = FVector::Dist(HumanRest[S.Thigh].Joint, HumanRest[S.Shin].Joint) + FVector::Dist(HumanRest[S.Shin].Joint, HumanRest[S.Foot].Joint) - 0.15f;
		const float Room = FMath::Sqrt(FMath::Max(Leg * Leg - FVector::DistSquared2D(Hip, Soles[Side].Ankle), 0.f));
		TooHigh = FMath::Max(TooHigh, float(Hip.Z - Soles[Side].Ankle.Z) - Room);
	}
	if (TooHigh > 0.f && In.Pet < 1.f && In.Sit <= 0.f)
	{
		PlaceTorso(Body, In, HipHeight - TooHigh / (1.f - In.Pet));
	}

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FHumanSide& S = Sides[Side];
		Body.Hang(S.Thigh, FQuat::Identity);
		Body.Reach(S.Thigh, S.Shin, S.Foot, Soles[Side].Ankle, FVector::ForwardVector, FVector(1.f, S.Out * FMath::Lerp(0.08f, 0.3f, In.Pet), 0.f));
		const float Outwards = FMath::Lerp(4.f * (1.f - Moving), 10.f, In.Pet) * S.Out;
		const FQuat Foot = Bent(Soles[Side].Pitch, Outwards);
		Body.Place(S.Foot, Body.Spot(S.Foot), Foot);
		Body.Hang(S.Toes, FQuat::Slerp(Foot, Bent(FMath::Max(Soles[Side].Pitch, 0.f), Outwards), Soles[Side].Flat));
	}
	PlaceHead(Body, In);
	PlaceArm(Body, In, 0);
	PlaceArm(Body, In, 1);
	return Body.Pose;
}
