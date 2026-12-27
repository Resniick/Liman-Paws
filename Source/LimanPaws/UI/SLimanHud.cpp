#include "UI/SLimanHud.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatControls.h"
#include "Core/LimanPlayerController.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MissionGiver.h"
#include "NPC/MoodTrustComponent.h"
#include "UI/LimanStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Hud"

namespace
{
	constexpr float EdgeMargin = 36.f;
	constexpr float BannerSeconds = 7.f;
	constexpr float HeadHeight = 105.f; // cm above the middle of a person

	EVisibility ShowIf(bool bShow) { return bShow ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }

	TSharedRef<STextBlock> Text(const TAttribute<FText>& What, int32 Size, bool bBold = false, const FLinearColor& Color = LimanStyle::Cream)
	{
		return SNew(STextBlock).Text(What).Font(LimanStyle::Font(Size, bBold)).ColorAndOpacity(Color);
	}
}

void SLimanHud::Construct(const FArguments& Arguments)
{
	Player = Arguments._Player;
	SetVisibility(TAttribute<EVisibility>::CreateLambda([this]
	{
		ALimanPlayerController* Ours = Cast<ALimanPlayerController>(Player.Get());
		return ShowIf(!Ours || (!Ours->IsMenuOpen() && !Ours->GetConversation().IsOpen() && !Ours->GetBook().IsOpen()));
	}));
	SetCanTick(true);
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot() [ MakeMark() ]
		+ SOverlay::Slot() [ MakeMeter() ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(EdgeMargin) [ MakeMission() ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(EdgeMargin) [ MakeBody() ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(EdgeMargin, 0.f, EdgeMargin, 90.f) [ MakeHint() ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 140.f, 0.f, 0.f) [ MakeBanner() ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, EdgeMargin, 0.f, 0.f) [ MakeStandoff() ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, EdgeMargin) [ MakeMoves() ]
	];
}

TSharedRef<SWidget> SLimanHud::MakeMission()
{
	const TSharedRef<SWidget> Mission = SNew(SBorder)
		.BorderImage(LimanStyle::Panel())
		.Padding(FMargin(20.f, 14.f))
		.Visibility_Lambda([this] { return ShowIf(!View.MissionTitle.IsEmpty()); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight() [ Text(TAttribute<FText>::CreateLambda([this] { return View.MissionTitle; }), 18, true) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth() [ Text(TAttribute<FText>::CreateLambda([this] { return View.MissionStep; }), 14, false, LimanStyle::Faded) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(14.f, 0.f, 0.f, 0.f) [ Text(TAttribute<FText>::CreateLambda([this] { return View.MissionProgress; }), 14, true, LimanStyle::Gold) ]
			]
		];

	// The way to the book, for those who do not read the list of controls.
	const auto Key = [this](const TCHAR* Keyboard, const FText& Gamepad, const FText& Page)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBorder).BorderImage(LimanStyle::KeyCap()).Padding(FMargin(8.f, 2.f))
				[ Text(TAttribute<FText>::CreateLambda([this, Keyboard = FText::AsCultureInvariant(Keyboard), Gamepad] { return bGamepad ? Gamepad : Keyboard; }), 12, true, LimanStyle::DeepSea) ]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 20.f, 0.f)
			[
				SNew(STextBlock).Text(Page).Font(LimanStyle::Font(13, true)).ColorAndOpacity(LimanStyle::Cream).ShadowOffset(FVector2D(1.f, 1.f)).ShadowColorAndOpacity(LimanStyle::DeepSea)
			];
	};
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left) [ Mission ]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 10.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			.Visibility_Lambda([this] { return ShowIf(View.Rival.IsEmpty()); })
			+ SHorizontalBox::Slot().AutoWidth() [ Key(TEXT("Q"), LOCTEXT("View", "View"), LOCTEXT("Missions", "Missions")) ]
			+ SHorizontalBox::Slot().AutoWidth() [ Key(TEXT("M"), LOCTEXT("DPadUp", "D-pad up"), LOCTEXT("Map", "Map")) ]
		];
}

