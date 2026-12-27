#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/LimanGameMode.h"
#include "Core/LimanPlayerController.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanTags.h"
#include "EngineUtils.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionSubsystem.h"
#include "Mission/Objective_CountEvent.h"
#include "Mission/Objective_EachOf.h"
#include "Mission/Objective_WinOverPeople.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MissionGiver.h"
#include "NPC/MoodTrustComponent.h"
#include "UI/BookView.h"
#include "UI/LimanBook.h"
#include "World/Breakable.h"
#include "World/SunnySpot.h"

namespace
{
	FGameplayTag BookTag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(Name); }

	/** Missions of every kind, and an old cat who gives them. */
	struct FBookGame : FCatGame
	{
		FBookGame()
		{
			Pets = Make(TEXT("Mission.HarborCharm"), TEXT("Pets"));
			UObjective_CountEvent* Count = NewObject<UObjective_CountEvent>(Pets);
			Count->EventTag = LimanTags::World_Event_Pet;
			Count->RequiredCount = 3;
			Count->Description = FText::FromString(TEXT("Get petted"));
			Pets->Objectives.Add(Count);

			Glass = Make(TEXT("Mission.Gravity"), TEXT("Glass"));
			UObjective_CountEvent* Broken = NewObject<UObjective_CountEvent>(Glass);
			Broken->EventTag = BookTag(TEXT("World.Event.Broken.Glass"));
			Broken->RequiredCount = 2;
			Glass->Objectives.Add(Broken);

			Later = Make(TEXT("Mission.GoodSpots"), TEXT("Later"));
			UObjective_EachOf* Rest = NewObject<UObjective_EachOf>(Later);
			Rest->EventTags = { BookTag(TEXT("World.Event.Rest.Quay")), BookTag(TEXT("World.Event.Rest.Pier")) };
			Later->Objectives.Add(Rest);
			Later->PrerequisiteTags.AddTag(Pets->MissionTag);

			SetMissions();
			Giver = Spawn<AMissionGiver>(FVector(500.f, 0.f, 14.f));
			Giver->DisplayName = FText::FromString(TEXT("Old"));
			Giver->Whereabouts = FText::FromString(TEXT("By the boats"));
			Area.Middle = FVector2D(0.f, 0.f);
			Area.Width = 2000.f;
		}

		static UMissionDataAsset* Make(const TCHAR* Tag, const TCHAR* Name)
		{
			UMissionDataAsset* Mission = NewObject<UMissionDataAsset>();
			Mission->MissionTag = BookTag(Tag);
			Mission->Title = FText::FromString(Name);
			Mission->Description = FText::FromString(FString::Printf(TEXT("what %s is"), Name));
			Mission->Purpose = FText::FromString(FString::Printf(TEXT("why %s"), Name));
			return Mission;
		}

		void SetMissions() const { Get<UMissionSubsystem>().SetMissions(TArray<TObjectPtr<UMissionDataAsset>>{ Pets, Glass, Later }); }
		void Start(const UMissionDataAsset* Mission) const { Get<UMissionSubsystem>().StartMission(Mission); }
		void Tell(const FGameplayTag& Event) const { Get<UGameEventSubsystem>().Broadcast({ Event, nullptr, nullptr }); }
		FString Shown() const { return Get<UMissionSubsystem>().GetFocusedMission().ToString(); }
		FBookView Read() const { return ReadBook(*Cat, Area); }

		/** Titles by group, such as "Active: Pets. Available: Glass." */
		FString Groups() const
		{
			const TCHAR* Names[] = { TEXT("Active"), TEXT("Available"), TEXT("Done") };
			FString All;
			for (const FBookMission& Mission : Read().Missions) { All += FString::Printf(TEXT("%s %s, "), Names[int32(Mission.Group)], *Mission.Title.ToString()); }
			return All + FString::Printf(TEXT("%d later"), Read().Later);
		}

		TArray<FMapPlace> Places(FMapPlace::EKind Kind) const
		{
			return Read().Places.FilterByPredicate([Kind](const FMapPlace& Place) { return Place.Kind == Kind; });
		}

		UMissionDataAsset* Pets;
		UMissionDataAsset* Glass;
		UMissionDataAsset* Later;
		AMissionGiver* Giver;
		FMapArea Area;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBookMissionsTest, "LimanPaws.UI.Book.SortsMissionsByHowFarTheyAre", LimanTestFlags)
