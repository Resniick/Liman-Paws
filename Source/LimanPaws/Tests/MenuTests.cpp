#include "Tests/CatGame.h"
#include "Tests/UpdateGround.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatControls.h"
#include "Core/LimanPlayerController.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Misc/ConfigCacheIni.h"
#include "Mission/MissionObjective.h"
#include "Mission/MissionSubsystem.h"
#include "Scalability.h"
#include "UI/LimanHud.h"
#include "UI/LimanMenu.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** Keeps settings in a file of its own while a test changes them, and puts everything back. */
	struct FTestSettings
	{
		FTestSettings()
			: File(FConfigCacheIni::NormalizeConfigIniPath(FPaths::ProjectSavedDir() / FString::Printf(TEXT("AutomationTest_Settings_%u.ini"), FPlatformProcess::GetCurrentProcessId())))
			, Game(GGameUserSettingsIni)
			, Editor(GEditorSettingsIni)
		{
			Forget();
			GConfig->Add(File, FConfigFile()); // Unreal ignores values for a file it does not know.
			GGameUserSettingsIni = GEditorSettingsIni = File;
			ULimanSettings::Get().SetToDefaults();
		}

		~FTestSettings()
		{
			Forget();
			Scalability::SetQualityLevels(Quality);
			GGameUserSettingsIni = Game;
			GEditorSettingsIni = Editor;
			ULimanSettings::Get().LoadSettings();
		}

		/** The settings as the next start of the game would find them. */
		ULimanSettings* Relaunch() const
		{
			GConfig->Flush(true, File);
			Scalability::FQualityLevels Other;
			Other.SetFromSingleQualityLevel(3);
			Scalability::SetQualityLevels(Other);
			GConfig->LoadFile(File);
			Scalability::LoadState(File); // The engine does this before anything else.
			ULimanSettings* Next = NewObject<ULimanSettings>();
			Next->SetToDefaults();
			Next->LoadSettings();
			return Next;
		}

		void Forget() const
		{
			GConfig->Remove(File);
			IFileManager::Get().Delete(*File);
		}

		const FString File, Game, Editor;
		const Scalability::FQualityLevels Quality = Scalability::GetQualityLevels();
	};

	/** A menu that writes down what it asked the game for. */
	struct FTestMenu : FLimanMenu
	{
		FTestMenu()
		{
			Setup({ [this] { return bHasSave; }, [this] { Asked += TEXT("continue "); }, [this] { Asked += TEXT("new "); }, [this] { Asked += TEXT("title "); },
				[this] { Asked += TEXT("quit "); }, [this] { ++Changes; },
				[this] { return Updater; }, [this] { Asked += TEXT("downloads "); } }, Controls.Get());
		}

		/** Moves to a line by its label, only with the buttons a player has. */
		bool GoTo(const TCHAR* Label)
		{
			for (int32 Step = 0; Step < GetLines().Num(); ++Step)
			{
				if (LabelHere() == Label)
				{
					return true;
				}
				Handle(EMenuInput::Down);
			}
			return false;
		}

		bool Pick(const TCHAR* Label)
		{
			const bool bFound = GoTo(Label);
			Handle(EMenuInput::Choose);
			return bFound;
		}

		FString Labels() const
		{
			return FString::JoinBy(GetLines(), TEXT(", "), [](const FMenuLine& Line) { return Line.Label.ToString(); });
		}

		FString LabelHere() const { return GetLines().IsValidIndex(GetSelected()) ? GetLines()[GetSelected()].Label.ToString() : FString(); }
		FString ValueHere() const { return GetLines().IsValidIndex(GetSelected()) && GetLines()[GetSelected()].Value ? GetLines()[GetSelected()].Value().ToString() : FString(); }

		TStrongObjectPtr<UCatControls> Controls{ UCatControls::Create(GetTransientPackage()) };
		TSharedPtr<FUpdater> Updater;
		bool bHasSave = false;
		FString Asked;
		int32 Changes = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsRestartTest, "LimanPaws.UI.Settings.SurviveARestart", LimanTestFlags)
