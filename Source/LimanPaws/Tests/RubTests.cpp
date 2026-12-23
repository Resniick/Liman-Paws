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
	TestTrue(FString::Printf(TEXT("Hands move, they do not jump (%.0f cm/s)"), Fastest), Fastest < 350.f);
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
			const FVector Shoulder = Pose.Parts[HumanPart::UpperArm0 + Side].GetLocation();
			const FVector Palm = Pose.Parts[HumanPart::LowerArm0 + Side].TransformPosition(FVector(0.f, 0.f, -HumanPose::ArmHalf));
			TestTrue(TEXT("Arms do not stretch"), FVector::Dist(Shoulder, Palm) <= 2.f * HumanPose::ArmHalf + 0.01f);
			TestTrue(TEXT("Hands stay above the ground"), Palm.Z > 5.f);
		}
	}
	return true;
}

#endif
