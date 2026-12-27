#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetCompilingManager.h"
#include "Engine/StaticMesh.h"
#include "World/Tram.h"

namespace LimanTramTest
{
	/** A line of three stops, straight and then round a bend, and the tram at the first of them. */
	struct FTramGame : FCatGame
	{
		ATram* Tram = nullptr;

		FTramGame()
		{
			SpawnBox(FVector(3000.f, 1500.f, -50.f), FVector(16000.f, 16000.f, 100.f));
			FActorSpawnParameters Later;
			Later.bDeferConstruction = true;
			Tram = Instance->GetWorld()->SpawnActor<ATram>(ATram::StaticClass(), FTransform::Identity, Later);
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Town/SM_Tram.SM_Tram"));
			FAssetCompilingManager::Get().FinishAllCompilation(); // Until the editor has built it, there is nothing to stand on.
			Tram->Body->SetStaticMesh(Mesh);
			for (int32 Index = 0; Index <= 10; ++Index) { Tram->Route.Add(FVector(Index * 200.f, 0.f, 0.f)); }
			for (int32 Index = 1; Index <= 12; ++Index)
			{
				const float Angle = FMath::DegreesToRadians(Index * 7.5f);
				Tram->Route.Add(FVector(2000.f + 1200.f * FMath::Sin(Angle), 1200.f - 1200.f * FMath::Cos(Angle), 0.f));
			}
			for (int32 Index = 1; Index <= 8; ++Index) { Tram->Route.Add(FVector(3200.f, 1200.f + Index * 200.f, 0.f)); }
			Tram->Stops = { 0, 8, Tram->Route.Num() - 1 };
			Tram->FinishSpawning(FTransform::Identity);
			Run(0.2f);
		}

		FVector Seen() const { return Tram->GetActorTransform().InverseTransformPosition(Cat->GetActorLocation()); }

		/** Until it stands at a stop again. */
		void ToNextStop()
		{
			while (Tram->IsStopped()) { Run(0.1f); }
			for (int32 Left = 600; Left > 0 && !Tram->IsStopped(); --Left) { Run(0.1f); }
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTramFloorTest, "LimanPaws.World.Tram.TheCatStandsOnItAndGoesAlong", LimanTestFlags)
bool FTramFloorTest::RunTest(const FString&)
{
	LimanTramTest::FTramGame Game;
	Game.Cat->TeleportTo(FVector(20.f, 0.f, ATram::Floor + 20.f), FRotator::ZeroRotator);
	Game.Run(0.5f);
	UTEST_TRUE("It stands on the floor of the tram", Game.Cat->GetCatMovement()->IsMovingOnGround() && Game.Cat->GetActorLocation().Z > ATram::Floor + 5.f);
	const FVector Before = Game.Seen();
	Game.ToNextStop();
	TestEqual(TEXT("At the next stop"), Game.Tram->GetStop(), 1);
	TestTrue(FString::Printf(TEXT("the cat is where it stood (%s, %s)"), *Before.ToCompactString(), *Game.Seen().ToCompactString()), FVector::Dist(Before, Game.Seen()) < 12.f && !Game.Cat->IsSettled());

	while (Game.Tram->IsStopped()) { Game.Run(0.1f); }
	Game.Run(2.f);
	Game.Run(0.8f, [&] { Game.Cat->AddMovementInput(Game.Tram->GetActorForwardVector()); });
	TestTrue(FString::Printf(TEXT("It can walk about while the tram goes (%.0f)"), Game.Seen().X - Before.X), Game.Seen().X - Before.X > 40.f && Game.Seen().X - Before.X < 130.f);
	for (int32 Left = 600; Left > 0 && !Game.Tram->IsStopped(); --Left) { Game.Run(0.1f); }
	TestEqual(TEXT("Round the bend to the last stop"), Game.Tram->GetStop(), 2);
	TestTrue(FString::Printf(TEXT("still aboard (%s)"), *Game.Seen().ToCompactString()), FMath::Abs(Game.Seen().Y) < 90.f && Game.Cat->GetActorLocation().Z > ATram::Floor);

	Game.ToNextStop();
	TestEqual(TEXT("And back it goes"), Game.Tram->GetStop(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTramHopTest, "LimanPaws.World.Tram.HopOnAndHopOff", LimanTestFlags)
bool FTramHopTest::RunTest(const FString&)
{
	LimanTramTest::FTramGame Game;
	// A platform beside the first stop, as high as the floor.
	Game.SpawnBox(FVector(0.f, -210.f, ATram::Floor / 2.f), FVector(700.f, 190.f, ATram::Floor));
	Game.Cat->TeleportTo(FVector(0.f, -190.f, ATram::Floor + 16.f), FRotator(0.f, 90.f, 0.f));
	Game.Run(0.4f);
	Game.Run(2.f, [&] { if (Game.Seen().Y < -5.f) { Game.Cat->AddMovementInput(FVector::RightVector); } });
	UTEST_TRUE(FString::Printf(TEXT("It walks on from the platform (%s)"), *Game.Seen().ToCompactString()), FMath::Abs(Game.Seen().Y) < 60.f && Game.Cat->GetMovementBase() == Game.Tram->Body);

	while (Game.Tram->IsStopped()) { Game.Run(0.1f); }
	Game.Run(2.5f);
	TestTrue(TEXT("Under way"), Game.Tram->GetSpeed() > 200.f);
	Game.Cat->GetCatMovement()->bWantsToSprint = true;
	Game.Run(2.f, [&] { if (FMath::Abs(Game.Seen().Y) < 230.f) { Game.Cat->AddMovementInput(FVector::RightVector); if (Game.Seen().Y > 60.f) { Game.Cat->Jump(); } } });
	Game.Run(1.f);
	TestTrue(FString::Printf(TEXT("It jumps off onto the ground (%s)"), *Game.Seen().ToCompactString()),
		Game.Cat->GetCatMovement()->IsMovingOnGround() && Game.Cat->GetActorLocation().Z < 30.f && Game.Cat->GetMovementBase() != Game.Tram->Body);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTramBrakeTest, "LimanPaws.World.Tram.ItBrakesForACatOnTheRails", LimanTestFlags)
bool FTramBrakeTest::RunTest(const FString&)
{
	LimanTramTest::FTramGame Game;
	Game.Cat->TeleportTo(FVector(1100.f, 0.f, 20.f), FRotator::ZeroRotator);
	while (Game.Tram->IsStopped()) { Game.Run(0.1f); }
	Game.Run(8.f);
	const float Stood = Game.Tram->GetActorLocation().X;
	TestTrue(FString::Printf(TEXT("It stands in front of the cat (%.0f)"), Stood), Game.Tram->GetSpeed() < 1.f && Stood + ATram::Half < 1080.f && Stood > 300.f);
	TestTrue(TEXT("which has not been moved"), FVector::Dist2D(Game.Cat->GetActorLocation(), FVector(1100.f, 0.f, 0.f)) < 10.f);
	Game.Cat->TeleportTo(FVector(1100.f, 600.f, 20.f), FRotator::ZeroRotator);
	Game.Run(2.f);
	TestTrue(TEXT("and goes on when it has left"), Game.Tram->GetActorLocation().X > Stood + 50.f);
	return true;
}

#endif
