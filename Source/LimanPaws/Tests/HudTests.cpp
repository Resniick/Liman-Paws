#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatControls.h"
#include "Core/LimanSaveGame.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "Mission/Objective_CountEvent.h"
#include "Core/LimanTags.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MoodTrustComponent.h"
#include "UI/HudView.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudKeysTest, "LimanPaws.UI.Hud.KeysMatchTheDevice", LimanTestFlags)
bool FHudKeysTest::RunTest(const FString& Parameters)
{
	const UCatControls* Controls = UCatControls::Create(GetTransientPackage());
	const auto Is = [&](const UInputAction* Action, const TCHAR* Keyboard, const TCHAR* Gamepad)
	{
		TestEqual(TEXT("Keyboard"), Controls->GetKeyText(Action, false).ToString(), FString(Keyboard));
		TestEqual(TEXT("Gamepad"), Controls->GetKeyText(Action, true).ToString(), FString(Gamepad));
	};
	Is(Controls->Jump, TEXT("Space"), TEXT("A"));
	Is(Controls->Sprint, TEXT("Shift"), TEXT("RT"));
	Is(Controls->Stalk, TEXT("Ctrl"), TEXT("B"));
	Is(Controls->Hurry, TEXT("C"), TEXT(""));
	Is(Controls->Meow, TEXT("E"), TEXT("X"));
	Is(Controls->Purr, TEXT("F"), TEXT("Y"));
	Is(Controls->Interact, TEXT("T"), TEXT("LB"));
	Is(Controls->Groom, TEXT("R"), TEXT("D-pad down"));
	Is(Controls->Swipe, TEXT("Left click"), TEXT("RB"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudHintTest, "LimanPaws.UI.Hud.HintsTeachHowToCharmSomeone", LimanTestFlags)
bool FHudHintTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	const UCatControls& Controls = Game.Cat->GetControls();
	const auto Hint = [&] { return ReadHud(*Game.Cat).HintAction; };
	TestTrue(TEXT("Alone: nothing to suggest"), ReadHud(*Game.Cat).Hint.IsEmpty() && !ReadHud(*Game.Cat).Person.IsValid());

	AHumanCharacter* Person = Game.Spawn<AHumanCharacter>(FVector(300.f, 0.f, 92.f));
	Game.Run(0.2f);
	TestTrue(TEXT("Someone nearby: meow"), Hint() == Controls.Meow);
	TestTrue(TEXT("They get the meter"), ReadHud(*Game.Cat).Person.Get() == Person);

	Game.Cat->GetBehavior()->RequestAction(ECatAction::Meow);
	TestTrue(TEXT("Curious but out of reach: advice without a button"), !Hint() && !ReadHud(*Game.Cat).Hint.IsEmpty());
	Person->SetActorLocation(FVector(90.f, 0.f, 92.f));
	TestTrue(TEXT("Close enough: rub"), Hint() == Controls.Purr);

	Game.Cat->GetBehavior()->RequestAction(ECatAction::Purr);
	Game.Run(1.f); // It gets to the legs.
	const float Before = ReadHud(*Game.Cat).Affection;
	Game.Run(1.f);
	TestTrue(TEXT("No nagging while it is going well"), ReadHud(*Game.Cat).Hint.IsEmpty());
	TestEqual(TEXT("The meter fills, in four seconds"), ReadHud(*Game.Cat).Affection - Before, 0.25f, 0.03f);
	Game.Cat->GetBehavior()->StopAction();

	Person->GetMoodTrust()->HandleCatEvent({ LimanTags::Cat_Action_Meow_Yowl, Game.Cat, nullptr, Game.Cat->GetActorLocation(), 1.f });
	TestTrue(TEXT("Annoyed: groom"), Hint() == Controls.Groom);

	Person->GetMoodTrust()->bGrumpy = true;
	Game.Get<ULimanSaveSubsystem>().StartNewGame();
	TestTrue(TEXT("Grumpy and nothing to give: advice"), !Hint() && !ReadHud(*Game.Cat).Hint.IsEmpty());
	Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld = 1;
	Game.Cat->SetActorLocationAndRotation(FVector(20.f, 0.f, 14.f), FRotator::ZeroRotator); // Rubbing led it round the legs.
	Game.Run(0.2f);
	TestTrue(TEXT("Grumpy with a trinket at hand: give it"), Hint() == Controls.Interact);
	TestEqual(TEXT("The trinket is counted"), ReadHud(*Game.Cat).Trinkets, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudMissionTest, "LimanPaws.UI.Hud.ShowsTheMissionAndStamina", LimanTestFlags)
bool FHudMissionTest::RunTest(const FString& Parameters)
{
	FCatGame Game;
	UMissionDataAsset* Mission = NewObject<UMissionDataAsset>();
	Mission->MissionTag = FGameplayTag::RequestGameplayTag(TEXT("Mission.HarborCharm"));
	Mission->Title = FText::FromString(TEXT("Title"));
	UObjective_CountEvent* Objective = NewObject<UObjective_CountEvent>(Mission);
	Objective->Description = FText::FromString(TEXT("Step"));
	Objective->EventTag = LimanTags::World_Event_Pet;
	Objective->RequiredCount = 3;
	Mission->Objectives.Add(Objective);
	UTEST_TRUE("Starts", Game.Get<UMissionSubsystem>().StartMission(Mission));
	Game.Get<UGameEventSubsystem>().Broadcast({ LimanTags::World_Event_Pet, nullptr, nullptr, FVector::ZeroVector, 1.f });

	const FHudView View = ReadHud(*Game.Cat);
	TestEqual(TEXT("Title"), View.MissionTitle.ToString(), FString(TEXT("Title")));
	TestEqual(TEXT("Step"), View.MissionStep.ToString(), FString(TEXT("Step")));
	TestEqual(TEXT("Count"), View.MissionProgress.ToString(), FString(TEXT("1 / 3")));

	TestEqual(TEXT("Rested"), View.Stamina, 1.f);
	Game.Cat->GetCatMovement()->bWantsToSprint = true;
	Game.SpeedAfterRunning(2.f);
	TestEqual(TEXT("After two seconds of sprinting"), ReadHud(*Game.Cat).Stamina, 0.88f, 0.03f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMeterPlaceTest, "LimanPaws.UI.Hud.MeterStaysOnScreen", LimanTestFlags)
bool FMeterPlaceTest::RunTest(const FString& Parameters)
{
	const FVector2D Screen(1920.f, 1080.f);
	TestEqual(TEXT("Over the head when there is room"), PlaceMeter(FVector2D(900.f, 400.f), Screen), FVector2D(900.f, 400.f));
	// Up close, the head is above the screen. That is where the cat rubs, so the meter matters most.
	const FVector2D Close = PlaceMeter(FVector2D(900.f, -700.f), Screen);
	TestTrue(TEXT("Pulled down when the head is above the screen"), Close.X == 900.f && Close.Y > 50.f && Close.Y < 200.f);
	const FVector2D Corner = PlaceMeter(FVector2D(300.f, 60.f), Screen);
	TestTrue(TEXT("Below the mission, which is in the top left corner"), Corner.X == 300.f && Corner.Y > 200.f && Corner.Y < 260.f);
	const FVector2D Aside = PlaceMeter(FVector2D(5000.f, 3000.f), Screen);
	TestTrue(TEXT("Pulled in from the side and the bottom"), Aside.X < 1850.f && Aside.X > 1600.f && Aside.Y < 1080.f && Aside.Y > 700.f);
	return true;
}

#endif
