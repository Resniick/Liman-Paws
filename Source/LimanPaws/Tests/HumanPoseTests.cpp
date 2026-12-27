#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "NPC/HumanPose.h"
#include "Tests/TestGame.h"

namespace
{
	/** Where a spot of the modelled person ends up when it follows a bone. */
	FVector PlaceOn(const FHumanPose& Pose, int32 Bone, const FVector& Spot)
	{
		return Pose.Bones[Bone].TransformPosition(Spot - HumanPose::Rest(Bone).Joint);
	}

	/** The parts of a sole that touch the ground, left or right: under the heel, under the ball, and the tip. */
	void Sole(const FHumanPose& Pose, int32 Side, FVector (&Spots)[3])
	{
		const int32 Foot = Side == 0 ? HumanBone::foot_l : HumanBone::foot_r, Toes = Side == 0 ? HumanBone::toes_l : HumanBone::toes_r;
		const FVector Ankle = HumanPose::Rest(Foot).Joint, Ball = HumanPose::Rest(Toes).Joint, Tip = HumanPose::Rest(Toes).End;
		Spots[0] = PlaceOn(Pose, Foot, FVector(Ankle.X - 4.5f, Ankle.Y, 0.f));
		Spots[1] = PlaceOn(Pose, Foot, FVector(Ball.X, Ball.Y, 0.f));
		Spots[2] = PlaceOn(Pose, Toes, FVector(Tip.X, Tip.Y, 0.f));
	}

