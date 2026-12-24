#include "UI/SLimanMenu.h"

#include "Core/LimanPlayerController.h"
#include "GeneralProjectSettings.h"
#include "Rendering/DrawElements.h"
#include "UI/LimanMenu.h"
#include "UI/LimanStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Menu"

namespace
{
	constexpr float LineWidth = 520.f;
	constexpr float LeftMargin = 110.f;
}

void SLimanMenu::Construct(const FArguments& Arguments)
{
	Player = Arguments._Player;
	SetVisibility(TAttribute<EVisibility>::CreateLambda([this]
	{
		const FLimanMenu* Menu = GetMenu();
		return Menu && Menu->IsOpen() ? EVisibility::Visible : EVisibility::Collapsed;
	}));
	ChildSlot
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Center)
	.Padding(LeftMargin, 0.f, 0.f, 0.f)
	[
		SAssignNew(Column, SVerticalBox)
	];
	if (FLimanMenu* Menu = GetMenu())
	{
		Menu->OnChanged.AddSP(this, &SLimanMenu::Rebuild);
	}
	Rebuild();
}

FLimanMenu* SLimanMenu::GetMenu() const
{
	return Player.IsValid() ? &Player->GetMenu() : nullptr;
}

bool SLimanMenu::IsSelected(int32 Index) const
{
	const FLimanMenu* Menu = GetMenu();
	return Menu && Menu->GetSelected() == Index;
}

void SLimanMenu::Rebuild()
{
	Column->ClearChildren();
	const FLimanMenu* Menu = GetMenu();
	if (!Menu || !Menu->IsOpen())
	{
		return;
	}
	Column->AddSlot().AutoHeight().Padding(18.f, 0.f, 0.f, 30.f)
	[
		Menu->GetPage() == EMenuPage::Title ? MakeTitle()
			: StaticCastSharedRef<SWidget>(SNew(STextBlock).Text(Menu->GetHeading()).Font(LimanStyle::Font(34, true)).ColorAndOpacity(LimanStyle::Cream))
	];
	for (int32 Index = 0; Index < Menu->GetLines().Num(); ++Index)
	{
		Column->AddSlot().AutoHeight().Padding(0.f, 2.f) [ MakeLine(Index, Menu->GetLines()[Index]) ];
	}
}

TSharedRef<SWidget> SLimanMenu::MakeTitle() const
{
	// A paw print: one big pad and four toes.
	struct FPad { float X, Y, Width, Height; };
	const FPad Pads[] = { { 22.f, 40.f, 44.f, 36.f }, { 2.f, 26.f, 18.f, 24.f }, { 22.f, 6.f, 19.f, 27.f }, { 47.f, 6.f, 19.f, 27.f }, { 68.f, 26.f, 18.f, 24.f } };
	const TSharedRef<SConstraintCanvas> Paw = SNew(SConstraintCanvas);
	for (const FPad& Pad : Pads)
	{
		Paw->AddSlot().Offset(FMargin(Pad.X, Pad.Y, Pad.Width, Pad.Height)).Alignment(FVector2D::ZeroVector)
		[
			SNew(SImage).Image(LimanStyle::Pad()).ColorAndOpacity(LimanStyle::Terracotta)
		];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight() [ SNew(SBox).WidthOverride(88.f).HeightOverride(84.f) [ Paw ] ]
		+ SVerticalBox::Slot().AutoHeight() [ SNew(STextBlock).Text(LOCTEXT("Name", "Liman Paws")).Font(LimanStyle::Font(62, true)).ColorAndOpacity(LimanStyle::Cream) ]
		+ SVerticalBox::Slot().AutoHeight() [ SNew(STextBlock).Text(LOCTEXT("Subtitle", "One stray cat and a whole harbor to charm")).Font(LimanStyle::Font(17)).ColorAndOpacity(LimanStyle::Faded) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(STextBlock).Text(FText::Format(LOCTEXT("Version", "Version {0}"), FText::AsCultureInvariant(GetDefault<UGeneralProjectSettings>()->ProjectVersion)))
				.Font(LimanStyle::Font(13)).ColorAndOpacity(LimanStyle::Faded)
		];
}

TSharedRef<SWidget> SLimanMenu::MakeLine(int32 Index, const FMenuLine& Line)
{
	const bool bReadOnly = !Line.CanSelect();
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Line.Label).Font(LimanStyle::Font(bReadOnly ? 16 : 21, !bReadOnly)).ColorAndOpacity(bReadOnly ? LimanStyle::Faded : LimanStyle::Cream)
		];
	if (Line.Adjust)
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center) [ MakeArrow(Index, -1) ];
	}
	if (Line.Value)
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).MinDesiredWidth(Line.Adjust ? 96.f : 0.f).HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text_Lambda([Value = Line.Value] { return Value(); }).Font(LimanStyle::Font(bReadOnly ? 16 : 19)).ColorAndOpacity(LimanStyle::Cream)
			]
		];
	}
	if (Line.Adjust)
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center) [ MakeArrow(Index, 1) ];
	}

	TSharedRef<SWidget> Content = Row;
	if (Line.Progress)
	{
		Content = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight() [ Row ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 14.f)
			[
				SNew(SBox).HeightOverride(12.f)
				[
					SNew(SProgressBar).Style(LimanStyle::Bar()).FillColorAndOpacity(LimanStyle::Gold)
						.Percent_Lambda([Progress = Line.Progress] { return TOptional<float>(Progress()); })
				]
			];
	}

	const TSharedRef<SBorder> Border = SNew(SBorder)
		.BorderImage_Lambda([this, Index, bReadOnly] { return !bReadOnly && IsSelected(Index) ? LimanStyle::Chosen() : FStyleDefaults::GetNoBrush(); })
		.Padding(FMargin(18.f, bReadOnly ? 4.f : 8.f))
		.OnMouseButtonDown_Lambda([this, Index, bReadOnly](const FGeometry&, const FPointerEvent&)
		{
			FLimanMenu* Menu = GetMenu();
			if (Menu && !bReadOnly)
			{
				Menu->Select(Index);
				Menu->Handle(EMenuInput::Choose);
			}
			return FReply::Handled().SetUserFocus(AsShared());
		})
		[ Content ];
	Border->SetOnMouseEnter(FNoReplyPointerEventHandler::CreateLambda([this, Index](const FGeometry&, const FPointerEvent&)
	{
		if (FLimanMenu* Menu = GetMenu())
		{
			Menu->Select(Index);
		}
	}));
	return SNew(SBox).WidthOverride(LineWidth) [ Border ];
}

