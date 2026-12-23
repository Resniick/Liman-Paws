#pragma once

#include "CoreMinimal.h"
#include "UI/HudView.h"
#include "Widgets/SCompoundWidget.h"

class APlayerController;

/** Draws a FHudView: mission top left, stamina and trinkets bottom left, hint bottom middle, meter over a person. */
class SLimanHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLimanHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Player)
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments);

	/** Congratulates the player for a few seconds. */
	void ShowMissionComplete();

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;

private:
	TSharedRef<SWidget> MakeMission();
	TSharedRef<SWidget> MakeHint();
	TSharedRef<SWidget> MakeBody();
	TSharedRef<SWidget> MakeMeter();
	TSharedRef<SWidget> MakeBanner();

	FText GetMoodText() const;
	FSlateColor GetMoodColor() const;

	TWeakObjectPtr<APlayerController> Player;
	FHudView View;
	FText KeyText;
	FText FinishedTitle;
	FText LastTitle;
	FVector2D MeterAt = FVector2D::ZeroVector;
	bool bMeterVisible = false;
	float BannerLeft = 0.f; // seconds
};
