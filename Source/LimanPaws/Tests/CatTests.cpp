#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatPose.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Cat/CatVoiceComponent.h"
#include "Core/LimanTags.h"
#include "Framework/Application/SlateApplication.h"
#include "Interaction/Interactable.h"
#include "Interaction/InteractionComponent.h"
#include "Tests/TestActors.h"

namespace
{
	/** A game with a floor and a cat standing on it. */
	struct FCatGame : FTestGame
	{
		FCatGame()
			: FTestGame(TEXT("Cat"))
		{
			SpawnBox(FVector(0.f, 0.f, -50.f), FVector(6000.f, 6000.f, 100.f));
			Cat = Spawn<ACatCharacter>(FVector(0.f, 0.f, 20.f));
			Cat->GetCatMovement()->bRunPhysicsWithNoController = true;
			BeginPlay();
			Run(0.5f);
		}

		/** Runs forward and returns the speed reached. */
		float SpeedAfterRunning(float Seconds)
		{
			Run(Seconds, [this] { Cat->AddMovementInput(FVector::ForwardVector); });
			return Cat->GetVelocity().Size2D();
		}

		AActor* AddNoticeable(ECatInterest Kind, const FVector& Location) const
		{
			AActor* Actor = SpawnBox(Location, FVector(10.f));
			UCatInterestComponent* Interest = NewObject<UCatInterestComponent>(Actor);
			Interest->Kind = Kind;
			Interest->RegisterComponent();
			return Actor;
		}

		ACatCharacter* Cat = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatSpeedTest, "LimanPaws.Cat.Movement.ReachesEachSpeed", LimanTestFlags)
bool FCatSpeedTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	UCatMovementComponent* Movement = Game.Cat->GetCatMovement();
	TestEqual(TEXT("Trot"), Game.SpeedAfterRunning(1.f), 300.f, 5.f);
	Movement->bWantsToSprint = true;
	TestEqual(TEXT("Sprint"), Game.SpeedAfterRunning(1.f), 650.f, 5.f);
	Movement->bWantsToSprint = false;
	Movement->bWantsToStalk = true;
	TestEqual(TEXT("Stalk"), Game.SpeedAfterRunning(1.f), 120.f, 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatJumpTest, "LimanPaws.Cat.Movement.JumpsAMetreTwenty", LimanTestFlags)
bool FCatJumpTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	const float Ground = Game.Cat->GetActorLocation().Z;
	float Highest = Ground;
	Game.Cat->Jump();
	Game.Run(1.5f, [&] { Highest = FMath::Max(Highest, float(Game.Cat->GetActorLocation().Z)); });
	TestEqual(TEXT("Height of a standing jump"), Highest - Ground, 120.f, 6.f);
	TestEqual(TEXT("The cat lands again"), float(Game.Cat->GetActorLocation().Z), Ground, 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatStaminaTest, "LimanPaws.Cat.Stamina.RunsOutAndComesBack", LimanTestFlags)
bool FCatStaminaTest::RunTest(const FString& Parameters)
{
	UCatStaminaComponent* Stamina = NewObject<UCatStaminaComponent>();
	Stamina->Advance(2.f, true, false);
	TestEqual(TEXT("Two seconds of sprinting cost 30"), Stamina->Get(), 70.f);
	Stamina->Advance(1.f, false, false);
	TestEqual(TEXT("A second of trotting restores 10"), Stamina->Get(), 80.f);
	Stamina->Advance(0.5f, false, true);
	TestEqual(TEXT("Half a second of rest restores 15"), Stamina->Get(), 95.f);
	Stamina->Advance(5.f, false, true);
	TestEqual(TEXT("It never goes over the maximum"), Stamina->Get(), 100.f);

	Stamina->Advance(10.f, true, false);
	TestEqual(TEXT("It never goes below zero"), Stamina->Get(), 0.f);
	TestFalse(TEXT("An exhausted cat cannot sprint"), Stamina->CanSprint());
	Stamina->Advance(1.f, false, false);
	TestFalse(TEXT("nor straight after getting a little back"), Stamina->CanSprint());
	Stamina->Advance(1.1f, false, false);
	TestTrue(TEXT("but it can after a short rest"), Stamina->CanSprint());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatExhaustedTest, "LimanPaws.Cat.Stamina.ExhaustedCatFallsBackToATrot", LimanTestFlags)
bool FCatExhaustedTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	Game.Cat->GetCatMovement()->bWantsToSprint = true;
	Game.Cat->GetStamina()->Advance(6.f, true, false); // 10 left, less than a second of sprinting
	TestEqual(TEXT("Still holding the button, but trotting"), Game.SpeedAfterRunning(1.5f), 300.f, 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatMeowChoiceTest, "LimanPaws.Cat.Behavior.MeowSuitsTheSituation", LimanTestFlags)
bool FCatMeowChoiceTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Chirp = LimanTags::Cat_Action_Meow_Chirp, Yowl = LimanTags::Cat_Action_Meow_Yowl, Hiss = LimanTags::Cat_Action_Meow_Hiss;
	const auto Meow = [](float Rival, float Food) { return UCatBehaviorComponent::ResolveMeow({ Rival, Food }); };
	TestEqual(TEXT("Nothing around: a friendly chirp"), Meow(1e6f, 1e6f), Chirp);
	TestEqual(TEXT("Food close by: a demanding yowl"), Meow(1e6f, 399.f), Yowl);
	TestEqual(TEXT("Food too far to smell"), Meow(1e6f, 401.f), Chirp);
	TestEqual(TEXT("A rival close by: a warning hiss"), Meow(599.f, 1e6f), Hiss);
	TestEqual(TEXT("A rival too far to care about"), Meow(601.f, 1e6f), Chirp);
	TestEqual(TEXT("A rival matters more than food"), Meow(500.f, 100.f), Hiss);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatMeowTest, "LimanPaws.Cat.Behavior.MeowsAreSpacedAndNoticeTheWorld", LimanTestFlags)
