#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBalanceComponent.h"
#include "Cat/CatFooting.h"
#include "Cat/CatLeapComponent.h"
#include "Cat/CatPose.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatSteps.h"
#include "Components/BoxComponent.h"
#include "World/WaterReturnVolume.h"

namespace LimanBalanceTest
{
	constexpr float High = 60.f; // cm above the floor

	/** Something narrow to stand on, turned by some degrees around the place where the cat starts. */
	AActor* AddBeam(const FCatGame& Game, float Width, float Degrees = 0.f, float Length = 400.f)
	{
		AActor* Beam = Game.SpawnBox(FVector(0.f, 0.f, High / 2.f), FVector(Length, Width, High));
		Beam->SetActorRotation(FRotator(0.f, Degrees, 0.f));
		return Beam;
	}

	void PutOn(const FCatGame& Game, float Yaw)
	{
		Game.Cat->SetActorLocationAndRotation(FVector(0.f, 0.f, High + Game.Cat->GetSimpleCollisionHalfHeight() + 1.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		Game.Run(0.2f);
	}

	float Feet(const FCatGame& Game) { return Game.Cat->GetActorLocation().Z - Game.Cat->GetSimpleCollisionHalfHeight(); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFootingTest, "LimanPaws.Cat.Balance.FeelsWhatItStandsOn", LimanTestFlags)
bool FFootingTest::RunTest(const FString& Parameters)
{
	using EKind = FCatFooting::EKind;
	for (const float Width : { 4.f, 8.f, 12.f })
	{
		for (const float Degrees : { 0.f, 17.f, 45.f, 100.f })
		{
			for (const float Off : { 0.f, 0.4f })
			{
				const FVector Along = FRotator(0.f, Degrees, 0.f).Vector(), Across(-Along.Y, Along.X, 0.f);
				const auto Beam = [&](const FVector& Place, float& Height) { Height = 0.f; return FMath::Abs(FVector::DotProduct(Place, Across)) <= Width / 2.f ? ECatGround::Ground : ECatGround::Nothing; };
				const FCatFooting Found = FCatFooting::Feel(Along * 7.f + Across * Width * Off, Beam);
				const FString What = FString::Printf(TEXT("%.0f cm wide, turned %.0f degrees, %.1f cm beside the middle: "), Width, Degrees, Width * Off);
				TestTrue(What + TEXT("a beam"), Found.Kind == EKind::Beam);
				TestEqual(What + TEXT("its width"), Found.Width, Width, 0.7f);
				TestTrue(What + TEXT("the way it runs"), FMath::Abs(FVector::DotProduct(Found.Along, Along)) > 0.99f);
				TestTrue(What + TEXT("its middle, right beside the cat"), FVector::Dist2D(Found.Middle, Along * 7.f) < 0.8f);
			}
		}
	}
	const auto Is = [this](const TCHAR* What, EKind Kind, TFunctionRef<ECatGround(const FVector&, float&)> Ground)
	{
		TestTrue(What, FCatFooting::Feel(FVector::ZeroVector, Ground).Kind == Kind);
	};
	const auto Level = [](bool bGround) { return bGround ? ECatGround::Ground : ECatGround::Nothing; };
	Is(TEXT("A floor is wide"), EKind::Wide, [&](const FVector&, float& Height) { Height = 0.f; return ECatGround::Ground; });
	Is(TEXT("So is a table, also at its edge"), EKind::Wide, [&](const FVector& Place, float& Height) { Height = 0.f; return Level(Place.X < 1.f); });
	Is(TEXT("and at its corner"), EKind::Wide, [&](const FVector& Place, float& Height) { Height = 0.f; return Level(Place.X < 3.f && Place.Y < 3.f); });
	Is(TEXT("A ledge along a wall is nothing to balance on"), EKind::Wide, [&](const FVector& Place, float& Height) { Height = 0.f; return Place.Y > 4.f ? ECatGround::Blocked : Level(Place.Y > -4.f); });
	Is(TEXT("The top of a post"), EKind::Post, [&](const FVector& Place, float& Height) { Height = 0.f; return Level(Place.Size2D() < 5.5f); });
	Is(TEXT("Beside everything"), EKind::None, [&](const FVector& Place, float& Height) { Height = 0.f; return Level(Place.X > 7.f); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNarrowPawsTest, "LimanPaws.Cat.Balance.PawsOnlyStandOnSomething", LimanTestFlags)
bool FNarrowPawsTest::RunTest(const FString& Parameters)
{
	struct FCase { const TCHAR* What; float Speed; float Yaw; TFunction<bool(const FVector&)> IsGround; };
	const FCase Cases[] = {
		{ TEXT("Walking along a rail"), 70.f, 0.f, [](const FVector& Place) { return FMath::Abs(Place.Y) <= 2.f; } },
		{ TEXT("Hurrying along a rail"), 120.f, 0.f, [](const FVector& Place) { return FMath::Abs(Place.Y) <= 4.f; } },
		{ TEXT("Standing across a rail"), 0.f, 90.f, [](const FVector& Place) { return FMath::Abs(Place.Y) <= 4.f; } },
		{ TEXT("Standing at the edge of a table"), 0.f, 0.f, [](const FVector& Place) { return Place.X < 1.f; } },
		{ TEXT("Standing on a post"), 0.f, 30.f, [](const FVector& Place) { return Place.Size2D() < 7.f; } }
	};
	for (const FCase& Case : Cases)
	{
		FCatSteps Steps;
		FTransform Body(FRotator(0.f, Case.Yaw, 0.f));
		Steps.Stand(Body);
		int32 Landed = 0, InTheAir = 0;
		bool bWasDown[4] = { true, true, true, true };
		for (float Time = 0.f; Time < 3.f; Time += 1.f / 60.f)
		{
			const FVector Velocity = Body.GetRotation().GetForwardVector() * Case.Speed;
			Body.AddToTranslation(Velocity / 60.f);
			Steps.Advance(1.f / 60.f, Body, Velocity, 0.f, [&](const FVector& Place) { return Case.IsGround(Place) ? TOptional<float>(0.f) : TOptional<float>(); });
			for (int32 Paw = 0; Paw < 4; ++Paw)
			{
				const FCatPaw& Now = Steps.Paws[Paw];
				InTheAir += Now.bDown && !Case.IsGround(Now.Place);
				Landed += Now.bDown && !bWasDown[Paw];
				bWasDown[Paw] = Now.bDown;
			}
		}
		TestEqual(FString(Case.What) + TEXT(": paws that stand on nothing"), InTheAir, 0);
		if (Case.Speed > 0.f)
		{
			TestTrue(FString::Printf(TEXT("%s: it takes steps (%d)"), Case.What, Landed), Landed > 15);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s: it stands still after a moment (%d steps)"), Case.What, Landed), Landed <= 8);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBalanceWalkTest, "LimanPaws.Cat.Balance.WalksAlongNarrowThings", LimanTestFlags)
bool FBalanceWalkTest::RunTest(const FString& Parameters)
{
	for (const float Width : { 4.f, 8.f, 12.f })
	{
		for (const float Aside : { 0.f, 25.f, -50.f }) // degrees between the push and the beam
		{
			for (const float FramesPerSecond : { 60.f, 20.f })
			{
				FCatGame Game;
				LimanBalanceTest::AddBeam(Game, Width, 30.f);
				LimanBalanceTest::PutOn(Game, 30.f);
				const FVector Along = FRotator(0.f, 30.f, 0.f).Vector(), Push = FRotator(0.f, 30.f + Aside, 0.f).Vector();
				float Furthest = 0.f;
				Game.Run(2.f, [&]
				{
					Game.Cat->AddMovementInput(Push);
					const FVector At = Game.Cat->GetActorLocation();
					Furthest = FMath::Max(Furthest, FMath::Abs(FVector::CrossProduct(At, Along).Z));
				}, FramesPerSecond);
				const FString What = FString::Printf(TEXT("%.0f cm wide, pushed %.0f degrees off, %.0f frames a second: "), Width, Aside, FramesPerSecond);
				TestEqual(What + TEXT("it is still up there"), LimanBalanceTest::Feet(Game), LimanBalanceTest::High, 3.f);
				TestTrue(What + FString::Printf(TEXT("in the middle (%.1f)"), Furthest), Furthest < Width / 2.f + 1.f);
				TestTrue(What + FString::Printf(TEXT("it got on (%.0f)"), FVector::DotProduct(Game.Cat->GetActorLocation(), Along)), FVector::DotProduct(Game.Cat->GetActorLocation(), Along) > 110.f);
				TestTrue(What + TEXT("and looks where it goes"), FVector::DotProduct(Game.Cat->GetActorForwardVector(), Along) > 0.98f);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBalanceStandTest, "LimanPaws.Cat.Balance.TurnsAlongItAndStepsOffWhenPushed", LimanTestFlags)
bool FBalanceStandTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	LimanBalanceTest::AddBeam(Game, 6.f);
	LimanBalanceTest::PutOn(Game, 70.f);
	Game.Run(1.5f);
	TestTrue(TEXT("Left alone, it turns along the beam"), FMath::Abs(Game.Cat->GetActorForwardVector().X) > 0.98f);
	TestEqual(TEXT("and stays up there"), LimanBalanceTest::Feet(Game), LimanBalanceTest::High, 3.f);
	const UCatPoseComponent* Pose = Game.Cat->FindComponentByClass<UCatPoseComponent>();
	for (const int32 Paw : { CatBone::fingers_l, CatBone::fingers_r, CatBone::toes_l, CatBone::toes_r })
	{
		const FVector At = Pose->GetComponentTransform().TransformPosition(Pose->GetPose().Bones[Paw].GetLocation());
		TestTrue(FString::Printf(TEXT("Each paw is on it (%.1f from the middle, %.1f high)"), At.Y, At.Z - LimanBalanceTest::High), FMath::Abs(At.Y) < 3.5f && At.Z - LimanBalanceTest::High < 2.5f && At.Z > LimanBalanceTest::High - 0.5f);
	}
	Game.Run(0.15f, [&] { Game.Cat->AddMovementInput(FVector::RightVector); });
	Game.Run(0.5f);
	TestEqual(TEXT("A nudge does not make it fall"), LimanBalanceTest::Feet(Game), LimanBalanceTest::High, 3.f);
	Game.Run(1.2f, [&] { Game.Cat->AddMovementInput(FVector::RightVector); });
	TestEqual(TEXT("Pushed on, it hops down"), LimanBalanceTest::Feet(Game), 0.f, 4.f);
	TestTrue(TEXT("on that side"), Game.Cat->GetActorLocation().Y > 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNoAirTest, "LimanPaws.Cat.Balance.NeverStandsOnAir", LimanTestFlags)
bool FNoAirTest::RunTest(const FString& Parameters)
{
	for (const float Beyond : { -6.f, 1.f, 6.f, 9.f })
	{
		FCatGame Game;
		Game.SpawnBox(FVector(-50.f - Beyond, 0.f, LimanBalanceTest::High / 2.f), FVector(100.f, 200.f, LimanBalanceTest::High));
		LimanBalanceTest::PutOn(Game, 0.f);
		Game.Run(1.f);
		TestEqual(FString::Printf(TEXT("With its middle %.0f cm past the edge of a table"), Beyond), LimanBalanceTest::Feet(Game), Beyond > 4.f ? 0.f : LimanBalanceTest::High, 3.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNarrowLeapTest, "LimanPaws.Cat.Balance.JumpsOntoTheMiddleOfNarrowThings", LimanTestFlags)
bool FNarrowLeapTest::RunTest(const FString& Parameters)
{
	for (const float Width : { 3.6f, 8.f })
	{
		for (const float Away : { 30.f, 61.f, 93.f })
		{
			FCatGame Game;
			Game.SpawnBox(FVector(Away, 0.f, 45.f), FVector(Width, 300.f, 90.f))->SetActorRotation(FRotator(0.f, 20.f, 0.f));
			Game.Run(0.2f);
			Game.Cat->Jump();
			Game.Run(2.5f);
			const FString What = FString::Printf(TEXT("%.1f cm wide, %.0f cm away: "), Width, Away);
			TestEqual(What + TEXT("it stands on it"), LimanBalanceTest::Feet(Game), 90.f, 3.f);
			const FVector From = Game.Cat->GetActorLocation() - FVector(Away, 0.f, 0.f);
			TestTrue(What + TEXT("in the middle"), FMath::Abs(From.RotateAngleAxis(-20.f, FVector::UpVector).X) < Width / 2.f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBalanceWaterTest, "LimanPaws.Cat.Balance.AlongTheRailOfABoat", LimanTestFlags)
bool FBalanceWaterTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	LimanBalanceTest::AddBeam(Game, 8.f, 0.f, 360.f);
	LimanBalanceTest::PutOn(Game, 0.f);
	AWaterReturnVolume* Water = Game.Spawn<AWaterReturnVolume>(FVector(0.f, 0.f, 10.f));
	Water->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(900.f, 900.f, 10.f));
	const FVector Push = FRotator(0.f, 20.f, 0.f).Vector();
	Game.Run(1.2f, [&] { Game.Cat->AddMovementInput(Push); });
	TestTrue(FString::Printf(TEXT("It walks along with water on both sides (%.0f)"), Game.Cat->GetActorLocation().X), Game.Cat->GetActorLocation().X > 60.f);
	Game.Run(1.6f, [&] { Game.Cat->AddMovementInput(Push); });
	TestEqual(TEXT("and stops where the rail ends"), LimanBalanceTest::Feet(Game), LimanBalanceTest::High, 3.f);
	return true;
}

#endif
