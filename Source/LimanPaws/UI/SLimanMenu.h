#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ALimanPlayerController;
class FLimanMenu;
class SVerticalBox;
struct FMenuLine;

/** Draws the menu and passes keys, buttons and clicks on to it. */
class SLimanMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLimanMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ALimanPlayerController>, Player)
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
	/** Null once the level is closing. */
	FLimanMenu* GetMenu() const;

	void Rebuild();
	TSharedRef<SWidget> MakeTitle() const;
	TSharedRef<SWidget> MakeLine(int32 Index, const FMenuLine& Line);
	TSharedRef<SWidget> MakeArrow(int32 Index, int32 Direction);
	bool IsSelected(int32 Index) const;

	TWeakObjectPtr<ALimanPlayerController> Player;
	TSharedPtr<SVerticalBox> Column;
};
