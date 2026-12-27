#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/SeaFish.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatSwimComponent.h"
#include "Components/BoxComponent.h"
#include "Core/LimanTags.h"
#include "World/WaterReturnVolume.h"

namespace LimanSwimTest
{
	/** Sea past the edge of the floor, with its surface at -90 cm, and a quay to climb back onto. */
	struct FSeaGame : FCatGame
	{
		static constexpr float Surface = -90.f;

		FSeaGame()
		{
			AWaterReturnVolume* Water = Spawn<AWaterReturnVolume>(FVector(5000.f, 0.f, Surface - 200.f));
			Water->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(2000.f, 3000.f, 200.f));
			Run(0.2f);
			Cat->SetActorLocation(FVector(3300.f, 0.f, -70.f)); // Just past the edge of the floor, which ends at 3000.
			Run(1.f);
		}

		UCatSwimComponent& Swim() const { return *Cat->FindComponentByClass<UCatSwimComponent>(); }
		float Height() const { return Cat->GetActorLocation().Z; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSwimsTest, "LimanPaws.Cat.Swim.StaysAfloatAndPaddles", LimanTestFlags)
bool FSwimsTest::RunTest(const FString&)
{
	LimanSwimTest::FSeaGame Game;
	Game.Run(3.f);
	TestTrue(TEXT("It swims"), Game.Swim().IsSwimming());
	TestTrue(FString::Printf(TEXT("at the surface (%.0f)"), Game.Height()), FMath::Abs(Game.Height() - (Game.Surface - 6.f)) < 6.f);
	Game.Run(2.f, [&Game] { Game.Cat->AddMovementInput(FVector::ForwardVector); });
	TestEqual(TEXT("at swimming speed"), static_cast<float>(Game.Cat->GetVelocity().Size2D()), 250.f, 15.f);
	TestEqual(TEXT("with its head up, it loses no breath"), Game.Swim().GetBreath(), 1.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDivesTest, "LimanPaws.Cat.Swim.DivesUntilItsBreathIsGone", LimanTestFlags)
bool FDivesTest::RunTest(const FString&)
{
	LimanSwimTest::FSeaGame Game;
	Game.Cat->GetCatMovement()->bWantsToStalk = true;
	Game.Run(2.f);
	TestTrue(FString::Printf(TEXT("Under water (%.0f)"), Game.Height()), Game.Height() < Game.Surface - 60.f);
	TestTrue(TEXT("holding its breath"), Game.Swim().GetBreath() < 0.95f);
	Game.Run(UCatSwimComponent::BreathSeconds);
	TestFalse(TEXT("Out of breath, it comes up"), Game.Cat->GetCatMovement()->bWantsToStalk);
	Game.Run(3.f);
	TestTrue(TEXT("to the surface"), Game.Height() > Game.Surface - 14.f);
	TestEqual(TEXT("and breathes again"), Game.Swim().GetBreath(), 1.f, 0.01f);

	Game.Cat->GetCatMovement()->bWantsToStalk = true;
	Game.Run(1.f);
	Game.Cat->Jump();
	TestFalse(TEXT("Jump also brings it up"), Game.Cat->GetCatMovement()->bWantsToStalk);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbsOutTest, "LimanPaws.Cat.Swim.ClambersOutOntoTheQuay", LimanTestFlags)
bool FClimbsOutTest::RunTest(const FString&)
{
	LimanSwimTest::FSeaGame Game;
	const FRotator TowardsLand(0.f, 180.f, 0.f);
	Game.Cat->SetActorRotation(TowardsLand);
	for (int32 Tick = 0; Tick < 200 && Game.Cat->GetActorLocation().X > 3020.f; ++Tick)
	{
		Game.Run(1.f / 60.f, [&Game] { Game.Cat->AddMovementInput(-FVector::ForwardVector); });
	}
	UTEST_TRUE("At the quay, still in the water", Game.Swim().IsSwimming());
	Game.Cat->Jump();
	Game.Run(1.5f);
	TestFalse(TEXT("Out of the water"), Game.Swim().IsSwimming());
	TestTrue(FString::Printf(TEXT("on the quay (%s)"), *Game.Cat->GetActorLocation().ToCompactString()),
		Game.Cat->GetCatMovement()->IsMovingOnGround() && Game.Cat->GetActorLocation().X < 3000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFishTest, "LimanPaws.Animals.Fish.IsCaughtAndComesBack", LimanTestFlags)
bool FFishTest::RunTest(const FString&)
{
	LimanSwimTest::FSeaGame Game;
	ASeaFish* Fish = Game.Spawn<ASeaFish>(Game.Cat->GetActorLocation() + FVector(400.f, 0.f, -40.f));
	Fish->Respawn = 1.f;
	int32 Caught = 0;
	Game.CountEvents(LimanTags::World_Event_Caught_Fish, Caught);
	Game.Run(2.f);
	TestTrue(TEXT("It keeps near its home"), FVector::Dist2D(Fish->GetActorLocation(), Fish->GetHome()) <= Fish->Circle + 10.f);
	TestEqual(TEXT("Nothing caught from afar"), Caught, 0);

	Fish->SetActorLocation(Game.Cat->GetActorLocation() + Game.Cat->GetActorForwardVector() * 25.f);
	Game.Cat->GetBehavior()->RequestAction(ECatAction::Swipe);
	Game.Run(0.1f);
	TestEqual(TEXT("Caught with a paw"), Caught, 1);
	TestTrue(TEXT("and gone"), Fish->IsGone() && Fish->IsHidden());
	Game.Run(1.5f);
	TestFalse(TEXT("Another one comes"), Fish->IsGone() || Fish->IsHidden());
	return true;
}

#endif
