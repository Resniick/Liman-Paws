#pragma once

#include "CoreMinimal.h"
#include "Styling/CoreStyle.h"

struct FSlateBrush;

/** The look of everything on screen: warm cream on deep sea blue, with terracotta for what matters. */
namespace LimanStyle
{
	inline const FLinearColor Cream(0.93f, 0.86f, 0.72f);
	inline const FLinearColor Faded(0.93f, 0.86f, 0.72f, 0.7f);
	inline const FLinearColor Sea(0.008f, 0.035f, 0.06f, 0.78f);
	inline const FLinearColor DeepSea(0.008f, 0.035f, 0.06f, 0.95f);
	inline const FLinearColor Turquoise(0.03f, 0.45f, 0.45f);
	inline const FLinearColor Terracotta(0.75f, 0.17f, 0.06f);
	inline const FLinearColor Gold(0.85f, 0.5f, 0.08f);

	// The book: ink on old paper.
	inline const FLinearColor Ink(0.022f, 0.03f, 0.045f);
	inline const FLinearColor FadedInk(0.022f, 0.03f, 0.045f, 0.68f);
	inline const FLinearColor RedInk(0.42f, 0.07f, 0.025f);

	inline FSlateFontInfo Font(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
	}

	/** Rounded, for text to sit on. */
	const FSlateBrush* Panel();

	/** The same, darker, for longer texts. */
	const FSlateBrush* Paper();

	/** A single key or gamepad button. */
	const FSlateBrush* KeyCap();

	/** Behind the selected line of a menu. */
	const FSlateBrush* Chosen();

	/** A plain round shape to tint. */
	const FSlateBrush* Pad();

	/** A round golden mark over someone who has a mission. */
	const FSlateBrush* Mark();

	/** The line one reads about, on paper. */
	const FSlateBrush* Marked();

	/** A small round spot to tint, with an inked edge. */
	const FSlateBrush* Spot();

	const struct FProgressBarStyle* Bar();
}
