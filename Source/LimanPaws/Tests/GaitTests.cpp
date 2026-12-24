#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cat/CatPose.h"
#include "Cat/CatSteps.h"
#include "Cat/CatTail.h"

namespace
{
	const int32 PawBone[4] = { CatBone::fingers_l, CatBone::fingers_r, CatBone::toes_l, CatBone::toes_r };

	/** A cat moving over flat ground without a game around it. */
	struct FTreadmill
	{
		static constexpr float Step = 1.f / 60.f;
		FCatSteps Steps;
		FTransform Body = FTransform::Identity;

		FTreadmill() { Steps.Stand(Body); }

		void Advance(float Speed, float TurnRate = 0.f)
		{
			Body.SetRotation(FRotator(0.f, Body.Rotator().Yaw + TurnRate * Step, 0.f).Quaternion());
			const FVector Velocity = Body.GetRotation().GetForwardVector() * Speed;
			Body.AddToTranslation(Velocity * Step);
			Steps.Advance(Step, Body, Velocity, TurnRate, [](const FVector&) { return 0.f; });
		}

		void Run(float Seconds, float Speed, TFunctionRef<void()> Each, float TurnRate = 0.f)
		{
			for (float Time = 0.f; Time < Seconds; Time += Step)
			{
				Advance(Speed, TurnRate);
				Each();
			}
		}

		FCatPoseInput Input(float Speed, float TurnRate = 0.f) const
		{
			FCatPoseInput In;
			In.Speed = Speed;
			In.TurnRate = TurnRate;
			Steps.Tell(In, Body);
			return In;
		}

