#include "UI/SLimanChess.h"

#include "Chess/ChessTable.h"
#include "Core/LimanPlayerController.h"
#include "UI/LimanMenu.h"
#include "UI/LimanStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "ChessScreen"

void SLimanChess::Construct(const FArguments& Arguments)
{
	Player = Arguments._Player;
	SetVisibility(TAttribute<EVisibility>::CreateLambda([this] { return GetTable() ? EVisibility::Visible : EVisibility::Collapsed; }));
	ChildSlot
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Top)
	.Padding(FMargin(0.f, 28.f))
	[
		SNew(SBorder)
		.BorderImage(LimanStyle::Panel())
		.Padding(FMargin(30.f, 12.f))
		.Visibility(EVisibility::HitTestInvisible)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Font(LimanStyle::Font(20, true))
				.ColorAndOpacity(LimanStyle::Cream)
				.Text_Lambda([this] { const AChessTable* Table = GetTable(); return Table ? Table->GetStatus() : FText(); })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Font(LimanStyle::Font(13))
				.ColorAndOpacity(LimanStyle::Faded)
				.Text(LOCTEXT("How", "Drag or click, or move with WASD and press Space   ·   N new game   ·   Esc get up"))
			]
		]
	];
}

AChessTable* SLimanChess::GetTable() const
{
	return Player.IsValid() ? Player->GetChess() : nullptr;
}

bool SLimanChess::PointAtMouse(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	// From the event, because while the button is held the viewport no longer hears where the mouse is.
	AChessTable* Table = GetTable();
	const FVector2D Pixel = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) * Geometry.Scale;
	FVector From, Way;
	if (!Table || !Player->DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, From, Way))
	{
		return false;
	}
	const int32 Square = Table->SquareHit(From, Way);
	Table->Point(Square);
	const FVector Top = Table->GetSquarePlace(0);
	if (Way.Z < -UE_KINDA_SMALL_NUMBER)
	{
		Table->Drag(From + Way * ((Top.Z - From.Z) / Way.Z));
	}
	return Square != INDEX_NONE;
}

FReply SLimanChess::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	AChessTable* Table = GetTable();
	if (!Table)
	{
		return FReply::Unhandled();
	}
	const FKey Key = Event.GetKey();
	if (Key == EKeys::N || Key == EKeys::Gamepad_FaceButton_Top)
	{
		if (!Event.IsRepeat())
		{
			Table->NewGame();
		}
		return FReply::Handled();
	}
	const EMenuInput Input = Key == EKeys::T || Key == EKeys::Gamepad_LeftShoulder ? EMenuInput::Back : FLimanMenu::FromKey(Key);
	if (Input == EMenuInput::None)
	{
		return FReply::Unhandled();
	}
	if (!Event.IsRepeat() || (Input != EMenuInput::Choose && Input != EMenuInput::Back))
	{
		Table->Handle(Input);
	}
	return FReply::Handled();
}

FReply SLimanChess::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	PointAtMouse(Geometry, Event);
	return FReply::Handled();
}

FReply SLimanChess::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	AChessTable* Table = GetTable();
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !Table)
	{
		return FReply::Handled();
	}
	if (PointAtMouse(Geometry, Event))
	{
		Table->Press();
	}
	return FReply::Handled().SetUserFocus(AsShared()).CaptureMouse(AsShared());
}

FReply SLimanChess::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	AChessTable* Table = GetTable();
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton && Table)
	{
		if (!PointAtMouse(Geometry, Event))
		{
			Table->Point(Table->GetChosen()); // Let go beside the board, it goes back where it was.
		}
		Table->Release();
	}
	return FReply::Handled().ReleaseMouseCapture();
}

void SLimanChess::OnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	if (AChessTable* Table = GetTable())
	{
		Table->Point(Table->GetChosen());
		Table->Release();
	}
}

#undef LOCTEXT_NAMESPACE
