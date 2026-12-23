#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanTags.h"
#include "Interaction/InteractionComponent.h"
#include "NPC/HumanCharacter.h"
#include "NPC/HumanPose.h"
#include "NPC/MoodTrustComponent.h"
#include "World/TrinketPickup.h"

namespace
{
	/** A level with a floor and people. The cat's actions are sent directly, so rules are tested without moving it. */
	struct FTownGame : FTestGame
	{
		FTownGame()
			: FTestGame(TEXT("Town"))
		{
			Open();
		}

		/** Also used after Relaunch(), which throws the old level away. */
		void Open()
		{
			SpawnBox(FVector(0.f, 0.f, -50.f), FVector(6000.f, 6000.f, 100.f));
			CatActor = SpawnBox(FVector(0.f, 0.f, 10.f), FVector(10.f));
			BeginPlay();
		}

		AHumanCharacter* AddPerson(const FVector& Location, bool bGrumpy = false, FName Id = NAME_None) const
		{
			AHumanCharacter* Person = Spawn<AHumanCharacter>(Location + FVector(0.f, 0.f, 92.f));
			Person->GetMoodTrust()->bGrumpy = bGrumpy;
			Person->GetMoodTrust()->PersonId = Id;
			Get<ULimanSaveSubsystem>().OnSaveReplaced.Broadcast(); // Read the save again, now that the person has a name.
			Run(0.1f);
			return Person;
		}

		void Send(const FGameplayTag& Action, AActor* Target = nullptr, float Magnitude = 1.f) const
		{
			FLimanGameEvent Event;
			Event.Tag = Action;
			Event.Instigator = CatActor;
			Event.Target = Target;
			Event.Location = CatActor->GetActorLocation();
			Event.Magnitude = Magnitude;
			Get<UGameEventSubsystem>().Broadcast(Event);
		}

		void Rub(AHumanCharacter* Person, float Seconds) const
		{
			Run(Seconds, [&] { Send(LimanTags::Cat_Action_Purr, Person, 1.f / 60.f); });
		}

