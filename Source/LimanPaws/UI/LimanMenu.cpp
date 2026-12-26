#include "UI/LimanMenu.h"

#include "Cat/CatControls.h"
#include "Core/LimanSettings.h"
#include "InputCoreTypes.h"
#include "Update/Updater.h"

#define LOCTEXT_NAMESPACE "Menu"

namespace LimanMenu
{
	static FText Percent(float Value)
	{
		return FText::Format(LOCTEXT("Percent", "{0}%"), FMath::RoundToInt(Value * 100.f));
	}

	static FText Both(const FText& Keyboard, const FText& Gamepad)
	{
		return FText::Format(INVTEXT("{0} / {1}"), Keyboard, Gamepad);
	}

	/** A download is never said to be nothing. */
	static FText Megabytes(int64 Bytes)
	{
		return FText::AsNumber(FMath::Max<int64>(1, FMath::DivideAndRoundUp<int64>(Bytes, 1'000'000)));
	}

	/** Moves a value by whole steps, without collecting rounding errors. */
	static float Stepped(float Value, int32 Direction, float Size)
	{
		return (FMath::RoundToInt(Value / Size) + Direction) * Size;
	}
}

void FLimanMenu::Setup(FMenuHost InHost, const UCatControls* InControls)
{
	Host = MoveTemp(InHost);
	Controls = InControls;
}

void FLimanMenu::Open(EMenuPage NewPage)
{
	Before.Reset();
	Show(NewPage);
	OfferUpdate();
}

FText FLimanMenu::GetHeading() const
{
	switch (Page)
	{
	case EMenuPage::ReplaceSave: return LOCTEXT("ReplaceHeading", "This replaces your saved game");
	case EMenuPage::Paused: return LOCTEXT("PausedHeading", "Paused");
	case EMenuPage::Settings: return LOCTEXT("SettingsHeading", "Settings");
	case EMenuPage::Controls: return LOCTEXT("ControlsHeading", "Controls");
	case EMenuPage::Update:
		if (const TSharedPtr<FUpdater> Updater = GetUpdater())
		{
			const FText Version = FText::AsCultureInvariant(Updater->GetVersion());
			switch (Updater->GetState())
			{
			case EUpdateState::Available:
			case EUpdateState::ByHand: return FText::Format(LOCTEXT("IsOut", "Version {0} is out"), Version);
			case EUpdateState::Failed: return LOCTEXT("UpdateFailed", "The update did not work");
			default: return FText::Format(LOCTEXT("Updating", "Updating to {0}"), Version);
			}
		}
		return FText::GetEmpty();
	default: return FText::GetEmpty();
	}
}

void FLimanMenu::Select(int32 Line)
{
	if (Lines.IsValidIndex(Line) && Lines[Line].CanSelect())
	{
		Selected = Line;
	}
}

void FLimanMenu::Handle(EMenuInput Input)
{
	if (!IsOpen())
	{
		return;
	}
	if (Input == EMenuInput::Back)
	{
		const TSharedPtr<FUpdater> Updater = Page == EMenuPage::Update ? GetUpdater() : nullptr;
		if (Updater)
		{
			const bool bStopsWork = Updater->CanCancel();
			Updater->Cancel(); // Also forgets what went wrong.
			if (bStopsWork || (Updater->GetState() != EUpdateState::Available && Updater->GetState() != EUpdateState::ByHand))
			{
				return;
			}
		}
		if (!Before.IsEmpty())
		{
			const TPair<EMenuPage, int32> Last = Before.Pop();
			Show(Last.Key);
			Select(Last.Value);
		}
		else if (Page == EMenuPage::Paused)
		{
			Host.Continue();
		}
		return;
	}
	if (!Lines.IsValidIndex(Selected))
	{
		return;
	}

	if (Input == EMenuInput::Up || Input == EMenuInput::Down)
	{
		const int32 Step = Input == EMenuInput::Down ? 1 : Lines.Num() - 1;
		do
		{
			Selected = (Selected + Step) % Lines.Num();
		}
		while (!Lines[Selected].CanSelect());
		return;
	}

	// Copied, because choosing a line can replace the lines while it runs.
	const FMenuLine Line = Lines[Selected];
	if (Input == EMenuInput::Choose && Line.Choose)
	{
		Line.Choose();
	}
	else if ((Input == EMenuInput::Left || Input == EMenuInput::Right) && Line.Adjust)
	{
		Line.Adjust(Input == EMenuInput::Right ? 1 : -1);
	}
}