TSharedRef<SWidget> SLimanHud::MakeBody()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 0.f, 0.f, 10.f)
		[
			SNew(SBorder)
			.BorderImage(LimanStyle::Panel())
			.Padding(FMargin(14.f, 8.f))
			.Visibility_Lambda([this] { return ShowIf(View.Trinkets > 0); })
			[ Text(TAttribute<FText>::CreateLambda([this] { return FText::Format(LOCTEXT("Trinkets", "{0}|plural(one=1 trinket,other={0} trinkets)"), View.Trinkets); }), 14, true) ]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
		[
			SNew(SBox)
			.WidthOverride(240.f)
			.HeightOverride(12.f)
			.Visibility_Lambda([this] { return ShowIf(View.Stamina < 0.995f); })
			[
				SNew(SProgressBar)
				.Style(LimanStyle::Bar())
				.Percent_Lambda([this] { return TOptional<float>(View.Stamina); })
				.FillColorAndOpacity_Lambda([this] { return FSlateColor(View.Stamina < 0.2f ? LimanStyle::Terracotta : LimanStyle::Turquoise); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SBox)
			.WidthOverride(240.f)
			.HeightOverride(12.f)
			.Visibility_Lambda([this] { return ShowIf(View.Breath < 0.995f); })
			[
				SNew(SProgressBar)
				.Style(LimanStyle::Bar())
				.Percent_Lambda([this] { return TOptional<float>(View.Breath); })
				.FillColorAndOpacity_Lambda([this] { return FSlateColor(View.Breath < 0.25f ? LimanStyle::Terracotta : LimanStyle::Cream); })
			]
		];
}

TSharedRef<SWidget> SLimanHud::MakeHint()
{
	return SNew(SBorder)
		.BorderImage(LimanStyle::Panel())
		.Padding(FMargin(16.f, 10.f))
		.Visibility_Lambda([this] { return ShowIf(!View.Hint.IsEmpty()); })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			.Padding(TAttribute<FMargin>::CreateLambda([this] { return FMargin(0.f, 0.f, View.HintAction ? 10.f : 0.f, 0.f); }))
			[
				SNew(SBorder)
				.BorderImage(LimanStyle::KeyCap())
				.Padding(FMargin(11.f, 4.f))
				.Visibility_Lambda([this] { return ShowIf(View.HintAction != nullptr); })
				[ Text(TAttribute<FText>::CreateLambda([this] { return KeyText; }), 15, true, LimanStyle::DeepSea) ]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text_Lambda([this] { return View.Hint; }).ColorAndOpacity(LimanStyle::Cream)
				.Font_Lambda([this] { return View.Rival.IsEmpty() ? LimanStyle::Font(15) : LimanStyle::Font(24, true); })
			]
		];
}

TSharedRef<SWidget> SLimanHud::MakeStandoff()
{
	const auto Nerve = [this](const TAttribute<FText>& Who, float FHudView::* Left, const FLinearColor& Color)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center) [ Text(Who, 14, true) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(180.f).HeightOverride(12.f)
				[
					SNew(SProgressBar).Style(LimanStyle::Bar()).FillColorAndOpacity(Color)
					.Percent_Lambda([this, Left] { return TOptional<float>(View.*Left); })
				]
			];
	};
	return SNew(SBorder)
		.BorderImage(LimanStyle::Panel())
		.Padding(FMargin(20.f, 10.f))
		.Visibility_Lambda([this] { return ShowIf(!View.Rival.IsEmpty()); })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth() [ Nerve(LOCTEXT("Yours", "Your nerve"), &FHudView::MyNerve, LimanStyle::Turquoise) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(30.f, 0.f, 0.f, 0.f) [ Nerve(TAttribute<FText>::CreateLambda([this] { return View.Rival; }), &FHudView::HisNerve, LimanStyle::Terracotta) ]
		];
}