	FHumanPoseInput AnyPerson(FRandomStream& Random)
	{
		FHumanPoseInput In;
		In.Speed = Random.FRandRange(0.f, 150.f);
		In.Stride = Random.FRand();
		In.Time = Random.FRandRange(0.f, 100.f);
		In.Look = Random.FRand();
		In.Pet = Random.FRand();
		In.Huff = Random.FRand();
		In.Blink = Random.FRand();
		In.Smile = Random.FRandRange(-1.f, 1.f);
		In.Brows = Random.FRandRange(-1.f, 1.f);
		In.Seen = FVector(Random.FRandRange(-200.f, 200.f), Random.FRandRange(-200.f, 200.f), Random.FRandRange(0.f, 170.f));
		In.Cat = FVector(Random.FRandRange(-50.f, 60.f), Random.FRandRange(-60.f, 60.f), Random.FRandRange(18.f, 40.f));
		In.Reach[0] = Random.FRand();
		In.Reach[1] = Random.FRand();
		In.Twist = Random.FRandRange(-30.f, 30.f);
		return In;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanPoseReachTest, "LimanPaws.NPC.People.PoseReachesTheCat", LimanTestFlags)
bool FHumanPoseReachTest::RunTest(const FString& Parameters)
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FHumanPoseInput Petting;
		Petting.Pet = 1.f;
		Petting.Reach[Side] = 1.f;
		Petting.Cat = FVector(42.f, Side == 0 ? -6.f : 6.f, 27.f);
		const FHumanPose Pose = HumanPose::Compute(Petting);
		const FVector Palm = HumanPose::Palm(Pose, Side);
		TestTrue(FString::Printf(TEXT("The palm is on the cat's back: %s"), *Palm.ToCompactString()), FVector::Dist(Palm, Petting.Cat) < 0.5f);
		const int32 Hand = Side == 0 ? HumanBone::hand_l : HumanBone::hand_r;
		const FVector Below = (Palm - PlaceOn(Pose, Hand, HumanPose::PalmAt(Side) + HumanPose::BackOfHand(Side) * 5.f)).GetSafeNormal();
		TestTrue(FString::Printf(TEXT("and lies flat on it (%.2f)"), Below.Z), Below.Z < -0.85f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanPoseWholeTest, "LimanPaws.NPC.People.PoseHoldsTogether", LimanTestFlags)
bool FHumanPoseWholeTest::RunTest(const FString& Parameters)
{
	FRandomStream Random(3);
	float Lowest = 0.f, Gap = 0.f;
	FString Where;
	for (int32 Sample = 0; Sample < 1000; ++Sample)
	{
		const FHumanPose Pose = HumanPose::Compute(AnyPerson(Random));
		for (int32 Bone = 1; Bone < HumanBone::Count; ++Bone)
		{
			UTEST_FALSE("Every bone is somewhere", Pose.Bones[Bone].ContainsNaN());
			const FString Name = HumanPose::Rest(Bone).Name.ToString();
			const int32 Parent = HumanPose::Rest(Bone).Parent;
			if (Parent <= 0 || Name.StartsWith(TEXT("brow")) || Name.StartsWith(TEXT("mouth")))
			{
				continue; // Faces are soft.
			}
			const float Apart = FVector::Dist(Pose.Bones[Bone].GetLocation(), PlaceOn(Pose, Parent, HumanPose::Rest(Bone).Joint));
			if (Apart > Gap)
			{
				Gap = Apart;
				Where = Name;
			}
		}
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FVector Spots[3];
			Sole(Pose, Side, Spots);
			Lowest = FMath::Min(Lowest, float(FMath::Min3(Spots[0].Z, Spots[1].Z, Spots[2].Z)));
		}
	}
	TestTrue(FString::Printf(TEXT("Limbs stay in one piece (largest gap %.2f cm, at %s)"), Gap, *Where), Gap < 0.1f);
	TestTrue(FString::Printf(TEXT("Feet stay above ground (lowest %.2f cm)"), Lowest), Lowest > -0.6f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanWalkTest, "LimanPaws.NPC.People.FeetDoNotSlide", LimanTestFlags)
bool FHumanWalkTest::RunTest(const FString& Parameters)
{
	for (const float Speed : { 45.f, 80.f, 110.f, 140.f })
	{
		constexpr int32 Steps = 200;
		const float Forward = HumanPose::CmPerCycle(Speed) / Steps;
		float Worst = 0.f, Highest = 0.f;
		int32 Standing = 0;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FVector Before[3] = {};
			float Slid = 0.f;
			for (int32 Step = 0; Step < 2 * Steps; ++Step)
			{
				FHumanPoseInput In;
				In.Speed = Speed;
				In.Stride = FMath::Frac(float(Step) / Steps);
				FVector Spots[3];
				Sole(HumanPose::Compute(In), Side, Spots);
				bool bDown = false;
				for (int32 Spot = 0; Spot < 3 && Step > 0; ++Spot)
				{
					if (!bDown && Spots[Spot].Z < 0.25f && Before[Spot].Z < 0.25f)
					{
						bDown = true;
						Slid += Spots[Spot].X - Before[Spot].X + Forward;
					}
				}
				Standing += bDown;
				Slid = bDown ? Slid : 0.f;
				Worst = FMath::Max(Worst, FMath::Abs(Slid));
				Highest = FMath::Max(Highest, float(Spots[0].Z));
				Before[0] = Spots[0]; Before[1] = Spots[1]; Before[2] = Spots[2];
			}
		}
		const float Share = float(Standing) / (4 * Steps);
		TestTrue(FString::Printf(TEXT("At %.0f cm/s a foot on the ground stays where it is (slides %.2f cm)"), Speed, Worst), Worst < 1.f);
		TestTrue(FString::Printf(TEXT("and is there a little over half of the time (%.2f)"), Share), Share > 0.52f && Share < 0.7f);
		TestTrue(FString::Printf(TEXT("Heels lift behind (%.1f cm)"), Highest), Highest > 7.f && Highest < 32.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanGazeTest, "LimanPaws.NPC.People.EyesFollow", LimanTestFlags)
bool FHumanGazeTest::RunTest(const FString& Parameters)
{
	const FVector Ahead = FVector::ForwardVector;
	for (const FVector& Seen : { FVector(150.f, 0.f, 20.f), FVector(200.f, 120.f, 20.f), FVector(120.f, -140.f, 60.f), FVector(300.f, 0.f, 165.f) })
	{
		FHumanPoseInput In;
		In.Look = 1.f;
		In.Seen = Seen;
		const FHumanPose Pose = HumanPose::Compute(In);
		for (const int32 Eye : { HumanBone::eye_l, HumanBone::eye_r })
		{
			const float Off = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Pose.Bones[Eye].GetRotation().RotateVector(Ahead), (Seen - Pose.Bones[Eye].GetLocation()).GetSafeNormal())));
			TestTrue(FString::Printf(TEXT("Looks at %s (%.1f degrees off)"), *Seen.ToCompactString(), Off), Off < 5.f);
		}
	}
	FHumanPoseInput Behind;
	Behind.Look = 1.f;
	Behind.Seen = FVector(-200.f, 10.f, 20.f);
	const FVector Face = HumanPose::Compute(Behind).Bones[HumanBone::head].GetRotation().RotateVector(Ahead);
	TestTrue(FString::Printf(TEXT("No head turns all the way round (%.0f degrees)"), Face.Rotation().Yaw), FMath::Abs(Face.Rotation().Yaw) < 75.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanFaceTest, "LimanPaws.NPC.People.FacesMove", LimanTestFlags)
