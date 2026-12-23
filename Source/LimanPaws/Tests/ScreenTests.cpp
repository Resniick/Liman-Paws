#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AssetCompilingManager.h"
#include "Cat/CatCharacter.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanPlayerController.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Engine/Engine.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MoodTrustComponent.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"

namespace
{
	UWorld* PlayedWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::Game)
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	APlayerController* Player() { return PlayedWorld()->GetFirstPlayerController(); }

	void Press(const FKey& Key, bool bDown)
	{
		Player()->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),
			Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
	}

	/** Presses a key where a real one arrives: at whatever the window has given the keys to. */
	void Tap(const FKey& Key)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}

	EMenuPage Page() { return CastChecked<ALimanPlayerController>(Player())->GetMenu().GetPage(); }

	/** Puts the cat in front of someone, both looking at each other, seen a little from the side. */
	void Visit(FName Id, float Distance)
	{
		for (TActorIterator<AHumanCharacter> It(PlayedWorld()); It; ++It)
		{
			if (It->GetMoodTrust()->PersonId == Id)
			{
				const FVector Feet = It->GetActorLocation() - FVector(0.f, 0.f, 75.f);
				const FVector Spot = Feet + FVector(-Distance, 0.f, 0.f);
				Player()->GetPawn()->TeleportTo(Spot, FRotator::ZeroRotator);
				Player()->SetControlRotation(FRotator(-8.f, 28.f, 0.f));
			}
		}
	}

	void Later(float Seconds, TFunction<void()> What)
	{
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FWaitLatentCommand(Seconds)));
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FFunctionLatentCommand([What = MoveTemp(What)] { What(); return true; })));
	}

	/** Glasses and flower pots must wait for the cat, also while the game is still loading. */
	void CheckLoose(FAutomationTestBase& Test, const TCHAR* When)
	{
		int32 Total = 0, Fallen = 0;
		FString Where;
		for (TActorIterator<AStaticMeshActor> It(PlayedWorld()); It; ++It)
		{
			if (It->GetStaticMeshComponent()->IsSimulatingPhysics())
			{
				++Total;
				if (It->GetActorUpVector().Z < 0.95f || (It->GetActorLocation().Z > 250.f && It->GetActorLocation().Z < 360.f))
				{
					++Fallen;
					Where += It->GetActorLocation().ToCompactString() + TEXT(" ");
				}
			}
		}
		Test.TestTrue(FString::Printf(TEXT("Nothing has fallen over %s (%d of %d: %s)"), When, Fallen, Total, *Where.Left(120)), Total > 0 && Fallen == 0);
	}

	/** Takes a picture of the window with everything on it. */
	void Picture(float Seconds, const TCHAR* Name)
	{
		Later(Seconds, [Name] { FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / TEXT("Saved/Pictures") / Name, true, false); });
		Later(0.3f, [] {});
	}
}

/** Plays the real game for a minute and photographs the window. Only runs in the game, not in the editor. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenTest, "LimanScreen.Harbor", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	UTEST_NOT_NULL("with a player", Player());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(0.f, [this] { CheckLoose(*this, TEXT("at the start")); });
	Later(1.f, [this] { CheckLoose(*this, TEXT("after 1 s")); });

	// The menu, by keyboard and gamepad.
	Picture(12.f, TEXT("Menu1-Title.png")); // Long enough for the cat to lie down.
	Later(0.f, [this]
	{
		TestTrue(TEXT("The title is up"), Page() == EMenuPage::Title);
		Tap(EKeys::Gamepad_DPad_Down);
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		TestTrue(TEXT("The gamepad opens the settings"), Page() == EMenuPage::Settings);
		Tap(EKeys::Down);
		Tap(EKeys::Down);
		TestTrue(TEXT("Drawing follows the screen's speed"), ULimanSettings::Get().IsVSyncEnabled());
		AddInfo(FString::Printf(TEXT("Graphics quality picked for this PC: %d of 0 to 3"), ULimanSettings::Get().GetQuality()));
	});
	Picture(0.3f, TEXT("Menu2-Settings.png"));
	Later(0.f, [this]
	{
		Tap(EKeys::Escape);
		Tap(EKeys::Down);
		Tap(EKeys::Enter);
		TestTrue(TEXT("The keyboard opens the controls"), Page() == EMenuPage::Controls);
	});
	Picture(0.3f, TEXT("Menu3-Controls.png"));
	Later(0.f, [this]
	{
		Tap(EKeys::Escape);
		Tap(EKeys::Up);
		Tap(EKeys::Up);
		Tap(EKeys::Enter);
		TestTrue(TEXT("New Game starts"), Page() == EMenuPage::None);
	});
	Picture(3.f, TEXT("Screen1-Start.png"));
	Later(0.f, [this]
	{
		Tap(EKeys::Escape);
	});
	Later(0.2f, [this] { TestTrue(TEXT("Escape pauses"), Page() == EMenuPage::Paused && PlayedWorld()->IsPaused()); });
	Picture(0.3f, TEXT("Menu4-Paused.png"));
	Later(0.f, [this] { Tap(EKeys::Escape); });
	Later(0.2f, [this] { TestTrue(TEXT("and again plays on"), Page() == EMenuPage::None && !PlayedWorld()->IsPaused()); });

	const TSharedRef<TPair<double, int32>> Timer = MakeShared<TPair<double, int32>>(0.0, 0);
	Later(0.f, [Timer] { *Timer = { FPlatformTime::Seconds(), int32(GFrameCounter) }; });
	Later(3.f, [this, Timer]
	{
		AddInfo(FString::Printf(TEXT("Frames per second: %.0f"), (int32(GFrameCounter) - Timer->Value) / (FPlatformTime::Seconds() - Timer->Key)));
	});

	Later(0.f, [] { Visit(TEXT("Elif"), 230.f); });
	Later(1.f, [] { Press(EKeys::E, true); });
	Picture(0.25f, TEXT("Screen2-Meow.png"));
	Later(0.f, [] { Press(EKeys::E, false); });
	Later(1.f, [] { Visit(TEXT("Elif"), 75.f); });
	Later(0.5f, [] { Press(EKeys::F, true); });
	Picture(2.5f, TEXT("Screen3-Rub.png"));
	Later(0.f, [] { Press(EKeys::F, false); Visit(TEXT("Kemal"), 200.f); });
	Picture(1.f, TEXT("Screen4-Grumpy.png"));
	Later(0.f, []
	{
		Visit(TEXT("Osman"), 260.f);
		for (int32 Pet = 0; Pet < 10; ++Pet)
		{
			PlayedWorld()->GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast({ LimanTags::World_Event_Pet, nullptr, nullptr });
		}
	});
	Picture(1.f, TEXT("Screen5-Complete.png"));
	return true;
}

#endif
