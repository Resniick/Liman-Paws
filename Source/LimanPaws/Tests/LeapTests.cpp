#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatEdgeComponent.h"
#include "Cat/CatLeap.h"
#include "Cat/CatLeapComponent.h"
#include "Components/BoxComponent.h"
#include "World/RecoveryPoint.h"
#include "World/WaterReturnVolume.h"

namespace
{
	/** What a jump did. Heights are of the feet above the floor, in cm. */
	struct FJumped
	{
		float Gathered = 0.f; // seconds on the ground before it
		float InTheAir = 0.f; // seconds
		float Highest = 0.f;
		float Fastest = 0.f;  // change of height in one frame
		FVector End = FVector::ZeroVector;
	};

	float FeetHeight(const FCatGame& Game) { return Game.Cat->GetActorLocation().Z - Game.Cat->GetSimpleCollisionHalfHeight(); }

	/** Presses jump and watches until the cat has stood still again for a moment. */
	FJumped Jump(const FCatGame& Game, const FVector& Push = FVector::ZeroVector, float FramesPerSecond = 60.f)
	{
		FJumped Jumped;
		const float Frame = 1.f / FramesPerSecond;
		Game.Cat->Jump();
		bool bLeft = false;
		for (float Time = 0.f; Time < 3.f; Time += Frame)
		{
			const float Before = FeetHeight(Game);
			Game.Run(Frame, [&] { Game.Cat->AddMovementInput(Push); }, FramesPerSecond);
			const bool bFalling = Game.Cat->GetCatMovement()->IsFalling();
			bLeft |= bFalling;
			(bFalling ? Jumped.InTheAir : Jumped.Gathered) += bLeft && !bFalling ? 0.f : Frame;
			Jumped.Highest = FMath::Max(Jumped.Highest, FeetHeight(Game));
			Jumped.Fastest = FMath::Max(Jumped.Fastest, FMath::Abs(FeetHeight(Game) - Before) / Frame);
			if (bLeft && !bFalling)
			{
				break;
			}
		}
		Game.Run(0.4f);
		Jumped.End = Game.Cat->GetActorLocation();
		return Jumped;
	}

