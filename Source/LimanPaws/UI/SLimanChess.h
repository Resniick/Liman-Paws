#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AChessTable;
class ALimanPlayerController;

/** Over the chess board: whose turn it is and how to play. Takes the keys and the mouse, and passes them to the table. */
class SLimanChess : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLimanChess) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ALimanPlayerController>, Player)
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override { return OnMouseButtonDown(Geometry, Event); }

private:
	/** Null unless the cat is playing. */
	AChessTable* GetTable() const;

	/** Points the table at the square under the mouse, and takes a held piece there. Returns false beside the board. */
	bool PointAtMouse(const FGeometry& Geometry, const FPointerEvent& Event) const;

	TWeakObjectPtr<ALimanPlayerController> Player;
};