TSharedRef<SWidget> SLimanHud::MakeMoves()
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	const auto Move = [this, &Row](TObjectPtr<UInputAction> UCatControls::* Action, const FText& Does)
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f)
		[
			SNew(SBorder).BorderImage(LimanStyle::Panel()).Padding(FMargin(12.f, 8.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBorder).BorderImage(LimanStyle::KeyCap()).Padding(FMargin(10.f, 4.f))
					[
						Text(TAttribute<FText>::CreateLambda([this, Action]
						{
							const APlayerController* Controller = Player.Get();
							const ACatCharacter* Cat = Controller ? Cast<ACatCharacter>(Controller->GetPawn()) : nullptr;
							return Cat ? Cat->GetControls().GetKeyText(Cat->GetControls().*Action, bGamepad) : FText::GetEmpty();
						}), 15, true, LimanStyle::DeepSea)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f) [ Text(Does, 15, true) ]
			]
		];
	};
	Move(&UCatControls::Swipe, LOCTEXT("MoveSwipe", "Swipe"));
	Move(&UCatControls::Arch, LOCTEXT("MoveBlock", "Block (hold)"));
	Move(&UCatControls::Jump, LOCTEXT("MoveDodge", "Jump back"));
	Move(&UCatControls::Interact, LOCTEXT("MoveLeave", "Walk away"));
	Row->SetVisibility(TAttribute<EVisibility>::CreateLambda([this] { return ShowIf(!View.Rival.IsEmpty()); }));
	return Row;
}