	/** A block whose near side is this far from the cat, this high. */
	void AddTable(const FCatGame& Game, float Away, float Height, float Deep = 80.f)
	{
		Game.SpawnBox(FVector(Away + Deep / 2.f, 0.f, Height / 2.f), FVector(Deep, 120.f, Height));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeapPlanTest, "LimanPaws.Cat.Leap.PassesOverTheEdge", LimanTestFlags)
bool FLeapPlanTest::RunTest(const FString& Parameters)
{
	constexpr float Gravity = 980.f, Clearance = 13.f;
	for (const float Rise : { 20.f, 70.f, 120.f })
	{
		for (const float Edge : { 0.f, 15.f, 90.f })
		{
			const FCatLeap Leap = FCatLeap::Onto(FVector::ZeroVector, FVector(Edge + 32.f, 0.f, Rise), Edge, Clearance, Gravity);
			const auto Height = [&](float Time) { return Leap.RiseSpeed * Time - Gravity * Time * Time / 2.f; };
			TestEqual(TEXT("It lands at the height of the thing"), Height(Leap.Seconds), Rise, 0.1f);
			TestEqual(TEXT("and on the spot"), Leap.Along(Leap.Seconds), Edge + 32.f, 0.1f);
			TestEqual(TEXT("The top of the jump is just above it"), Height(Leap.RiseSpeed / Gravity), Rise + Clearance, 0.1f);
			float Last = 0.f;
			bool bBumped = false, bBack = false;
			for (float Time = 0.f; Time < Leap.Seconds; Time += 0.01f)
			{
				bBumped |= Leap.Along(Time) > Edge + 0.5f && Height(Time) < Rise - 0.5f;
				bBack |= Leap.Along(Time) < Last - 0.01f;
				Last = Leap.Along(Time);
			}
			TestFalse(FString::Printf(TEXT("Rise %.0f from %.0f cm: it does not bump into the side"), Rise, Edge), bBumped);
			TestFalse(TEXT("It never goes backwards"), bBack);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeapHeightTest, "LimanPaws.Cat.Leap.IsAsHighAsWhatIsAhead", LimanTestFlags)
bool FLeapHeightTest::RunTest(const FString& Parameters)
{
	float LastGathered = 0.f;
	for (const float Height : { 30.f, 71.f, 115.f })
	{
		for (const float Away : { 12.5f, 45.f, 85.f }) // against it, near it, a leap away
		{
			FCatGame Game;
			AddTable(Game, Away, Height);
			Game.Run(0.2f);
			const FJumped Jumped = Jump(Game);
			const FString What = FString::Printf(TEXT("%.0f cm high, %.0f cm away: "), Height, Away);
			TestEqual(What + TEXT("the cat stands on top"), float(Jumped.End.Z) - Game.Cat->GetSimpleCollisionHalfHeight(), Height, 3.f);
			TestTrue(What + FString::Printf(TEXT("with all of itself (at %.0f)"), Jumped.End.X), Jumped.End.X > Away + 12.f && Jumped.End.X < Away + 45.f);
			TestTrue(What + FString::Printf(TEXT("it went no higher than it had to (%.0f)"), Jumped.Highest), Jumped.Highest > Height + 6.f && Jumped.Highest < Height + 22.f);
			if (Away == 45.f)
			{
				TestTrue(What + FString::Printf(TEXT("the higher, the longer it gathers itself (%.2f s)"), Jumped.Gathered), Jumped.Gathered > LastGathered + 0.05f && Jumped.Gathered < 0.75f);
				LastGathered = Jumped.Gathered;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeapGatherTest, "LimanPaws.Cat.Leap.GathersItselfFirst", LimanTestFlags)
bool FLeapGatherTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	AddTable(Game, 40.f, 100.f);
	Game.Run(0.2f);
	const FVector Before = Game.Cat->GetActorLocation();
	Game.Cat->Jump();
	Game.Run(0.3f);
	TestTrue(TEXT("Still on the ground"), Game.Cat->GetCatMovement()->IsMovingOnGround());
	TestTrue(TEXT("preparing"), Game.Cat->GetLeap()->GetGathered() > 0.3f);
	TestTrue(TEXT("in its place"), FVector::Dist(Before, Game.Cat->GetActorLocation()) < 15.f);
	Game.Cat->Jump(); // Pressing again changes nothing.
	Game.Run(0.4f);
	TestTrue(TEXT("Then it leaps"), Game.Cat->GetLeap()->IsLeaping());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeapFreeTest, "LimanPaws.Cat.Leap.WithoutATargetItIsAHop", LimanTestFlags)
bool FLeapFreeTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	const FJumped Still = Jump(Game);
	TestEqual(TEXT("Height of a hop"), Still.Highest, 42.f, 4.f);
	TestTrue(FString::Printf(TEXT("It does not shoot up (%.0f cm/s)"), Still.Fastest), Still.Fastest < 320.f);
	TestEqual(TEXT("It lands again"), float(Still.End.Z) - Game.Cat->GetSimpleCollisionHalfHeight(), 0.f, 3.f);

	Game.Cat->GetCatMovement()->bWantsToSprint = true;
	Game.SpeedAfterRunning(1.f);
	const FVector From = Game.Cat->GetActorLocation();
	const FJumped Run = Jump(Game, FVector::ForwardVector);
	TestTrue(FString::Printf(TEXT("Out of a run it is long (%.0f cm)"), Run.End.X - From.X), Run.End.X - From.X > 200.f);
	TestTrue(FString::Printf(TEXT("and starts at once (%.2f s)"), Run.Gathered), Run.Gathered < 0.12f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeapRunningTest, "LimanPaws.Cat.Leap.OutOfARunOntoSomething", LimanTestFlags)
bool FLeapRunningTest::RunTest(const FString& Parameters)
{
	for (const float FramesPerSecond : { 60.f, 20.f })
	{
		FCatGame Game;
		AddTable(Game, 700.f, 75.f, 120.f);
		Game.Cat->GetCatMovement()->bWantsToSprint = true;
		while (Game.Cat->GetActorLocation().X < 560.f) { Game.SpeedAfterRunning(1.f / 60.f); }
		const FJumped Jumped = Jump(Game, FVector::ForwardVector, FramesPerSecond);
		TestTrue(FString::Printf(TEXT("At %.0f pictures a second it went up there (%.0f)"), FramesPerSecond, Jumped.Highest), Jumped.Highest > 80.f && Jumped.Highest < 100.f);
		TestEqual(TEXT("and stays there"), float(Jumped.End.Z) - Game.Cat->GetSimpleCollisionHalfHeight(), 75.f, 3.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeapNoRoomTest, "LimanPaws.Cat.Leap.OnlyWhereThereIsRoom", LimanTestFlags)
bool FLeapNoRoomTest::RunTest(const FString& Parameters)
{
	{
		FCatGame Game;
		AddTable(Game, 40.f, 200.f);
		Game.Run(0.2f);
		TestEqual(TEXT("A wall is too high: only a hop"), Jump(Game).Highest, 42.f, 4.f);
	}
	{
		FCatGame Game;
		AddTable(Game, 40.f, 60.f);
		Game.SpawnBox(FVector(80.f, 0.f, 85.f), FVector(80.f, 120.f, 10.f)); // a shelf 20 cm above it
		Game.Run(0.2f);
		Jump(Game);
		TestTrue(TEXT("The cat does not squeeze in where it does not fit"), FMath::Abs(FeetHeight(Game) - 60.f) > 5.f);
	}
	{
		FCatGame Game;
		AddTable(Game, 40.f, 70.f);
		Game.SpawnBox(FVector(65.f, 0.f, 76.f), FVector(6.f, 6.f, 10.f), /*bMovable*/ true); // a glass where it lands
		Game.Run(0.2f);
		Jump(Game);
		TestEqual(TEXT("A glass is no reason not to"), FeetHeight(Game), 70.f, 6.f);
	}
	return true;
}

namespace
{
	/** A quay that ends at X = 200, with the sea 90 cm below it. */
	struct FQuay : FTestGame
	{
		explicit FQuay(bool bWater = true, bool bBoat = false)
			: FTestGame(TEXT("Quay"))
		{
			SpawnBox(FVector(-900.f, 0.f, -100.f), FVector(2200.f, 4000.f, 200.f));
			SpawnBox(FVector(1200.f, 0.f, -350.f), FVector(6000.f, 4000.f, 100.f));
			if (bWater)
			{
				Spawn<AWaterReturnVolume>(FVector(2200.f, 0.f, -190.f))->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(2000.f, 2000.f, 100.f));
			}
			if (bBoat)
			{
				SpawnBox(FVector(330.f, 0.f, -80.f), FVector(240.f, 300.f, 60.f));
			}
			Spawn<ARecoveryPoint>(FVector(-1500.f, 0.f, 20.f));
			Cat = Spawn<ACatCharacter>(FVector(0.f, 0.f, 20.f));
			Cat->GetCatMovement()->bRunPhysicsWithNoController = true;
			BeginPlay();
			Run(0.5f);
		}

		void Walk(float Seconds, const FVector& Way = FVector::ForwardVector, float FramesPerSecond = 60.f) const
		{
			Run(Seconds, [&] { Cat->AddMovementInput(Way); }, FramesPerSecond);
		}

		/** Walks until the cat stands at the edge, or for so many seconds. */
		void WalkToEdge(const FVector& Way = FVector::ForwardVector, float FramesPerSecond = 60.f) const
		{
			for (int32 Frame = 0; Frame < 6.f * FramesPerSecond && !Cat->GetEdge()->IsHesitating() && IsAshore(); ++Frame) { Walk(1.f / FramesPerSecond, Way, FramesPerSecond); }
		}

		bool IsAshore() const { return Cat->GetCatMovement()->IsMovingOnGround() && Cat->GetActorLocation().Z > 0.f; }

		ACatCharacter* Cat = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdgeStopTest, "LimanPaws.Cat.Edge.StopsAboveWaterAndJumpsWhenPushedOn", LimanTestFlags)
bool FEdgeStopTest::RunTest(const FString& Parameters)
{
	struct FTry { const TCHAR* Name; bool bSprint; float FramesPerSecond; };
	for (const FTry& Try : { FTry{ TEXT("Walking"), false, 60.f }, FTry{ TEXT("Sprinting"), true, 60.f }, FTry{ TEXT("Sprinting on a slow PC"), true, 15.f } })
	{
		FQuay Quay;
		Quay.Cat->GetCatMovement()->bWantsToSprint = Try.bSprint;
		Quay.WalkToEdge(FVector::ForwardVector, Try.FramesPerSecond);
		TestTrue(FString::Printf(TEXT("%s, the cat stops"), Try.Name), Quay.Cat->GetEdge()->IsHesitating() && Quay.IsAshore());
		TestTrue(FString::Printf(TEXT("%s, with its paws on the edge (%.1f)"), Try.Name, Quay.Cat->GetActorLocation().X), Quay.Cat->GetActorLocation().X > 180.f && Quay.Cat->GetActorLocation().X < 193.f);
		Quay.Walk(0.8f, FVector::ForwardVector, Try.FramesPerSecond);
		TestTrue(TEXT("It thinks about it first"), Quay.IsAshore());
		TestTrue(TEXT("and gets ready"), Quay.Cat->GetEdge()->GetNerve() > 0.4f);
		float Highest = 0.f;
		for (int32 Frame = 0; Frame < 1.f * Try.FramesPerSecond && Quay.Cat->GetActorLocation().Z > -60.f; ++Frame)
		{
			Quay.Walk(1.f / Try.FramesPerSecond, FVector::ForwardVector, Try.FramesPerSecond);
			Highest = FMath::Max(Highest, float(Quay.Cat->GetActorLocation().Z));
		}
		TestTrue(FString::Printf(TEXT("Pushed on, it jumps (%.0f cm up)"), Highest), Highest > 30.f);
		TestTrue(FString::Printf(TEXT("clear of the wall (%.0f)"), Quay.Cat->GetActorLocation().X), Quay.Cat->GetActorLocation().X > 260.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdgeAbortTest, "LimanPaws.Cat.Edge.StaysOnLandWhenLetGo", LimanTestFlags)
bool FEdgeAbortTest::RunTest(const FString& Parameters)
{
	FQuay Quay;
	for (int32 Time = 0; Time < 3; ++Time) // Changing its mind again and again does not add up to a jump.
	{
		Quay.WalkToEdge();
		Quay.Walk(0.9f);
		Quay.Run(0.6f);
		TestTrue(TEXT("Let go, it stays"), Quay.IsAshore());
		TestTrue(TEXT("and relaxes"), Quay.Cat->GetEdge()->GetNerve() < 0.01f);
	}
	Quay.WalkToEdge();
	Quay.Walk(1.f, FVector::BackwardVector);
	TestTrue(TEXT("It can turn round and leave"), Quay.IsAshore() && Quay.Cat->GetActorLocation().X < 130.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdgeAlongTest, "LimanPaws.Cat.Edge.WalksAlongIt", LimanTestFlags)
bool FEdgeAlongTest::RunTest(const FString& Parameters)
{
	FQuay Quay;
	Quay.WalkToEdge();
	const float From = Quay.Cat->GetActorLocation().Y;
	Quay.Walk(4.f, FVector(0.35f, 1.f, 0.f).GetSafeNormal());
	TestTrue(TEXT("Mostly along the edge, it does not fall in"), Quay.IsAshore());
	TestTrue(FString::Printf(TEXT("and gets on (%.0f cm in 4 s)"), Quay.Cat->GetActorLocation().Y - From), Quay.Cat->GetActorLocation().Y - From > 300.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEdgeOtherTest, "LimanPaws.Cat.Edge.OnlyWaterMakesItStop", LimanTestFlags)
bool FEdgeOtherTest::RunTest(const FString& Parameters)
{
	for (const bool bBoat : { false, true })
	{
		FQuay Quay(/*bWater*/ bBoat, bBoat);
		Quay.Walk(3.2f);
		TestTrue(bBoat ? TEXT("It walks off onto a boat") : TEXT("It walks off onto dry land"), Quay.Cat->GetActorLocation().X > 215.f && Quay.Cat->GetActorLocation().Z < 0.f);
	}
	FQuay Quay;
	Quay.WalkToEdge();
	Quay.Cat->Jump();
	Quay.Walk(0.6f);
	TestFalse(TEXT("Asked to jump, it does not wait"), Quay.IsAshore());
	return true;
}

#endif