EMenuInput FLimanMenu::FromKey(const FKey& Key)
{
	static const TMap<FKey, EMenuInput> Known = {
		{ EKeys::Up, EMenuInput::Up }, { EKeys::W, EMenuInput::Up }, { EKeys::Gamepad_DPad_Up, EMenuInput::Up }, { EKeys::Gamepad_LeftStick_Up, EMenuInput::Up },
		{ EKeys::Down, EMenuInput::Down }, { EKeys::S, EMenuInput::Down }, { EKeys::Gamepad_DPad_Down, EMenuInput::Down }, { EKeys::Gamepad_LeftStick_Down, EMenuInput::Down },
		{ EKeys::Left, EMenuInput::Left }, { EKeys::A, EMenuInput::Left }, { EKeys::Gamepad_DPad_Left, EMenuInput::Left }, { EKeys::Gamepad_LeftStick_Left, EMenuInput::Left },
		{ EKeys::Right, EMenuInput::Right }, { EKeys::D, EMenuInput::Right }, { EKeys::Gamepad_DPad_Right, EMenuInput::Right }, { EKeys::Gamepad_LeftStick_Right, EMenuInput::Right },
		{ EKeys::Enter, EMenuInput::Choose }, { EKeys::SpaceBar, EMenuInput::Choose }, { EKeys::Gamepad_FaceButton_Bottom, EMenuInput::Choose },
		{ EKeys::Escape, EMenuInput::Back }, { EKeys::Gamepad_FaceButton_Right, EMenuInput::Back }
	};
	return Known.FindRef(Key, EMenuInput::None);
}

