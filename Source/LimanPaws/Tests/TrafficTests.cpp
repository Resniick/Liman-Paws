#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/StaticMesh.h"
#include "World/Car.h"
#include "World/Traffic.h"
#include "World/Tunnel.h"

namespace LimanTrafficTest
{
	/** A straight road that begins again at its beginning when it ends, with vehicles that are plain boxes. */
	struct FRoadGame : FCatGame
	{
		ATraffic* Traffic = nullptr;

		explicit FRoadGame(int32 Count)
		{
			SpawnBox(FVector(20000.f, 0.f, -50.f), FVector(44000.f, 4000.f, 100.f));
			FActorSpawnParameters Later;
			Later.bDeferConstruction = true;
			Traffic = Instance->GetWorld()->SpawnActor<ATraffic>(ATraffic::StaticClass(), FTransform::Identity, Later);
			for (int32 Index = 0; Index <= 100; ++Index) { Traffic->Route.Add(FVector(Index * 400.f, 0.f, 0.f)); }
			Traffic->Begin = 0;
			Traffic->End = 100;
			Traffic->Count = Count;
			FTrafficKind Kind;
			Kind.Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			Traffic->Kinds.Add(Kind);
			Kind.Speed = 900.f;
			Kind.bOvertakes = false;
			Kind.Share = 0.3f;
			Traffic->Kinds.Add(Kind);
			Traffic->FinishSpawning(FTransform::Identity);
		}

