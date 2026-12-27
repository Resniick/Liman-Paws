#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatSwimComponent.h"
#include "Components/BoxComponent.h"
#include "Interaction/InteractionComponent.h"
#include "World/TinyBoat.h"
#include "World/WaterReturnVolume.h"

namespace LimanRideTest
{
	/** A quay that ends at x = 3000, sea past it, and a boat moored beside it with the cat standing by. */
	struct FBoatGame : FCatGame
	{
		static constexpr float Surface = -90.f;
		ATinyBoat* Boat = nullptr;

		FBoatGame()
		{
			AWaterReturnVolume* Water = Spawn<AWaterReturnVolume>(FVector(6000.f, 0.f, Surface - 200.f));
			Water->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(3000.f, 3000.f, 200.f));
			Boat = Spawn<ATinyBoat>(FVector(3070.f, 0.f, Surface), FRotator(0.f, 90.f, 0.f));
			Cat->SetActorLocation(FVector(2975.f, 0.f, 20.f));
			Cat->SetActorRotation(FRotator::ZeroRotator);
			Run(0.5f);
		}

		/** Holds keys down: how far to the right, and how far forward. */
		void Push(float Right, float Forward, float Seconds)
		{
			Cat->Push(FVector2D(Right, Forward));
			Run(Seconds);
			Cat->Push(FVector2D::ZeroVector);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoatTest, "LimanPaws.World.Ride.TheBoatTakesTheCatOutAndBack", LimanTestFlags)
bool FBoatTest::RunTest(const FString&)
{
	LimanRideTest::FBoatGame Game;
	TestTrue(TEXT("The button gets the cat in"), Game.Cat->GetInteraction()->Interact());
	UTEST_TRUE("It is aboard", Game.Boat->GetRider() == Game.Cat && Game.Cat->IsSettled());

	const FVector Moored = Game.Boat->GetActorLocation();
	Game.Push(1.f, 0.f, 1.f);
	TestTrue(TEXT("The rudder alone does not turn it"), FMath::Abs(Game.Boat->GetActorRotation().Yaw - 90.f) < 1.f);
	Game.Push(-1.f, 1.f, 2.5f); // It lies along the quay, and out to sea is to the left.
	Game.Push(0.f, 1.f, 3.f);
	TestTrue(FString::Printf(TEXT("Throttle and rudder take it out (%s, %.0f)"), *Game.Boat->GetActorLocation().ToCompactString(), Game.Boat->GetActorRotation().Yaw),
		Game.Boat->GetActorLocation().X > Moored.X + 400.f && Game.Boat->GetActorRotation().Yaw < 45.f);
	TestTrue(TEXT("with the cat in it"), FVector::Dist2D(Game.Cat->GetActorLocation(), Game.Boat->GetActorLocation()) < 60.f);
	TestEqual(TEXT("on the water"), static_cast<float>(Game.Boat->GetActorLocation().Z), Game.Surface, 1.f);

	Game.Boat->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	Game.Push(0.f, 1.f, 12.f);
	TestTrue(FString::Printf(TEXT("It comes back and stops at the quay (%s)"), *Game.Boat->GetActorLocation().ToCompactString()),
		Game.Boat->GetActorLocation().X > 3000.f && Game.Boat->GetActorLocation().X < 3200.f);
	const float Quay = Game.Boat->GetActorLocation().X;
	Game.Push(0.f, -1.f, 1.5f);
	TestTrue(TEXT("It can go astern"), Game.Boat->GetActorLocation().X > Quay + 20.f);
	Game.Push(0.f, 1.f, 4.f);

	Game.Run(1.f); // So that it lies still, and the button knows what is near.
	TestTrue(TEXT("The button gets it out"), Game.Cat->GetInteraction()->Interact());
	Game.Run(1.f);
	TestTrue(FString::Printf(TEXT("onto the quay (%s)"), *Game.Cat->GetActorLocation().ToCompactString()),
		!Game.Cat->IsSettled() && Game.Cat->GetCatMovement()->IsMovingOnGround() && Game.Cat->GetActorLocation().X < 3000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOverboardTest, "LimanPaws.World.Ride.GettingOutAtSeaMeansASwim", LimanTestFlags)
bool FOverboardTest::RunTest(const FString&)
{
	LimanRideTest::FBoatGame Game;
	Game.Boat->GetOn(*Game.Cat);
	Game.Boat->SetActorRotation(FRotator::ZeroRotator);
	Game.Push(0.f, 1.f, 5.f);
	Game.Boat->GetOff();
	Game.Run(1.5f);
	TestTrue(TEXT("It swims"), Game.Cat->GetSwim()->IsSwimming());
	TestTrue(TEXT("and the boat lies still"), Game.Boat->GetRider() == nullptr);
	return true;
}

#endif