void FLimanMenu::Show(EMenuPage NewPage)
{
	Page = NewPage;
	Lines.Reset();
	Selected = 0;

	const auto Add = [this](const FText& Label, TFunction<void()> Choose) { Lines.Add({ Label, nullptr, MoveTemp(Choose), nullptr }); };
	const auto AddPage = [this, &Add](const FText& Label, EMenuPage Next)
	{
		Add(Label, [this, Next]
		{
			Before.Emplace(Page, Selected);
			Show(Next);
		});
	};
	const auto AddSetting = [this](const FText& Label, TFunction<FText()> Value, TFunction<void(int32)> Change)
	{
		TFunction<void(int32)> Adjust = [this, Change = MoveTemp(Change)](int32 Direction)
		{
			Change(Direction);
			ULimanSettings::Get().SaveSettings(); // At once, in case the game is closed from here.
			Host.SettingsChanged();
		};
		Lines.Add({ Label, MoveTemp(Value), nullptr, MoveTemp(Adjust) });
	};
	const auto AddBack = [this, &Add] { Add(LOCTEXT("Back", "Back"), [this] { Handle(EMenuInput::Back); }); };
	const auto AddKey = [this](const FText& Label, const FText& Keys) { Lines.Add({ Label, [Keys] { return Keys; }, nullptr, nullptr }); };

	switch (Page)
	{
	case EMenuPage::Title:
		if (Host.HasSave())
		{
			Add(LOCTEXT("Continue", "Continue"), Host.Continue);
			AddPage(LOCTEXT("NewGame", "New Game"), EMenuPage::ReplaceSave);
		}
		else
		{
			Add(LOCTEXT("NewGame", "New Game"), Host.NewGame);
		}
		AddPage(LOCTEXT("Settings", "Settings"), EMenuPage::Settings);
		AddPage(LOCTEXT("Controls", "Controls"), EMenuPage::Controls);
		if (const TSharedPtr<FUpdater> Updater = GetUpdater(); Updater && Updater->GetState() != EUpdateState::None)
		{
			AddPage(FText::Format(LOCTEXT("UpdateTo", "Update to {0}"), FText::AsCultureInvariant(Updater->GetVersion())), EMenuPage::Update);
		}
		Add(LOCTEXT("Quit", "Quit"), Host.QuitToDesktop);
		break;

	case EMenuPage::Update:
		if (const TSharedPtr<FUpdater> Updater = GetUpdater())
		{
			AddUpdateLines(*Updater);
		}
		break;

	case EMenuPage::ReplaceSave:
		// The mouse is still where New Game was, on the second line. Another click there must do no harm.
		Add(LOCTEXT("StartOver", "Start over"), Host.NewGame);
		Add(LOCTEXT("Keep", "Keep my game"), [this] { Handle(EMenuInput::Back); });
		Selected = 1;
		break;

	case EMenuPage::Paused:
		Add(LOCTEXT("Resume", "Resume"), Host.Continue);
		AddPage(LOCTEXT("Settings", "Settings"), EMenuPage::Settings);
		AddPage(LOCTEXT("Controls", "Controls"), EMenuPage::Controls);
		Add(LOCTEXT("ToTitle", "Quit to title"), Host.QuitToTitle);
		break;

	case EMenuPage::Settings:
	{
		using namespace LimanMenu;
		AddSetting(LOCTEXT("Music", "Music volume"), [] { return Percent(ULimanSettings::Get().GetMusicVolume()); },
			[](int32 Direction) { ULimanSettings::Get().SetMusicVolume(Stepped(ULimanSettings::Get().GetMusicVolume(), Direction, 0.1f)); });
		AddSetting(LOCTEXT("Effects", "Effects volume"), [] { return Percent(ULimanSettings::Get().GetEffectsVolume()); },
			[](int32 Direction) { ULimanSettings::Get().SetEffectsVolume(Stepped(ULimanSettings::Get().GetEffectsVolume(), Direction, 0.1f)); });
		AddSetting(LOCTEXT("Graphics", "Graphics quality"),
			[]
			{
				const FText Names[] = { LOCTEXT("Low", "Low"), LOCTEXT("Medium", "Medium"), LOCTEXT("High", "High"), LOCTEXT("Highest", "Highest") };
				return Names[ULimanSettings::Get().GetQuality()];
			},
			[](int32 Direction) { ULimanSettings::Get().SetQuality(ULimanSettings::Get().GetQuality() + Direction); });
		AddSetting(LOCTEXT("Mouse", "Mouse sensitivity"),
			[] { return FText::AsCultureInvariant(FString::Printf(TEXT("%.1f"), ULimanSettings::Get().GetMouseSensitivity())); },
			[](int32 Direction) { ULimanSettings::Get().SetMouseSensitivity(Stepped(ULimanSettings::Get().GetMouseSensitivity(), Direction, 0.1f)); });
		AddSetting(LOCTEXT("Invert", "Invert up and down"), [] { return ULimanSettings::Get().IsLookInverted() ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); },
			[](int32) { ULimanSettings::Get().SetLookInverted(!ULimanSettings::Get().IsLookInverted()); });
		Lines.Last().Choose = [Toggle = Lines.Last().Adjust] { Toggle(1); };
		AddBack();
		break;
	}

	case EMenuPage::Controls:
		AddKey(LOCTEXT("Move", "Walk"), LOCTEXT("MoveKeys", "W A S D / Left stick"));
		AddKey(LOCTEXT("Hurry", "Walk faster or slower"), LOCTEXT("HurryKeys", "C / Push the stick further"));
		AddKey(LOCTEXT("Look", "Look around"), LOCTEXT("LookKeys", "Mouse / Right stick"));
		if (const UCatControls* Cat = Controls.Get())
		{
			const TPair<FText, const UInputAction*> Actions[] = {
				{ LOCTEXT("Jump", "Jump"), Cat->Jump },
				{ LOCTEXT("Sprint", "Sprint (hold)"), Cat->Sprint },
				{ LOCTEXT("Stalk", "Stalk"), Cat->Stalk },
				{ LOCTEXT("MeowKey", "Meow"), Cat->Meow },
				{ LOCTEXT("Purr", "Rub and purr (hold)"), Cat->Purr },
				{ LOCTEXT("Interact", "Talk, take or give"), Cat->Interact },
				{ LOCTEXT("GroomKey", "Groom (hold)"), Cat->Groom },
				{ LOCTEXT("Swipe", "Swipe"), Cat->Swipe },
				{ LOCTEXT("ArchKey", "Arch your back (hold)"), Cat->Arch }
			};
			for (const TPair<FText, const UInputAction*>& Action : Actions)
			{
				AddKey(Action.Key, LimanMenu::Both(Cat->GetKeyText(Action.Value, false), Cat->GetKeyText(Action.Value, true)));
			}
		}
		AddKey(LOCTEXT("Missions", "Missions"), LOCTEXT("MissionKeys", "Q / View"));
		AddKey(LOCTEXT("Map", "Map"), LOCTEXT("MapKeys", "M / D-pad up"));
		AddKey(LOCTEXT("Pause", "Pause"), LOCTEXT("PauseKeys", "Esc / Menu"));
		AddBack();
		break;

	default:
		break;
	}

	while (Lines.IsValidIndex(Selected) && !Lines[Selected].CanSelect())
	{
		++Selected;
	}
	OnChanged.Broadcast();
}

