#include "UI/SLimanTalk.h"

#include "Core/LimanPlayerController.h"
#include "UI/LimanStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Talk"

void SLimanTalk::Construct(const FArguments& Arguments)
{
	Player = Arguments._Player;
	SetVisibility(TAttribute<EVisibility>::CreateLambda([this]
	{
		const FConversation* Talk = GetTalk();
		return Talk && Talk->IsOpen() ? EVisibility::Visible : EVisibility::Collapsed;
	}));
	ChildSlot
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Bottom)
	.Padding(TAttribute<FMargin>::CreateLambda([this]
	{
		// A story without anyone telling it stands in the sky, over the picture of the harbor.
		const FConversation* Talk = GetTalk();
		return FMargin(0.f, 0.f, 0.f, Talk && Talk->GetWho().IsEmpty() ? 640.f : 64.f);
	}))
	[
		SNew(SBox)
		.WidthOverride(980.f)
		[
			SNew(SBorder)
			.BorderImage(LimanStyle::Paper())
			.Padding(FMargin(40.f, 26.f, 40.f, 24.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
				[
					SNew(STextBlock)
					.Font(LimanStyle::Font(19, true))
					.ColorAndOpacity(LimanStyle::Gold)
					.Text_Lambda([this] { const FConversation* Talk = GetTalk(); return Talk ? Talk->GetWho() : FText(); })
					.Visibility_Lambda([this] { const FConversation* Talk = GetTalk(); return Talk && !Talk->GetWho().IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox)
					.MinDesiredHeight(68.f) // Two lines, so the panel does not jump from page to page.
					[
						SNew(STextBlock)
						.Font(LimanStyle::Font(21))
						.ColorAndOpacity(LimanStyle::Cream)
						.AutoWrapText(true)
						.LineHeightPercentage(1.15f)
						.Text_Lambda([this] { const FConversation* Talk = GetTalk(); return Talk ? Talk->GetLine() : FText(); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 14.f, 0.f, 0.f)
				[
					SAssignNew(Answers, SHorizontalBox)
				]
			]
		]
	];
	if (FConversation* Talk = GetTalk())
	{
		Talk->OnChanged.AddSP(this, &SLimanTalk::Rebuild);
	}
	Rebuild();
}

FConversation* SLimanTalk::GetTalk() const
{
	return Player.IsValid() ? &Player->GetConversation() : nullptr;
}

void SLimanTalk::Rebuild()
{
	Answers->ClearChildren();
	const FConversation* Talk = GetTalk();
	if (!Talk || !Talk->IsOpen())
	{
		return;
	}
	const TArray<FText> Choices = Talk->GetChoices();
	for (int32 Index = 0; Index < Choices.Num(); ++Index)
	{
		Answers->AddSlot().AutoWidth().Padding(12.f, 0.f, 0.f, 0.f) [ MakeChoice(Index, Choices[Index]) ];
	}
	if (Choices.IsEmpty())
	{
		Answers->AddSlot().AutoWidth() [ MakeChoice(INDEX_NONE, LOCTEXT("GoOn", "Go on")) ];
	}
}

TSharedRef<SWidget> SLimanTalk::MakeChoice(int32 Index, const FText& Label)
{
	const TSharedRef<SBorder> Border = SNew(SBorder)
		.BorderImage_Lambda([this, Index]
		{
			const FConversation* Talk = GetTalk();
			return Index == INDEX_NONE || (Talk && Talk->GetSelected() == Index) ? LimanStyle::Chosen() : LimanStyle::Panel();
		})
		.Padding(FMargin(22.f, 8.f))
		.OnMouseButtonDown_Lambda([this, Index](const FGeometry&, const FPointerEvent&)
		{
			if (FConversation* Talk = GetTalk())
			{
				Talk->Select(Index);
				Talk->Handle(EMenuInput::Choose);
			}
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text(Label).Font(LimanStyle::Font(17, true)).ColorAndOpacity(LimanStyle::Cream)
		];
	Border->SetOnMouseEnter(FNoReplyPointerEventHandler::CreateLambda([this, Index](const FGeometry&, const FPointerEvent&)
	{
		if (FConversation* Talk = GetTalk())
		{
			Talk->Select(Index);
		}
	}));
	return Border;
}

FReply SLimanTalk::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// The button that starts a conversation also goes on with it.
	const FKey Key = Event.GetKey();
	const EMenuInput Input = Key == EKeys::T || Key == EKeys::Gamepad_LeftShoulder ? EMenuInput::Choose : FLimanMenu::FromKey(Key);
	FConversation* Talk = GetTalk();
	if (!Talk || Input == EMenuInput::None)
	{
		return FReply::Unhandled();
	}
	if (!Event.IsRepeat()) // Holding the button must not rush through a whole conversation.
	{
		Talk->Handle(Input);
	}
	return FReply::Handled();
}

FReply SLimanTalk::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	FConversation* Talk = GetTalk();
	if (Talk && Talk->GetChoices().IsEmpty())
	{
		Talk->Handle(EMenuInput::Choose); // A click anywhere goes on. An answer has to be clicked on.
	}
	const bool bOpen = Talk && Talk->IsOpen();
	return bOpen ? FReply::Handled().SetUserFocus(AsShared()) : FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
