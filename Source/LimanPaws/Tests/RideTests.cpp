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

		void Push(const FVector& Way, float Seconds)
		{
			Run(Seconds, [this, Way] { Cat->AddMovementInput(Way); });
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
	Game.Push(FVector::ForwardVector, 4.f);
	TestTrue(FString::Printf(TEXT("Pushing out to sea takes it out (%s)"), *Game.Boat->GetActorLocation().ToCompactString()),
		Game.Boat->GetActorLocation().X > Moored.X + 400.f);
	TestTrue(TEXT("with the cat in it"), FVector::Dist2D(Game.Cat->GetActorLocation(), Game.Boat->GetActorLocation()) < 60.f);
	TestEqual(TEXT("on the water"), static_cast<float>(Game.Boat->GetActorLocation().Z), Game.Surface, 1.f);

	Game.Push(-FVector::ForwardVector, 12.f);
	TestTrue(FString::Printf(TEXT("It comes back and stops at the quay (%s)"), *Game.Boat->GetActorLocation().ToCompactString()),
		Game.Boat->GetActorLocation().X > 3000.f && Game.Boat->GetActorLocation().X < 3200.f);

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
	Game.Push(FVector::ForwardVector, 5.f);
	Game.Boat->GetOff();
	Game.Run(1.5f);
	TestTrue(TEXT("It swims"), Game.Cat->GetSwim()->IsSwimming());
	TestTrue(TEXT("and the boat lies still"), Game.Boat->GetRider() == nullptr);
	return true;
}

#endif