		AActor* CatActor = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMoodChirpTest, "LimanPaws.NPC.Mood.ChirpOpensTheDoor", LimanTestFlags)
bool FMoodChirpTest::RunTest(const FString& Parameters)
{
	FTownGame Game;
	AHumanCharacter* Near = Game.AddPerson(FVector(490.f, 0.f, 0.f));
	AHumanCharacter* Far = Game.AddPerson(FVector(0.f, 510.f, 0.f));
	Game.Rub(Near, 1.f);
	TestEqual(TEXT("Rubbing a stranger does nothing"), Near->GetMoodTrust()->GetAffection(), 0.f);
	TestTrue(TEXT("They have not even noticed"), Near->GetMoodTrust()->GetMood() == EHumanMood::Neutral);

	Game.Send(LimanTags::Cat_Action_Meow_Chirp);
	TestTrue(TEXT("A chirp makes someone nearby curious"), Near->GetMoodTrust()->GetMood() == EHumanMood::Curious);
	TestTrue(TEXT("but not someone far away"), Far->GetMoodTrust()->GetMood() == EHumanMood::Neutral);

	Game.Run(16.f);
	TestTrue(TEXT("Curiosity passes if nothing follows"), Near->GetMoodTrust()->GetMood() == EHumanMood::Neutral);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMoodPetTest, "LimanPaws.NPC.Mood.EnoughRubbingGivesOnePet", LimanTestFlags)
bool FMoodPetTest::RunTest(const FString& Parameters)
{
	int32 Pets = 0;
	FTownGame Game;
	Game.CountEvents(LimanTags::World_Event_Pet, Pets);
	AHumanCharacter* Person = Game.AddPerson(FVector(80.f, 0.f, 0.f));
	Game.Send(LimanTags::Cat_Action_Meow_Chirp);
	Game.Rub(Person, 2.f);
	TestEqual(TEXT("Two seconds are worth 50"), Person->GetMoodTrust()->GetAffection(), 50.f, 0.5f);
	TestEqual(TEXT("Not enough yet"), Pets, 0);
	Game.Rub(Person, 2.1f);
	TestEqual(TEXT("Four seconds give a pet"), Pets, 1);
	TestTrue(TEXT("The person is charmed"), Person->GetMoodTrust()->GetMood() == EHumanMood::Charmed);
	TestTrue(TEXT("and crouches down"), Person->IsPetting());
	Game.Rub(Person, 7.f);
	TestEqual(TEXT("More rubbing does not give another"), Pets, 1);
	TestFalse(TEXT("They stand up again"), Person->IsPetting());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMoodAgainTest, "LimanPaws.NPC.Mood.SamePersonAgainAfterAMinute", LimanTestFlags)
bool FMoodAgainTest::RunTest(const FString& Parameters)
{
	int32 Pets = 0;
	FTownGame Game;
	Game.CountEvents(LimanTags::World_Event_Pet, Pets);
	AHumanCharacter* Person = Game.AddPerson(FVector(80.f, 0.f, 0.f));
	const UMoodTrustComponent* Mood = Person->GetMoodTrust();
	Game.Send(LimanTags::Cat_Action_Meow_Chirp);
	Game.Rub(Person, 4.1f);
	UTEST_EQUAL("First pet", Pets, 1);

	// Being annoying must not be a way around the wait.
	Game.Send(LimanTags::Cat_Action_Meow_Yowl);
	Game.Run(11.f);
	Game.Send(LimanTags::Cat_Action_Meow_Chirp);
	TestTrue(TEXT("Still content after a yowl wore off"), Mood->GetMood() == EHumanMood::Charmed);

	Game.Run(47.f); // 58 s after the pet
	Game.Send(LimanTags::Cat_Action_Meow_Chirp);
	Game.Rub(Person, 1.f);
	TestEqual(TEXT("Not again within a minute"), Mood->GetAffection(), 0.f);

	Game.Run(2.f);
	Game.Send(LimanTags::Cat_Action_Meow_Chirp);
	Game.Rub(Person, 4.1f);
	TestEqual(TEXT("After a minute they pet the cat again"), Pets, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMoodAnnoyTest, "LimanPaws.NPC.Mood.LoudCatsAreAnnoying", LimanTestFlags)
bool FMoodAnnoyTest::RunTest(const FString& Parameters)
{
	for (const FGameplayTag& Loud : { FGameplayTag(LimanTags::Cat_Action_Meow_Yowl), FGameplayTag(LimanTags::Cat_Action_Meow_Hiss) })
	{
		FTownGame Game;
		AHumanCharacter* Person = Game.AddPerson(FVector(80.f, 0.f, 0.f));
		AHumanCharacter* Far = Game.AddPerson(FVector(0.f, 510.f, 0.f));
		const UMoodTrustComponent* Mood = Person->GetMoodTrust();
		Game.Send(LimanTags::Cat_Action_Meow_Chirp);
		Game.Rub(Person, 2.f);
		Game.Send(Loud);
		TestEqual(TEXT("It costs 30 affection"), Mood->GetAffection(), 20.f, 0.5f);
		TestTrue(TEXT("The person is annoyed"), Mood->GetMood() == EHumanMood::Annoyed);
		TestTrue(TEXT("Someone far away does not mind"), Far->GetMoodTrust()->GetMood() == EHumanMood::Neutral);

		Game.Send(LimanTags::Cat_Action_Meow_Chirp);
		Game.Rub(Person, 1.f);
		TestEqual(TEXT("Charm does not work on them now"), Mood->GetAffection(), 20.f, 0.5f);
		Game.Send(Loud);
		TestEqual(TEXT("Affection never goes below zero"), Mood->GetAffection(), 0.f);

		Game.Run(9.7f);
		TestTrue(TEXT("Still annoyed just before 10 s"), Mood->GetMood() == EHumanMood::Annoyed);
		Game.Run(0.5f);
		TestTrue(TEXT("Over it after 10 s"), Mood->GetMood() == EHumanMood::Neutral);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMoodGroomTest, "LimanPaws.NPC.Mood.GroomingNearbyCalmsPeople", LimanTestFlags)
bool FMoodGroomTest::RunTest(const FString& Parameters)
{
	FTownGame Game;
	AHumanCharacter* Person = Game.AddPerson(FVector(200.f, 0.f, 0.f));
	const UMoodTrustComponent* Mood = Person->GetMoodTrust();
	const auto Groom = [&](float Seconds) { Game.Run(Seconds, [&] { Game.Send(LimanTags::Cat_Action_Groom, nullptr, 1.f / 60.f); }); };
	Game.Send(LimanTags::Cat_Action_Meow_Yowl);
	Groom(4.8f);
	TestTrue(TEXT("Still annoyed just before 5 s"), Mood->GetMood() == EHumanMood::Annoyed);
	Groom(0.4f);
	TestTrue(TEXT("Calm after 5 s instead of 10"), Mood->GetMood() == EHumanMood::Neutral);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMoodGrumpyTest, "LimanPaws.NPC.Mood.GrumpyPeopleRememberAGift", LimanTestFlags)
bool FMoodGrumpyTest::RunTest(const FString& Parameters)
{
	FTownGame Game;
	AHumanCharacter* Person = Game.AddPerson(FVector(80.f, 0.f, 0.f), /*bGrumpy*/ true, TEXT("Kemal"));
	Game.Send(LimanTags::Cat_Action_Meow_Chirp);
	Game.Rub(Person, 5.f);
	TestTrue(TEXT("Charm does not work on a grumpy person"), Person->GetMoodTrust()->GetMood() == EHumanMood::Wary);
	TestEqual(TEXT("at all"), Person->GetMoodTrust()->GetAffection(), 0.f);
	TestFalse(TEXT("Without a trinket there is nothing to give"), Person->CanInteract(Game.CatActor));

	Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld = 1;
	UTEST_TRUE("With one, there is", Person->CanInteract(Game.CatActor));
	Person->Interact(Game.CatActor);
	TestEqual(TEXT("The trinket is gone"), Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld, 0);
	TestTrue(TEXT("The gift makes them curious"), Person->GetMoodTrust()->GetMood() == EHumanMood::Curious);
	TestFalse(TEXT("They do not want another"), Person->CanInteract(Game.CatActor));

	Game.Relaunch();
	Game.Open();
	Person = Game.AddPerson(FVector(80.f, 0.f, 0.f), true, TEXT("Kemal"));
	AHumanCharacter* Other = Game.AddPerson(FVector(80.f, 80.f, 0.f), true, TEXT("Osman"));
	Game.Send(LimanTags::Cat_Action_Meow_Chirp);
	TestTrue(TEXT("They remember after a restart"), Person->GetMoodTrust()->GetMood() == EHumanMood::Curious);
	TestTrue(TEXT("Another grumpy person got nothing"), Other->GetMoodTrust()->GetMood() == EHumanMood::Wary);

	Game.Get<ULimanSaveSubsystem>().StartNewGame();
	TestTrue(TEXT("A new game makes them grumpy again"), Person->GetMoodTrust()->GetMood() == EHumanMood::Wary);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrinketTest, "LimanPaws.World.Trinket.TakenOnceAndRemembered", LimanTestFlags)
bool FTrinketTest::RunTest(const FString& Parameters)
{
	int32 Collected = 0;
	FTownGame Game;
	const auto Place = [&Game]
	{
		ATrinketPickup* Made = Game.Spawn<ATrinketPickup>(FVector(50.f, 0.f, 10.f));
		Made->TrinketId = TEXT("Pier");
		Game.Get<ULimanSaveSubsystem>().OnSaveReplaced.Broadcast();
		return Made;
	};
	Game.CountEvents(LimanTags::World_Event_Trinket_Collected, Collected);
	ATrinketPickup* Trinket = Place();
	UTEST_TRUE("It can be taken", Trinket->CanInteract(Game.CatActor));
	Trinket->Interact(Game.CatActor);
	TestEqual(TEXT("The cat carries one"), Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld, 1);
	TestEqual(TEXT("It was announced"), Collected, 1);
	TestTrue(TEXT("It is gone from the world"), Trinket->IsTaken() && !Trinket->CanInteract(Game.CatActor));

	Game.Relaunch();
	Game.Open();
	Trinket = Place();
	TestTrue(TEXT("It stays gone after a restart"), Trinket->IsTaken());
	TestEqual(TEXT("and is still carried"), Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld, 1);
	Game.Get<ULimanSaveSubsystem>().StartNewGame();
	TestFalse(TEXT("A new game puts it back"), Trinket->IsTaken());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealPetTest, "LimanPaws.NPC.Mood.ARealCatEarnsAPet", LimanTestFlags)
bool FRealPetTest::RunTest(const FString& Parameters)
{
	int32 Pets = 0;
	FCatGame Game;
	Game.CountEvents(LimanTags::World_Event_Pet, Pets);
	AHumanCharacter* Near = Game.Spawn<AHumanCharacter>(FVector(80.f, 0.f, 92.f));
	AHumanCharacter* Next = Game.Spawn<AHumanCharacter>(FVector(0.f, 115.f, 92.f));
	Game.Run(0.2f);
	Game.Cat->GetBehavior()->RequestAction(ECatAction::Meow);
	UTEST_TRUE("Both people are curious", Near->GetMoodTrust()->GetMood() == EHumanMood::Curious && Next->GetMoodTrust()->GetMood() == EHumanMood::Curious);

	float Closest = 1e6f, Farthest = 0.f, Turned = 0.f;
	FVector Last = Game.Cat->GetActorLocation() - Near->GetActorLocation();
	UTEST_TRUE("The cat starts rubbing", Game.Cat->GetBehavior()->RequestAction(ECatAction::Purr));
	Game.Run(3.8f, [&]
	{
		const FVector Now = Game.Cat->GetActorLocation() - Near->GetActorLocation();
		Closest = FMath::Min(Closest, float(Now.Size2D()));
		Farthest = FMath::Max(Farthest, float(Now.Size2D()));
		Turned += FMath::FindDeltaAngleDegrees(FMath::RadiansToDegrees(FMath::Atan2(Last.Y, Last.X)), FMath::RadiansToDegrees(FMath::Atan2(Now.Y, Now.X)));
		Last = Now;
	});
	TestEqual(TEXT("Only the nearest person gains affection"), Next->GetMoodTrust()->GetAffection(), 0.f);
	TestTrue(TEXT("and does"), Near->GetMoodTrust()->GetAffection() > 90.f);
	Game.Run(0.5f);
	TestEqual(TEXT("One pet"), Pets, 1);
	TestTrue(FString::Printf(TEXT("The cat goes round their legs: %.0f degrees, %.0f to %.0f cm away"), Turned, Closest, Farthest),
		FMath::Abs(Turned) > 180.f && Farthest < 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrollTest, "LimanPaws.NPC.People.StrollAndStopForTheCat", LimanTestFlags)
bool FStrollTest::RunTest(const FString& Parameters)
{
	FTownGame Game;
	AHumanCharacter* Person = Game.AddPerson(FVector(300.f, 0.f, 0.f));
	Person->StrollPoints = { FVector(0.f, 300.f, 0.f), FVector(0.f, -300.f, 0.f) };
	float MostLeft = 0.f, MostRight = 0.f;
	Game.Run(20.f, [&]
	{
		MostLeft = FMath::Min(MostLeft, float(Person->GetActorLocation().Y));
		MostRight = FMath::Max(MostRight, float(Person->GetActorLocation().Y));
	});
	TestTrue(FString::Printf(TEXT("They walk between their points (reached %.0f and %.0f)"), MostLeft, MostRight), MostLeft < -250.f && MostRight > 250.f);

	Game.Run(10.f, [&] { Game.Send(LimanTags::Cat_Action_Meow_Chirp); });
	const FVector Stopped = Person->GetActorLocation();
	Game.Run(2.f);
	TestTrue(TEXT("They stand still when curious"), FVector::Dist(Stopped, Person->GetActorLocation()) < 1.f);
	const FVector ToCat = (Game.CatActor->GetActorLocation() - Stopped).GetSafeNormal2D();
	TestTrue(TEXT("and turn to the cat"), FVector::DotProduct(ToCat, Person->GetActorForwardVector()) > 0.95f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrollBlockedTest, "LimanPaws.NPC.People.GiveUpOnABlockedPath", LimanTestFlags)
bool FStrollBlockedTest::RunTest(const FString& Parameters)
{
	FTownGame Game;
	AHumanCharacter* Person = Game.AddPerson(FVector(300.f, 0.f, 0.f));
	Game.SpawnBox(FVector(300.f, 150.f, 100.f), FVector(400.f, 20.f, 200.f));
	Person->StrollPoints = { FVector(0.f, 300.f, 0.f), FVector(0.f, -300.f, 0.f) };
	float MostLeft = 0.f;
	Game.Run(20.f, [&] { MostLeft = FMath::Min(MostLeft, float(Person->GetActorLocation().Y)); });
	TestTrue(TEXT("They turn round and walk somewhere else"), MostLeft < -250.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHumanPoseTest, "LimanPaws.NPC.People.PoseReachesTheCat", LimanTestFlags)
bool FHumanPoseTest::RunTest(const FString& Parameters)
{
	const auto End = [](const FTransform& Part, float Length) { return Part.TransformPosition(FVector(0.f, 0.f, -Length)); };
	FHumanPoseInput Petting;
	Petting.Pet = 1.f;
	Petting.Reach[1] = 1.f;
	const FVector Hand = End(HumanPose::Compute(Petting).Parts[HumanPart::LowerArm1], HumanPose::ArmHalf);
	TestTrue(FString::Printf(TEXT("A petting hand is on the cat's back: %s"), *Hand.ToCompactString()), Hand.Z > 22.f && Hand.Z < 36.f && Hand.X > 35.f && Hand.X < 60.f);

	float LowestFoot = 0.f, LargestGap = 0.f;
	FRandomStream Random(3);
	for (int32 Sample = 0; Sample < 1000; ++Sample)
	{
		FHumanPoseInput Input;
		Input.Speed = Random.FRandRange(0.f, 150.f);
		Input.Stride = Random.FRand();
		Input.Time = Random.FRandRange(0.f, 100.f);
		Input.Look = Random.FRand();
		Input.Pet = Random.FRand();
		Input.Huff = Random.FRand();
		const FHumanPose Pose = HumanPose::Compute(Input);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			LowestFoot = FMath::Min(LowestFoot, float(End(Pose.Parts[HumanPart::LowerLeg0 + Side], HumanPose::LegHalf).Z));
			LargestGap = FMath::Max(LargestGap, float(FVector::Dist(End(Pose.Parts[HumanPart::UpperLeg0 + Side], HumanPose::LegHalf), Pose.Parts[HumanPart::LowerLeg0 + Side].GetLocation())));
			LargestGap = FMath::Max(LargestGap, float(FVector::Dist(End(Pose.Parts[HumanPart::UpperArm0 + Side], HumanPose::ArmHalf), Pose.Parts[HumanPart::LowerArm0 + Side].GetLocation())));
		}
	}
	TestTrue(FString::Printf(TEXT("Feet stay above ground (lowest %.2f)"), LowestFoot), LowestFoot > -1.f);
	TestTrue(FString::Printf(TEXT("Limbs stay in one piece (largest gap %.2f)"), LargestGap), LargestGap < 0.1f);
	return true;
}

#endif