bool FSettingsRestartTest::RunTest(const FString& Parameters)
{
	const FTestSettings Files;
	ULimanSettings& Settings = ULimanSettings::Get();
	Settings.SetMusicVolume(0.3f);
	Settings.SetEffectsVolume(0.6f);
	Settings.SetMouseSensitivity(1.7f);
	Settings.SetLookInverted(true);
	Settings.SetQuality(1);
	Settings.SaveSettings();

	const ULimanSettings* Next = Files.Relaunch();
	TestEqual(TEXT("Music"), Next->GetMusicVolume(), 0.3f, 0.001f);
	TestEqual(TEXT("Effects"), Next->GetEffectsVolume(), 0.6f, 0.001f);
	TestEqual(TEXT("Mouse"), Next->GetMouseSensitivity(), 1.7f, 0.001f);
	TestTrue(TEXT("Inverted"), Next->IsLookInverted());
	TestEqual(TEXT("Quality"), Next->GetQuality(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsPickedTest, "LimanPaws.UI.Settings.AChosenQualityIsKept", LimanTestFlags)
bool FSettingsPickedTest::RunTest(const FString& Parameters)
{
	const FTestSettings Files;
	ULimanSettings& Settings = ULimanSettings::Get();
	TestFalse(TEXT("Nothing is picked before the first start"), Settings.IsQualityPicked());
	Settings.SetQuality(3);
	TestTrue(TEXT("A choice in the menu counts"), Settings.IsQualityPicked());
	Settings.SaveSettings();
	TestTrue(TEXT("and is kept"), Files.Relaunch()->IsQualityPicked());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsOldLookTest, "LimanPaws.UI.Settings.QualityFromAnOlderLookIsPickedAgain", LimanTestFlags)
bool FSettingsOldLookTest::RunTest(const FString& Parameters)
{
	const FTestSettings Files;
	// Version 0.1 was much lighter to draw, so what it picked is too high now. This is how it wrote its file.
	Files.Forget();
	FFileHelper::SaveStringToFile(TEXT(";METADATA=(Diff=true, UseCommands=true)\r\n[/Script/LimanPaws.LimanSettings]\r\nMusicVolume=0.400000\r\nbQualityPicked=True\r\n\r\n[ScalabilityGroups]\r\nsg.ShadowQuality=3\r\n"), *Files.File);
	const ULimanSettings* Old = Files.Relaunch();
	TestEqual(TEXT("Settings from 0.1 are read"), Old->GetMusicVolume(), 0.4f, 0.001f);
	TestFalse(TEXT("but its quality is measured again"), Old->IsQualityPicked());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsLimitsTest, "LimanPaws.UI.Settings.StayWithinLimits", LimanTestFlags)
bool FSettingsLimitsTest::RunTest(const FString& Parameters)
{
	const FTestSettings Files;
	ULimanSettings& Settings = ULimanSettings::Get();
	Settings.SetMusicVolume(4.f);
	Settings.SetEffectsVolume(-1.f);
	Settings.SetMouseSensitivity(0.f);
	Settings.SaveSettings();
	TestEqual(TEXT("Not louder than full"), Settings.GetMusicVolume(), 1.f);
	TestEqual(TEXT("Not quieter than silent"), Settings.GetEffectsVolume(), 0.f);
	TestEqual(TEXT("The mouse always turns the camera"), Settings.GetMouseSensitivity(), ULimanSettings::MinSensitivity);

	// Someone edited the file by hand, or it was damaged.
	const TCHAR* Section = TEXT("/Script/LimanPaws.LimanSettings");
	GConfig->SetString(Section, TEXT("MusicVolume"), TEXT("900"), Files.File);
	GConfig->SetString(Section, TEXT("MouseSensitivity"), TEXT("nonsense"), Files.File);
	const ULimanSettings* Next = Files.Relaunch();
	TestEqual(TEXT("A wild volume from the file is tamed"), Next->GetMusicVolume(), 1.f);
	TestTrue(TEXT("and so is a senseless sensitivity"), Next->GetMouseSensitivity() >= ULimanSettings::MinSensitivity && Next->GetMouseSensitivity() <= ULimanSettings::MaxSensitivity);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuTitleTest, "LimanPaws.UI.Menu.TitleOffersContinueOnlyWithASave", LimanTestFlags)
bool FMenuTitleTest::RunTest(const FString& Parameters)
{
	FTestMenu Menu;
	Menu.Open(EMenuPage::Title);
	TestEqual(TEXT("The first time"), Menu.Labels(), FString(TEXT("New Game, Settings, Controls, Quit")));
	TestEqual(TEXT("Starting is one press away"), Menu.GetSelected(), 0);
	TestTrue(TEXT("New Game"), Menu.Pick(TEXT("New Game")));
	TestEqual(TEXT("starts at once, as there is nothing to lose"), Menu.Asked, FString(TEXT("new ")));

	Menu.Asked.Reset();
	Menu.bHasSave = true;
	Menu.Open(EMenuPage::Title);
	TestEqual(TEXT("With a save"), Menu.Labels(), FString(TEXT("Continue, New Game, Settings, Controls, Quit")));
	Menu.Handle(EMenuInput::Choose);
	Menu.Open(EMenuPage::Title);
	Menu.Pick(TEXT("Quit"));
	TestEqual(TEXT("Continue comes first, and Quit quits"), Menu.Asked, FString(TEXT("continue quit ")));

	Menu.Asked.Reset();
	Menu.Open(EMenuPage::Title);
	Menu.Handle(EMenuInput::Back);
	TestTrue(TEXT("Back does nothing on the title"), Menu.GetPage() == EMenuPage::Title && Menu.Asked.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuReplaceTest, "LimanPaws.UI.Menu.NewGameAsksBeforeReplacingASave", LimanTestFlags)
bool FMenuReplaceTest::RunTest(const FString& Parameters)
{
	FTestMenu Menu;
	Menu.bHasSave = true;
	Menu.Open(EMenuPage::Title);
	Menu.Pick(TEXT("New Game"));
	TestTrue(TEXT("It asks first"), Menu.GetPage() == EMenuPage::ReplaceSave && Menu.Asked.IsEmpty());
	TestEqual(TEXT("A second click in the same place hits the harmless line"), Menu.GetLines()[1].Label.ToString(), FString(TEXT("Keep my game")));
	TestEqual(TEXT("which is also the one chosen beforehand"), Menu.GetSelected(), 1);
	Menu.Handle(EMenuInput::Choose);
	TestTrue(TEXT("Pressing on without reading keeps the save"), Menu.GetPage() == EMenuPage::Title && Menu.Asked.IsEmpty());

	Menu.Pick(TEXT("New Game"));
	Menu.Pick(TEXT("Start over"));
	TestEqual(TEXT("Only a clear yes starts over"), Menu.Asked, FString(TEXT("new ")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuFastClickTest, "LimanPaws.UI.Menu.FastClicksOnAnArrowAllCount", LimanTestFlags)
bool FMenuFastClickTest::RunTest(const FString& Parameters)
{
	const FTestSettings Files;
	FTestGame Game(TEXT("Menu"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor")));
	Game.Run(0.2f);
	ALimanPlayerController* Player = Cast<ALimanPlayerController>(Game.Instance->GetFirstLocalPlayerController());
	Player->GetMenu().Open(EMenuPage::Settings);

	// The arrow that lowers the first setting, the music.
	TSharedPtr<SWidget> Arrow;
	TFunction<void(const TSharedRef<SWidget>&)> Search = [&](const TSharedRef<SWidget>& Widget)
	{
		if (!Arrow && Widget->GetType() == TEXT("STextBlock") && StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString() == TEXT("\u2039"))
		{
			Arrow = Widget->GetParentWidget();
		}
		for (int32 Child = 0; Child < Widget->GetChildren()->Num(); ++Child) { Search(Widget->GetChildren()->GetChildAt(Child)); }
	};
	Search(Player->GetHUD<ALimanHud>()->GetMenuWidget().ToSharedRef());
	UTEST_TRUE("The arrow is there", Arrow.IsValid());
	const FPointerEvent Click;
	Arrow->OnMouseButtonDown(FGeometry(), Click);
	Arrow->OnMouseButtonDoubleClick(FGeometry(), Click); // What Windows calls every second click of a fast row.
	Arrow->OnMouseButtonDown(FGeometry(), Click);
	TestEqual(TEXT("Three fast clicks are three steps"), ULimanSettings::Get().GetMusicVolume(), 0.5f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuSettingsTest, "LimanPaws.UI.Menu.SettingsChangeWithLeftAndRight", LimanTestFlags)
bool FMenuSettingsTest::RunTest(const FString& Parameters)
{
	const FTestSettings Files;
	FTestMenu Menu;
	Menu.Open(EMenuPage::Paused);
	Menu.Pick(TEXT("Settings"));
	TestTrue(TEXT("Settings open"), Menu.GetPage() == EMenuPage::Settings);

	TestTrue(TEXT("Music"), Menu.GoTo(TEXT("Music volume")));
	TestEqual(TEXT("starts at"), Menu.ValueHere(), FString(TEXT("80%")));
	Menu.Handle(EMenuInput::Right);
	TestEqual(TEXT("Right turns it up"), Menu.ValueHere(), FString(TEXT("90%")));
	for (int32 Press = 0; Press < 20; ++Press)
	{
		Menu.Handle(EMenuInput::Left);
	}
	TestEqual(TEXT("Left turns it down, no further than silent"), Menu.ValueHere(), FString(TEXT("0%")));
	TestTrue(TEXT("The game hears about it at once"), Menu.Changes >= 21);

	TestTrue(TEXT("Graphics"), Menu.GoTo(TEXT("Graphics quality")));
	ULimanSettings::Get().SetQuality(2);
	TestEqual(TEXT("is named"), Menu.ValueHere(), FString(TEXT("High")));
	Menu.Handle(EMenuInput::Left);
	TestEqual(TEXT("and lowered"), ULimanSettings::Get().GetQuality(), 1);

	TestTrue(TEXT("Mouse"), Menu.GoTo(TEXT("Mouse sensitivity")));
	Menu.Handle(EMenuInput::Right);
	TestEqual(TEXT("goes up in tenths"), Menu.ValueHere(), FString(TEXT("1.1")));

	TestTrue(TEXT("Invert"), Menu.GoTo(TEXT("Invert up and down")));
	Menu.Handle(EMenuInput::Choose);
	TestEqual(TEXT("is switched by the main button too"), Menu.ValueHere(), FString(TEXT("On")));

	TestEqual(TEXT("It is already on disk, in case the game is closed now"), Files.Relaunch()->GetMusicVolume(), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuBackTest, "LimanPaws.UI.Menu.BackReturnsToWhereYouWere", LimanTestFlags)
bool FMenuBackTest::RunTest(const FString& Parameters)
{
	FTestMenu Menu;
	Menu.Open(EMenuPage::Paused);
	Menu.Pick(TEXT("Controls"));
	TestTrue(TEXT("Controls open"), Menu.GetPage() == EMenuPage::Controls);
	Menu.Handle(EMenuInput::Back);
	TestTrue(TEXT("Back to the pause"), Menu.GetPage() == EMenuPage::Paused);
	TestEqual(TEXT("on the line it came from"), Menu.LabelHere(), FString(TEXT("Controls")));
	Menu.Handle(EMenuInput::Back);
	TestEqual(TEXT("Back from the pause plays on"), Menu.Asked, FString(TEXT("continue ")));
	Menu.Open(EMenuPage::None);
	TestFalse(TEXT("Closed"), Menu.IsOpen());
	Menu.Handle(EMenuInput::Choose);
	TestEqual(TEXT("A closed menu does nothing"), Menu.Asked, FString(TEXT("continue ")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuKeysTest, "LimanPaws.UI.Menu.GamepadAndKeyboardDoTheSame", LimanTestFlags)
bool FMenuKeysTest::RunTest(const FString& Parameters)
{
	struct FExpected { EMenuInput Input; TArray<FKey> Keys; };
	const FExpected Expected[] = {
		{ EMenuInput::Up, { EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up } },
		{ EMenuInput::Down, { EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down } },
		{ EMenuInput::Left, { EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left } },
		{ EMenuInput::Right, { EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right } },
		{ EMenuInput::Choose, { EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom } },
		{ EMenuInput::Back, { EKeys::Escape, EKeys::Gamepad_FaceButton_Right } },
		{ EMenuInput::None, { EKeys::F5, EKeys::LeftAlt } }
	};
	for (const FExpected& Entry : Expected)
	{
		for (const FKey& Key : Entry.Keys)
		{
			TestTrue(Key.ToString(), FLimanMenu::FromKey(Key) == Entry.Input);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuControlsTest, "LimanPaws.UI.Menu.ControlsPageListsEveryKey", LimanTestFlags)
bool FMenuControlsTest::RunTest(const FString& Parameters)
{
	FTestMenu Menu;
	Menu.Open(EMenuPage::Paused);
	Menu.Pick(TEXT("Controls"));
	FString All;
	int32 Selectable = 0;
	for (const FMenuLine& Line : Menu.GetLines())
	{
		const FString Value = Line.Value ? Line.Value().ToString() : FString();
		All += Value + TEXT("\n");
		Selectable += Line.CanSelect();
		TestTrue(Line.Label.ToString() + TEXT(" names a key for both devices"), Line.CanSelect() || (Value.Contains(TEXT(" / ")) && !Value.EndsWith(TEXT(" / ")) && !Value.StartsWith(TEXT(" / "))));
	}
	for (const TCHAR* Key : { TEXT("Space"), TEXT("Shift"), TEXT("Ctrl"), TEXT("Left click"), TEXT("D-pad down"), TEXT("LB") })
	{
		TestTrue(Key, All.Contains(Key));
	}
	TestEqual(TEXT("Only Back can be selected"), Selectable, 1);
	Menu.Handle(EMenuInput::Choose);
	TestTrue(TEXT("and goes back"), Menu.GetPage() == EMenuPage::Paused);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitleFlowTest, "LimanPaws.World.Harbor.FromTitleToPlayAndBack", LimanTestFlags)
bool FTitleFlowTest::RunTest(const FString& Parameters)
{
	const FTestSettings Files;
	const FGameplayTag Mission = FGameplayTag::RequestGameplayTag(TEXT("Mission.HarborCharm"));
	FTestGame Game(TEXT("Title"));
	const auto Player = [&Game] { return Cast<ALimanPlayerController>(Game.Instance->GetFirstLocalPlayerController()); };
	const auto Status = [&Game, Mission] { return Game.Get<UMissionSubsystem>().GetStatus(Mission); };
	const auto Choose = [&Player](const TCHAR* Label)
	{
		FLimanMenu& Menu = Player()->GetMenu();
		const int32 Line = Menu.GetLines().IndexOfByPredicate([Label](const FMenuLine& Each) { return Each.Label.ToString() == Label; });
		Menu.Select(Line);
		Menu.Handle(EMenuInput::Choose);
		return Line != INDEX_NONE;
	};

	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor")));
	Game.Run(0.5f);
	UTEST_NOT_NULL("Our own player", Player());
	UTEST_TRUE("It starts at the title", Player()->GetMenu().GetPage() == EMenuPage::Title);
	TestTrue(TEXT("with the mouse to click with"), Player()->bShowMouseCursor);
	TestTrue(TEXT("and nothing started yet"), Status() == EMissionStatus::NotStarted);
	TestNotEqual(TEXT("The camera shows the harbor, not the cat's back"), Player()->GetViewTarget(), static_cast<AActor*>(Player()->GetPawn()));

	const auto ListenToTheEnd = [&]
	{
		for (int32 Page = 0; Page < 20 && Player()->GetConversation().IsOpen(); ++Page) { Player()->GetConversation().Handle(EMenuInput::Choose); }
	};

	// A first game begins without loading anything, with the story.
	TestTrue(TEXT("New Game"), Choose(TEXT("New Game")));
	Game.Run(0.5f);
	TestFalse(TEXT("The menu is gone"), Player()->IsMenuOpen());
	UTEST_TRUE("The story begins", Player()->GetConversation().IsOpen());
	TestTrue(TEXT("over the view of the harbor"), Player()->GetViewTarget() != Player()->GetPawn());
	ListenToTheEnd();
	Game.Run(2.f);
	TestFalse(TEXT("Then the mouse is gone"), Player()->bShowMouseCursor);
	TestTrue(TEXT("Nothing starts by itself"), Status() == EMissionStatus::NotStarted);
	Game.Get<UMissionSubsystem>().StartMission(Game.Get<UMissionSubsystem>().GetMissions()[0]);
	TestTrue(TEXT("The first mission is this one"), Status() == EMissionStatus::Active);
	TestEqual(TEXT("The camera is back at the cat"), Player()->GetViewTarget(), static_cast<AActor*>(Player()->GetPawn()));
	const FVector Start = Player()->GetPawn()->GetActorLocation();
	Game.Key(EKeys::W, true);
	Game.Run(1.f);
	TestTrue(TEXT("The cat walks"), FVector::Dist2D(Start, Player()->GetPawn()->GetActorLocation()) > 80.f);

	// Pause, with a key still held down.
	Game.Key(EKeys::Escape, true);
	Game.Run(0.1f);
	Game.Key(EKeys::Escape, false);
	Game.Key(EKeys::W, false);
	UTEST_TRUE("Escape pauses", Player()->GetMenu().GetPage() == EMenuPage::Paused && Game.Instance->GetWorld()->IsPaused());
	const FVector Still = Player()->GetPawn()->GetActorLocation();
	Game.Run(0.5f);
	TestEqual(TEXT("Nothing moves"), Player()->GetPawn()->GetActorLocation(), Still);
	Player()->GetMenu().Handle(EMenuInput::Back);
	Game.Run(0.5f);
	TestTrue(TEXT("Back plays on"), !Player()->IsMenuOpen() && !Game.Instance->GetWorld()->IsPaused());
	Game.Key(EKeys::Gamepad_Special_Right, true);
	Game.Run(0.1f);
	Game.Key(EKeys::Gamepad_Special_Right, false);
	TestTrue(TEXT("The gamepad's menu button pauses too"), Player()->GetMenu().GetPage() == EMenuPage::Paused);

	// To the title and back into the same game.
	Game.Get<UGameEventSubsystem>().Broadcast({ LimanTags::World_Event_Pet, nullptr, nullptr });
	Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld = 2;
	TestTrue(TEXT("Quit to title"), Choose(TEXT("Quit to title")));
	UTEST_TRUE("travels", Game.Travel());
	Game.Run(0.5f);
	UTEST_TRUE("The title is back", Player()->GetMenu().GetPage() == EMenuPage::Title);
	TestTrue(TEXT("Continue"), Choose(TEXT("Continue")));
	Game.Run(0.5f);
	TestFalse(TEXT("The story is told once"), Player()->GetConversation().IsOpen());
	TestEqual(TEXT("The pet still counts"), Game.Get<UMissionSubsystem>().GetCurrentObjective(Mission)->GetProgressText().ToString(), FString(TEXT("1 / 10")));
	TestEqual(TEXT("and so do the trinkets"), Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld, 2);

	// Start over.
	Player()->GetMenu().Open(EMenuPage::Title);
	Choose(TEXT("New Game"));
	TestTrue(TEXT("Start over"), Choose(TEXT("Start over")));
	UTEST_TRUE("travels, so the town is as new", Game.Travel());
	Game.Run(0.5f);
	TestTrue(TEXT("straight into the story"), !Player()->IsMenuOpen() && Player()->GetConversation().IsOpen());
	ListenToTheEnd();
	TestTrue(TEXT("with nothing begun yet"), Status() == EMissionStatus::NotStarted);
	TestEqual(TEXT("and nothing carried"), Game.Get<ULimanSaveSubsystem>().Get().TrinketsHeld, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLookSettingsTest, "LimanPaws.UI.Settings.MouseTurnsTheCameraAsChosen", LimanTestFlags)
bool FLookSettingsTest::RunTest(const FString& Parameters)
{
	const FTestSettings Files;
	FTestGame Game(TEXT("Look"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(0.3f);
	APlayerController* Player = Game.Instance->GetFirstLocalPlayerController();
	const auto Turn = [&]
	{
		Player->SetControlRotation(FRotator::ZeroRotator);
		Game.MoveMouse(FVector2D(10.f, 5.f));
		Game.Run(0.05f);
		return Player->GetControlRotation().GetNormalized();
	};
	const FRotator Normal = Turn();
	TestTrue(TEXT("Right turns right and up looks up"), Normal.Yaw > 0.1f && Normal.Pitch > 0.05f);
	ULimanSettings::Get().SetMouseSensitivity(2.f);
	const FRotator Fast = Turn();
	TestEqual(TEXT("Twice as fast sideways"), Fast.Yaw, Normal.Yaw * 2.0, 0.05);
	ULimanSettings::Get().SetLookInverted(true);
	const FRotator Inverted = Turn();
	TestEqual(TEXT("Inverted looks down"), Inverted.Pitch, -Fast.Pitch, 0.05);
	TestEqual(TEXT("but still turns right"), Inverted.Yaw, Fast.Yaw, 0.05);
	ULimanSettings::Get().SetLookInverted(false);
	for (int32 Times = 0; Times < 20; ++Times) { Game.MoveMouse(FVector2D(0.f, 100.f)); Game.Run(0.05f); }
	TestEqual(TEXT("It looks up only so far"), Player->GetControlRotation().GetNormalized().Pitch, 35.0, 0.5);
	return true;
}

namespace
{
	/** A menu with an updater behind it. */
	struct FUpdateMenu : FUpdaterGround
	{
		explicit FUpdateMenu(const TCHAR* Name)
			: FUpdaterGround(Name)
		{
			Menu.bHasSave = true;
			Menu.Updater = Updater;
			Updater->OnChanged.AddLambda([this] { Menu.HandleUpdate(); });
		}

		FTestMenu Menu;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuUpdateOfferTest, "LimanPaws.UI.Menu.UpdateIsOfferedOnce", LimanTestFlags)
bool FMenuUpdateOfferTest::RunTest(const FString& Parameters)
{
	FUpdateMenu Game(TEXT("MenuOffer"));
	FTestMenu& Menu = Game.Menu;
	Menu.Open(EMenuPage::Title);
	TestEqual("The title is as always", Menu.Labels(), FString(TEXT("Continue, New Game, Settings, Controls, Quit")));
	Menu.GoTo(TEXT("Settings"));
	Game.Updater->Check();
	TestEqual("A newer version is shown when it is found", Menu.GetPage(), EMenuPage::Update);
	TestEqual("by name", Menu.GetHeading().ToString(), FString(TEXT("Version 1.1 is out")));
	TestEqual("with its size and a choice", Menu.Labels(), FString(TEXT("1 MB to download. Your progress stays., Update now, Later")));
	TestEqual("Someone who was just pressing a button starts nothing", Menu.LabelHere(), FString(TEXT("Later")));
	Menu.Handle(EMenuInput::Choose);
	TestEqual("Later leads back", Menu.GetPage(), EMenuPage::Title);
	TestEqual("where the offer stays", Menu.Labels(), FString(TEXT("Continue, New Game, Settings, Controls, Update to 1.1, Quit")));
	Menu.Open(EMenuPage::Title);
	TestEqual("It is not pushed a second time", Menu.GetPage(), EMenuPage::Title);
	Menu.Pick(TEXT("Update to 1.1"));
	TestEqual("but can be opened", Menu.GetPage(), EMenuPage::Update);

	FUpdateMenu Playing(TEXT("MenuPlaying"));
	Playing.Menu.Open(EMenuPage::None);
	Playing.Updater->Check();
	TestEqual("Nobody is disturbed while playing", Playing.Menu.GetPage(), EMenuPage::None);
	Playing.Menu.Open(EMenuPage::Paused);
	TestEqual("or in a pause", Playing.Menu.GetPage(), EMenuPage::Paused);
	Playing.Menu.Open(EMenuPage::Title);
	TestEqual("The next title says it", Playing.Menu.GetPage(), EMenuPage::Update);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuUpdateProgressTest, "LimanPaws.UI.Menu.UpdateShowsProgressAndCanBeCancelled", LimanTestFlags)
bool FMenuUpdateProgressTest::RunTest(const FString& Parameters)
{
	FUpdateMenu Game(TEXT("MenuProgress"));
	FTestMenu& Menu = Game.Menu;
	Menu.Open(EMenuPage::Title);
	Game.Updater->Check();
	Game.Trouble = 1; // So that it has to wait in the middle.
	Menu.Pick(TEXT("Update now"));
	TestEqual("The work begins", Menu.GetHeading().ToString(), FString(TEXT("Updating to 1.1")));
	while (Game.Waiting.IsEmpty() && Game.Updater->IsWorking()) { FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread); FPlatformProcess::Sleep(0.002f); }
	UTEST_EQUAL("It says what it does", Menu.Labels(), FString(TEXT("Downloading, Cancel")));
	TestTrue("how far it is", Menu.GetLines()[0].Value().ToString().EndsWith(TEXT(" of 1 MB")));
	TestTrue("and draws that", Menu.GetLines()[0].Progress && Menu.GetLines()[0].Progress() >= 0.f && Menu.GetLines()[0].Progress() < 1.f);
	Menu.Handle(EMenuInput::Back);
	TestTrue("Back cancels it", Menu.GetPage() == EMenuPage::Update && !Game.Updater->IsWorking());
	TestEqual("and the choice is there again", Menu.LabelHere(), FString(TEXT("Later")));

	Menu.Pick(TEXT("Update now"));
	UTEST_TRUE("The second time it comes to an end", Game.Settle());
	TestEqual("It is done", Game.Updater->GetState(), EUpdateState::Done);
	TestEqual("There is nothing left to choose", Menu.Labels(), FString(TEXT("Starting the new version")));
	Menu.Handle(EMenuInput::Down);
	Menu.Handle(EMenuInput::Choose);
	Menu.Handle(EMenuInput::Back);
	TestEqual("and no way out before the game starts again", Menu.GetPage(), EMenuPage::Update);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuUpdateFailedTest, "LimanPaws.UI.Menu.UpdateSaysWhyItFailed", LimanTestFlags)
bool FMenuUpdateFailedTest::RunTest(const FString& Parameters)
{
	FUpdateMenu Game(TEXT("MenuFailed"));
	FTestMenu& Menu = Game.Menu;
	Menu.Open(EMenuPage::Title);
	Game.Updater->Check();
	Game.Updater->GetFreeSpace = [] { return int64(0); };
	Menu.Pick(TEXT("Update now"));
	TestEqual("It did not work", Menu.GetHeading().ToString(), FString(TEXT("The update did not work")));
	TestEqual("because of this", Menu.Labels(), FString(TEXT("There is not enough room on the disk., Try again, Open the download page, Later")));
	Menu.Pick(TEXT("Open the download page"));
	TestEqual("One can get it by hand", Menu.Asked, FString(TEXT("downloads ")));
	Menu.Pick(TEXT("Later"));
	TestEqual("or go on playing", Menu.GetPage(), EMenuPage::Title);
	Game.Updater->GetFreeSpace = [] { return MAX_int64; };
	Menu.Pick(TEXT("Update to 1.1"));
	Menu.Pick(TEXT("Update now"));
	TestTrue("Later it can work", Game.Settle() && Game.Updater->GetState() == EUpdateState::Done);

	FUpdateMenu Other(TEXT("MenuByHand"));
	FUpdateGround::Put(Other.Web / TEXT("latest/download/update.json"), TEXT("{\"version\":\"2.0\",\"format\":2}"));
	Other.Menu.Open(EMenuPage::Title);
	Other.Updater->Check();
	TestEqual("A version for a newer updater", Other.Menu.Labels(), FString(TEXT("This one has to be downloaded by hand., Open the download page, Later")));
	return true;
}

#endif