		int32 PawsDown() const
		{
			int32 Down = 0;
			for (const FCatPaw& Paw : Steps.Paws) { Down += Paw.bDown; }
			return Down;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitSlideTest, "LimanPaws.Cat.Gait.PawsDoNotSlide", LimanTestFlags)
bool FGaitSlideTest::RunTest(const FString& Parameters)
{
	struct FRun { float Speed, TurnRate; };
	for (const FRun& Run : { FRun{ 30.f, 0.f }, FRun{ 60.f, 0.f }, FRun{ 100.f, 0.f }, FRun{ 100.f, 90.f }, FRun{ 165.f, 0.f }, FRun{ 200.f, 0.f }, FRun{ 240.f, 0.f }, FRun{ 340.f, 0.f }, FRun{ 420.f, 0.f } })
	{
		FTreadmill Mill;
		Mill.Run(2.f, Run.Speed, [] {}, Run.TurnRate);
		FVector Landed[4];
		bool bWasDown[4] = {};
		float Worst = 0.f;
		int32 WorstPaw = 0;
		Mill.Run(3.f, Run.Speed, [&]
		{
			const FCatPose Pose = CatPose::Compute(Mill.Input(Run.Speed, Run.TurnRate));
			for (int32 Paw = 0; Paw < 4; ++Paw)
			{
				// What is drawn, not what was planned: the leg must reach the spot.
				const FVector Drawn = Mill.Body.TransformPosition(Pose.Bones[PawBone[Paw]].GetLocation());
				const bool bDown = Mill.Steps.Paws[Paw].bDown;
				if (bDown && !bWasDown[Paw])
				{
					Landed[Paw] = Drawn;
				}
				else if (bDown && FVector::Dist2D(Drawn, Landed[Paw]) > Worst)
				{
					Worst = FVector::Dist2D(Drawn, Landed[Paw]);
					WorstPaw = Paw;
				}
				bWasDown[Paw] = bDown;
			}
		}, Run.TurnRate);
		TestTrue(FString::Printf(TEXT("At %.0f cm/s, turning %.0f degrees/s, a paw on the ground stays there (paw %d moved %.2f cm)"), Run.Speed, Run.TurnRate, WorstPaw, Worst), Worst < 1.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitBeatTest, "LimanPaws.Cat.Gait.WalkIsFourBeats", LimanTestFlags)
bool FGaitBeatTest::RunTest(const FString& Parameters)
{
	FTreadmill Mill;
	Mill.Run(2.f, 100.f, [] {});
	TArray<TPair<int32, float>> Landings;
	bool bWasDown[4] = { true, true, true, true };
	float Time = 0.f;
	int32 Fewest = 4;
	Mill.Run(2.f, 100.f, [&]
	{
		Time += FTreadmill::Step;
		Fewest = FMath::Min(Fewest, Mill.PawsDown());
		for (int32 Paw = 0; Paw < 4; ++Paw)
		{
			if (Mill.Steps.Paws[Paw].bDown && !bWasDown[Paw]) { Landings.Emplace(Paw, Time); }
			bWasDown[Paw] = Mill.Steps.Paws[Paw].bDown;
		}
	});
	UTEST_TRUE("Several strides were taken", Landings.Num() >= 12);
	const float Beat = (Landings.Last().Value - Landings[0].Value) / (Landings.Num() - 1);
	// Hind left, front left, hind right, front right.
	const int32 Next[4] = { 3, 2, 0, 1 };
	for (int32 Index = 1; Index < Landings.Num(); ++Index)
	{
		TestEqual(TEXT("The paw that lands after the other"), Landings[Index].Key, Next[Landings[Index - 1].Key]);
		TestEqual(TEXT("Seconds between two paws landing"), Landings[Index].Value - Landings[Index - 1].Value, Beat, 0.035f);
	}
	TestTrue(FString::Printf(TEXT("A walking cat always stands on two paws or more (fewest: %d)"), Fewest), Fewest >= 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitPrintTest, "LimanPaws.Cat.Gait.HindPawsLandInFrontPrints", LimanTestFlags)
bool FGaitPrintTest::RunTest(const FString& Parameters)
{
	FTreadmill Mill;
	Mill.Run(3.f, 60.f, [] {});
	FVector Print[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bWasDown[4] = { true, true, true, true };
	int32 Checked = 0;
	Mill.Run(4.f, 60.f, [&]
	{
		for (int32 Paw = 0; Paw < 4; ++Paw)
		{
			const FCatPaw& Now = Mill.Steps.Paws[Paw];
			if (Now.bDown && !bWasDown[Paw])
			{
				if (Paw < 2)
				{
					Print[Paw] = Now.Place;
				}
				else if (!Print[Paw - 2].IsZero())
				{
					++Checked;
					TestTrue(FString::Printf(TEXT("The hind paw lands in the print of the front paw (%.1f cm off)"), FVector::Dist2D(Now.Place, Print[Paw - 2])), FVector::Dist2D(Now.Place, Print[Paw - 2]) < 3.f);
				}
			}
			bWasDown[Paw] = Now.bDown;
		}
	});
	return TestTrue(TEXT("Hind paws landed"), Checked >= 6);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitGallopTest, "LimanPaws.Cat.Gait.GallopLeavesTheGround", LimanTestFlags)
bool FGaitGallopTest::RunTest(const FString& Parameters)
{
	const auto ShareInTheAir = [](float Speed)
	{
		FTreadmill Mill;
		Mill.Run(2.f, Speed, [] {});
		int32 Frames = 0, Flying = 0;
		Mill.Run(3.f, Speed, [&] { ++Frames; Flying += Mill.PawsDown() == 0; });
		return float(Flying) / Frames;
	};
	const float Gallop = ShareInTheAir(420.f);
	TestTrue(FString::Printf(TEXT("A galloping cat flies much of the time (%.2f)"), Gallop), Gallop > 0.3f && Gallop < 0.65f);
	TestEqual(TEXT("A walking cat never does"), ShareInTheAir(100.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitBoundTest, "LimanPaws.Cat.Gait.SprintIsARowOfLeaps", LimanTestFlags)
bool FGaitBoundTest::RunTest(const FString& Parameters)
{
	FTreadmill Mill;
	Mill.Run(2.f, 420.f, [] {});
	float Lowest = 100.f, Highest = 0.f, Straight = 0.f, Folded = 1000.f, PushedApart = 0.f;
	float LandedAt[2] = {};
	bool bWasDown[2] = { true, true };
	float Time = 0.f;
	Mill.Run(3.f, 420.f, [&]
	{
		Time += FTreadmill::Step;
		const FCatPose Pose = CatPose::Compute(Mill.Input(420.f));
		const float Back = Pose.Bones[CatBone::spine2].GetLocation().Z;
		Lowest = FMath::Min(Lowest, Back);
		Highest = FMath::Max(Highest, Back);
		const float Paws = Pose.Bones[CatBone::fingers_l].GetLocation().X - Pose.Bones[CatBone::toes_l].GetLocation().X;
		Straight = FMath::Max(Straight, Paws);
		Folded = FMath::Min(Folded, Paws);
		for (const int32 Side : { 0, 1 })
		{
			const FCatPaw& Paw = Mill.Steps.Paws[2 + Side];
			if (Paw.bDown && !bWasDown[Side]) { LandedAt[Side] = Time; }
			bWasDown[Side] = Paw.bDown;
		}
		if (LandedAt[0] > 0.f && LandedAt[1] > LandedAt[0]) { PushedApart = FMath::Max(PushedApart, LandedAt[1] - LandedAt[0]); }
	});
	TestTrue(FString::Printf(TEXT("The back rises and sinks with every leap (%.1f cm)"), Highest - Lowest), Highest - Lowest > 5.f);
	TestTrue(FString::Printf(TEXT("The paws reach far apart (%.0f cm) and gather under the cat (%.0f cm)"), Straight, Folded), Straight > 42.f && Folded < 6.f);
	TestTrue(FString::Printf(TEXT("Both hind paws push off nearly together (%.3f s apart)"), PushedApart), PushedApart < 0.06f);
	const FCatGait Gait = CatPose::GaitAt(420.f);
	return TestTrue(FString::Printf(TEXT("Each leap is longer than the cat (%.0f cm)"), 420.f / Gait.Strides), 420.f / Gait.Strides > 140.f);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitStopTest, "LimanPaws.Cat.Gait.StopsOnFourPaws", LimanTestFlags)
bool FGaitStopTest::RunTest(const FString& Parameters)
{
	for (const float Speed : { 60.f, 100.f, 240.f, 420.f })
	{
		FTreadmill Mill;
		Mill.Run(1.37f, Speed, [] {});
		Mill.Run(1.2f, 0.f, [] {});
		TestEqual(TEXT("Paws on the ground after stopping"), Mill.PawsDown(), 4);
		FVector Before[4];
		for (int32 Paw = 0; Paw < 4; ++Paw) { Before[Paw] = Mill.Steps.Paws[Paw].Place; }
		Mill.Run(1.f, 0.f, [] {});
		for (int32 Paw = 0; Paw < 4; ++Paw)
		{
			TestEqual(TEXT("A cat that stands still does not shuffle"), Mill.Steps.Paws[Paw].Place, Before[Paw]);
		}
	}
	return true;
}

namespace
{
	/** Where the paws are after two seconds of running, at a frame rate. */
	FCatSteps After(float Speed, float FramesPerSecond)
	{
		FCatSteps Steps;
		FTransform Body = FTransform::Identity;
		Steps.Stand(Body);
		for (int32 Frame = 0; Frame < FMath::RoundToInt(2.f * FramesPerSecond); ++Frame)
		{
			Body.AddToTranslation(FVector(Speed / FramesPerSecond, 0.f, 0.f));
			Steps.Advance(1.f / FramesPerSecond, Body, FVector(Speed, 0.f, 0.f), 0.f, [](const FVector&) { return 0.f; });
		}
		return Steps;
	}

	/** Any mix of states, also ones that should never meet. */
	FCatPoseInput AnyInput(FRandomStream& Random)
	{
		FTreadmill Mill;
		const float Speed = Random.FRandRange(0.f, 420.f);
		const float TurnRate = Random.FRandRange(-600.f, 600.f);
		Mill.Run(Random.FRandRange(0.2f, 0.8f), Speed, [] {}, TurnRate);
		FCatPoseInput In = Mill.Input(Speed, TurnRate);
		In.Time = Random.FRandRange(0.f, 1000.f);
		In.VerticalSpeed = Random.FRandRange(-600.f, 600.f);
		for (float* Value : { &In.Air, &In.Crouch, &In.Loaf, &In.Groom, &In.Purr, &In.Swipe, &In.Squash, &In.Gather })
		{
			*Value = Random.FRand() < 0.5f ? 0.f : Random.FRand();
		}
		In.RubSide = Random.FRandRange(-1.f, 1.f);
		In.TailRaise = Random.FRand();
		In.TailSwing = Random.FRandRange(-30.f, 30.f);
		return In;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitBonesTest, "LimanPaws.Cat.Gait.BonesKeepTheirLength", LimanTestFlags)
bool FGaitBonesTest::RunTest(const FString& Parameters)
{
	using namespace CatBone;
	const int32 Chain[][2] = {
		{ spine1, spine2 }, { spine2, chest }, { chest, neck1 }, { neck1, neck2 }, { neck2, head }, { head, jaw }, { head, ear_l }, { head, ear_r },
		{ upperarm_l, forearm_l }, { forearm_l, hand_l }, { hand_l, fingers_l }, { upperarm_r, forearm_r }, { forearm_r, hand_r }, { hand_r, fingers_r },
		{ pelvis, thigh_l }, { thigh_l, shin_l }, { shin_l, foot_l }, { foot_l, toes_l }, { pelvis, thigh_r }, { thigh_r, shin_r }, { shin_r, foot_r }, { foot_r, toes_r },
		{ pelvis, tail1 }, { tail1, tail2 }, { tail2, tail3 }, { tail3, tail4 }, { tail4, tail5 }, { tail5, tail6 }, { tail6, tail7 }, { tail7, tail8 }
	};
	FRandomStream Random(7);
	float Worst = 0.f;
	int32 WorstBone = 0;
	bool bValid = true;
	for (int32 Sample = 0; Sample < 1500; ++Sample)
	{
		const FCatPose Pose = CatPose::Compute(AnyInput(Random));
		for (const FTransform& Bone : Pose.Bones) { bValid &= Bone.IsValid(); }
		for (const auto& Pair : Chain)
		{
			const float Rest = FVector::Dist(CatPose::Rest(Pair[0]).Joint, CatPose::Rest(Pair[1]).Joint);
			const float Error = FMath::Abs(float(FVector::Dist(Pose.Bones[Pair[0]].GetLocation(), Pose.Bones[Pair[1]].GetLocation())) - Rest);
			if (Error > Worst) { Worst = Error; WorstBone = Pair[1]; }
		}
	}
	TestTrue(TEXT("Every bone has a valid place"), bValid);
	return TestTrue(FString::Printf(TEXT("Bones neither stretch nor come apart (worst: %.3f cm at %s)"), Worst, *CatPose::Rest(WorstBone).Name.ToString()), Worst < 0.05f);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitFrameRateTest, "LimanPaws.Cat.Gait.StepsAlikeOnASlowPc", LimanTestFlags)
bool FGaitFrameRateTest::RunTest(const FString& Parameters)
{
	for (const float Speed : { 100.f, 420.f })
	{
		const FCatSteps Smooth = After(Speed, 60.f), Slow = After(Speed, 10.f);
		for (int32 Paw = 0; Paw < 4; ++Paw)
		{
			TestEqual(FString::Printf(TEXT("Paw %d at %.0f cm/s"), Paw, Speed), Slow.Paws[Paw].Place, Smooth.Paws[Paw].Place, 2.f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitTeleportTest, "LimanPaws.Cat.Gait.PawsComeAlongWhenTheCatIsMoved", LimanTestFlags)
bool FGaitTeleportTest::RunTest(const FString& Parameters)
{
	FTreadmill Mill;
	Mill.Run(1.f, 100.f, [] {});
	Mill.Body.AddToTranslation(FVector(5000.f, 0.f, 0.f));
	Mill.Advance(0.f);
	for (int32 Paw = 0; Paw < 4; ++Paw)
	{
		TestEqual(TEXT("A paw"), Mill.Steps.Paws[Paw].Place, Mill.Body.TransformPosition(CatPose::StandingPaw(Paw)), 0.1f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitKneeTest, "LimanPaws.Cat.Gait.KneesStayUnderTheBack", LimanTestFlags)
bool FGaitKneeTest::RunTest(const FString& Parameters)
{
	for (const float Speed : { 60.f, 100.f, 200.f, 240.f, 340.f, 420.f })
	{
		FTreadmill Mill;
		Mill.Run(2.f, Speed, [] {});
		float Highest = -100.f;
		Mill.Run(2.f, Speed, [&]
		{
			const FCatPose Pose = CatPose::Compute(Mill.Input(Speed));
			for (const int32 Side : { 0, 1 })
			{
				const int32 Knee = Side ? CatBone::shin_r : CatBone::shin_l, Hip = Side ? CatBone::thigh_r : CatBone::thigh_l;
				Highest = FMath::Max(Highest, float(Pose.Bones[Knee].GetLocation().Z - Pose.Bones[Hip].GetLocation().Z));
			}
		});
		TestTrue(FString::Printf(TEXT("At %.0f cm/s a folded knee stays well below the hip (%.1f cm)"), Speed, Highest), Highest < -2.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitLandingTest, "LimanPaws.Cat.Gait.LandsOnAllPaws", LimanTestFlags)
bool FGaitLandingTest::RunTest(const FString& Parameters)
{
	// The last moment of a fall is a little above the ground. The next one is on it, and the cat stands still.
	FTreadmill Mill;
	Mill.Steps.Stand(FTransform(FVector(0.f, 0.f, 6.f)));
	Mill.Advance(0.f);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		TestEqual(FString::Printf(TEXT("Height of paw %d above the ground"), Index), float(Mill.Steps.Paws[Index].Place.Z), 0.f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGaitGroundTest, "LimanPaws.Cat.Gait.StaysAboveTheGround", LimanTestFlags)
bool FGaitGroundTest::RunTest(const FString& Parameters)
{
	FRandomStream Random(11);
	float Lowest = 100.f;
	int32 LowestBone = 0;
	for (int32 Sample = 0; Sample < 1500; ++Sample)
	{
		FCatPoseInput In = AnyInput(Random);
		In.Air = 0.f; // In the air there is no ground to respect.
		const FCatPose Pose = CatPose::Compute(In);
		for (int32 Bone = 1; Bone < CatBone::Count; ++Bone)
		{
			if (Pose.Bones[Bone].GetLocation().Z < Lowest) { Lowest = Pose.Bones[Bone].GetLocation().Z; LowestBone = Bone; }
		}
	}
	TestTrue(FString::Printf(TEXT("Nothing sinks into the ground (lowest: %.2f cm, %s)"), Lowest, *CatPose::Rest(LowestBone).Name.ToString()), Lowest > 0.3f);

	const FCatPose Standing = CatPose::Compute(FCatPoseInput());
	for (const int32 Bone : PawBone)
	{
		TestEqual(TEXT("A standing cat has every paw on the ground"), float(Standing.Bones[Bone].GetLocation().Z), float(CatPose::Rest(Bone).Joint.Z), 0.1f);
	}
	return true;
}

namespace
{
	/** How steeply the tail points up from root to tip, in degrees, and how far to the side its tip is, in cm. */
	FVector2f TailOf(const FCatPose& Pose)
	{
		const FVector Way = Pose.Bones[CatBone::tail8].GetLocation() - Pose.Bones[CatBone::tail1].GetLocation();
		return FVector2f(FMath::RadiansToDegrees(FMath::Atan2(Way.Z, Way.Size2D())), Way.Y);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTailWalkTest, "LimanPaws.Cat.Tail.HangsLowAndMovesOnAWalk", LimanTestFlags)
bool FTailWalkTest::RunTest(const FString& Parameters)
{
	FTreadmill Mill;
	FCatTail Tail(3);
	float Time = 0.f, Up = 0.f, Lowest = 90.f, Highest = -90.f, Quietest = 100.f, Fastest = 0.f;
	float Left = 0.f, Right = 0.f, Window = 0.f, LastSide = 0.f;
	Mill.Run(90.f, 100.f, [&]
	{
		Tail.Advance(FTreadmill::Step, 0.f, false);
		FCatPoseInput In = Mill.Input(100.f);
		In.Time = Time += FTreadmill::Step;
		In.TailRaise = Tail.Raise;
		In.TailSwing = Tail.Swing;
		const FVector2f Now = TailOf(CatPose::Compute(In));
		Up += Now.X > 45.f ? FTreadmill::Step : 0.f;
		Lowest = FMath::Min(Lowest, Now.X);
		Highest = FMath::Max(Highest, Now.X);
		Fastest = FMath::Max(Fastest, Time > 0.1f ? FMath::Abs(Now.Y - LastSide) / FTreadmill::Step : 0.f);
		LastSide = Now.Y;
		Left = FMath::Min(Left, Now.Y);
		Right = FMath::Max(Right, Now.Y);
		if ((Window += FTreadmill::Step) > 3.f)
		{
			Quietest = FMath::Min(Quietest, Right - Left);
			Left = Right = Now.Y;
			Window = 0.f;
		}
	});
	TestTrue(FString::Printf(TEXT("It seldom points up (%.0f of 90 s)"), Up), Up < 12.f);
	TestTrue(FString::Printf(TEXT("It is not always as high (%.0f to %.0f degrees)"), Lowest, Highest), Highest - Lowest > 25.f && Lowest < 5.f);
	TestTrue(FString::Printf(TEXT("The tip always sways (at least %.1f cm in 3 s)"), Quietest), Quietest > 5.f);
	return TestTrue(FString::Printf(TEXT("without jerks (%.0f cm/s)"), Fastest), Fastest < 90.f);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTailGreetTest, "LimanPaws.Cat.Tail.GoesUpToGreetAndSwingsAfterTurns", LimanTestFlags)
bool FTailGreetTest::RunTest(const FString& Parameters)
{
	for (const float FramesPerSecond : { 60.f, 10.f })
	{
		FCatTail Tail;
		const auto Run = [&](float Seconds, float TurnRate, bool bGreeting, TFunctionRef<void()> Each)
		{
			for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * FramesPerSecond); ++Frame) { Tail.Advance(1.f / FramesPerSecond, TurnRate, bGreeting); Each(); }
		};
		Run(1.5f, 0.f, true, [] {});
		FCatPoseInput In;
		In.TailRaise = Tail.Raise;
		const float Steep = TailOf(CatPose::Compute(In)).X;
		TestTrue(FString::Printf(TEXT("Up for someone it likes (%.0f degrees)"), Steep), Steep > 60.f);
		Run(6.f, 0.f, false, [] {});
		TestTrue(TEXT("and down again after"), Tail.Raise < 0.65f);

		Run(1.f, 300.f, false, [] {});
		TestTrue(FString::Printf(TEXT("In a turn it trails (%.0f degrees)"), Tail.Swing), Tail.Swing > 12.f && Tail.Swing < 32.f);
		float Past = 0.f;
		Run(4.f, 0.f, false, [&] { Past = FMath::Min(Past, Tail.Swing); });
		TestTrue(FString::Printf(TEXT("then swings past (%.1f)"), Past), Past < -3.f);
		TestEqual(TEXT("and comes to rest"), Tail.Swing, 0.f, 0.5f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLidsTest, "LimanPaws.Cat.Eyes.HalfClosedWhilePurring", LimanTestFlags)
bool FLidsTest::RunTest(const FString& Parameters)
{
	const auto Watch = [](float Purr, float Gather)
	{
		FVector3f Seen(1.f, 0.f, 0.f); // most open, most closed, mean
		for (int32 Frame = 0; Frame < 3600; ++Frame)
		{
			FCatPoseInput In;
			In.Time = Frame / 60.f;
			In.Purr = Purr;
			In.Gather = Gather;
			const float Lids = CatPose::Compute(In).Lids;
			Seen = FVector3f(FMath::Min(Seen.X, Lids), FMath::Max(Seen.Y, Lids), Seen.Z + Lids / 3600.f);
		}
		return Seen;
	};
	const FVector3f Purring = Watch(1.f, 0.f), Awake = Watch(0.f, 0.f), Leaping = Watch(0.f, 1.f);
	TestTrue(FString::Printf(TEXT("Purring it squints all the time (at least %.2f)"), Purring.X), Purring.X > 0.35f);
	TestTrue(FString::Printf(TEXT("half closed, not asleep (%.2f)"), Purring.Z), Purring.Z < 0.75f);
	TestTrue(TEXT("and slowly closes them now and then"), Purring.Y > 0.99f);
	TestTrue(FString::Printf(TEXT("Otherwise they are open (%.3f)"), Awake.Z), Awake.X == 0.f && Awake.Z < 0.08f);
	TestTrue(TEXT("and it blinks"), Awake.Y > 0.9f);

	// The rims of both lids, in the middle of the opening, come together over the eyeball.
	const auto Rim = [](int32 Lid, float Purr, float Time)
	{
		FCatPoseInput In;
		In.Purr = Purr;
		In.Time = Time;
		const bool bUpper = Lid == CatBone::lid_up_l || Lid == CatBone::lid_up_r;
		const FCatPose Pose = CatPose::Compute(In);
		const FTransform Head = Pose.Bones[CatBone::head];
		const FVector Turned = Head.GetRotation().Inverse().RotateVector(Pose.Bones[Lid].GetRotation().RotateVector(FVector(1.f, 0.f, bUpper ? 0.44f : -0.48f).GetSafeNormal()));
		return float(Turned.Z);
	};
	constexpr float Shut = 0.75f; // seconds: in the middle of a slow blink
	for (const bool bLeft : { true, false })
	{
		const int32 Up = bLeft ? CatBone::lid_up_l : CatBone::lid_up_r, Low = bLeft ? CatBone::lid_low_l : CatBone::lid_low_r;
		TestTrue(TEXT("Open, the lids are apart"), Rim(Up, 0.f, Shut) - Rim(Low, 0.f, Shut) > 0.7f);
		TestTrue(FString::Printf(TEXT("Closed, they meet (%.2f, %.2f)"), Rim(Up, 1.f, Shut), Rim(Low, 1.f, Shut)), FMath::Abs(Rim(Up, 1.f, Shut) - Rim(Low, 1.f, Shut)) < 0.12f);
	}
	return TestTrue(TEXT("but never while it aims for a jump"), Leaping.Y < 0.01f);
}

#endif
