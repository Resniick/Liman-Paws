#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/LimanTags.h"
#include "NPC/HumanCharacter.h"
#include "NPC/HumanPoseComponent.h"
#include "NPC/MoodTrustComponent.h"

namespace
{
	/** Someone standing a metre in front of the cat, looking at it. */
	struct FRubGame : FCatGame
	{
		FRubGame()
		{
			Person = Spawn<AHumanCharacter>(FVector(100.f, 0.f, 92.f));
			Person->SetActorRotation(FRotator(0.f, 180.f, 0.f));
			Run(0.3f);
		}

		void Purr(float Seconds, TFunctionRef<void()> Each = [] {})
		{
			Run(Seconds, [&]
			{
				Each();
				Cat->GetBehavior()->RequestAction(ECatAction::Purr);
			});
		}

		/** The cat rubs until it is petted. */
		bool PurrUntilPetted()
		{
			Person->GetMoodTrust()->HandleCatEvent({ LimanTags::Cat_Action_Meow_Chirp, Cat, nullptr, Cat->GetActorLocation(), 1.f });
			for (int32 Try = 0; Try < 80 && !Person->IsPetting(); ++Try)
			{
				Purr(0.1f);
			}
			return Person->IsPetting();
		}

		/** Between the cat's side and the nearest leg, in cm. Below zero they are inside each other. */
		float Gap() const
		{
			const UCatInterestComponent& Legs = *Person->FindComponentByClass<UCatInterestComponent>();
			const FTransform& Ground = Cat->GetPose()->GetComponentTransform();
			const FCatPose& Pose = Cat->GetPose()->GetPose();
			const FVector Flat(1.f, 1.f, 0.f);
			const FVector Rump = Ground.TransformPosition(Pose.Bones[CatBone::pelvis].GetLocation()) * Flat;
			const FVector Shoulders = Ground.TransformPosition(Pose.Bones[CatBone::neck1].GetLocation()) * Flat;
			float Nearest = 1000.f;
			for (const FVector& Leg : Legs.Legs)
			{
				Nearest = FMath::Min(Nearest, float(FMath::PointDistToSegment(Leg * Flat, Rump, Shoulders)) - Legs.LegRadius - UCatPoseComponent::Flank);
			}
			return Nearest;
		}

		/** How far the outer half of the tail is from the person, in cm. Below zero it is inside. */
		float TailGap() const
		{
			const TStaticArray<FVector4, UCatPoseComponent::Balls> Balls = Cat->GetPose()->GetBalls();
			float Nearest = 1000.f;
			for (int32 Ball = UCatPoseComponent::Balls - 2; Ball < UCatPoseComponent::Balls; ++Ball)
			{
				FVector Out;
				Nearest = FMath::Min(Nearest, UCatInterestComponent::GapTo(Person->FindComponentByClass<UCatInterestComponent>()->Body, FVector(Balls[Ball]), Out));
			}
			return Nearest;
		}

		/** How far the cheeks and nose are from the person, in cm. A little below zero they press into the clothes. */
		float HeadGap() const
		{
			const UCatPoseComponent& Pose = *Cat->GetPose();
			const FCatBoneRest& Rest = CatPose::Rest(CatBone::head);
			const FVector Nose = Pose.GetComponentTransform().TransformPosition(Pose.GetPose().Bones[CatBone::head].TransformPosition(Rest.End - Rest.Joint));
			const FVector4 Ball = Pose.GetBalls()[0];
			const TConstArrayView<FCatBodyPart> Body = Person->FindComponentByClass<UCatInterestComponent>()->Body;
			FVector Out;
			return FMath::Min(UCatInterestComponent::GapTo(Body, FVector(Ball), Out) - float(Ball.W), UCatInterestComponent::GapTo(Body, Nose, Out));
		}

		/** How many of the paws on the ground stand in a shoe. */
		int32 PawsInShoes() const
		{
			int32 Found = 0;
			for (const FCatPaw& Paw : Cat->GetPose()->GetSteps().Paws)
			{
				FVector Out;
				Found += Paw.bDown && UCatInterestComponent::GapTo(Person->FindComponentByClass<UCatInterestComponent>()->Shoes, Paw.Place + FVector(0.f, 0.f, 3.f), Out) < 0.f;
			}
			return Found;
		}

		float PersonYaw() const { return Person->GetActorRotation().Yaw; }

