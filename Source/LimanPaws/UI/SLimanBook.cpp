#include "UI/SLimanBook.h"

#include "Core/LimanGameMode.h"
#include "Core/LimanPlayerController.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MoodTrustComponent.h"
#include "UI/HudView.h"
#include "UI/LimanStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Book"

namespace LimanBookLook
{
	const FVector2D PaperSize(1500.f, 960.f);
	constexpr float MapSize = 830.f;
	constexpr float ListWidth = 500.f;

	static TSharedRef<STextBlock> Write(const FText& What, int32 Size, bool bBold = false, const FLinearColor& Color = LimanStyle::Ink)
	{
		return SNew(STextBlock).Text(What).Font(LimanStyle::Font(Size, bBold)).ColorAndOpacity(Color).AutoWrapText(true).LineHeightPercentage(1.12f);
	}

	/** Written on the map: with paper around the letters, so they can be read on anything. */
	static TSharedRef<SWidget> WriteOnMap(const FText& What, int32 Size, bool bBold, const FLinearColor& Color)
	{
		FSlateFontInfo Font = LimanStyle::Font(Size, bBold);
		Font.OutlineSettings = FFontOutlineSettings(2, FLinearColor(0.80f, 0.68f, 0.48f, 0.9f));
		return SNew(STextBlock).Text(What).Font(Font).ColorAndOpacity(Color).Visibility(EVisibility::HitTestInvisible);
	}

	static FLinearColor MoodColor(EHumanMood Mood)
	{
		switch (Mood)
		{
		case EHumanMood::Curious: return LimanStyle::Turquoise;
		case EHumanMood::Charmed: return FLinearColor(0.80f, 0.16f, 0.28f);
		case EHumanMood::Annoyed: return FLinearColor(0.75f, 0.10f, 0.02f);
		case EHumanMood::Wary: return FLinearColor(0.16f, 0.12f, 0.24f);
		default: return LimanStyle::Cream;
		}
	}

	static TSharedRef<SWidget> Dot(const FLinearColor& Color, float Size, const FSlateBrush* Look = LimanStyle::Spot())
	{
		return SNew(SBox).WidthOverride(Size).HeightOverride(Size) [ SNew(SImage).Image(Look).ColorAndOpacity(Color) ];
	}

	/** Around someone or something the mission needs, or on its own. */
	static TSharedRef<SWidget> NeededDot(const FLinearColor& Middle)
	{
		return SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center) [ Dot(LimanStyle::Gold, 30.f, LimanStyle::Mark()) ]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center) [ Dot(Middle, 16.f) ];
	}

	static TSharedRef<SWidget> NewsDot()
	{
		return SNew(SBorder).BorderImage(LimanStyle::Mark()).Padding(FMargin(11.f, 1.f, 11.f, 3.f)) [ Write(INVTEXT("!"), 17, true) ];
	}
}

void SLimanBook::Construct(const FArguments& Arguments)
{
	Player = Arguments._Player;
	SetVisibility(TAttribute<EVisibility>::CreateLambda([this]
	{
		const FLimanBook* Book = GetBook();
		return Book && Book->IsOpen() ? EVisibility::Visible : EVisibility::Collapsed;
	}));
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.006f, 0.012f, 0.55f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SAssignNew(Paper, SBox).WidthOverride(LimanBookLook::PaperSize.X).HeightOverride(LimanBookLook::PaperSize.Y)
		]
	];
	if (FLimanBook* Book = GetBook())
	{
		Book->OnChanged.AddSP(this, &SLimanBook::Rebuild);
	}
}

FLimanBook* SLimanBook::GetBook() const
{
	return Player.IsValid() ? &Player->GetBook() : nullptr;
}

void SLimanBook::Rebuild()
{
	const FLimanBook* Book = GetBook();
	const ALimanGameMode* Mode = Player.IsValid() ? Player->GetWorld()->GetAuthGameMode<ALimanGameMode>() : nullptr;
	if (!Book || !Book->IsOpen() || !Mode)
	{
		Paper->SetContent(SNullWidget::NullWidget);
		return;
	}
	PaperBrush.SetResourceObject(Mode->BookPaper);
	Paper->SetContent(
		SNew(SBorder)
		.BorderImage(&PaperBrush)
		.Padding(FMargin(38.f, 24.f, 38.f, 30.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 18.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth() [ MakeTab(EBookPage::Missions, INVTEXT("Q"), LOCTEXT("Missions", "Missions")) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f, 0.f, 0.f) [ MakeTab(EBookPage::Map, INVTEXT("M"), LOCTEXT("Map", "Map")) ]
				+ SHorizontalBox::Slot().FillWidth(1.f) [ SNew(SSpacer) ]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					MakeButton(FStyleDefaults::GetNoBrush(), FMargin(14.f, 8.f), [](FLimanBook& Open) { Open.Close(); }, LimanBookLook::Write(LOCTEXT("Close", "Close (Esc)"), 15, true, LimanStyle::FadedInk))
				]
			]
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				Book->GetPage() == EBookPage::Map ? MakeMap(Book->GetView(), *Mode) : MakeMissions(Book->GetView())
			]
		]);
}