bool FCatMeowTest::RunTest(const FString& Parameters)
{
	int32 Meows = 0, Hisses = 0;
	FCatGame Game;
	Game.CountEvents(LimanTags::Cat_Action_Meow, Meows);
	Game.CountEvents(LimanTags::Cat_Action_Meow_Hiss, Hisses);
	UCatBehaviorComponent* Behavior = Game.Cat->GetBehavior();

	TestTrue(TEXT("The first meow"), Behavior->RequestAction(ECatAction::Meow));
	TestFalse(TEXT("Too soon for another"), Behavior->RequestAction(ECatAction::Meow));
	Game.Run(0.5f);
	TestFalse(TEXT("Still too soon after 0.5 s"), Behavior->RequestAction(ECatAction::Meow));
	Game.Run(0.2f);
	Game.AddNoticeable(ECatInterest::Rival, FVector(300.f, 0.f, 10.f));
	TestTrue(TEXT("Fine after 0.7 s"), Behavior->RequestAction(ECatAction::Meow));
	TestEqual(TEXT("Two meows were announced"), Meows, 2);
	TestEqual(TEXT("The one near a rival was a hiss"), Hisses, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatPurrTest, "LimanPaws.Cat.Behavior.PurrStopsWhenThePersonLeaves", LimanTestFlags)
bool FCatPurrTest::RunTest(const FString& Parameters)
{
	int32 Purrs = 0;
	FCatGame Game;
	Game.CountEvents(LimanTags::Cat_Action_Purr, Purrs);
	UCatBehaviorComponent* Behavior = Game.Cat->GetBehavior();
	TestFalse(TEXT("Nobody to rub against"), Behavior->RequestAction(ECatAction::Purr));

	AActor* Person = Game.AddNoticeable(ECatInterest::Person, FVector(100.f, 0.f, 90.f));
	TestTrue(TEXT("Someone in reach"), Behavior->RequestAction(ECatAction::Purr));
	Game.Run(0.5f);
	TestEqual(TEXT("Purring is announced every frame"), Purrs, 30);
	TestTrue(TEXT("The cat keeps at it"), Behavior->GetCurrentAction() == ECatAction::Purr && Behavior->GetTarget() == Person);

	Person->SetActorLocation(FVector(1000.f, 0.f, 90.f));
	Game.Run(0.1f);
	TestTrue(TEXT("It stops when the person walks off"), Behavior->GetCurrentAction() == ECatAction::None);
	TestNull(TEXT("and forgets them"), Behavior->GetTarget());

	const int32 Before = Purrs;
	Game.Run(0.2f);
	TestEqual(TEXT("No more purring is announced"), Purrs, Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatPurrGoneTest, "LimanPaws.Cat.Behavior.PurrSurvivesThePersonVanishing", LimanTestFlags)
bool FCatPurrGoneTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	AActor* Person = Game.AddNoticeable(ECatInterest::Person, FVector(80.f, 0.f, 90.f));
	UTEST_TRUE("Purring starts", Game.Cat->GetBehavior()->RequestAction(ECatAction::Purr));
	Person->Destroy();
	Game.Run(0.1f);
	TestTrue(TEXT("Purring stops"), Game.Cat->GetBehavior()->GetCurrentAction() == ECatAction::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatFocusTest, "LimanPaws.Cat.Behavior.PurrStopsWhenTheWindowLosesFocus", LimanTestFlags)
bool FCatFocusTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	Game.AddNoticeable(ECatInterest::Person, FVector(80.f, 0.f, 90.f));
	UTEST_TRUE("Purring starts", Game.Cat->GetBehavior()->RequestAction(ECatAction::Purr));
	FSlateApplication::Get().OnApplicationActivationStateChanged().Broadcast(false);
	TestTrue(TEXT("Purring stops"), Game.Cat->GetBehavior()->GetCurrentAction() == ECatAction::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatRestTest, "LimanPaws.Cat.Behavior.RestsUntilItMoves", LimanTestFlags)
bool FCatRestTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	UCatBehaviorComponent* Behavior = Game.Cat->GetBehavior();
	TestTrue(TEXT("Grooming starts"), Behavior->RequestAction(ECatAction::Groom));
	Game.Run(0.2f);
	TestTrue(TEXT("Grooming is rest"), Behavior->IsResting());
	Game.SpeedAfterRunning(0.1f);
	TestTrue(TEXT("Walking ends it"), Behavior->GetCurrentAction() == ECatAction::None);

	Game.Run(9.f);
	TestFalse(TEXT("Not loafing yet after 9 s"), Behavior->IsResting());
	Game.Run(2.f);
	TestTrue(TEXT("Loafing after standing still for 10 s"), Behavior->GetCurrentAction() == ECatAction::Loaf);
	Game.Cat->Jump();
	Game.Run(0.1f);
	TestTrue(TEXT("Jumping ends it"), Behavior->GetCurrentAction() == ECatAction::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatSwipeTest, "LimanPaws.Cat.Behavior.SwipeKnocksThingsAway", LimanTestFlags)
bool FCatSwipeTest::RunTest(const FString& Parameters)
{
	int32 Swipes = 0;
	FCatGame Game;
	Game.CountEvents(LimanTags::Cat_Action_Swipe, Swipes);
	AActor* Glass = Game.SpawnBox(FVector(35.f, 0.f, 5.f), FVector(8.f), /*bMovable*/ true);
	AActor* Behind = Game.SpawnBox(FVector(-35.f, 0.f, 5.f), FVector(8.f), /*bMovable*/ true);
	Game.Run(0.5f);
	const FVector GlassStart = Glass->GetActorLocation(), BehindStart = Behind->GetActorLocation();

	TestTrue(TEXT("The cat swipes"), Game.Cat->GetBehavior()->RequestAction(ECatAction::Swipe));
	TestFalse(TEXT("and needs a moment before the next"), Game.Cat->GetBehavior()->RequestAction(ECatAction::Swipe));
	Game.Run(0.5f);
	TestTrue(TEXT("What is in front moves away"), Glass->GetActorLocation().X > GlassStart.X + 10.f);
	TestTrue(TEXT("What is behind stays put"), FVector::Dist(Behind->GetActorLocation(), BehindStart) < 2.f);
	TestEqual(TEXT("One swipe was announced"), Swipes, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatPoseTest, "LimanPaws.Cat.Pose.StaysInOnePieceAndAboveGround", LimanTestFlags)
bool FCatPoseTest::RunTest(const FString& Parameters)
{
	FRandomStream Random(7);
	float LargestGap = 0.f, LowestPaw = 0.f;
	bool bValid = true;
	for (int32 Sample = 0; Sample < 2000; ++Sample)
	{
		FCatPoseInput Input;
		Input.Speed = Random.FRandRange(0.f, 700.f);
		Input.TurnRate = Random.FRandRange(-600.f, 600.f);
		Input.Stride = Random.FRand();
		Input.Time = Random.FRandRange(0.f, 1000.f);
		Input.Crouch = Random.FRand();
		Input.Loaf = Random.FRand();
		Input.Groom = Random.FRand();
		Input.Purr = Random.FRand();
		Input.Swipe = Random.FRand();
		const FCatPose Pose = CatPose::Compute(Input);
		for (const FTransform& Part : Pose.Parts)
		{
			bValid &= Part.IsValid();
		}
		for (int32 Leg = 0; Leg < 4; ++Leg)
		{
			const FVector Knee = Pose.Parts[CatPart::UpperLeg0 + Leg].TransformPosition(FVector(0.f, 0.f, -CatPose::LegLength));
			const FTransform& Lower = Pose.Parts[CatPart::LowerLeg0 + Leg];
			LargestGap = FMath::Max(LargestGap, float(FVector::Dist(Knee, Lower.GetLocation())));
			LowestPaw = FMath::Min(LowestPaw, float(Lower.TransformPosition(FVector(0.f, 0.f, -CatPose::LegLength)).Z));
		}
	}
	TestTrue(TEXT("Every part has a valid place"), bValid);
	TestTrue(FString::Printf(TEXT("Legs never come apart at the knee (largest gap %.2f cm)"), LargestGap), LargestGap < 0.1f);
	TestTrue(FString::Printf(TEXT("Paws never sink into the ground (lowest %.2f cm)"), LowestPaw), LowestPaw > -1.f);

	const FCatPose Standing = CatPose::Compute(FCatPoseInput());
	for (int32 Leg = 0; Leg < 4; ++Leg)
	{
		TestEqual(TEXT("A standing cat has every paw on the ground"),
			float(Standing.Parts[CatPart::LowerLeg0 + Leg].TransformPosition(FVector(0.f, 0.f, -CatPose::LegLength)).Z), 0.f, 0.5f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatAssetsTest, "LimanPaws.Cat.Assets.NothingIsMissing", LimanTestFlags)
bool FCatAssetsTest::RunTest(const FString& Parameters)
{
	UClass* CatClass = LoadClass<ACatCharacter>(nullptr, TEXT("/Game/Cat/BP_Cat.BP_Cat_C"));
	UTEST_NOT_NULL("BP_Cat", CatClass);
	for (const UActorComponent* Component : CatClass->GetDefaultObject<ACatCharacter>()->GetComponents())
	{
		if (!Component->IsA<UCatPoseComponent>() && !Component->IsA<UCatVoiceComponent>())
		{
			continue;
		}
		for (TFieldIterator<FObjectProperty> Slot(Component->GetClass(), EFieldIterationFlags::None); Slot; ++Slot)
		{
			if (Slot->HasAnyPropertyFlags(CPF_Edit))
			{
				TestNotNull(FString::Printf(TEXT("%s of %s"), *Slot->GetName(), *Component->GetName()),
					Slot->GetObjectPropertyValue_InContainer(Component));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInteractionTest, "LimanPaws.Interaction.PicksTheNearestUsableThingInFront", LimanTestFlags)
bool FInteractionTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	UInteractionComponent* Interaction = Game.Cat->GetInteraction();
	Game.Run(0.2f);
	TestNull(TEXT("Nothing to use"), Interaction->GetFocused());
	TestFalse(TEXT("so using does nothing"), Interaction->Interact());

	ATestInteractable* Behind = Game.Spawn<ATestInteractable>(FVector(-50.f, 0.f, 10.f));
	ATestInteractable* Far = Game.Spawn<ATestInteractable>(FVector(140.f, 0.f, 10.f));
	ATestInteractable* Near = Game.Spawn<ATestInteractable>(FVector(100.f, 20.f, 10.f));
	ATestInteractable* Used = Game.Spawn<ATestInteractable>(FVector(60.f, 0.f, 10.f));
	Used->bUsable = false;
	ATestInteractable* TooFar = Game.Spawn<ATestInteractable>(FVector(200.f, 0.f, 10.f));
	Game.Run(0.2f);

	TestEqual(TEXT("The nearest usable one in front"), Interaction->GetFocused(), static_cast<AActor*>(Near));
	TestTrue(TEXT("Using it works"), Interaction->Interact());
	TestEqual(TEXT("It was used once"), Near->Uses, 1);
	TestEqual(TEXT("Nothing else was"), Behind->Uses + Far->Uses + Used->Uses + TooFar->Uses, 0);
	return true;
}

#endif
