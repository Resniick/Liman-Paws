#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraComponent.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatStaminaComponent.h"
#include "Cat/CatVoiceComponent.h"
#include "Core/LimanTags.h"
#include "Framework/Application/SlateApplication.h"
#include "Interaction/Interactable.h"
#include "Interaction/InteractionComponent.h"
#include "Tests/TestActors.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatVoiceTest, "LimanPaws.Cat.Voice.NeverTheSameMeowTwice", LimanTestFlags)
bool FCatVoiceTest::RunTest(const FString& Parameters)
{
	TSet<int32> Heard;
	int32 Last = INDEX_NONE;
	for (int32 Time = 0; Time < 200; ++Time)
	{
		const int32 Now = UCatVoiceComponent::PickOther(4, Last);
		TestTrue(TEXT("One of the four, and not the last one"), Now >= 0 && Now < 4 && Now != Last);
		Heard.Add(Last = Now);
	}
	TestEqual(TEXT("All of them are heard"), Heard.Num(), 4);
	TestEqual(TEXT("With only one there is no choice"), UCatVoiceComponent::PickOther(1, 0), 0);
	return TestEqual(TEXT("After a longer list"), UCatVoiceComponent::PickOther(1, 3), 0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatSpeedTest, "LimanPaws.Cat.Movement.ReachesEachSpeed", LimanTestFlags)
bool FCatSpeedTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	UCatMovementComponent* Movement = Game.Cat->GetCatMovement();
	TestEqual(TEXT("A slow walk, unless told otherwise"), Game.SpeedAfterRunning(1.f), 100.f, 5.f);
	Movement->bWantsToHurry = true;
	TestEqual(TEXT("A brisk walk"), Game.SpeedAfterRunning(1.f), 165.f, 5.f);
	Movement->bWantsToSprint = true;
	TestEqual(TEXT("Sprint"), Game.SpeedAfterRunning(1.f), 420.f, 5.f);
	Movement->bWantsToSprint = false;
	Movement->bWantsToStalk = true;
	TestEqual(TEXT("Stalk"), Game.SpeedAfterRunning(1.f), 60.f, 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatGroundTest, "LimanPaws.Cat.Movement.StandsOnTheGround", LimanTestFlags)
bool FCatGroundTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	Game.Run(1.f);
	FHitResult Ground;
	const FVector At = Game.Cat->GetActorLocation();
	UTEST_TRUE("There is ground", Game.Instance->GetWorld()->LineTraceSingleByObjectType(Ground, At, At - FVector(0.f, 0.f, 50.f), FCollisionObjectQueryParams(ECC_WorldStatic)));
	TestEqual(TEXT("The body stands on the ground, not in the air above it"), float(Game.Cat->FindComponentByClass<UCatPoseComponent>()->GetComponentLocation().Z), float(Ground.ImpactPoint.Z), 0.15f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatStaminaTest, "LimanPaws.Cat.Stamina.RunsOutAndComesBack", LimanTestFlags)
bool FCatStaminaTest::RunTest(const FString& Parameters)
{
	UCatStaminaComponent* Stamina = NewObject<UCatStaminaComponent>();
	Stamina->Advance(5.f, true, false);
	TestEqual(TEXT("Five seconds of sprinting cost 30"), Stamina->Get(), 70.f);
	Stamina->Advance(1.f, false, false);
	TestEqual(TEXT("A second of trotting restores 10"), Stamina->Get(), 80.f);
	Stamina->Advance(0.5f, false, true);
	TestEqual(TEXT("Half a second of rest restores 15"), Stamina->Get(), 95.f);
	Stamina->Advance(5.f, false, true);
	TestEqual(TEXT("It never goes over the maximum"), Stamina->Get(), 100.f);

	Stamina->Advance(20.f, true, false);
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
	Game.Cat->GetStamina()->Advance(16.f, true, false); // 4 left, less than a second of sprinting
	TestEqual(TEXT("Still holding the button, but trotting"), Game.SpeedAfterRunning(1.5f), 240.f, 5.f);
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
	Game.Run(0.1f);
	TestEqual(TEXT("Nobody feels it from a distance"), Purrs, 0);
	Game.Run(1.5f);
	Purrs = 0;
	Game.Run(0.5f);
	TestEqual(TEXT("At the legs, purring is announced every frame"), Purrs, 30);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatCameraTest, "LimanPaws.Cat.Camera.LookingUpBringsItCloserSlowly", LimanTestFlags)
bool FCatCameraTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	APlayerController* Player = Game.Instance->GetFirstLocalPlayerController();
	if (!Player) { Player = Game.Spawn<APlayerController>(FVector::ZeroVector); }
	Player->Possess(Game.Cat);
	const UCameraComponent* Camera = Game.Cat->FindComponentByClass<UCameraComponent>();
	FString Seen;
	float Before = 0.f, Jump = 0.f, Closest = 1000.f;
	for (int32 Pitch = -60; Pitch <= 35; ++Pitch) // as far as the mouse goes up
	{
		Player->SetControlRotation(FRotator(Pitch, 0.f, 0.f));
		Game.Run(0.05f);
		const FVector Off = Camera->GetComponentLocation() - Game.Cat->GetActorLocation();
		const float Away = Off.Size();
		if (Pitch > -60) { Jump = FMath::Max(Jump, FMath::Abs(Away - Before)); }
		Before = Away;
		Closest = FMath::Min(Closest, Away);
		if (Pitch % 4 == 0) { Seen += FString::Printf(TEXT(" %d:%.0f/%.0f"), Pitch, Away, Off.Z); }
	}
	AddInfo(TEXT("Pitch, how far away and how much higher than the cat:") + Seen);
	TestTrue(FString::Printf(TEXT("One degree never moves it much (%.0f cm)"), Jump), Jump < 9.f);
	TestTrue(FString::Printf(TEXT("It never ends up at the cat's belly (%.0f cm)"), Closest), Closest > 55.f);

	Player->SetControlRotation(FRotator(-10.f, 0.f, 0.f));
	Game.SpawnBox(Game.Cat->GetActorLocation() + FVector(0.f, 0.f, 26.f + 3.f), FVector(500.f, 200.f, 6.f)); // the seat of a long bench
	Game.Run(0.5f);
	TestTrue(TEXT("Under something low it stays below it, and behind the cat"), Camera->GetComponentLocation().Z < Game.Cat->GetActorLocation().Z + 26.f
		&& Game.Cat->GetActorLocation().X - Camera->GetComponentLocation().X > 40.f);
	return true;
}

#endif