TSharedRef<SWidget> SLimanBook::MakeButton(const FSlateBrush* Look, const FMargin& Padding, TFunction<void(FLimanBook&)> What, const TSharedRef<SWidget>& Content)
{
	const auto Click = [this, What = MoveTemp(What)](const FGeometry&, const FPointerEvent&)
	{
		if (FLimanBook* Book = GetBook())
		{
			What(*Book);
		}
		const FLimanBook* Book = GetBook();
		return Book && Book->IsOpen() ? FReply::Handled().SetUserFocus(AsShared()) : FReply::Handled();
	};
	return SNew(SBorder).BorderImage(Look).Padding(Padding).OnMouseButtonDown_Lambda(Click).OnMouseDoubleClick_Lambda(Click) [ Content ];
}

TSharedRef<SWidget> SLimanBook::MakeTab(EBookPage Page, const FText& Key, const FText& Name)
{
	const bool bHere = GetBook()->GetPage() == Page;
	return MakeButton(bHere ? LimanStyle::Chosen() : LimanStyle::Marked(), FMargin(20.f, 9.f), [Page](FLimanBook& Book)
	{
		if (Book.GetPage() != Page)
		{
			Book.Press(Page);
		}
	},
	SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ LimanBookLook::Write(Name, 20, true, bHere ? LimanStyle::Cream : LimanStyle::Ink) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
		[
			SNew(SBorder).BorderImage(LimanStyle::KeyCap()).Padding(FMargin(8.f, 1.f)) [ LimanBookLook::Write(Key, 13, true, LimanStyle::DeepSea) ]
		]);
}

TSharedRef<SWidget> SLimanBook::MakeMissions(const FBookView& View)
{
	using namespace LimanBookLook;
	const FText Headings[] = { LOCTEXT("Active", "Under way"), LOCTEXT("Available", "Available"), LOCTEXT("Done", "Completed") };
	const TSharedRef<SScrollBox> List = SNew(SScrollBox).ScrollBarVisibility(EVisibility::Collapsed);
	for (int32 Group = 0; Group < 3; ++Group)
	{
		List->AddSlot().Padding(12.f, Group ? 22.f : 0.f, 0.f, 6.f) [ Write(Headings[Group], 15, true, LimanStyle::RedInk) ];
		bool bAny = false;
		for (int32 Index = 0; Index < View.Missions.Num(); ++Index)
		{
			if (int32(View.Missions[Index].Group) == Group)
			{
				List->AddSlot().Padding(0.f, 2.f) [ MakeMissionLine(Index, View.Missions[Index]) ];
				bAny = true;
			}
		}
		if (!bAny)
		{
			const FText Nothing[] = { LOCTEXT("NoActive", "Nothing right now. Someone always needs a cat."), LOCTEXT("NoAvailable", "Nothing new at the moment."), LOCTEXT("NoDone", "Nothing yet.") };
			List->AddSlot().Padding(12.f, 2.f) [ Write(Nothing[Group], 15, false, LimanStyle::FadedInk) ];
		}
	}
	if (View.Later > 0)
	{
		List->AddSlot().Padding(12.f, 26.f, 0.f, 0.f)
		[
			Write(FText::Format(LOCTEXT("Later", "{0}|plural(one=One more comes later,other={0} more come later)"), View.Later), 14, false, LimanStyle::FadedInk)
		];
	}
	const int32 Selected = GetBook()->GetSelected();
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).WidthOverride(ListWidth) [ List ] ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(28.f, 0.f, 36.f, 0.f)
		[
			SNew(SBox).WidthOverride(2.f) [ SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(LimanStyle::Ink.CopyWithNewOpacity(0.25f)) ]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			View.Missions.IsValidIndex(Selected) ? MakeMissionText(View.Missions[Selected]) : SNullWidget::NullWidget
		];
}

