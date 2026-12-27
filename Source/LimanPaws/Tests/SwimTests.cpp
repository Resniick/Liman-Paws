#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/SeaFish.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatSwimComponent.h"
#include "Components/BoxComponent.h"
#include "Core/LimanTags.h"
#include "EngineUtils.h"
#include "World/Swell.h"
#include "World/WaterReturnVolume.h"

namespace LimanSwimTest
{
	/** Sea past the edge of the floor, with its surface at -90 cm, and a quay to climb back onto. */
	struct FSeaGame : FCatGame
	{
		static constexpr float Surface = -90.f;

		FSeaGame()
		{
			AWaterReturnVolume* Water = Spawn<AWaterReturnVolume>(FVector(5000.f, 0.f, Surface - 1500.f));
			Water->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(2000.f, 3000.f, 1500.f));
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
	TestTrue(FString::Printf(TEXT("at the surface (%.0f)"), Game.Height()), FMath::Abs(Game.Height() - (Game.Surface - 10.f)) < 6.f);
	Game.Run(2.f, [&Game] { Game.Cat->AddMovementInput(FVector::ForwardVector); });
	TestEqual(TEXT("at swimming speed"), static_cast<float>(Game.Cat->GetVelocity().Size2D()), 250.f, 15.f);
	TestEqual(TEXT("with its head up, it loses no breath"), Game.Swim().GetBreath(), 1.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidesTheWavesTest, "LimanPaws.Cat.Swim.RidesTheWaves", LimanTestFlags)
bool FRidesTheWavesTest::RunTest(const FString&)
{
	// Numbers from Tools/liman_waves.py, with which the sea is drawn.
	const FVector Near = LimanSwell::Move(FVector2D(-4200.0, -9000.0), 10.0), Out = LimanSwell::Move(FVector2D(-9000.0, 2000.0), 120.5);
	TestTrue(FString::Printf(TEXT("The same wave as one sees (%s)"), *Near.ToString()), Near.Equals(FVector(16.292, 4.095, -10.593), 0.1));
	TestTrue(FString::Printf(TEXT("further out too (%s)"), *Out.ToString()), Out.Equals(FVector(50.525, -4.659, 25.605), 0.1));
	TestEqual(TEXT("and calm where a boat lies"), static_cast<float>(LimanSwell::Move(FVector2D(-1900.0, -4300.0), 5.0).Z), 1.708f, 0.02f);

	LimanSwimTest::FSeaGame Game;
	for (const TActorIterator<AWaterReturnVolume> It(Game.Instance->GetWorld()); AWaterReturnVolume* Sea = *It;)
	{
		Sea->bWaves = true;
		break;
	}
	Game.Run(3.f);
	float Furthest = 0.f, Highest = -100.f, Lowest = 100.f;
	Game.Run(12.f, [&]
	{
		const float Wave = AWaterReturnVolume::WaveAt(*Game.Instance->GetWorld(), Game.Cat->GetActorLocation());
		Furthest = FMath::Max(Furthest, FMath::Abs(Game.Height() - (Game.Surface + Wave - 10.f)));
		Highest = FMath::Max(Highest, Wave);
		Lowest = FMath::Min(Lowest, Wave);
		Game.Cat->AddMovementInput(FVector::ForwardVector);
	});
	TestTrue(FString::Printf(TEXT("There are waves (%.0f to %.0f)"), Lowest, Highest), Highest - Lowest > 8.f);
	TestTrue(FString::Printf(TEXT("and it stays on them (%.1f off)"), Furthest), Furthest < 5.f);
	TestTrue(TEXT("swimming all the time"), Game.Swim().IsSwimming());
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSwimsWhereItLooksTest, "LimanPaws.Cat.Swim.GoesWhereOneLooksUnderWater", LimanTestFlags)
bool FSwimsWhereItLooksTest::RunTest(const FString&)
{
	TestEqual(TEXT("The camera a little above the cat means straight on"), static_cast<float>(UCatSwimComponent::WayFrom(FRotator(-15.f, 40.f, 0.f)).Z), 0.f, 0.001f);
	TestTrue(TEXT("Looking down means down"), UCatSwimComponent::WayFrom(FRotator(-60.f, 0.f, 0.f)).Z < -0.6f);
	TestTrue(TEXT("Looking up means up"), UCatSwimComponent::WayFrom(FRotator(30.f, 0.f, 0.f)).Z > 0.5f);

	LimanSwimTest::FSeaGame Game;
	UCatMovementComponent& Movement = *Game.Cat->GetCatMovement();
	const auto SwimTo = [&Game](float Pitch) { return [&Game, Pitch] { Game.Cat->AddMovementInput(UCatSwimComponent::WayFrom(FRotator(Pitch, 0.f, 0.f))); }; };
	Movement.bWantsToStalk = true;
	Game.Run(2.f, SwimTo(-55.f));
	const float Deep = Game.Height();
	TestTrue(FString::Printf(TEXT("It swims down (%.0f)"), Deep), Deep < Game.Surface - 250.f);
	TestTrue(TEXT("with its nose first"), Game.Swim().IsUnder() && Game.Cat->GetPose()->GetInput().Tilt < -20.f);
	Game.Run(3.f);
	TestTrue(FString::Printf(TEXT("Left alone it stays about there (%.0f)"), Game.Height()), FMath::Abs(Game.Height() - Deep) < 110.f && Game.Swim().IsUnder());
	const float From = Game.Cat->GetActorLocation().X, Level = Game.Height();
	Game.Run(2.f, SwimTo(-13.f));
	TestTrue(TEXT("It swims straight on"), Game.Cat->GetActorLocation().X > From + 400.f && FMath::Abs(Game.Height() - Level) < 30.f);
	Game.Run(4.f, SwimTo(35.f));
	TestTrue(FString::Printf(TEXT("and up to the surface (%.0f)"), Game.Height()), Game.Height() > Game.Surface - 14.f);
	TestFalse(TEXT("where it floats"), Movement.bWantsToStalk || Game.Swim().IsUnder());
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