		AHumanCharacter* Person;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRubTouchTest, "LimanPaws.Cat.Rub.TouchesTheLegs", LimanTestFlags)
bool FRubTouchTest::RunTest(const FString& Parameters)
{
	FRubGame Game;
	UTEST_EQUAL("A person has two legs", Game.Person->FindComponentByClass<UCatInterestComponent>()->Legs.Num(), 2);
	Game.Purr(2.5f);
	float Widest = -100.f, Deepest = 100.f, Walked = 0.f;
	const auto Angle = [&] { return (Game.Cat->GetActorLocation() - Game.Person->GetActorLocation()).Rotation().Yaw; };
	float Last = Angle();
	Game.Purr(8.f, [&]
	{
		Widest = FMath::Max(Widest, Game.Gap());
		Deepest = FMath::Min(Deepest, Game.Gap());
		Walked += FMath::Abs(FRotator::NormalizeAxis(Angle() - Last));
		Last = Angle();
	});
	TestTrue(FString::Printf(TEXT("The flank stays against a leg (widest gap %.1f cm)"), Widest), Widest < 2.f);
	TestTrue(FString::Printf(TEXT("without going into it (deepest %.1f cm)"), Deepest), Deepest > -1.5f);
	TestTrue(FString::Printf(TEXT("all the way round (%.0f degrees)"), Walked), Walked > 360.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRubTailTest, "LimanPaws.Cat.Rub.StaysOutOfPeople", LimanTestFlags)
bool FRubTailTest::RunTest(const FString& Parameters)
{
	for (const int32 Chance : { 0, 3, 8 }) // The tail has moods, and hands start somewhere else in their rhythm.
	{
		FMath::RandInit(Chance * 7919);
		FRubGame Game;
		const auto Watch = [&](const TCHAR* When, float Seconds)
		{
			int32 Frames = 0, Inside = 0, Trodden = 0, Hidden = 0, Touching = 0;
			float Deepest = 1000.f, Buried = 1000.f;
			Game.Purr(Seconds, [&]
			{
				++Frames;
				const float Head = Game.HeadGap(), Tail = Game.TailGap();
				Buried = FMath::Min(Buried, Head);
				Hidden += Head < -1.5f;
				Touching += Head > -1.5f && Head < 1.5f;
				Deepest = FMath::Min(Deepest, Tail);
				Inside += Tail < -0.5f;
				Trodden += Game.PawsInShoes();
			});
			TestTrue(FString::Printf(TEXT("%s: the tail stays outside (%.0f %% of the time inside, deepest %.1f cm)"), When, 100.f * Inside / Frames, -Deepest), Inside < 0.03f * Frames && Deepest > -3.f);
			TestTrue(FString::Printf(TEXT("%s: the head stays outside (%.0f %% of the time inside, deepest %.1f cm)"), When, 100.f * Hidden / Frames, -Buried), Hidden < 0.03f * Frames && Buried > -3.f);
			TestTrue(FString::Printf(TEXT("%s: but a cheek goes along the legs (%.0f %% of the time)"), When, 100.f * Touching / Frames), Touching > 0.06f * Frames);
			TestTrue(FString::Printf(TEXT("%s: and no paw is in a shoe (%.1f %%)"), When, 25.f * Trodden / Frames), Trodden < 0.02f * Frames);
		};
		Game.Purr(3.f);
		Watch(TEXT("Rubbing"), 6.f);
		UTEST_TRUE("The cat is petted", Game.PurrUntilPetted());
		Game.Purr(0.8f);
		Watch(TEXT("Petted"), Game.Person->PetSeconds - 1.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRubBlockedTest, "LimanPaws.Cat.Rub.OnlyCountsAtTheLegs", LimanTestFlags)
bool FRubBlockedTest::RunTest(const FString& Parameters)
{
	FRubGame Game;
	AActor* Wall = Game.SpawnBox(FVector(50.f, 0.f, 50.f), FVector(10.f, 1200.f, 100.f));
	TestFalse(TEXT("Nobody pets a cat on the other side of a wall"), Game.PurrUntilPetted());
	Wall->Destroy();
	TestTrue(TEXT("but they do once it gets to them"), Game.PurrUntilPetted());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRubTurnTest, "LimanPaws.Cat.Rub.TurnsRoundWhenSomethingIsInTheWay", LimanTestFlags)
bool FRubTurnTest::RunTest(const FString& Parameters)
{
	FRubGame Game;
	Game.SpawnBox(FVector(126.f, 0.f, 50.f), FVector(16.f, 400.f, 100.f)); // Too close behind the legs to get through.
	Game.Purr(3.f);
	float Lowest = 360.f, Highest = -360.f, StillFor = 0.f, Longest = 0.f;
	Game.Purr(14.f, [&]
	{
		const float Angle = FRotator::NormalizeAxis((Game.Cat->GetActorLocation() - Game.Person->GetActorLocation()).Rotation().Yaw - 180.f);
		Lowest = FMath::Min(Lowest, Angle);
		Highest = FMath::Max(Highest, Angle);
		StillFor = Game.Cat->GetVelocity().Size2D() < 5.f ? StillFor + 1.f / 60.f : 0.f;
		Longest = FMath::Max(Longest, StillFor);
	});
	TestTrue(FString::Printf(TEXT("It rubs along both sides (%.0f to %.0f degrees)"), Lowest, Highest), Lowest < -40.f && Highest > 40.f);
	TestTrue(FString::Printf(TEXT("and does not keep pushing at the wall (%.1f s)"), Longest), Longest < 0.8f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRubWalkerTest, "LimanPaws.Cat.Rub.CatchesUpWithSomeoneWalking", LimanTestFlags)
bool FRubWalkerTest::RunTest(const FString& Parameters)
{
	FRubGame Game;
	Game.Person->StrollPoints = { FVector(2500.f, 0.f, 0.f) };
	Game.Purr(4.f);
	TestTrue(FString::Printf(TEXT("The cat reaches the legs (%.1f cm away)"), Game.Gap()), Game.Gap() < 2.f);
	TestTrue(TEXT("with its eyes half closed"), Game.Cat->GetPose()->GetPose().Lids > 0.3f);
	const FVector Here = Game.Person->GetActorLocation();
	Game.Purr(3.f);
	TestTrue(TEXT("and the person stops for it"), FVector::Dist2D(Here, Game.Person->GetActorLocation()) < 5.f);
	Game.Cat->GetBehavior()->StopAction();
	Game.Run(4.f, [&] { Game.Cat->AddMovementInput(FVector::BackwardVector); });
	TestTrue(TEXT("until it leaves"), FVector::Dist2D(Here, Game.Person->GetActorLocation()) > 50.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRubLeaveTest, "LimanPaws.Cat.Rub.LeavesWithoutAJolt", LimanTestFlags)
bool FRubLeaveTest::RunTest(const FString& Parameters)
{
	FRubGame Game;
	Game.Purr(3.f);
	UTEST_TRUE("The cat is at the legs", Game.Gap() < 2.f);
	Game.Cat->GetBehavior()->StopAction();
	const FVector Away = (Game.Cat->GetActorLocation() - Game.Person->GetActorLocation()).GetSafeNormal2D();
	FVector Before = Game.Cat->GetActorLocation();
	float Furthest = 0.f;
	Game.Run(1.5f, [&]
	{
		Furthest = FMath::Max(Furthest, float(FVector::Dist2D(Before, Game.Cat->GetActorLocation())));
		Before = Game.Cat->GetActorLocation();
		Game.Cat->AddMovementInput(Away);
	});
	TestTrue(FString::Printf(TEXT("It is never thrown (%.1f cm in one frame)"), Furthest), Furthest < 2.5f);
	TestTrue(TEXT("It gets away"), FVector::Dist2D(Game.Cat->GetActorLocation(), Game.Person->GetActorLocation()) > 90.f);

	Game.Run(2.f, [&] { Game.Cat->AddMovementInput(-Away); });
	TestTrue(TEXT("From then on the person is solid again"), FVector::Dist2D(Game.Cat->GetActorLocation(), Game.Person->GetActorLocation()) > 38.f); // Rounded at the bottom.
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPettingTurnTest, "LimanPaws.NPC.Petting.PersonDoesNotTurn", LimanTestFlags)
bool FPettingTurnTest::RunTest(const FString& Parameters)
{
	FRubGame Game;
	UTEST_TRUE("The cat is petted", Game.PurrUntilPetted());
	const float Yaw = Game.PersonYaw();
	TestTrue(TEXT("The person still faces where the cat came from"), FMath::Abs(FRotator::NormalizeAxis(Yaw - 180.f)) < 20.f);
	float Turned = 0.f, Around = 0.f, Widest = 0.f, Time = 0.f;
	const auto Angle = [&] { return (Game.Cat->GetActorLocation() - Game.Person->GetActorLocation()).Rotation().Yaw; };
	float Last = Angle();
	Game.Purr(Game.Person->PetSeconds - 0.1f, [&]
	{
		Turned = FMath::Max(Turned, FMath::Abs(FRotator::NormalizeAxis(Game.PersonYaw() - Yaw)));
		Around += FMath::Abs(FRotator::NormalizeAxis(Angle() - Last));
		Last = Angle();
		Time += 1.f / 60.f;
		Widest = Time > 1.f ? FMath::Max(Widest, Game.Gap()) : 0.f;
	});
	TestTrue(FString::Printf(TEXT("The cat goes round (%.0f degrees)"), Around), Around > 180.f);
	TestTrue(FString::Printf(TEXT("and the person does not (%.1f degrees)"), Turned), Turned < 0.5f);
	TestTrue(FString::Printf(TEXT("The cat stays against the legs of someone crouching (widest gap %.1f cm)"), Widest), Widest < 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPettingHandTest, "LimanPaws.NPC.Petting.HandStrokesTheCat", LimanTestFlags)
bool FPettingHandTest::RunTest(const FString& Parameters)
{
	for (const int32 Chance : { 0, 3, 8 }) // Everyone starts somewhere else in the rhythm of breathing and stroking. The hand is fastest from 3.
	{
		FMath::RandInit(Chance * 7919);
		FRubGame Game;
		UTEST_TRUE("The cat is petted", Game.PurrUntilPetted());
		Game.Purr(0.8f);
		int32 Frames = 0, Touching = 0;
		float Worst = 0.f, Fastest = 0.f;
		const UHumanPoseComponent& Body = *Game.Person->FindComponentByClass<UHumanPoseComponent>();
		FVector Before[2] = { Body.GetHand(0), Body.GetHand(1) };
		Game.Purr(Game.Person->PetSeconds - 1.f, [&]
		{
			++Frames;
			bool bTouch = false;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FVector Hand = Body.GetHand(Side);
				Fastest = FMath::Max(Fastest, float(FVector::Dist(Hand, Before[Side])) * 60.f);
				Before[Side] = Hand;
				if (Body.GetInput().Reach[Side] > 0.99f)
				{
					bTouch = true;
					Worst = FMath::Max(Worst, float(FMath::PointDistToSegment(Hand, Game.Cat->GetPose()->GetBackSpot(0.f), Game.Cat->GetPose()->GetBackSpot(1.f))));
				}
			}
			Touching += bTouch;
		});
		TestTrue(FString::Printf(TEXT("A hand is on the cat for a good part of the time (%.0f %%)"), 100.f * Touching / Frames), Touching > 0.3f * Frames); // Half of each lap is behind the back, out of reach.
		TestTrue(FString::Printf(TEXT("and lies on its back (%.1f cm off)"), Worst), Worst < 4.f);
		TestTrue(FString::Printf(TEXT("Hands move, they do not jump (%.0f cm/s)"), Fastest), Fastest < 450.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPettingStayTest, "LimanPaws.NPC.Petting.StaysWhileTheCatIsThere", LimanTestFlags)
bool FPettingStayTest::RunTest(const FString& Parameters)
{
	FRubGame Game;
	Game.Person->StrollPoints = { FVector(600.f, 0.f, 0.f), FVector::ZeroVector };
	UTEST_TRUE("The cat is petted", Game.PurrUntilPetted());
	const FVector Here = Game.Person->GetActorLocation();
	Game.Purr(Game.Person->PetSeconds + 3.f);
	TestFalse(TEXT("Petting is over"), Game.Person->IsPetting());
	TestTrue(TEXT("The person stays while the cat rubs on"), FVector::Dist2D(Here, Game.Person->GetActorLocation()) < 5.f);

	Game.Cat->GetBehavior()->StopAction();
	Game.Run(4.f, [&] { Game.Cat->AddMovementInput(FVector::BackwardVector); });
	TestTrue(TEXT("and walks on when it has left"), FVector::Dist2D(Here, Game.Person->GetActorLocation()) > 50.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPettingReachTest, "LimanPaws.NPC.Petting.HandStaysWithinReach", LimanTestFlags)
bool FPettingReachTest::RunTest(const FString& Parameters)
{
	const auto Hand = [](const FVector& Cat, int32 InUse) { return HumanPose::HandFor(Cat, InUse, HumanPose::TwistFor(Cat)); };
	TestEqual(TEXT("A cat in front to the left: the left hand"), Hand(FVector(30.f, -20.f, 27.f), INDEX_NONE), 0);
	TestEqual(TEXT("to the right: the right hand"), Hand(FVector(30.f, 20.f, 27.f), INDEX_NONE), 1);
	TestEqual(TEXT("in the middle: whichever hand is there already"), Hand(FVector(30.f, 3.f, 27.f), 0), 0);
	TestEqual(TEXT("behind the back: neither"), Hand(FVector(-45.f, 0.f, 27.f), 1), int32(INDEX_NONE));
	for (float Angle = 0.f; Angle < 360.f; Angle += 15.f)
	{
		FHumanPoseInput In;
		In.Pet = 1.f;
		In.Cat = FRotator(0.f, Angle, 0.f).RotateVector(FVector(35.f, 0.f, 27.f));
		In.Reach[0] = In.Reach[1] = 1.f;
		const FHumanPose Pose = HumanPose::Compute(In);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			TestTrue(TEXT("Hands stay above the ground"), HumanPose::Palm(Pose, Side).Z > 5.f);
		}
	}
	return true;
}

#endif