TSharedRef<SWidget> SLimanBook::MakeMissionLine(int32 Index, const FBookMission& Mission)
{
	using namespace LimanBookLook;
	const bool bHere = GetBook()->GetSelected() == Index;
	const FText Aside = Mission.Group == FBookMission::EGroup::Active ? Mission.Progress : FText::GetEmpty();
	const FLinearColor Color = Mission.Group == FBookMission::EGroup::Done ? LimanStyle::FadedInk : LimanStyle::Ink;
	return MakeButton(bHere ? LimanStyle::Marked() : FStyleDefaults::GetNoBrush(), FMargin(12.f, 9.f), [Index](FLimanBook& Book) { Book.Select(Index); },
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
		[
			SNew(SBox).WidthOverride(16.f)
			[
				Mission.bFollowed ? Dot(LimanStyle::Gold, 16.f) : Mission.Group == FBookMission::EGroup::Available ? Dot(LimanStyle::Cream, 16.f) : SNullWidget::NullWidget
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center) [ Write(Mission.Title, 19, true, Color) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 4.f, 0.f)
		[
			SNew(STextBlock).Text(Aside).Font(LimanStyle::Font(17, true)).ColorAndOpacity(LimanStyle::RedInk)
		]);
}

TSharedRef<SWidget> SLimanBook::MakeMissionText(const FBookMission& Mission)
{
	using namespace LimanBookLook;
	const TSharedRef<SVerticalBox> Text = SNew(SVerticalBox);
	const auto Add = [&Text](const TSharedRef<SWidget>& What, float Above) { Text->AddSlot().AutoHeight().Padding(0.f, Above, 0.f, 0.f) [ What ]; };
	const auto Heading = [&Add](const FText& What) { Add(Write(What, 14, true, LimanStyle::RedInk), 30.f); };

	Add(Write(Mission.Title, 32, true), 4.f);
	Add(Write(Mission.Summary, 19), 14.f);
	Heading(LOCTEXT("Why", "Why"));
	Add(Write(Mission.Purpose, 19), 6.f);

	switch (Mission.Group)
	{
	case FBookMission::EGroup::Active:
		Heading(LOCTEXT("Now", "Now"));
		Add(Write(Mission.Step, 19), 6.f);
		Add(Write(Mission.Progress, 34, true, LimanStyle::RedInk), 6.f);
		if (Mission.bFollowed)
		{
			Add(Write(LOCTEXT("Shown", "This is the one you see while you play."), 15, false, LimanStyle::FadedInk), 26.f);
		}
		else
		{
			Text->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 26.f, 0.f, 0.f)
			[
				MakeButton(LimanStyle::Chosen(), FMargin(22.f, 10.f), [](FLimanBook& Book) { Book.Handle(EMenuInput::Choose); }, Write(LOCTEXT("Follow", "Show this while I play"), 17, true, LimanStyle::Cream))
			];
		}
		break;

	case FBookMission::EGroup::Available:
		Heading(LOCTEXT("Where", "Where to start"));
		Add(Write(Mission.Giver, 19, true), 6.f);
		Add(Write(Mission.Whereabouts, 19), 2.f);
		break;

	default:
		Heading(LOCTEXT("DoneHeading", "Completed"));
		Add(Write(LOCTEXT("DoneText", "Well done. The harbor remembers."), 19), 6.f);
		break;
	}
	return Text;
}