TSharedRef<SWidget> SLimanMenu::MakeArrow(int32 Index, int32 Direction)
{
	const auto Click = [this, Index, Direction](const FGeometry&, const FPointerEvent&)
	{
		if (FLimanMenu* Menu = GetMenu())
		{
			Menu->Select(Index);
			Menu->Handle(Direction > 0 ? EMenuInput::Right : EMenuInput::Left);
		}
		return FReply::Handled().SetUserFocus(AsShared());
	};
	return SNew(SBorder)
		.BorderImage(FStyleDefaults::GetNoBrush())
		.Padding(FMargin(12.f, 0.f))
		.OnMouseButtonDown_Lambda(Click)
		.OnMouseDoubleClick_Lambda(Click) // Every second click of a fast row.
		[
			SNew(STextBlock).Text(Direction > 0 ? INVTEXT("\u203A") : INVTEXT("\u2039")).Font(LimanStyle::Font(24, true)).ColorAndOpacity(LimanStyle::Cream)
		];
}

FReply SLimanMenu::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const EMenuInput Input = FLimanMenu::FromKey(Event.GetKey());
	FLimanMenu* Menu = GetMenu();
	if (!Menu || Input == EMenuInput::None)
	{
		return FReply::Unhandled();
	}
	// Holding a direction keeps going, but holding the pause key must not close the pause again.
	if (!Event.IsRepeat() || (Input != EMenuInput::Choose && Input != EMenuInput::Back))
	{
		Menu->Handle(Input);
	}
	return FReply::Handled();
}

FReply SLimanMenu::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled().SetUserFocus(AsShared()); // A click beside the lines must not take the keys away.
}

int32 SLimanMenu::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out,
	int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	// Dark on the left where the text is, clear on the right where the harbor is.
	const FVector2f Size = Geometry.GetLocalSize();
	constexpr int32 Steps = 16; // Eased, as a straight fade shows where it ends.
	TArray<FSlateGradientStop> Stops;
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const float Across = float(Step) / Steps;
		Stops.Emplace(FVector2D(Size.X * Across, 0.f), LimanStyle::DeepSea.CopyWithNewOpacity(0.92f * (1.f - FMath::SmoothStep(0.1f, 0.85f, Across))));
	}
	FSlateDrawElement::MakeGradient(Out, Layer, Geometry.ToPaintGeometry(), Stops, Orient_Vertical);
	return SCompoundWidget::OnPaint(Args, Geometry, Culling, Out, Layer + 1, Style, bParentEnabled);
}

#undef LOCTEXT_NAMESPACE