void FLimanMenu::HandleUpdate()
{
	if (Page == EMenuPage::Update)
	{
		Show(EMenuPage::Update);
	}
	else
	{
		OfferUpdate();
	}
}

void FLimanMenu::OfferUpdate()
{
	const TSharedPtr<FUpdater> Updater = GetUpdater();
	if (Page == EMenuPage::Title && Updater && !Updater->bSeen && (Updater->GetState() == EUpdateState::Available || Updater->GetState() == EUpdateState::ByHand))
	{
		Updater->bSeen = true;
		Before.Emplace(Page, Selected);
		Show(EMenuPage::Update);
	}
}

void FLimanMenu::AddUpdateLines(const FUpdater& Updater)
{
	using namespace LimanMenu;
	const auto Add = [this](const FText& Label, TFunction<void()> Choose) { Lines.Add({ Label, nullptr, MoveTemp(Choose), nullptr }); };
	const auto Start = [this]
	{
		if (const TSharedPtr<FUpdater> Now = GetUpdater())
		{
			Now->Start();
		}
	};
	const FText ByHand = LOCTEXT("ByHand", "Open the download page"), Later = LOCTEXT("Later", "Later");
	const TFunction<void()> GoBack = [this] { Handle(EMenuInput::Back); };

	switch (Updater.GetState())
	{
	case EUpdateState::Available:
		Add(FText::Format(LOCTEXT("UpdateSize", "{0} MB to download. Your progress stays."), Megabytes(Updater.GetDownloadSize())), nullptr);
		Add(LOCTEXT("UpdateNow", "Update now"), Start);
		Add(Later, GoBack);
		Selected = 2; // The page comes by itself, maybe while someone is pressing Continue.
		break;

	case EUpdateState::ByHand:
		Add(LOCTEXT("NeedsHand", "This one has to be downloaded by hand."), nullptr);
		Add(ByHand, Host.OpenDownloads);
		Add(Later, GoBack);
		Selected = 2;
		break;

	case EUpdateState::Preparing:
		Lines.Add({ LOCTEXT("Preparing", "Getting ready"), nullptr, nullptr, nullptr, [] { return 0.f; } });
		Add(LOCTEXT("Cancel", "Cancel"), GoBack);
		break;

	case EUpdateState::Downloading:
		Lines.Add({ LOCTEXT("Downloading", "Downloading"),
			[Weak = Updater.AsWeak()]
			{
				const TSharedPtr<const FUpdater> Now = Weak.Pin();
				return Now ? FText::Format(LOCTEXT("SoFar", "{0} of {1} MB"), FText::AsNumber(Now->GetDownloaded() / 1'000'000), Megabytes(Now->GetDownloadSize())) : FText();
			},
			nullptr, nullptr,
			[Weak = Updater.AsWeak()]
			{
				const TSharedPtr<const FUpdater> Now = Weak.Pin();
				return Now ? float(double(Now->GetDownloaded()) / FMath::Max<int64>(1, Now->GetDownloadSize())) : 0.f;
			} });
		Add(LOCTEXT("Cancel", "Cancel"), GoBack);
		break;

	case EUpdateState::Installing:
		Lines.Add({ LOCTEXT("Installing", "Putting it in place"), nullptr, nullptr, nullptr, [] { return 1.f; } });
		break;

	case EUpdateState::Done:
		Lines.Add({ LOCTEXT("Restarting", "Starting the new version"), nullptr, nullptr, nullptr, [] { return 1.f; } });
		break;

	case EUpdateState::Failed:
		Add(Updater.GetProblem() == EUpdateProblem::NoRoom ? LOCTEXT("NoRoom", "There is not enough room on the disk.")
			: Updater.GetProblem() == EUpdateProblem::CannotWrite ? LOCTEXT("CannotWrite", "The game cannot change its own folder.")
			: LOCTEXT("NoConnection", "The connection broke off."), nullptr);
		Add(LOCTEXT("TryAgain", "Try again"), Start);
		Add(ByHand, Host.OpenDownloads);
		Add(Later, GoBack);
		break;

	default:
		break;
	}
}

#undef LOCTEXT_NAMESPACE
