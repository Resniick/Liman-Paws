#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatClimbComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Core/LimanTags.h"
#include "UI/HudView.h"
#include "World/ClimbArea.h"

namespace
{
	/** A cat in front of a wall that is 60 cm away and has a plant on it. */
	struct FClimbGame : FCatGame
	{
		explicit FClimbGame(float WallHeight = 400.f, bool bPlant = true)
		{
			Wall = SpawnBox(FVector(60.f + 200.f, 0.f, WallHeight / 2.f), FVector(400.f, 600.f, WallHeight));
			if (bPlant)
			{
				Area = Spawn<AClimbArea>(FVector(60.f, 0.f, 0.f));
				Area->Height = WallHeight - 25.f;
			}
			Run(0.4f);
		}

		UCatClimbComponent& Climb() const { return *Cat->FindComponentByClass<UCatClimbComponent>(); }
		float Feet() const { return Cat->GetActorLocation().Z - Cat->GetSimpleCollisionHalfHeight(); }

		void Push(const FVector& Way, float Seconds, float FramesPerSecond = 60.f) const
		{
			Run(Seconds, [&] { Cat->AddMovementInput(Way); }, FramesPerSecond);
		}

		/** Jumps at the plant, and hangs there. */
		bool Start() const
		{
			Push(FVector::ForwardVector, 0.4f);
			Cat->Jump();
			Push(FVector::ForwardVector, 0.6f);
			Run(0.4f);
			return Climb().IsClimbing();
		}