TSharedRef<SWidget> SLimanBook::MakeMap(const FBookView& View, const ALimanGameMode& Mode)
{
	using namespace LimanBookLook;
	MapBrush.SetResourceObject(Mode.MapPicture);
	MapBrush.ImageSize = FVector2f(MapSize, MapSize);
	const bool bWhole = GetBook()->IsWholeMap();
	const FBox2D Shown = GetBook()->GetMapWindow();
	MapBrush.SetUVRegion(FBox2f(Shown));
	CatBrush.SetResourceObject(Mode.MapCat);
	CatBrush.ImageSize = FVector2f(60.f, 60.f);

	const TSharedRef<SConstraintCanvas> Marks = SNew(SConstraintCanvas);
	const auto IsShown = [&Shown](const FVector2D& At) { return Shown.ExpandBy(-0.01).IsInside(At); };
	const auto Put = [&Marks, &Shown](const FVector2D& Where, const TSharedRef<SWidget>& What, float Below = 0.f)
	{
		const FVector2D At = (Where - Shown.Min) / Shown.GetSize();
		Marks->AddSlot().AutoSize(true).Alignment(FVector2D(0.5f, Below > 0.f ? 0.f : Below < 0.f ? 1.f : 0.5f)).Offset(FMargin(float(At.X) * MapSize, float(At.Y) * MapSize + Below, 0.f, 0.f)) [ What ];
	};
	for (const FLimanMapName& Name : Mode.MapNames)
	{
		const FVector2D At = Mode.GetMapArea().Place(FVector(Name.Place, 0.f));
		if ((bWhole ? Name.bFar : Name.bNear) && IsShown(At))
		{
			Put(At, WriteOnMap(Name.Name, bWhole ? 16 : 13, false, bWhole ? LimanStyle::Ink : LimanStyle::FadedInk));
		}
	}
	TArray<TPair<const FMapPlace*, float>> Names; // and how far below its place each is written, or above
	TArray<FMapPlace> Places = View.Places;
	for (FMapPlace& Place : Places)
	{
		const bool bBeyond = !IsShown(Place.At);
		if (bBeyond && !Place.bMarked && Place.Kind != FMapPlace::EKind::Cat)
		{
			continue;
		}
		const FBox2D Inside(Shown.ExpandBy(-0.03 * Shown.GetSize().X));
		Place.At = bBeyond ? Inside.GetClosestPointTo(Place.At) : Place.At; // What is needed shows at the edge, on the way to it.
		float Below = 0.f;
		switch (Place.Kind)
		{
		case FMapPlace::EKind::Cat:
			if (Mode.MapCat)
			{
				Put(Place.At, SNew(SImage).Image(&CatBrush).RenderTransformPivot(FVector2D(0.5f, 0.5f)).RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Place.Turn)))));
			}
			break;

		case FMapPlace::EKind::Giver:
			Put(Place.At, Place.bMarked ? NewsDot() : Dot(FLinearColor(0.75f, 0.32f, 0.05f), 20.f));
			Below = 17.f;
			break;

		case FMapPlace::EKind::Person:
			Put(Place.At, Place.bMarked ? NeededDot(MoodColor(Place.Mood)) : Dot(MoodColor(Place.Mood), 20.f));
			Below = Place.bMarked ? 16.f : 11.f;
			break;

		case FMapPlace::EKind::Wanted:
			Put(Place.At, Dot(LimanStyle::Gold, 24.f, LimanStyle::Mark()));
			Below = 13.f;
			break;
		}
		if (!Place.Name.IsEmpty() && (!bWhole || Place.bMarked))
		{
			Names.Emplace(&Place, Below);
		}
	}
	const FMapPlace* Me = Places.FindByPredicate([](const FMapPlace& Place) { return Place.Kind == FMapPlace::EKind::Cat; });
	for (const TPair<const FMapPlace*, float>& Name : Names)
	{
		const FVector2D Off = Me ? (Me->At - Name.Key->At) / Shown.GetSize() * MapSize : FVector2D(MapSize, MapSize);
		const bool bCovered = FMath::Abs(Off.X) < 50.f && Off.Y > -10.f && Off.Y < 60.f; // The cat sits where the name would be.
		Put(Name.Key->At, WriteOnMap(Name.Key->Name, 13, true, LimanStyle::Ink), bCovered ? -Name.Value : Name.Value);
	}
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(MapSize).HeightOverride(MapSize).Clipping(EWidgetClipping::ClipToBounds)
			[
				SNew(SOverlay)
				+ SOverlay::Slot() [ SNew(SImage).Image(&MapBrush) ]
				+ SOverlay::Slot() [ Marks ]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(22.f)
				[
					MakeButton(LimanStyle::Chosen(), FMargin(16.f, 7.f), [](FLimanBook& Book) { Book.Handle(EMenuInput::Choose); },
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ Write(bWhole ? LOCTEXT("Near", "Around you") : LOCTEXT("Whole", "The whole land"), 15, true, LimanStyle::Cream) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
						[
							SNew(SBorder).BorderImage(LimanStyle::KeyCap()).Padding(FMargin(8.f, 1.f)) [ Write(LOCTEXT("Enter", "Enter"), 12, true, LimanStyle::DeepSea) ]
						])
				]
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(40.f, 0.f, 0.f, 0.f) [ MakePeople(View) ];
}

