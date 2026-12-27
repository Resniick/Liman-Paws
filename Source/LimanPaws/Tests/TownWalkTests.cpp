#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cat/CatCharacter.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatSwimComponent.h"
#include "Core/LimanPlayerController.h"

namespace LimanWalk
{
	/** The harbor with its cat, which is led from place to place. */
	struct FWalk : FTestGame
	{
		ACatCharacter* Cat = nullptr;

		FWalk()
			: FTestGame(TEXT("Walk"))
		{
			if (OpenMap(TEXT("/Game/Maps/L_Harbor?Play")))
			{
				Run(0.5f);
				Cat = Cast<ACatCharacter>(Instance->GetFirstLocalPlayerController()->GetPawn());
			}
		}

		void Put(const FVector& At)
		{
			Cat->TeleportTo(At, FRotator::ZeroRotator, false, true);
			Run(0.6f, [] {}, 30.f);
		}

		/** Walks in a straight line towards a place. True if it got within 30 cm of it on the map. */
		bool GoTo(const FVector2D& To, float Seconds = 8.f)
		{
			for (int32 Tick = 0; Tick < Seconds * 30.f; ++Tick)
			{
				const FVector2D Left = To - FVector2D(Cat->GetActorLocation());
				if (Left.Size() < 30.f)
				{
					return true;
				}
				Run(1.f / 30.f, [this, Left] { Cat->AddMovementInput(FVector(Left.GetSafeNormal(), 0.f)); }, 30.f);
			}
			return false;
		}

		FString Where() const { return Cat->GetActorLocation().ToCompactString(); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLighthouseTest, "LimanPaws.World.Town.TheCatSwimsToTheLighthouseAndClimbsIt", LimanTestFlags)
bool FLighthouseTest::RunTest(const FString&)
{
	LimanWalk::FWalk Walk;
	UTEST_NOT_NULL("The cat", Walk.Cat);
	const FVector2D Isle(-9500.f, -4000.f), Tower = Isle + FVector2D(-150.f, 0.f);

	Walk.Put(FVector(Isle.X + 1500.f, Isle.Y, -80.f));
	TestTrue(TEXT("It swims off the island"), Walk.Cat->GetSwim()->IsSwimming());
	TestTrue(TEXT("It gets to the island"), Walk.GoTo(Isle + FVector2D(700.f, 0.f), 12.f));
	TestTrue(FString::Printf(TEXT("and walks ashore (%s)"), *Walk.Where()), !Walk.Cat->GetSwim()->IsSwimming() && Walk.Cat->GetCatMovement()->IsMovingOnGround());

	TestTrue(FString::Printf(TEXT("In at the door (%s)"), *Walk.Where()), Walk.GoTo(Tower + FVector2D(330.f, 0.f)) && Walk.GoTo(Tower + FVector2D(150.f, 0.f)));
	for (int32 Step = 0; Step <= 60; Step += 2)
	{
		const float Angle = FMath::DegreesToRadians(30.f + Step * 9.f);
		if (!Walk.GoTo(Tower + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 145.f, 3.f))
		{
			AddError(FString::Printf(TEXT("Stuck on the stair at step %d (%s)"), Step, *Walk.Where()));
			return true;
		}
	}
	const float Out = FMath::DegreesToRadians(235.f);
	Walk.GoTo(Tower + FVector2D(FMath::Cos(Out), FMath::Sin(Out)) * 200.f, 4.f);
	TestTrue(FString::Printf(TEXT("Up on the gallery (%s)"), *Walk.Where()), Walk.Cat->GetActorLocation().Z > 680.f && Walk.Cat->GetCatMovement()->IsMovingOnGround());
	return true;
}

#endif