		AStaticMeshActor* Wall = nullptr;
		AClimbArea* Area = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbAreaTest, "LimanPaws.World.ClimbArea.KnowsItsSurface", LimanTestFlags)
bool FClimbAreaTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("ClimbArea"));
	AClimbArea* Flat = Game.Spawn<AClimbArea>(FVector(100.f, 50.f, 10.f));
	const FClimbHold Hold = Flat->At(FVector(20.f, 80.f, 210.f));
	TestTrue(TEXT("The surface is where the leaves end"), Hold.Point.Equals(FVector(86.f, 80.f, 210.f), 0.1f));
	TestTrue(TEXT("and faces the cat"), Hold.Normal.Equals(FVector::BackwardVector, 0.001f));
	TestEqual(TEXT("so high"), Hold.Up, 200.f, 0.1f);
	const auto Near = [&](const FVector& Place) { return AClimbArea::FindNear(*Game.Instance->GetWorld(), Place, 40.f); };
	TestTrue(TEXT("Found from close by"), Near(FVector(60.f, 50.f, 100.f)) == Flat);
	TestNull(TEXT("not from far away"), Near(FVector(20.f, 50.f, 100.f)));
	TestNull(TEXT("beside it"), Near(FVector(60.f, 200.f, 100.f)));
	TestNull(TEXT("above it"), Near(FVector(60.f, 50.f, 450.f)));
	TestNull(TEXT("or from behind the wall"), Near(FVector(130.f, 50.f, 100.f)));

	AClimbArea* Trunk = Game.Spawn<AClimbArea>(FVector(1000.f, 0.f, 0.f), FRotator(0.f, 30.f, 0.f));
	Trunk->Radius = 50.f;
	Trunk->RadiusAtTop = 30.f;
	const FClimbHold Bark = Trunk->At(FVector(1000.f, 90.f, 200.f));
	TestTrue(TEXT("A trunk is round, and thinner higher up"), Bark.Point.Equals(FVector(1000.f, 40.f, 200.f), 0.1f));
	TestTrue(TEXT("and faces every way"), Bark.Normal.Equals(FVector::RightVector, 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbStartTest, "LimanPaws.Cat.Climb.JumpingAtAPlantHoldsOn", LimanTestFlags)
bool FClimbStartTest::RunTest(const FString& Parameters)
{
	{
		FClimbGame Game;
		Game.Push(FVector::ForwardVector, 1.f);
		TestFalse(TEXT("Walking against it is not climbing"), Game.Climb().IsClimbing());
		TestTrue(TEXT("It sees that it could"), Game.Climb().SeesHold(FVector::ForwardVector) && !Game.Climb().SeesHold(FVector::BackwardVector));
		TestTrue(TEXT("and says so"), !ReadHud(*Game.Cat).Hint.IsEmpty());
		Game.Area->bLeadsUp = false;
		TestTrue(TEXT("but only where it leads somewhere"), ReadHud(*Game.Cat).Hint.IsEmpty());
		UTEST_TRUE("Jumping is", Game.Start());
		const float Before = Game.Feet();
		TestTrue(FString::Printf(TEXT("It is off the ground (%.0f)"), Before), Before > 8.f);
		Game.Run(3.f);
		TestTrue(TEXT("Without a push it stays where it is"), Game.Climb().IsClimbing() && FMath::Abs(Game.Feet() - Before) < 1.f);
		TestTrue(TEXT("with its nose to the wall"), FVector::DotProduct(Game.Cat->GetActorForwardVector(), FVector::ForwardVector) > 0.99f);
		TestTrue(TEXT("and does not lie down there"), Game.Cat->GetBehavior()->GetCurrentAction() == ECatAction::None);
	}
	{
		FClimbGame Thick;
		Thick.Area->Depth = 30.f;
		Thick.Push(FVector::ForwardVector, 1.f); // right up to the wall, among the leaves
		TestTrue(TEXT("Also from among thick leaves"), Thick.Start());
	}
	{
		FClimbGame Bare(400.f, false);
		TestFalse(TEXT("Bare walls stay walls"), Bare.Start());
	}
	{
		FClimbGame Past;
		Past.Push(FVector(0.35f, 1.f, 0.f), 0.4f);
		Past.Cat->Jump();
		Past.Push(FVector(-0.5f, 1.f, 0.f), 0.5f);
		TestFalse(TEXT("A jump past it is not one onto it"), Past.Climb().IsClimbing());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbMoveTest, "LimanPaws.Cat.Climb.GoesUpDownAndSideways", LimanTestFlags)
bool FClimbMoveTest::RunTest(const FString& Parameters)
{
	for (const float FramesPerSecond : { 20.f, 60.f, 144.f })
	{
		FClimbGame Game;
		UTEST_TRUE("It climbs", Game.Start());
		const float First = Game.Feet();
		Game.Push(FVector::ForwardVector, 1.5f, FramesPerSecond);
		Game.Run(0.4f);
		const float Second = Game.Feet();
		TestEqual(FString::Printf(TEXT("Towards the wall is up (at %.0f)"), FramesPerSecond), Second - First, Game.Climb().UpSpeed * 1.5f, 20.f);
		Game.Push(FVector::RightVector, 0.8f, FramesPerSecond);
		TestTrue(TEXT("Along it is sideways"), Game.Cat->GetActorLocation().Y > 25.f && FMath::Abs(Game.Feet() - Second) < 3.f);
		Game.Push(FVector::RightVector, 4.f, FramesPerSecond);
		TestTrue(TEXT("no further than the plant"), Game.Climb().IsClimbing() && Game.Cat->GetActorLocation().Y < Game.Area->HalfWidth + 1.f);
		Game.Push(FVector::BackwardVector, 0.6f, FramesPerSecond);
		TestTrue(TEXT("Away from it is down"), Game.Climb().IsClimbing() && Game.Feet() < Second - 25.f);
		Game.Push(FVector::BackwardVector, 3.f, FramesPerSecond);
		TestTrue(TEXT("until it stands on the ground"), !Game.Climb().IsClimbing() && Game.Cat->GetCatMovement()->IsMovingOnGround() && Game.Feet() < 4.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbLetGoTest, "LimanPaws.Cat.Climb.JumpingLetsGo", LimanTestFlags)
bool FClimbLetGoTest::RunTest(const FString& Parameters)
{
	FClimbGame Game;
	UTEST_TRUE("It climbs", Game.Start());
	Game.Push(FVector::ForwardVector, 1.f);
	const float Before = Game.Cat->GetActorLocation().X;
	Game.Cat->Jump();
	Game.Run(1.5f);
	TestTrue(TEXT("It is back on the ground"), !Game.Climb().IsClimbing() && Game.Cat->GetCatMovement()->IsMovingOnGround());
	TestTrue(TEXT("a little away from the wall"), Game.Cat->GetActorLocation().X < Before - 25.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbBalconyTest, "LimanPaws.Cat.Climb.GoesRoundABalcony", LimanTestFlags)
bool FClimbBalconyTest::RunTest(const FString& Parameters)
{
	for (const float Side : { 1.f, -1.f })
	{
		FClimbGame Game;
		Game.SpawnBox(FVector(60.f - 60.f, 40.f * Side, 210.f), FVector(120.f, 160.f, 20.f)); // open for 60 cm on the other side
		UTEST_TRUE("It climbs", Game.Start());
		Game.Push(FVector::ForwardVector, 6.f);
		TestTrue(FString::Printf(TEXT("There is a way beside it (%.0f)"), Game.Feet()), Game.Feet() > 300.f);
	}
	FClimbGame Shut;
	Shut.SpawnBox(FVector(0.f, 0.f, 210.f), FVector(120.f, 600.f, 20.f));
	UTEST_TRUE("It climbs", Shut.Start());
	Shut.Push(FVector::ForwardVector, 4.f);
	const FVector Here = Shut.Cat->GetActorLocation();
	Shut.Push(FVector::ForwardVector, 1.f);
	TestTrue(TEXT("Under one that is as wide as the wall it waits"), Shut.Climb().IsClimbing() && FVector::Dist(Here, Shut.Cat->GetActorLocation()) < 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbObstacleTest, "LimanPaws.Cat.Climb.GoesOverAFlowerBox", LimanTestFlags)
bool FClimbObstacleTest::RunTest(const FString& Parameters)
{
	FClimbGame Game;
	Game.SpawnBox(FVector(60.f - 12.f, 0.f, 150.f), FVector(24.f, 110.f, 20.f));
	UTEST_TRUE("It climbs", Game.Start());
	Game.Push(FVector::ForwardVector, 3.f);
	TestTrue(FString::Printf(TEXT("Something that sticks out does not stop it (%.0f)"), Game.Feet()), Game.Feet() > 200.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbTrunkTest, "LimanPaws.Cat.Climb.GoesRoundATrunk", LimanTestFlags)
bool FClimbTrunkTest::RunTest(const FString& Parameters)
{
	FClimbGame Game(20.f, false);
	Game.SpawnBox(FVector(90.f, 0.f, 200.f), FVector(54.f, 54.f, 400.f));
	Game.Wall->Destroy();
	AClimbArea* Trunk = Game.Spawn<AClimbArea>(FVector(90.f, 0.f, 0.f));
	Trunk->Radius = 40.f;
	Trunk->RadiusAtTop = 30.f;
	UTEST_TRUE("It climbs", Game.Start());
	Game.Push(FVector::ForwardVector, 1.f);
	const auto Aside = [&] { return FVector::CrossProduct(FVector::UpVector, -Game.Climb().GetHold().Normal); };
	Game.Run(2.5f, [&] { Game.Cat->AddMovementInput(Aside()); });
	const FVector Out = (Game.Cat->GetActorLocation() - Trunk->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
	TestTrue(TEXT("Still on the bark"), Game.Climb().IsClimbing() && Out.Size() > 40.f && Out.Size() < 62.f);
	TestTrue(TEXT("but on another side of it"), Out.GetSafeNormal().X > -0.3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbTopTest, "LimanPaws.Cat.Climb.PullsItselfOverTheEdge", LimanTestFlags)
bool FClimbTopTest::RunTest(const FString& Parameters)
{
	int32 Told = 0;
	for (const float FramesPerSecond : { 20.f, 60.f, 144.f })
	{
		for (const bool bParapet : { false, true })
		{
			FClimbGame Game(300.f);
			if (bParapet)
			{
				Game.SpawnBox(FVector(60.f + 11.f, 0.f, 340.f), FVector(22.f, 600.f, 80.f));
				Game.Area->Height = 355.f;
			}
			Game.CountEvents(LimanTags::Cat_Action_Climb, Told);
			UTEST_TRUE("It climbs", Game.Start());
			for (float Time = 0.f; Time < 6.f && (Game.Climb().IsClimbing() || Game.Cat->GetCatMovement()->IsFalling()); Time += 0.1f) { Game.Push(FVector::ForwardVector, 0.1f, FramesPerSecond); }
			Game.Run(0.2f);
			TestTrue(FString::Printf(TEXT("It stands on top at %.0f frames a second (%.0f)"), FramesPerSecond, Game.Feet()),
				Game.Cat->GetCatMovement()->IsMovingOnGround() && Game.Feet() > (bParapet ? 378.f : 298.f));
		}
	}
	TestEqual(TEXT("and tells of it each time"), Told, 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbDownTest, "LimanPaws.Cat.Climb.ClimbsDownFromTheEdge", LimanTestFlags)
bool FClimbDownTest::RunTest(const FString& Parameters)
{
	FClimbGame Game(300.f);
	Game.Cat->TeleportTo(FVector(110.f, 0.f, 320.f), FRotator(0.f, 180.f, 0.f));
	Game.Run(0.3f);
	bool bClimbed = false, bFell = false;
	float Fastest = 0.f;
	FVector Last = Game.Cat->GetActorLocation();
	Game.Run(8.f, [&]
	{
		Game.Cat->AddMovementInput(FVector::BackwardVector);
		bClimbed |= Game.Climb().IsClimbing();
		bFell |= bClimbed && Game.Feet() > 20.f && Game.Cat->GetCatMovement()->IsFalling();
		Fastest = FMath::Max(Fastest, float(FVector::Dist(Last, Game.Cat->GetActorLocation())) * 60.f);
		Last = Game.Cat->GetActorLocation();
	});
	TestTrue(TEXT("It goes over the edge and down the plant"), bClimbed && !bFell);
	TestTrue(FString::Printf(TEXT("without a jerk (%.0f cm/s)"), Fastest), Fastest < 330.f);
	TestTrue(TEXT("to the ground"), Game.Cat->GetCatMovement()->IsMovingOnGround() && Game.Feet() < 4.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbTiredTest, "LimanPaws.Cat.Climb.ATiredCatSlidesDown", LimanTestFlags)
bool FClimbTiredTest::RunTest(const FString& Parameters)
{
	FClimbGame Game(2000.f);
	UTEST_TRUE("It climbs", Game.Start());
	Game.Push(FVector::ForwardVector, 6.f);
	const float Left = Game.Cat->GetStamina()->Get();
	TestTrue(FString::Printf(TEXT("Six meters leave it with some strength (%.0f)"), Left), Left > 33.f && Left < 70.f);
	Game.Push(FVector::ForwardVector, 8.f);
	const float High = Game.Feet();
	Game.Push(FVector::ForwardVector, 1.f);
	TestTrue(TEXT("In the end it slides, however much it wants up"), Game.Climb().IsClimbing() && Game.Feet() < High - 60.f && Game.Feet() > High - 150.f);
	for (int32 Second = 0; Second < 20 && Game.Climb().IsClimbing(); ++Second) { Game.Push(FVector::ForwardVector, 1.f); }
	TestTrue(TEXT("down to the ground"), Game.Cat->GetCatMovement()->IsMovingOnGround());
	TestFalse(TEXT("and does not start again at once"), Game.Start());
	Game.Run(4.f);
	TestTrue(TEXT("but after a rest"), Game.Start());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbPoseTest, "LimanPaws.Cat.Climb.PawsStayOnTheSurface", LimanTestFlags)
bool FClimbPoseTest::RunTest(const FString& Parameters)
{
	FClimbGame Game;
	UTEST_TRUE("It climbs", Game.Start());
	Game.Push(FVector::ForwardVector, 0.5f);
	float Lowest = 1.f, Deepest = 0.f, Slipped = 0.f, Highest = 0.f;
	FVector Before[4];
	bool bDown[4] = {};
	Game.Run(1.5f, [&]
	{
		Game.Cat->AddMovementInput(FVector::ForwardVector);
		const FCatSteps& Steps = Game.Cat->GetPose()->GetSteps();
		const FTransform& Body = Game.Cat->GetPose()->GetComponentTransform();
		const FClimbHold& Hold = Game.Climb().GetHold();
		for (int32 Paw = 0; Paw < 4; ++Paw)
		{
			const FVector At = Steps.InTheWorld(Paw);
			const float Off = FVector::DotProduct(At - Hold.Point, Hold.Normal);
			Deepest = FMath::Min(Deepest, Off);
			Highest = FMath::Max(Highest, Off);
			if (Steps.Paws[Paw].bDown && bDown[Paw]) { Slipped = FMath::Max(Slipped, float(FVector::Dist(At, Before[Paw]))); }
			Before[Paw] = At;
			bDown[Paw] = Steps.Paws[Paw].bDown;
		}
		const FVector Nose = Body.TransformVectorNoScale(Game.Cat->GetPose()->GetPose().Bones[CatBone::head].GetRotation().GetForwardVector());
		Lowest = FMath::Min(Lowest, float(Nose.Z));
		TestTrue(TEXT("Head up, belly to the wall"), Body.GetUnitAxis(EAxis::X).Z > 0.95f && FVector::DotProduct(Body.GetUnitAxis(EAxis::Z), Hold.Normal) > 0.95f);
	});
	TestTrue(FString::Printf(TEXT("It looks where it is going (%.2f)"), Lowest), Lowest > 0.7f);
	TestTrue(FString::Printf(TEXT("No paw in the wall (%.2f)"), Deepest), Deepest > -0.3f);
	TestTrue(FString::Printf(TEXT("They let go and reach (%.2f)"), Highest), Highest > 1.f && Highest < 8.f);
	TestTrue(FString::Printf(TEXT("and those that hold do not slip (%.2f)"), Slipped), Slipped < 0.2f);
	return true;
}

#endif