TSharedRef<SWidget> SLimanHud::MakeMeter()
{
	return SNew(SConstraintCanvas)
		+ SConstraintCanvas::Slot()
		.AutoSize(true)
		.Alignment(FVector2D(0.5f, 1.f))
		.Offset(TAttribute<FMargin>::CreateLambda([this] { return FMargin(float(MeterAt.X), float(MeterAt.Y), 0.f, 0.f); }))
		[
			SNew(SBorder)
			.BorderImage(LimanStyle::Panel())
			.Padding(FMargin(12.f, 7.f))
			.Visibility_Lambda([this] { return ShowIf(bMeterVisible); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth() [ Text(TAttribute<FText>::CreateLambda([this] { return View.Person.IsValid() ? View.Person->DisplayName : FText::GetEmpty(); }), 13, true) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Font(LimanStyle::Font(13))
						.Text_Lambda([this] { return GetMoodText(); })
						.ColorAndOpacity_Lambda([this] { return GetMoodColor(); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 5.f, 0.f, 1.f)
				[
					SNew(SBox)
					.WidthOverride(150.f)
					.HeightOverride(9.f)
					.Visibility_Lambda([this] { return ShowIf(View.Affection > 0.f); })
					[
						SNew(SProgressBar)
						.Style(LimanStyle::Bar())
						.Percent_Lambda([this] { return TOptional<float>(View.Affection); })
						.FillColorAndOpacity(LimanStyle::Terracotta)
					]
				]
			]
		];
}

TSharedRef<SWidget> SLimanHud::MakeBanner()
{
	return SNew(SBorder)
		.BorderImage(LimanStyle::Panel())
		.Padding(FMargin(48.f, 24.f))
		.Visibility_Lambda([this] { return ShowIf(BannerLeft > 0.f); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center) [ Text(LOCTEXT("Complete", "Mission complete"), 16, false, LimanStyle::Gold) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f) [ Text(TAttribute<FText>::CreateLambda([this] { return FinishedTitle; }), 30, true) ]
		];
}

TSharedRef<SWidget> SLimanHud::MakeMark()
{
	return SNew(SConstraintCanvas)
		+ SConstraintCanvas::Slot()
		.AutoSize(true)
		.Alignment(FVector2D(0.5f, 1.f))
		.Offset(TAttribute<FMargin>::CreateLambda([this] { return FMargin(float(MarkAt.X), float(MarkAt.Y), 0.f, 0.f); }))
		[
			SNew(SVerticalBox)
			.Visibility_Lambda([this] { return ShowIf(View.Giver.IsValid()); })
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(LimanStyle::Mark())
				.Padding(FMargin(15.f, 3.f, 15.f, 5.f))
				[ Text(INVTEXT("!"), 24, true, LimanStyle::DeepSea) ]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 0.f)
			[
				SNew(SBorder)
				.BorderImage(LimanStyle::Panel())
				.Padding(FMargin(10.f, 3.f))
				[ Text(TAttribute<FText>::CreateLambda([this] { return MarkText; }), 13, true) ]
			]
		];
}

void SLimanHud::UpdateMark(const APlayerController& Controller, const FGeometry& Geometry)
{
	const AActor* Giver = View.Giver.Get();
	if (!Giver || !Controller.PlayerCameraManager)
	{
		return;
	}
	constexpr float OverHead = 34.f; // cm above his middle
	const FVector Head = Giver->GetActorLocation() + FVector(0.f, 0.f, OverHead);
	const FTransform Eye(Controller.PlayerCameraManager->GetCameraRotation(), Controller.PlayerCameraManager->GetCameraLocation());
	const FVector Seen = Eye.InverseTransformPosition(Head);
	FVector2D Pixels = FVector2D::ZeroVector;
	const bool bInFront = Seen.X > 0.f && Controller.ProjectWorldLocationToScreen(Head, Pixels, true);
	MarkAt = PlaceMark(Pixels / Geometry.Scale, bInFront, Seen.Y > 0.f, Geometry.GetLocalSize());
	const int32 Meters = FMath::RoundToInt(FVector::Dist(Head, Controller.GetPawn()->GetActorLocation()) / 100.f);
	MarkText = Meters > 5 ? FText::Format(LOCTEXT("Away", "{0}, {1} m"), View.GiverName, Meters) : View.GiverName;
}

void SLimanHud::ShowMissionComplete(const FText& Title)
{
	FinishedTitle = Title;
	BannerLeft = BannerSeconds;
}

void SLimanHud::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	BannerLeft = FMath::Max(BannerLeft - DeltaTime, 0.f);
	bMeterVisible = false;

	const APlayerController* Controller = Player.Get();
	const ACatCharacter* Cat = Controller ? Cast<ACatCharacter>(Controller->GetPawn()) : nullptr;
	if (!Cat)
	{
		View = FHudView();
		return;
	}
	View = ReadHud(*Cat);
	UpdateMark(*Controller, Geometry);

	const UInputDeviceSubsystem* Devices = UInputDeviceSubsystem::Get();
	bGamepad = Devices && Controller->GetLocalPlayer()
		&& Devices->GetMostRecentlyUsedHardwareDevice(Controller->GetLocalPlayer()->GetPlatformUserId()).PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad;
	KeyText = Cat->GetControls().GetKeyText(View.HintAction, bGamepad);

	if (const AHumanCharacter* Person = View.Person.Get())
	{
		FVector2D Pixels;
		const FVector2D Screen = Geometry.GetLocalSize();
		const FVector Head = Person->GetActorLocation() + FVector(0.f, 0.f, Person->IsPetting() ? 40.f : HeadHeight);
		if (Controller->ProjectWorldLocationToScreen(Head, Pixels, true))
		{
			bMeterVisible = true;
			MeterAt = PlaceMeter(Pixels / Geometry.Scale, Screen); // From pixels to widget units, which grow with the screen.
		}
		else if (View.Affection > 0.f)
		{
			bMeterVisible = true; // They are behind the camera. Keep showing how it goes.
			MeterAt = PlaceMeter(FVector2D(Screen.X / 2.f, 0.f), Screen);
		}
	}
}

FText SLimanHud::GetMoodText() const
{
	const AHumanCharacter* Person = View.Person.Get();
	return DescribeMood(Person ? Person->GetMoodTrust()->GetMood() : EHumanMood::Neutral);
}

FSlateColor SLimanHud::GetMoodColor() const
{
	const AHumanCharacter* Person = View.Person.Get();
	switch (Person ? Person->GetMoodTrust()->GetMood() : EHumanMood::Neutral)
	{
	case EHumanMood::Curious:
	case EHumanMood::Charmed: return LimanStyle::Gold;
	case EHumanMood::Annoyed:
	case EHumanMood::Wary: return FLinearColor(1.f, 0.35f, 0.2f);
	default: return LimanStyle::Faded;
	}
}

#undef LOCTEXT_NAMESPACE