bool FHumanFaceTest::RunTest(const FString& Parameters)
{
	/** How far a spot of the face is above where it would be if the face never moved. */
	const auto Up = [](const FHumanPose& Pose, int32 Bone, const FVector& Spot)
	{
		return Pose.Bones[HumanBone::head].InverseTransformPosition(PlaceOn(Pose, Bone, Spot)).Z + HumanPose::Rest(HumanBone::head).Joint.Z - Spot.Z;
	};
	FHumanPoseInput In;
	In.Blink = 1.f;
	const FVector Lid = HumanPose::Rest(HumanBone::lid_l).Joint + FVector(1.2f, 0.f, 0.55f); // the edge of the upper lid
	TestTrue(TEXT("Lids close"), Up(HumanPose::Compute(In), HumanBone::lid_l, Lid) < -0.8f);
	In.Blink = 0.f;
	TestTrue(TEXT("and open"), Up(HumanPose::Compute(In), HumanBone::lid_l, Lid) > -0.25f);
	In.Smile = 1.f;
	TestTrue(TEXT("A smile lifts the corners of the mouth"), Up(HumanPose::Compute(In), HumanBone::mouth_r, HumanPose::Rest(HumanBone::mouth_r).Joint) > 0.3f);
	In.Smile = -1.f;
	In.Brows = -1.f;
	TestTrue(TEXT("Annoyed, they sink"), Up(HumanPose::Compute(In), HumanBone::mouth_r, HumanPose::Rest(HumanBone::mouth_r).Joint) < -0.2f);
	TestTrue(TEXT("and so do the brows"), Up(HumanPose::Compute(In), HumanBone::brow_r, HumanPose::Rest(HumanBone::brow_r).Joint) < -0.2f);
	const auto Kindness = [&] // how much more the inner end of the brow is lifted than the outer one
	{
		const FVector Middle = HumanPose::Rest(HumanBone::brow_r).Joint;
		return Up(HumanPose::Compute(In), HumanBone::brow_r, Middle - FVector(0.f, 2.f, 0.f)) - Up(HumanPose::Compute(In), HumanBone::brow_r, Middle + FVector(0.f, 2.f, 0.f));
	};
	TestTrue(TEXT("Annoyed, the brows slant down to the nose"), Kindness() < -0.3f);
	In.Brows = 0.4f;
	TestTrue(TEXT("Petting a cat, they slant the other way"), Kindness() > 0.15f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanArmsTest, "LimanPaws.NPC.People.ArmsStayOutside", LimanTestFlags)
bool FHumanArmsTest::RunTest(const FString& Parameters)
{
	for (const float Front : { 0.f, 5.f })
	{
		FHumanPoseInput In;
		In.Front = Front;
		In.Huff = 1.f;
		const FHumanPose Crossed = HumanPose::Compute(In);
		const FVector Left = Crossed.Bones[HumanBone::hand_l].GetLocation(), Right = Crossed.Bones[HumanBone::hand_r].GetLocation();
		TestTrue(FString::Printf(TEXT("Crossed arms are in front of the chest: %s and %s"), *Left.ToCompactString(), *Right.ToCompactString()), FMath::Min(Left.X, Right.X) > 13.f + Front);
		TestTrue(TEXT("each hand past the middle, or nearly"), Left.Y > -5.f && Right.Y < 5.f);
		TestTrue(TEXT("and one over the other"), FMath::Abs(Left.Z - Right.Z) > 3.f || FMath::Abs(Left.X - Right.X) > 4.f);
	}
	for (float Stride = 0.f; Stride < 1.f; Stride += 0.05f)
	{
		FHumanPoseInput In;
		In.Speed = 110.f;
		In.Stride = Stride;
		const FHumanPose Pose = HumanPose::Compute(In);
		TestTrue(TEXT("Swinging hands pass beside the hips"), FMath::Abs(Pose.Bones[HumanBone::hand_l].GetLocation().Y) > 21.f && FMath::Abs(Pose.Bones[HumanBone::hand_r].GetLocation().Y) > 21.f);
	}
	return true;
}

#endif

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanSitTest, "LimanPaws.NPC.People.SitsWithKneesForwardAndFeetDown", LimanTestFlags)

bool FHumanSitTest::RunTest(const FString&)
{
	FHumanPoseInput In;
	const FHumanPose Standing = HumanPose::Compute(In);
	In.Sit = 1.f;
	const FHumanPose Sitting = HumanPose::Compute(In);
	const FVector Hips = Sitting.Bones[HumanBone::pelvis].GetLocation();
	TestTrue(TEXT("The hips come down to a seat"), Hips.Z > 45.f && Hips.Z < 62.f);
	TestTrue(TEXT("and back"), Hips.X < -10.f);
	TestTrue(TEXT("The knees are far in front of them"), Sitting.Bones[HumanBone::shin_l].GetLocation().X > Hips.X + 30.f);
	TestTrue(TEXT("The feet stay on the ground"), FMath::Abs(Sitting.Bones[HumanBone::foot_r].GetLocation().Z - Standing.Bones[HumanBone::foot_r].GetLocation().Z) < 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanHoldTest, "LimanPaws.NPC.People.HoldsAHandWhereAsked", LimanTestFlags)

bool FHumanHoldTest::RunTest(const FString&)
{
	for (const float Sit : { 0.f, 1.f })
	{
		FHumanPoseInput In;
		In.Sit = Sit;
		In.Hold = 1.f;
		In.Held = FVector(32.f, 14.f, Sit > 0.f ? 80.f : 110.f);
		const float Off = FVector::Dist(HumanPose::Palm(HumanPose::Compute(In), 1), In.Held);
		TestTrue(FString::Printf(TEXT("The right palm is there (%.1f cm off)"), Off), Off < 3.f);
	}
	return true;
}

#endif
