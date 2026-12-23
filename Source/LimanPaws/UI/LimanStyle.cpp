#include "UI/LimanStyle.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"

const FSlateBrush* LimanStyle::Panel()
{
	static const FSlateRoundedBoxBrush Brush(Sea, 10.f);
	return &Brush;
}

const FSlateBrush* LimanStyle::Paper()
{
	static const FSlateRoundedBoxBrush Brush(DeepSea.CopyWithNewOpacity(0.9f), 16.f);
	return &Brush;
}

const FSlateBrush* LimanStyle::KeyCap()
{
	static const FSlateRoundedBoxBrush Brush(Cream, 6.f);
	return &Brush;
}

const FSlateBrush* LimanStyle::Chosen()
{
	static const FSlateRoundedBoxBrush Brush(Terracotta, 8.f);
	return &Brush;
}

const FSlateBrush* LimanStyle::Pad()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 14.f);
	return &Brush;
}

const FSlateBrush* LimanStyle::Mark()
{
	static const FSlateRoundedBoxBrush Brush(Gold, 20.f, Cream, 2.f);
	return &Brush;
}

const FSlateBrush* LimanStyle::Marked()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor(0.42f, 0.25f, 0.09f, 0.35f), 8.f);
	return &Brush;
}

const FSlateBrush* LimanStyle::Spot()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 10.f, Ink, 2.f);
	return &Brush;
}

const FProgressBarStyle* LimanStyle::Bar()
{
	static const FProgressBarStyle Style = FProgressBarStyle()
		.SetBackgroundImage(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, 0.5f), 4.f))
		.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));
	return &Style;
}
