#pragma once

#include "CoreMinimal.h"
#include "UI/BookView.h"
#include "UI/LimanMenu.h"

enum class EBookPage : uint8
{
	None,
	Missions,
	Map
};

/** What the book asks the game for. */
struct FBookHost
{
	TFunction<FBookView()> Read;
	TFunction<bool(FGameplayTag)> Follow;
};

/** A book with two pages, missions and a map. Knows nothing about drawing; SLimanBook does that. */
class LIMANPAWS_API FLimanBook
{
public:
	void Setup(FBookHost InHost) { Host = MoveTemp(InHost); }

	/** The key of a page: opens the book there, turns to that page, or closes the book if it was already there. */
	void Press(EBookPage Which);

	void Close();

	bool IsOpen() const { return Page != EBookPage::None; }
	EBookPage GetPage() const { return Page; }
	const FBookView& GetView() const { return View; }

	/** The mission that is read about, an index into the view. */
	int32 GetSelected() const { return Selected; }
	void Select(int32 Mission);

	/** The part of the map's picture to show, where 0, 0 to 1, 1 is all of it: what is around the cat, or everything. */
	FBox2D GetMapWindow() const;
	bool IsWholeMap() const { return bWholeMap; }
	void ShowWholeMap(bool bWhole);

	void Handle(EMenuInput Input);

	/** The page, the selected mission, the followed one or the scale of the map changed. */
	FSimpleMulticastDelegate OnChanged;

private:
	void Show(EBookPage Which);

	FBookHost Host;
	FBookView View;
	EBookPage Page = EBookPage::None;
	int32 Selected = 0;
	bool bWholeMap = false;
};
