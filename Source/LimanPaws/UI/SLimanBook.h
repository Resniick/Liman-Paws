#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UI/LimanBook.h"
#include "Widgets/SCompoundWidget.h"

class ALimanGameMode;
class ALimanPlayerController;
class SBox;

/** Draws the book: missions on one page, the map on the other. Passes keys and clicks on to it. */
class SLimanBook : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLimanBook) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ALimanPlayerController>, Player)
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override { return OnMouseButtonDown(Geometry, Event); }

private:
	/** Null once the level is closing. */
	FLimanBook* GetBook() const;

	void Rebuild();
	TSharedRef<SWidget> MakeTab(EBookPage Page, const FText& Key, const FText& Name);
	TSharedRef<SWidget> MakeMissions(const FBookView& View);
	TSharedRef<SWidget> MakeMissionLine(int32 Index, const FBookMission& Mission);
	TSharedRef<SWidget> MakeMissionText(const FBookMission& Mission);
	TSharedRef<SWidget> MakeMap(const FBookView& View, const ALimanGameMode& Mode);
	/** Who is on the part of the map that is shown. On the whole of it, only those who matter now. */
	TSharedRef<SWidget> MakePeople(const FBookView& View);

	/** Something to click on, that then calls What. */
	TSharedRef<SWidget> MakeButton(const FSlateBrush* Look, const FMargin& Padding, TFunction<void(FLimanBook&)> What, const TSharedRef<SWidget>& Content);

	TWeakObjectPtr<ALimanPlayerController> Player;
	TSharedPtr<SBox> Paper;
	FSlateBrush PaperBrush;
	FSlateBrush MapBrush;
	FSlateBrush CatBrush;
};