bool FBookMissionsTest::RunTest(const FString& Parameters)
{
	FBookGame Game;
	TestEqual(TEXT("A new game"), Game.Groups(), FString(TEXT("Available Pets, Available Glass, 1 later")));
	FBookView View = Game.Read();
	UTEST_EQUAL("Two on offer", View.Missions.Num(), 2);
	TestEqual(TEXT("What it is"), View.Missions[0].Summary.ToString(), FString(TEXT("what Pets is")));
	TestEqual(TEXT("Why"), View.Missions[0].Purpose.ToString(), FString(TEXT("why Pets")));
	TestEqual(TEXT("Who has it"), View.Missions[0].Giver.ToString(), FString(TEXT("Talk to Old")));
	TestEqual(TEXT("and where"), View.Missions[0].Whereabouts.ToString(), FString(TEXT("By the boats")));

	Game.Start(Game.Glass);
	TestEqual(TEXT("What is being done comes first"), Game.Groups(), FString(TEXT("Active Glass, Available Pets, 1 later")));
	Game.Start(Game.Pets);
	Game.Tell(LimanTags::World_Event_Pet);
	View = Game.Read();
	TestEqual(TEXT("in the order they were offered"), Game.Groups(), FString(TEXT("Active Pets, Active Glass, 1 later")));
	TestEqual(TEXT("What to do"), View.Missions[0].Step.ToString(), FString(TEXT("Get petted")));
	TestEqual(TEXT("How far"), View.Missions[0].Progress.ToString(), FString(TEXT("1 / 3")));
	TestTrue(TEXT("The one on the screen is marked"), View.Missions[0].bFollowed && !View.Missions[1].bFollowed);

	Game.Tell(LimanTags::World_Event_Pet);
	Game.Tell(LimanTags::World_Event_Pet);
	TestEqual(TEXT("Finished, and the last one opens"), Game.Groups(), FString(TEXT("Active Glass, Available Later, Done Pets, 0 later")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFollowTest, "LimanPaws.Mission.TheFollowedOneStaysOnTheScreen", LimanTestFlags)
bool FFollowTest::RunTest(const FString& Parameters)
{
	FBookGame Game;
	TestFalse(TEXT("Only a mission that is being done can be followed"), Game.Get<UMissionSubsystem>().Follow(Game.Pets->MissionTag));
	Game.Start(Game.Pets);
	Game.Start(Game.Glass);
	TestEqual(TEXT("The newest is shown"), Game.Shown(), FString(TEXT("Mission.Gravity")));
	Game.Tell(LimanTags::World_Event_Pet);
	TestEqual(TEXT("or the one worked on"), Game.Shown(), FString(TEXT("Mission.HarborCharm")));
	TestTrue(TEXT("Follow the other"), Game.Get<UMissionSubsystem>().Follow(Game.Glass->MissionTag));
	Game.Tell(LimanTags::World_Event_Pet);
	TestEqual(TEXT("It stays"), Game.Shown(), FString(TEXT("Mission.Gravity")));

	const TStrongObjectPtr<UMissionDataAsset> Keep[] = { TStrongObjectPtr<UMissionDataAsset>(Game.Pets), TStrongObjectPtr<UMissionDataAsset>(Game.Glass), TStrongObjectPtr<UMissionDataAsset>(Game.Later) };
	Game.Relaunch();
	Game.SetMissions();
	TestEqual(TEXT("also the next day"), Game.Shown(), FString(TEXT("Mission.Gravity")));
	Game.Tell(BookTag(TEXT("World.Event.Broken.Glass")));
	Game.Tell(BookTag(TEXT("World.Event.Broken.Glass")));
	TestEqual(TEXT("until it is finished"), Game.Shown(), FString(TEXT("Mission.HarborCharm")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapAreaTest, "LimanPaws.UI.Book.APlaceInTownIsOnePlaceOnTheMap", LimanTestFlags)
bool FMapAreaTest::RunTest(const FString& Parameters)
{
	FMapArea Area;
	Area.Middle = FVector2D(100.f, 200.f);
	Area.Width = 1000.f;
	const auto Check = [&](const TCHAR* What, const FVector& World, const FVector2D& Map)
	{
		const FVector2D Got = Area.Place(World);
		TestTrue(FString::Printf(TEXT("%s: %s"), What, *Got.ToString()), Got.Equals(Map, 0.001f));
	};
	Check(TEXT("The middle"), FVector(100.f, 200.f, 50.f), FVector2D(0.5f, 0.5f));
	Check(TEXT("Inland is up"), FVector(600.f, 200.f, 0.f), FVector2D(0.5f, 0.f));
	Check(TEXT("With the sea behind, right is right"), FVector(100.f, 700.f, 0.f), FVector2D(1.f, 0.5f));
	Check(TEXT("What is off the page stays at its edge"), FVector(100.f, 9000.f, 0.f), FVector2D(1.f, 0.5f));
	Check(TEXT("on either side"), FVector(-9000.f, -9000.f, 0.f), FVector2D(0.f, 1.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapPlacesTest, "LimanPaws.UI.Book.TheMapShowsWhoIsWhereAndWhatIsNeeded", LimanTestFlags)
bool FMapPlacesTest::RunTest(const FString& Parameters)
{
	FBookGame Game;
	Game.Cat->TeleportTo(FVector(-500.f, 0.f, 14.f), FRotator(0.f, 90.f, 0.f));
	TArray<FMapPlace> Me = Game.Places(FMapPlace::EKind::Cat);
	UTEST_EQUAL("One cat", Me.Num(), 1);
	TestTrue(TEXT("where it is, looking to the right"), Me[0].At.Equals(FVector2D(0.5f, 0.75f), 0.001f) && FMath::IsNearlyEqual(Me[0].Turn, 90.f, 0.1f));

	TArray<FMapPlace> Old = Game.Places(FMapPlace::EKind::Giver);
	UTEST_EQUAL("One giver", Old.Num(), 1);
	TestTrue(TEXT("with news"), Old[0].bMarked && Old[0].Name.ToString() == TEXT("Old") && Old[0].At.Equals(FVector2D(0.5f, 0.25f), 0.001f));

	AHumanCharacter* Kind = Game.Spawn<AHumanCharacter>(FVector(0.f, 500.f, 90.f));
	Kind->DisplayName = FText::FromString(TEXT("Kind"));
	AHumanCharacter* Grumpy = Game.Spawn<AHumanCharacter>(FVector(0.f, -500.f, 90.f));
	Grumpy->DisplayName = FText::FromString(TEXT("Grumpy"));
	Grumpy->GetMoodTrust()->bGrumpy = true;
	Grumpy->GetMoodTrust()->PersonId = TEXT("Grumpy");
	const auto Marked = [&](FMapPlace::EKind Kind_)
	{
		return FString::JoinBy(Game.Places(Kind_).FilterByPredicate([](const FMapPlace& Place) { return Place.bMarked; }), TEXT(" "), [](const FMapPlace& Place) { return Place.Name.ToString(); });
	};
	TestEqual(TEXT("Two people"), Game.Places(FMapPlace::EKind::Person).Num(), 2);
	TestEqual(TEXT("nobody needed"), Marked(FMapPlace::EKind::Person), FString());

	Game.Start(Game.Pets);
	TestEqual(TEXT("To be petted, go to whoever pets"), Marked(FMapPlace::EKind::Person), FString(TEXT("Kind")));
	Kind->GetMoodTrust()->HandleCatEvent({ LimanTags::Cat_Action_Meow_Chirp, Game.Cat, nullptr, Kind->GetActorLocation(), 1.f });
	Kind->GetMoodTrust()->HandleCatEvent({ LimanTags::Cat_Action_Purr, Game.Cat, Kind, Kind->GetActorLocation(), 100.f });
	UTEST_TRUE("Someone pets the cat", Kind->IsPetting());
	TestEqual(TEXT("but not back to someone who just did"), Marked(FMapPlace::EKind::Person), FString());
	Game.Run(Kind->GetMoodTrust()->SecondsBetweenPets + 1.f, [] {}, 10.f);
	TestEqual(TEXT("until they feel like it again"), Marked(FMapPlace::EKind::Person), FString(TEXT("Kind")));

	const FGameplayTag BrokenGlass = BookTag(TEXT("World.Event.Broken.Glass"));
	for (const FVector& At : { FVector(300.f, 300.f, 50.f), FVector(330.f, 320.f, 50.f), FVector(-300.f, 600.f, 50.f) })
	{
		Game.Spawn<ABreakable>(At)->EventTag = BrokenGlass;
	}
	Game.Spawn<ABreakable>(FVector(0.f, 0.f, 50.f))->EventTag = BookTag(TEXT("World.Event.Broken.Pot"));
	TestEqual(TEXT("Glasses are not needed for that"), Game.Places(FMapPlace::EKind::Wanted).Num(), 0);
	Game.Start(Game.Glass);
	TestEqual(TEXT("Now they are, with one mark for a whole table and none for a pot"), Game.Places(FMapPlace::EKind::Wanted).Num(), 2);

	ASunnySpot* Quay = Game.Spawn<ASunnySpot>(FVector(700.f, 700.f, 0.f));
	Quay->EventTag = BookTag(TEXT("World.Event.Rest.Quay"));
	Quay->DisplayName = FText::FromString(TEXT("Quay"));
	ASunnySpot* Pier = Game.Spawn<ASunnySpot>(FVector(-700.f, 700.f, 0.f));
	Pier->EventTag = BookTag(TEXT("World.Event.Rest.Pier"));
	Pier->DisplayName = FText::FromString(TEXT("Pier"));
	Game.Tell(LimanTags::World_Event_Pet);
	Game.Tell(LimanTags::World_Event_Pet);
	Game.Tell(LimanTags::World_Event_Pet);
	Game.Start(Game.Later);
	TestEqual(TEXT("Both spots"), Marked(FMapPlace::EKind::Wanted), FString(TEXT("Quay Pier")));
	Game.Tell(Quay->EventTag);
	TestEqual(TEXT("then only the other"), Marked(FMapPlace::EKind::Wanted), FString(TEXT("Pier")));

	UObjective_WinOverPeople* Gifts = NewObject<UObjective_WinOverPeople>(Game.Instance);
	TestTrue(TEXT("Presents go to the grumpy"), Gifts->Wants(*Grumpy) && !Gifts->Wants(*Kind));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBookPagesTest, "LimanPaws.UI.Book.TurnsItsPages", LimanTestFlags)
bool FBookPagesTest::RunTest(const FString& Parameters)
{
	FLimanBook Book;
	FBookView View;
	View.Missions.SetNum(3);
	View.Missions[0].Tag = BookTag(TEXT("Mission.HarborCharm"));
	View.Missions[0].Group = View.Missions[1].Group = FBookMission::EGroup::Active;
	View.Missions[1].Tag = BookTag(TEXT("Mission.Gravity"));
	View.Missions[1].bFollowed = true;
	FString Followed;
	Book.Setup({ [&] { return View; }, [&](FGameplayTag Mission) { Followed += Mission.ToString(); View.Missions[0].bFollowed = true; View.Missions[1].bFollowed = false; return true; } });
	int32 Changes = 0;
	Book.OnChanged.AddLambda([&] { ++Changes; });

	Book.Press(EBookPage::Missions);
	TestTrue(TEXT("Opens on its page"), Book.GetPage() == EBookPage::Missions && Changes == 1);
	TestEqual(TEXT("at the mission on the screen"), Book.GetSelected(), 1);
	Book.Press(EBookPage::Map);
	TestTrue(TEXT("The other key turns the page"), Book.GetPage() == EBookPage::Map);
	Book.Press(EBookPage::Map);
	TestFalse(TEXT("The same key closes"), Book.IsOpen());
	Book.Press(EBookPage::Map);
	Book.Handle(EMenuInput::Left);
	TestTrue(TEXT("Left turns too"), Book.GetPage() == EBookPage::Missions);
	Book.Handle(EMenuInput::Right);
	TestTrue(TEXT("and right"), Book.GetPage() == EBookPage::Map);
	Book.Handle(EMenuInput::Down);
	Book.Handle(EMenuInput::Choose);
	TestEqual(TEXT("On the map there is nothing to choose"), Followed, FString());
	Book.Handle(EMenuInput::Back);
	TestFalse(TEXT("Back closes"), Book.IsOpen());

	Book.Press(EBookPage::Missions);
	Book.Handle(EMenuInput::Choose);
	TestEqual(TEXT("Already followed"), Followed, FString());
	Book.Handle(EMenuInput::Up);
	Book.Handle(EMenuInput::Up);
	TestEqual(TEXT("The first is the last one up"), Book.GetSelected(), 0);
	Book.Handle(EMenuInput::Choose);
	TestEqual(TEXT("Follows"), Followed, FString(TEXT("Mission.HarborCharm")));
	TestTrue(TEXT("and shows it"), Book.GetView().Missions.Num() == 3 && Book.GetView().Missions[0].bFollowed && Book.GetSelected() == 0);
	Book.Select(2);
	Book.Handle(EMenuInput::Choose);
	TestEqual(TEXT("One on offer has to be accepted first"), Followed, FString(TEXT("Mission.HarborCharm")));
	Book.Select(9);
	TestEqual(TEXT("There is no tenth"), Book.GetSelected(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapScaleTest, "LimanPaws.UI.Book.TheMapShowsWhatIsAroundTheCatOrEverything", LimanTestFlags)
bool FMapScaleTest::RunTest(const FString& Parameters)
{
	FLimanBook Book;
	FBookView View;
	FMapPlace& Cat = View.Places.AddDefaulted_GetRef();
	Cat.Kind = FMapPlace::EKind::Cat;
	Book.Setup({ [&] { return View; }, [](FGameplayTag) { return true; } });
	const auto Check = [&](const TCHAR* What, const FVector2D& From, const FVector2D& To)
	{
		const FBox2D Shown = Book.GetMapWindow();
		TestTrue(FString::Printf(TEXT("%s: %s"), What, *Shown.ToString()), Shown.Min.Equals(From, 0.001) && Shown.Max.Equals(To, 0.001));
	};
	Cat.At = FVector2D(0.4, 0.6);
	Book.Press(EBookPage::Map);
	Check(TEXT("Half as wide as the land, with the cat in the middle"), FVector2D(0.15, 0.35), FVector2D(0.65, 0.85));
	Book.Handle(EMenuInput::Choose);
	Check(TEXT("Then everything"), FVector2D(0., 0.), FVector2D(1., 1.));
	Book.Handle(EMenuInput::Choose);
	Check(TEXT("and back"), FVector2D(0.15, 0.35), FVector2D(0.65, 0.85));
	Book.ShowWholeMap(true);
	Book.Close();
	Cat.At = FVector2D(0.1, 0.98);
	Book.Press(EBookPage::Map);
	Check(TEXT("It opens around the cat again, and does not leave the paper"), FVector2D(0., 0.5), FVector2D(0.5, 1.));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBookInGameTest, "LimanPaws.World.Harbor.TheBookStopsTheGameAndGivesItBack", LimanTestFlags)
bool FBookInGameTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("BookKeys"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor")));
	Game.Run(0.3f);
	const auto Player = [&] { return Cast<ALimanPlayerController>(Game.Instance->GetFirstLocalPlayerController()); };
	const auto Tap = [&](const FKey& Key)
	{
		Game.Key(Key, true);
		Game.Run(0.05f);
		Game.Key(Key, false);
		Game.Run(0.05f);
	};
	const auto Page = [&] { return Player()->GetBook().GetPage(); };
	const auto Paused = [&] { return Game.Instance->GetWorld()->IsPaused(); };
	Tap(EKeys::Q);
	Tap(EKeys::M);
	TestTrue(TEXT("Not over the title"), Page() == EBookPage::None);

	UTEST_TRUE("The game starts", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.5f);
	for (const TPair<FKey, EBookPage>& Way : { TPair<FKey, EBookPage>(EKeys::Q, EBookPage::Missions), TPair<FKey, EBookPage>(EKeys::M, EBookPage::Map),
		TPair<FKey, EBookPage>(EKeys::Gamepad_Special_Left, EBookPage::Missions), TPair<FKey, EBookPage>(EKeys::Gamepad_DPad_Up, EBookPage::Map) })
	{
		Tap(Way.Key);
		TestTrue(FString::Printf(TEXT("%s opens its page"), *Way.Key.ToString()), Page() == Way.Value && Paused() && Player()->bShowMouseCursor);
		Player()->GetBook().Handle(EMenuInput::Back);
		TestTrue(TEXT("Closed, the game goes on"), Page() == EBookPage::None && !Paused() && !Player()->bShowMouseCursor);
		Game.RepeatKey(Way.Key);
		Game.Run(0.05f);
		TestTrue(TEXT("A finger still on the key does not open it again"), Page() == EBookPage::None);
		Game.Key(Way.Key, false);
	}
	const ALimanGameMode* Mode = Game.Instance->GetWorld()->GetAuthGameMode<ALimanGameMode>();
	TestTrue(TEXT("The map is painted, and so are the cat on it and the paper"), Mode->MapPicture && Mode->MapCat && Mode->BookPaper && Mode->MapNames.Num() > 0);
	TestTrue(TEXT("It knows the harbor"), Player()->GetBook().GetView().Missions.Num() >= 2 && Player()->GetBook().GetView().Places.Num() >= 8);
	for (const FMapPlace& Place : Player()->GetBook().GetView().Places)
	{
		TestTrue(FString::Printf(TEXT("%s is on the map, at %s"), *Place.Name.ToString(), *Place.At.ToString()), Place.At.X > 0.f && Place.At.X < 1.f && Place.At.Y > 0.f && Place.At.Y < 1.f);
	}

	// Q and M pressed one after the other in the same frame, and Escape just after.
	Game.Key(EKeys::Q, true);
	Game.Key(EKeys::M, true);
	Game.Run(0.05f);
	TestTrue(TEXT("Both at once open one of them"), Player()->GetBook().IsOpen() && Paused());
	Player()->GetBook().Close();
	Game.Key(EKeys::Q, false);
	Game.Key(EKeys::M, false);
	Tap(EKeys::Escape);
	TestTrue(TEXT("Then Escape pauses"), Player()->IsMenuOpen() && Paused());
	Tap(EKeys::Q);
	TestFalse(TEXT("The book stays shut over the menu"), Player()->GetBook().IsOpen());
	Player()->GetMenu().Handle(EMenuInput::Back);

	// In the middle of a jump.
	Tap(EKeys::SpaceBar);
	Game.Run(0.1f);
	const float High = Player()->GetPawn()->GetActorLocation().Z;
	Tap(EKeys::M);
	Game.Run(1.f);
	TestEqual(TEXT("A jump waits"), float(Player()->GetPawn()->GetActorLocation().Z), High, 12.f);
	Player()->GetBook().Close();
	Game.Run(1.5f);
	TestTrue(TEXT("and lands"), Player()->GetPawn()->GetActorLocation().Z < High - 10.f);

	// While someone talks.
	FTalk Talk;
	Talk.Lines.Add(FText::FromString(TEXT("Listen")));
	Player()->Talk(MoveTemp(Talk), nullptr);
	Tap(EKeys::Q);
	TestFalse(TEXT("Not while someone talks"), Player()->GetBook().IsOpen());
	return true;
}

#endif