TSharedRef<SWidget> SLimanBook::MakePeople(const FBookView& View)
{
	using namespace LimanBookLook;
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	const auto Row = [&List](const TSharedRef<SWidget>& Sign, const FText& Name, const FText& About)
	{
		List->AddSlot().AutoHeight().Padding(0.f, 6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ SNew(SBox).WidthOverride(46.f).HeightOverride(36.f).HAlign(HAlign_Center).VAlign(VAlign_Center) [ Sign ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f) [ Write(Name, 18, true) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(12.f, 2.f, 0.f, 0.f) [ Write(About, 15, false, LimanStyle::FadedInk) ]
		];
	};
	List->AddSlot().AutoHeight().Padding(12.f, 0.f, 0.f, 6.f) [ Write(LOCTEXT("Who", "Who is where"), 15, true, LimanStyle::RedInk) ];
	if (CatBrush.GetResourceObject())
	{
		Row(SNew(SBox).WidthOverride(38.f).HeightOverride(38.f) [ SNew(SImage).Image(&CatBrush) ], LOCTEXT("You", "You"), FText::GetEmpty());
	}
	bool bNeeded = false;
	const FBox2D Shown = GetBook()->GetMapWindow();
	const auto Matters = [&](const FMapPlace& Place) { return Place.bMarked || (!GetBook()->IsWholeMap() && Shown.IsInside(Place.At)); };
	for (const FMapPlace& Place : View.Places)
	{
		if (Place.Kind == FMapPlace::EKind::Giver)
		{
			Row(Place.bMarked ? NewsDot() : Dot(FLinearColor(0.75f, 0.32f, 0.05f), 20.f), Place.Name, Place.bMarked ? LOCTEXT("News", "has something to say") : FText::GetEmpty());
		}
		bNeeded |= Place.bMarked && Place.Kind != FMapPlace::EKind::Giver;
	}
	for (const FMapPlace& Place : View.Places)
	{
		if (Place.Kind == FMapPlace::EKind::Person && Matters(Place))
		{
			Row(Place.bMarked ? NeededDot(MoodColor(Place.Mood)) : Dot(MoodColor(Place.Mood), 20.f), Place.Name, DescribeMood(Place.Mood));
		}
	}
	const FBookMission* Followed = View.Missions.FindByPredicate([](const FBookMission& Mission) { return Mission.bFollowed; });
	if (Followed)
	{
		List->AddSlot().AutoHeight().Padding(12.f, 30.f, 0.f, 6.f) [ Write(LOCTEXT("Showing", "Your mission"), 15, true, LimanStyle::RedInk) ];
		List->AddSlot().AutoHeight().Padding(12.f, 0.f, 0.f, 0.f) [ Write(Followed->Title, 18, true) ];
		List->AddSlot().AutoHeight().Padding(12.f, 2.f, 0.f, 4.f) [ Write(FText::Format(INVTEXT("{0}  {1}"), Followed->Step, Followed->Progress), 16) ];
		if (bNeeded)
		{
			Row(Dot(LimanStyle::Gold, 24.f, LimanStyle::Mark()), FText::GetEmpty(), LOCTEXT("Gold", "Gold shows where to go."));
		}
	}
	return List;
}

FReply SLimanBook::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	FLimanBook* Book = GetBook();
	if (!Book)
	{
		return FReply::Unhandled();
	}
	const FKey Key = Event.GetKey();
	const EMenuInput Input = Key == EKeys::Gamepad_LeftShoulder ? EMenuInput::Left : Key == EKeys::Gamepad_RightShoulder ? EMenuInput::Right : FLimanMenu::FromKey(Key);
	const bool bMissions = Key == EKeys::Q || Key == EKeys::Gamepad_Special_Left;
	const bool bMap = Key == EKeys::M || (Key == EKeys::Gamepad_DPad_Up && Book->GetPage() == EBookPage::Map); // On the other page it moves up the list.
	if (!bMissions && !bMap && Input == EMenuInput::None)
	{
		return FReply::Unhandled();
	}
	if (!Event.IsRepeat() || Input == EMenuInput::Up || Input == EMenuInput::Down) // The key that opened the book is often still down.
	{
		if (bMissions || bMap)
		{
			if (!Event.IsRepeat())
			{
				Book->Press(bMissions ? EBookPage::Missions : EBookPage::Map);
			}
		}
		else
		{
			Book->Handle(Input);
		}
	}
	return FReply::Handled();
}

FReply SLimanBook::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	FLimanBook* Book = GetBook();
	if (!Book || Book->GetPage() != EBookPage::Map)
	{
		return FReply::Unhandled();
	}
	Book->ShowWholeMap(Event.GetWheelDelta() < 0.f);
	return FReply::Handled();
}

FReply SLimanBook::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled().SetUserFocus(AsShared()); // A click beside everything must not take the keys away.
}

#undef LOCTEXT_NAMESPACE