		/** How little room there is between any two in the same lane, in cm. */
		float Tightest() const
		{
			float Least = UE_BIG_NUMBER;
			for (const ATraffic::FVehicle& One : Traffic->GetVehicles())
			{
				for (const ATraffic::FVehicle& Each : Traffic->GetVehicles())
				{
					if (&One != &Each && One.Way == Each.Way && FMath::Abs(One.Aside - Each.Aside) < One.Wide + Each.Wide)
					{
						const float Away = FMath::Fmod((Each.At - One.At) * One.Way + Traffic->GetRound(), Traffic->GetRound());
						Least = FMath::Min(Least, Away - One.Half - Each.Half);
					}
				}
			}
			return Least;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrafficFlowTest, "LimanPaws.World.Traffic.TheyDriveOnTheRightAndKeepTheirDistance", LimanTestFlags)
bool FTrafficFlowTest::RunTest(const FString&)
{
	LimanTrafficTest::FRoadGame Game(40);
	UTEST_EQUAL("All are there", Game.Traffic->GetVehicles().Num(), 40);
	TArray<int32> Lanes;
	for (const ATraffic::FVehicle& One : Game.Traffic->GetVehicles()) { Lanes.Add(One.Lane); }
	int32 Changed = 0;
	float Tightest = UE_BIG_NUMBER;
	for (int32 Second = 0; Second < 40; ++Second)
	{
		Game.Run(1.f);
		Tightest = FMath::Min(Tightest, Game.Tightest());
		for (int32 Index = 0; Index < Lanes.Num(); ++Index)
		{
			const ATraffic::FVehicle& One = Game.Traffic->GetVehicles()[Index];
			Changed += One.Lane != Lanes[Index];
			Lanes[Index] = One.Lane;
			UTEST_TRUE("On the right of the road", One.Body->GetComponentLocation().Y * One.Way > 100.f);
		}
	}
	TestTrue(FString::Printf(TEXT("Nobody drives into anybody (%.0f cm)"), Tightest), Tightest > 40.f);
	TestTrue(FString::Printf(TEXT("The fast ones overtake (%d times)"), Changed), Changed > 3);
	float Mean = 0.f;
	for (const ATraffic::FVehicle& One : Game.Traffic->GetVehicles()) { Mean += One.Speed / Lanes.Num(); }
	TestTrue(FString::Printf(TEXT("and it flows (%.0f)"), Mean), Mean > 700.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrafficCatTest, "LimanPaws.World.Traffic.TheyStopForACat", LimanTestFlags)
bool FTrafficCatTest::RunTest(const FString&)
{
	LimanTrafficTest::FRoadGame Game(24);
	Game.Cat->TeleportTo(FVector(20000.f, 590.f, 20.f), FRotator::ZeroRotator);
	const FVector Stood = Game.Cat->GetActorLocation();
	Game.Run(25.f);
	TestTrue(FString::Printf(TEXT("Nobody touches the cat (%s)"), *Game.Cat->GetActorLocation().ToCompactString()), FVector::Dist2D(Stood, Game.Cat->GetActorLocation()) < 5.f);
	const auto Waiting = [&]
	{
		return Game.Traffic->GetVehicles().ContainsByPredicate([&](const ATraffic::FVehicle& One)
			{ return One.Way > 0 && One.Speed < 20.f && FMath::Abs(One.Aside - 590.f) < 60.f && 20000.f - One.At > One.Half && 20000.f - One.At < 700.f; });
	};
	TestTrue(TEXT("Someone waits in front of it"), Waiting());
	Game.Cat->TeleportTo(FVector(20000.f, 1500.f, 20.f), FRotator::ZeroRotator);
	Game.Run(6.f);
	TestFalse(TEXT("and goes on when it has left"), Waiting());

	// Right in front of one that comes at full speed.
	const ATraffic::FVehicle* Coming = Game.Traffic->GetVehicles().FindByPredicate([](const ATraffic::FVehicle& One) { return One.Way > 0 && One.Speed > 800.f && One.At > 5000.f && One.At < 35000.f; });
	UTEST_NOT_NULL("Someone comes", Coming);
	Game.Cat->TeleportTo(FVector(Coming->At + Coming->Half + 260.f, Coming->Aside, 20.f), FRotator::ZeroRotator);
	const FVector Jumped = Game.Cat->GetActorLocation();
	Game.Run(2.f);
	TestTrue(FString::Printf(TEXT("Even then nothing happens to it (%.0f)"), FVector::Dist2D(Jumped, Game.Cat->GetActorLocation())), FVector::Dist2D(Jumped, Game.Cat->GetActorLocation()) < 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTunnelTest, "LimanPaws.World.Tunnel.HalfwayThroughOneTheOtherGoesOn", LimanTestFlags)
bool FTunnelTest::RunTest(const FString&)
{
	FCatGame Game;
	Game.SpawnBox(FVector(-14000.f, 9000.f, 250.f), FVector(8000.f, 8000.f, 100.f)); // where the other one stands, 3 m higher
	ATunnel* Tunnel = Game.Spawn<ATunnel>(FVector::ZeroVector);
	Tunnel->AtTheEnd = FTransform(FVector(0.f, 0.f, 0.f));
	Tunnel->AtTheBeginning = FTransform(FRotator(0.f, 90.f, 0.f), FVector(-14000.f, 8000.f, 300.f));
	Tunnel->Halfway = FTransform(FVector(1000.f, 0.f, 0.f));

	Game.Cat->TeleportTo(FVector(900.f, 40.f, 20.f), FRotator::ZeroRotator);
	Game.Run(0.5f);
	Game.Run(1.5f, [&] { Game.Cat->AddMovementInput(Game.Cat->GetActorForwardVector()); });
	const FVector Seen = Tunnel->AtTheBeginning.InverseTransformPosition(Game.Cat->GetActorLocation());
	TestTrue(FString::Printf(TEXT("It is in the other one, just as far along (%s)"), *Seen.ToCompactString()), Seen.X > 1000.f && Seen.X < 1150.f && FMath::Abs(Seen.Y - 40.f) < 15.f && Seen.Z < 30.f);
	TestTrue(TEXT("and still walks straight on"), FMath::Abs(FRotator::NormalizeAxis(Game.Cat->GetActorRotation().Yaw - 90.f)) < 5.f && Game.Cat->GetVelocity().Y > 60.f);

	Game.Run(0.5f);
	Game.Run(3.f, [&] { Game.Cat->AddMovementInput(FVector(0.f, -1.f, 0.f)); });
	TestTrue(FString::Printf(TEXT("Back again it is in the first one (%s)"), *Game.Cat->GetActorLocation().ToCompactString()), Game.Cat->GetActorLocation().X > 700.f && Game.Cat->GetActorLocation().X < 1000.f && Game.Cat->GetActorLocation().Z < 30.f);

	ACar* Car = Game.Spawn<ACar>(FVector(300.f, 0.f, ACar::RideHeight));
	Car->GetOn(*Game.Cat);
	Game.Cat->Push(FVector2D(0.f, 1.f));
	Game.Run(2.2f);
	const FVector Driven = Tunnel->AtTheBeginning.InverseTransformPosition(Car->GetActorLocation());
	TestTrue(FString::Printf(TEXT("A car goes through as well (%s at %.0f)"), *Driven.ToCompactString(), Car->GetSpeed()), Driven.X > 1000.f && FMath::Abs(Driven.Y) < 30.f && Car->GetSpeed() > 500.f);
	TestTrue(TEXT("with the cat in it"), FVector::Dist(Game.Cat->GetActorLocation(), Car->GetActorLocation()) < 120.f);
	return true;
}

#endif
