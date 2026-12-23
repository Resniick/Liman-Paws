#include "UI/LimanStyle.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/SlateTypes.h"

const FSlateBrush* LimanStyle::Panel()
{
	static const FSlateRoundedBoxBrush Brush(Sea, 10.f);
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

const FProgressBarStyle* LimanStyle::Bar()
{
	static const FProgressBarStyle Style = FProgressBarStyle()
		.SetBackgroundImage(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, 0.5f), 4.f))
		.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));
	return &Style;
}
