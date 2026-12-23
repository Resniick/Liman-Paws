#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ALimanPlayerController;
class FConversation;
class SHorizontalBox;

/** Draws what someone says at the bottom of the screen, with the answers under it. */
class SLimanTalk : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLimanTalk) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ALimanPlayerController>, Player)
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override { return OnMouseButtonDown(Geometry, Event); }

private:
	/** Null once the level is closing. */
	FConversation* GetTalk() const;

	void Rebuild();
	TSharedRef<SWidget> MakeChoice(int32 Index, const FText& Label);

	TWeakObjectPtr<ALimanPlayerController> Player;
	TSharedPtr<SHorizontalBox> Answers;
};
