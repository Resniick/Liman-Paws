#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AssetCompilingManager.h"
#include "Cat/CatBalanceComponent.h"
#include "Cat/CatBehaviorComponent.h"
#include "Cat/CatCharacter.h"
#include "Cat/CatEdgeComponent.h"
#include "Cat/CatLeapComponent.h"
#include "Cat/CatMovementComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Chess/ChessTable.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanPlayerController.h"
#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Core/LimanSettings.h"
#include "Core/LimanTags.h"
#include "Core/PosedMeshComponent.h"
#include "DynamicResolutionState.h"
#include "Engine/Engine.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "RHI.h"
#include "RHIStats.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionObjective.h"
#include "Mission/MissionSubsystem.h"
#include "NPC/HumanCharacter.h"
#include "NPC/HumanPoseComponent.h"
#include "NPC/MissionGiver.h"
#include "NPC/MoodTrustComponent.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"
#include "World/Breakable.h"
#include "World/SunnySpot.h"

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

	FConversation& Talk() { return CastChecked<ALimanPlayerController>(Player())->GetConversation(); }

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

	/** Straight to the play, with the first mission running. */
	void SkipStory()
	{
		while (Talk().IsOpen()) { Talk().Handle(EMenuInput::Choose); }
		UMissionSubsystem* Missions = PlayedWorld()->GetGameInstance()->GetSubsystem<UMissionSubsystem>();
		Missions->StartMission(Missions->GetMissions()[0]);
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

	/** Waits for something, but not forever. */
	void Until(float Seconds, TFunction<bool()> Done)
	{
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FUntilCommand([Done = MoveTemp(Done)] { return Done(); }, [] { return true; }, Seconds)));
	}

	/** How far the first mission is, such as "1 / 10". */
	FString Pets()
	{
		const UMissionObjectiveBase* Step = PlayedWorld()->GetGameInstance()->GetSubsystem<UMissionSubsystem>()->GetCurrentObjective(FGameplayTag::RequestGameplayTag(TEXT("Mission.HarborCharm")));
		return Step ? Step->GetProgressText().ToString() : FString();
	}

	/** Takes a picture of the window, with everything on it or only the world behind. */
	void Picture(float Seconds, const FString& Name, bool bAll = true)
	{
		Later(Seconds, [Name, bAll] { FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / TEXT("Saved/Pictures") / Name, bAll, false); });
		Later(0.3f, [] {});
	}
}

/** The cat on the quay with painted fur and with real hairs, close by, and what the hairs cost the graphics card. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatCloseTest, "LimanScreen.CatClose", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FCatCloseTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	UWorld& World = *PlayedWorld();
	const FVector Feet = Player()->GetPawn()->GetActorLocation() - FVector(0.f, 0.f, 13.5f) + FVector(0.f, 150.f, 0.f);
	AActor* Cat = World.SpawnActor<AActor>();
	USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(Cat);
	Body->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Cat/SK_Cat")));
	Cat->SetRootComponent(Body);
	Body->RegisterComponent();
	Cat->SetActorLocationAndRotation(Feet, FRotator(0.f, 180.f, 0.f));
	UGroomComponent* Fur = NewObject<UGroomComponent>(Cat);
	Fur->SetupAttachment(Body);
	Fur->SetGroomAsset(LoadObject<UGroomAsset>(nullptr, TEXT("/Game/Cat/GR_Cat")), LoadObject<UGroomBindingAsset>(nullptr, TEXT("/Game/Cat/GB_Cat")));
	Fur->RegisterComponent();
	Fur->SetVisibility(false);
	ACameraActor* Eye = World.SpawnActor<ACameraActor>();
	Player()->SetViewTarget(Eye);
	const auto Look = [=](FVector From, FVector At, float Field)
	{
		Eye->SetActorLocationAndRotation(Cat->GetActorTransform().TransformPosition(From), (Cat->GetActorTransform().TransformVectorNoScale(At - From)).Rotation());
		Eye->GetCameraComponent()->SetFieldOfView(Field);
	};
	TSharedRef<double> Bare = MakeShared<double>(0.0);
	TSharedRef<TPair<double, int32>> Sum = MakeShared<TPair<double, int32>>(0.0, 0);
	const auto Measure = [this, Sum](TFunction<void(double)> Use)
	{
		Later(1.f, [Sum] { *Sum = { 0.0, 0 }; });
		Until(3.f, [Sum] { Sum->Key += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); ++Sum->Value; return false; });
		Later(0.f, [Sum, Use] { Use(Sum->Key / FMath::Max(Sum->Value, 1)); });
	};
	const auto Both = [=](const TCHAR* Name)
	{
		Later(0.f, [=] { Look(FVector(120.f, -150.f, 45.f), FVector(-8.f, 0.f, 16.f), 22.f); });
		Picture(1.5f, FString::Printf(TEXT("Cat%s1.png"), Name), false);
		Later(0.f, [=] { Look(FVector(110.f, -35.f, 38.f), FVector(17.f, 0.f, 26.f), 13.f); });
		Picture(1.5f, FString::Printf(TEXT("Cat%s2.png"), Name), false);
		Later(0.f, [=] { Look(FVector(-190.f, -60.f, 90.f), FVector(0.f, 0.f, 25.f), 80.f); });
		Picture(1.5f, FString::Printf(TEXT("Cat%s3.png"), Name), false);
	};
	Both(TEXT("Painted"));
	Measure([this, Bare](double Time) { *Bare = Time; });
	Later(0.f, [=] { Fur->SetVisibility(true); });
	Both(TEXT("Hairs"));
	Measure([this, Bare](double Time) { AddInfo(FString::Printf(TEXT("GPU %.2f ms without hairs, %.2f ms with"), *Bare, Time)); });
	return true;
}

/** The cat walking, walking fast, prowling and sprinting with real keys, seen from the side it passes and from behind as the player does. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatMovesTest, "LimanScreen.CatMoves", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FCatMovesTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	const TSharedRef<FTransform> Start = MakeShared<FTransform>();
	const TSharedRef<ACameraActor*> Eye = MakeShared<ACameraActor*>(nullptr);
	Later(2.f, [this, Start, Eye]
	{
		Tap(EKeys::Enter);
		TestTrue(TEXT("New Game starts"), Page() == EMenuPage::None);
		SkipStory();
		*Start = Player()->GetPawn()->GetActorTransform();
		*Eye = PlayedWorld()->SpawnActor<ACameraActor>();
		(*Eye)->GetCameraComponent()->SetFieldOfView(28.f);
	});
	const auto Run = [=, this](const TCHAR* Name, FKey Also, float Before, float Between)
	{
		for (const bool bSide : { true, false })
		{
			Later(0.6f, [=]
			{
				APawn* Cat = Player()->GetPawn();
				Cat->SetActorLocationAndRotation(Start->GetLocation(), Start->GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
				Player()->SetControlRotation(Start->Rotator() + FRotator(-10.f, 0.f, 0.f));
				(*Eye)->AttachToActor(Cat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
				(*Eye)->SetActorRelativeLocation(FVector(30.f, 170.f, 14.f));
				(*Eye)->SetActorRelativeRotation((FVector(-4.f, 0.f, 4.f) - FVector(30.f, 170.f, 14.f)).Rotation());
				if (bSide) { Player()->SetViewTarget(*Eye); } else { Player()->SetViewTarget(Cat); }
				if (Also.IsValid()) { Press(Also, true); }
				Press(EKeys::W, true);
			});
			for (int32 Shot = 0; Shot < (bSide ? 4 : 2); ++Shot)
			{
				Later(Shot == 0 ? Before : Between, [=] { FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / TEXT("Saved/Pictures") / FString::Printf(TEXT("Moves-%s-%s%d.png"), Name, bSide ? TEXT("side") : TEXT("behind"), Shot + 1), false, false); });
			}
			Later(0.1f, [=, this]
			{
				const APawn* Cat = Player()->GetPawn();
				const UPosedMeshComponent* Body = Cat->FindComponentByClass<UPosedMeshComponent>();
				FHitResult Object, Visible;
				const FVector Paw = Body->GetBoneLocation(TEXT("toes_l"));
				FCollisionQueryParams Query(NAME_None, false, Cat);
				PlayedWorld()->LineTraceSingleByObjectType(Object, Paw + FVector(0, 0, 20), Paw - FVector(0, 0, 40), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
				Query.bTraceComplex = true;
				PlayedWorld()->LineTraceSingleByChannel(Visible, Paw + FVector(0, 0, 20), Paw - FVector(0, 0, 40), ECC_Visibility, Query);
				AddInfo(FString::Printf(TEXT("%s: %.0f cm/s. Heights: capsule bottom %.1f, body %.1f, paw %.1f, ground to walk on %.1f, ground as drawn %.1f (%s)"), Name, Cat->GetVelocity().Size2D(),
					Cat->GetActorLocation().Z - Cat->GetSimpleCollisionHalfHeight(), Body->GetComponentLocation().Z, Paw.Z, Object.ImpactPoint.Z, Visible.ImpactPoint.Z, *GetNameSafe(Visible.GetActor())));
				Press(EKeys::W, false);
				if (Also.IsValid()) { Press(Also, false); }
			});
			if (Also == EKeys::LeftControl || Also == EKeys::C) // These stay on until the key is pressed again.
			{
				Later(0.1f, [=] { Press(Also, true); });
				Later(0.1f, [=] { Press(Also, false); });
			}
		}
	};
	Run(TEXT("Walk"), FKey(), 1.5f, 0.12f);
	Run(TEXT("Brisk"), EKeys::C, 1.5f, 0.1f);
	Run(TEXT("Prowl"), EKeys::LeftControl, 1.5f, 0.2f);
	Run(TEXT("Sprint"), EKeys::LeftShift, 0.9f, 0.1f);
	return true;
}

/** The cat rubbing against someone's legs and being petted, seen from close by and as the player sees it. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRubScreenTest, "LimanScreen.Rub", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FRubScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(2.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, [] { SkipStory(); });
	Later(0.5f, [] { Visit(TEXT("Elif"), 85.f); });
	Later(0.5f, [] { Press(EKeys::E, true); });
	Later(0.2f, []
	{
		Press(EKeys::E, false);
		Press(EKeys::F, true);
		ACameraActor* Eye = PlayedWorld()->SpawnActor<ACameraActor>();
		const FVector Legs = Player()->GetPawn()->GetActorLocation() + FVector(85.f, 0.f, 0.f);
		Eye->SetActorLocationAndRotation(Legs + FVector(-210.f, -200.f, 70.f), FVector(210.f, 200.f, -50.f).Rotation());
		Eye->GetCameraComponent()->SetFieldOfView(38.f);
		Player()->SetViewTarget(Eye);
	});
	for (int32 Shot = 1; Shot <= 6; ++Shot)
	{
		Picture(Shot == 1 ? 1.6f : 0.5f, FString::Printf(TEXT("Rub%d.png"), Shot), false);
	}
	Until(10.f, [] { return Pets() == TEXT("1 / 10"); });
	for (int32 Shot = 1; Shot <= 5; ++Shot)
	{
		Picture(0.6f, FString::Printf(TEXT("Pet%d.png"), Shot), false);
	}
	Later(0.f, [this]
	{
		TestEqual(TEXT("The cat was petted"), Pets(), FString(TEXT("1 / 10")));
		Player()->SetViewTarget(Player()->GetPawn());
	});
	Picture(0.3f, TEXT("Pet6.png"));
	return true;
}

/** The cat on narrow things: how it stands there, and how it walks. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBalanceScreenTest, "LimanScreen.Balance", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FBalanceScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, []
	{
		SkipStory();
		Player()->SetViewTarget(PlayedWorld()->SpawnActor<ACameraActor>());
	});
	/** Places are relative to the piece. The cat is dropped from a little above, facing Yaw, and walks towards Way. */
	struct FSpot { const TCHAR* Name; const TCHAR* Piece; FVector At; float Yaw; float Way; FVector Eye; float Rest = 0.f; };
	static const FSpot Spots[] = {
		{ TEXT("BenchBack"), TEXT("SM_Bench"), FVector(37.5f, -40.f, 95.f), 0.f, 90.f, FVector(-110.f, 60.f, 40.f) },
		{ TEXT("BenchLoaf"), TEXT("SM_Bench"), FVector(37.5f, -40.f, 95.f), 0.f, 90.f, FVector(-110.f, 60.f, 40.f), 11.f },
		{ TEXT("BenchSeat"), TEXT("SM_Bench"), FVector(-22.f, 40.f, 48.f), 180.f, 270.f, FVector(-110.f, 80.f, 35.f) },
		{ TEXT("BoatRail"), TEXT("SM_Boat"), FVector(-30.f, 106.f, 73.f), 90.f, 0.f, FVector(90.f, 110.f, 40.f) },
		{ TEXT("BoatThwart"), TEXT("SM_Boat"), FVector(60.f, 30.f, 66.f), 0.f, 270.f, FVector(110.f, 90.f, 60.f) },
		{ TEXT("Bollard"), TEXT("SM_Bollard"), FVector(2.f, 3.f, 60.f), 40.f, 40.f, FVector(100.f, -90.f, 30.f) }
	};
	for (const FSpot& Spot : Spots)
	{
		Later(0.f, [this, &Spot]
		{
			for (TActorIterator<AStaticMeshActor> It(PlayedWorld()); It; ++It)
			{
				const UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
				if (Mesh && Mesh->GetName() == Spot.Piece)
				{
					const FTransform& There = It->GetActorTransform();
					ACatCharacter* Cat = CastChecked<ACatCharacter>(Player()->GetPawn());
					Cat->GetBehavior()->StopAction();
					Cat->SetActorLocationAndRotation(There.TransformPosition(Spot.At + FVector(0.f, 0.f, 16.f)), FRotator(0.f, There.Rotator().Yaw + Spot.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
					Player()->SetControlRotation(FRotator(0.f, There.Rotator().Yaw + Spot.Way, 0.f));
					ACameraActor* Eye = CastChecked<ACameraActor>(Player()->GetViewTarget());
					const FVector From = There.TransformPosition(Spot.At + Spot.Eye), At = There.TransformPosition(Spot.At + FVector(0.f, 0.f, 8.f));
					Eye->SetActorLocationAndRotation(From, (At - From).Rotation());
					Eye->GetCameraComponent()->SetFieldOfView(38.f);
					return;
				}
			}
			AddError(FString::Printf(TEXT("There is no %s in the harbor"), Spot.Piece));
		});
		Picture(0.25f, FString::Printf(TEXT("%s1.png"), Spot.Name), false);
		Picture(1.2f + Spot.Rest, FString::Printf(TEXT("%s2.png"), Spot.Name), false);
		Later(0.f, [this, &Spot]
		{
			const ACatCharacter* Cat = CastChecked<ACatCharacter>(Player()->GetPawn());
			const UCatPoseComponent* Pose = Cat->GetPose();
			const float Feet = Cat->GetActorLocation().Z - Cat->GetSimpleCollisionHalfHeight();
			AddInfo(FString::Printf(TEXT("%s: feet at %.1f, body at %.1f, back %.1f above, turned %s, falling %d, action %d, balancing %d, width %.1f"), Spot.Name, Feet, Pose->GetComponentLocation().Z,
				Pose->GetBackSpot(0.5f).Z - Feet, *Pose->GetComponentRotation().ToCompactString(), Cat->GetCatMovement()->IsFalling(), int32(Cat->GetBehavior()->GetCurrentAction()), Cat->FindComponentByClass<UCatBalanceComponent>()->IsBalancing(), Cat->FindComponentByClass<UCatBalanceComponent>()->GetWidth()));
			for (int32 Paw = 0; Paw < 4; ++Paw)
			{
				// Drawn, planned, and what there is to see under the drawn one.
				static const int32 Bones[4] = { CatBone::fingers_l, CatBone::fingers_r, CatBone::toes_l, CatBone::toes_r };
				const FVector Drawn = Pose->GetComponentTransform().TransformPosition(Pose->GetPose().Bones[Bones[Paw]].GetLocation());
				const FVector Planned = Pose->GetSteps().Paws[Paw].Place;
				FHitResult Hit;
				const FCollisionQueryParams Query(NAME_None, true, Cat);
				const bool bGround = PlayedWorld()->LineTraceSingleByObjectType(Hit, Drawn + FVector(0.f, 0.f, 5.f), Drawn - FVector(0.f, 0.f, 8.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query);
				AddInfo(FString::Printf(TEXT("paw %d drawn %s planned %s, %.1f above the ground, down %d"), Paw, *(Drawn - Cat->GetActorLocation()).ToCompactString(), *(Planned - Cat->GetActorLocation()).ToCompactString(), bGround ? Drawn.Z - Hit.ImpactPoint.Z : -99.f, Pose->GetSteps().Paws[Paw].bDown));
				TestTrue(FString::Printf(TEXT("%s: something is right under paw %d"), Spot.Name, Paw), bGround && FMath::Abs(Drawn.Z - Hit.ImpactPoint.Z) < 3.f);
			}
		});
		Later(0.f, [] { Press(EKeys::W, true); });
		Picture(0.35f, FString::Printf(TEXT("%s3.png"), Spot.Name), false);
		Picture(0.2f, FString::Printf(TEXT("%s4.png"), Spot.Name), false);
		Later(0.f, [] { Press(EKeys::W, false); });
	}
	return true;
}

/** The cat walking to the edge of things with a real key held down, stopping there and jumping down. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJumpDownScreenTest, "LimanScreen.JumpDown", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FJumpDownScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, []
	{
		SkipStory();
		Player()->SetViewTarget(PlayedWorld()->SpawnActor<ACameraActor>());
	});
	/** Places are relative to the piece. The cat stands there and walks towards Way. */
	struct FSpot { const TCHAR* Name; const TCHAR* Piece; FVector At; float Way; FVector Eye; };
	static const FSpot Spots[] = {
		{ TEXT("DownSeat"), TEXT("SM_Bench"), FVector(6.f, 0.f, 48.f), 180.f, FVector(-50.f, 210.f, 25.f) },
		{ TEXT("DownBack"), TEXT("SM_Bench"), FVector(37.5f, 0.f, 95.f), 0.f, FVector(40.f, 260.f, 10.f) },
		{ TEXT("DownBarrel"), TEXT("SM_Barrel"), FVector(0.f, 0.f, 92.f), 90.f, FVector(230.f, 50.f, 10.f) }
	};
	for (const FSpot& Spot : Spots)
	{
		Later(0.f, [this, &Spot]
		{
			for (TActorIterator<AStaticMeshActor> It(PlayedWorld()); It; ++It)
			{
				const UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
				if (Mesh && Mesh->GetName() == Spot.Piece)
				{
					const FTransform& There = It->GetActorTransform();
					ACatCharacter* Cat = CastChecked<ACatCharacter>(Player()->GetPawn());
					Cat->GetBehavior()->StopAction();
					Cat->SetActorLocationAndRotation(There.TransformPosition(Spot.At + FVector(0.f, 0.f, 16.f)), FRotator(0.f, There.Rotator().Yaw + Spot.Way, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
					Player()->SetControlRotation(FRotator(0.f, There.Rotator().Yaw + Spot.Way, 0.f));
					ACameraActor* Eye = CastChecked<ACameraActor>(Player()->GetViewTarget());
					const FVector From = There.TransformPosition(Spot.At + Spot.Eye), At = There.TransformPosition(Spot.At + FRotator(0.f, Spot.Way, 0.f).Vector() * 35.f) - FVector(0.f, 0.f, Spot.At.Z * 0.4f);
					Eye->SetActorLocationAndRotation(From, (At - From).Rotation());
					Eye->GetCameraComponent()->SetFieldOfView(48.f);
					return;
				}
			}
			AddError(FString::Printf(TEXT("There is no %s in the harbor"), Spot.Piece));
		});
		Later(0.5f, [] { Press(EKeys::W, true); });
		for (int32 Shot = 0; Shot < 10; ++Shot)
		{
			Later(0.12f, [this, &Spot, Shot]
			{
				const ACatCharacter* Cat = CastChecked<ACatCharacter>(Player()->GetPawn());
				AddInfo(FString::Printf(TEXT("%s%d: %s, falling %d, nerve %.2f, landing found %d"), Spot.Name, Shot, *Cat->GetActorLocation().ToCompactString(), Cat->GetCatMovement()->IsFalling(), Cat->GetEdge()->GetNerve(), Cat->GetLeap()->HasTarget()));
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / TEXT("Saved/Pictures") / FString::Printf(TEXT("%s%d.png"), Spot.Name, Shot), false, false);
			});
		}
		Later(0.1f, [] { Press(EKeys::W, false); });
	}
	return true;
}

/** The cat rubbing against everyone, and their clothes giving way to it. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClothesScreenTest, "LimanScreen.Clothes", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FClothesScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, []
	{
		SkipStory();
		Player()->SetViewTarget(PlayedWorld()->SpawnActor<ACameraActor>());
	});
	for (const TCHAR* Name : { TEXT("Ayse"), TEXT("Zeynep"), TEXT("Deniz"), TEXT("Kemal"), TEXT("Osman"), TEXT("Elif") })
	{
		Later(0.f, [Name] { Visit(Name, 75.f); });
		Later(0.3f, [] { Press(EKeys::E, true); });
		Later(0.1f, []
		{
			Press(EKeys::E, false);
			Press(EKeys::F, true);
		});
		for (int32 Shot = 1; Shot <= 8; ++Shot) // Three standing, and the others petting the cat, from more and more in front of it.
		{
			Later(Shot == 1 ? 1.f : Shot == 4 ? 1.6f : 0.6f, [Name, Shot]
			{
				for (TActorIterator<AHumanCharacter> It(PlayedWorld()); It; ++It)
				{
					if (It->GetMoodTrust()->PersonId == Name)
					{
						// From the side where the cat is.
						const FVector Feet = It->GetActorLocation() - FVector(0.f, 0.f, 90.f), Cat = Player()->GetPawn()->GetActorLocation();
						const FVector Away = (Cat - Feet).GetSafeNormal2D().RotateAngleAxis(Shot < 4 ? 35.f : 35.f * (Shot - 6), FVector::UpVector);
						const FVector From = Feet + Away * 170.f + FVector(0.f, 0.f, 62.f);
						ACameraActor* Eye = CastChecked<ACameraActor>(Player()->GetViewTarget());
						Eye->SetActorLocationAndRotation(From, (FMath::Lerp(Feet, Cat, 0.6f) + FVector(0.f, 0.f, 16.f) - From).Rotation());
						Eye->GetCameraComponent()->SetFieldOfView(36.f);
					}
				}
			});
			Picture(0.2f, FString::Printf(TEXT("Clothes%s%d.png"), Name, Shot), false); // A moment for the picture to settle.
		}
		Later(0.f, [] { Press(EKeys::F, false); });
	}
	return true;
}

/** Everyone in town, in the light of the harbor: whole and close by. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPeopleScreenTest, "LimanScreen.People", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FPeopleScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, []
	{
		SkipStory();
		Player()->SetViewTarget(PlayedWorld()->SpawnActor<ACameraActor>());
	});
	for (const TCHAR* Name : { TEXT("Ayse"), TEXT("Kemal"), TEXT("Elif"), TEXT("Osman"), TEXT("Zeynep"), TEXT("Deniz") })
	{
		/** Stands next to them and keeps up while they walk. Places are relative to their feet, for someone of ordinary height. */
		const auto Stand = [Name](const FVector& From, const FVector& At, float Field)
		{
			for (TActorIterator<AHumanCharacter> It(PlayedWorld()); It; ++It)
			{
				if (It->GetMoodTrust()->PersonId == Name)
				{
					ACameraActor* Eye = CastChecked<ACameraActor>(Player()->GetViewTarget());
					const float Size = It->FindComponentByClass<UHumanPoseComponent>()->GetComponentScale().Z;
					Eye->AttachToActor(*It, FAttachmentTransformRules::KeepRelativeTransform);
					Eye->SetActorRelativeLocation(From * Size - FVector(0.f, 0.f, 90.f));
					Eye->SetActorRelativeRotation((At - From).Rotation());
					Eye->GetCameraComponent()->SetFieldOfView(Field);
				}
			}
		};
		Later(0.f, [Stand] { Stand(FVector(300.f, -150.f, 120.f), FVector(0.f, 0.f, 90.f), 60.f); });
		Picture(1.5f, FString::Printf(TEXT("%s1.png"), Name), false);
		Later(0.f, [Stand] { Stand(FVector(75.f, -34.f, 158.f), FVector(3.f, 0.f, 158.f), 36.f); });
		Picture(1.5f, FString::Printf(TEXT("%s2.png"), Name), false);
	}
	return true;
}

/** Measures for a while how fast the game is, and adds that to a line. */
static void Measure(const FString& What, const TSharedRef<FString>& Line)
{
	typedef TPair<double, uint64> FStart;
	const TSharedRef<FStart> Timer = MakeShared<FStart>(0.0, 0);
	const TSharedRef<FStart> Gpu = MakeShared<FStart>(0.0, 0);
	Later(0.f, [Timer] { *Timer = { FPlatformTime::Seconds(), GFrameCounter }; });
	Until(1.5f, [Gpu] { Gpu->Key += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); ++Gpu->Value; return false; });
	Later(0.f, [What, Timer, Gpu, Line]
	{
		FDynamicResolutionStateInfos Inner;
		GEngine->GetDynamicResolutionCurrentStateInfos(Inner);
		*Line += FString::Printf(TEXT(", %s %.0f fps (%.1f ms, drawn at %.0f %%)"), *What, (GFrameCounter - Timer->Value) / (FPlatformTime::Seconds() - Timer->Key), Gpu->Key / Gpu->Value,
			100.f * FMath::Max(Inner.ResolutionFractionApproximations[GDynamicPrimaryResolutionFraction], 0.f));
	});
}

/** How fast the game is in nine places, for every graphics quality. Run it as large as a real screen: run-tests.ps1 -Filter LimanScreen.Speed -Game -Size 2560x1440 -ShowInfo */
/** Walks through nine places and measures how fast each is drawn. */
static void MeasureSpeed(FAutomationTestBase& Test, bool bEveryQuality)
{
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, [] { SkipStory(); });
	const int32 Picked = ULimanSettings::Get().GetQuality();
	Later(0.f, [&Test, Picked]
	{
		Test.AddInfo(FString::Printf(TEXT("Picked for this PC: quality %d. The picture is %d x %d."), Picked, GEngine->GameViewport->Viewport->GetSizeXY().X, GEngine->GameViewport->Viewport->GetSizeXY().Y));
	});
	struct FPlace { const TCHAR* Name; FVector Feet; float Yaw; };
	static const FPlace Places[] = {
		{ TEXT("the start"), FVector(-850.f, -650.f, 60.f), 20.f }, { TEXT("the quay"), FVector(-1000.f, 4300.f, 60.f), -95.f }, { TEXT("the bazaar"), FVector(900.f, -3300.f, 60.f), 80.f },
		{ TEXT("the square"), FVector(2150.f, 1900.f, 360.f), -40.f }, { TEXT("the pier"), FVector(-4500.f, -1100.f, 60.f), 0.f },
		{ TEXT("the beach"), FVector(-300.f, -9000.f, 160.f), 30.f }, { TEXT("the wood"), FVector(9200.f, -5200.f, 700.f), -20.f }, { TEXT("the city"), FVector(4000.f, 32900.f, 210.f), 10.f }, { TEXT("the avenue"), FVector(10400.f, 30000.f, 210.f), 60.f }
	};
	for (int32 Quality = 0; Quality < 4; ++Quality)
	{
		if (!bEveryQuality && Quality != Picked) { continue; }

		Later(0.f, [Quality] { ULimanSettings::Get().SetQuality(Quality); });
		const TSharedRef<FString> Line = MakeShared<FString>();
		for (const FPlace& Place : Places)
		{
			Later(0.f, [&Place]
			{
				Player()->GetPawn()->SetActorLocation(Place.Feet, false, nullptr, ETeleportType::ResetPhysics);
				Player()->SetControlRotation(FRotator(-6.f, Place.Yaw, 0.f));
			});
			Later(2.5f, [] {});
			Measure(Place.Name, Line);
			Picture(0.f, FString::Printf(TEXT("Speed%d-%s.png"), Quality, *FString(Place.Name).RightChop(4)), false);
		}
		Later(0.f, [&Test, Quality, Line] { Test.AddInfo(FString::Printf(TEXT("Quality %d%s"), Quality, **Line)); });
	}
	// What takes the time, in the log.
	Later(0.f, [Picked] { ULimanSettings::Get().SetQuality(Picked); });
	Later(3.f, [] { GEngine->Exec(PlayedWorld(), TEXT("ProfileGPU")); });
	Later(1.f, [] {});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpeedScreenTest, "LimanScreen.Speed", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FSpeedScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	MeasureSpeed(*this, true);
	return true;
}

/** Only the quality picked for this PC, to try things out in under a minute. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuickSpeedScreenTest, "LimanScreen.QuickSpeed", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FQuickSpeedScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	MeasureSpeed(*this, false);
	return true;
}

/** The board as the player sees it, after a move: Saved/Pictures/Chess1.png. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChessScreenTest, "LimanScreen.Chess", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FChessScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, [] { SkipStory(); });
	Later(1.f, []
	{
		for (TActorIterator<AChessTable> It(PlayedWorld()); It; ++It)
		{
			Player()->GetPawn()->SetActorLocation(It->GetActorLocation() + FVector(-90.f, 0.f, 30.f), false, nullptr, ETeleportType::ResetPhysics);
			It->Sit(*CastChecked<ACatCharacter>(Player()->GetPawn()));
			It->NewGame();
			It->Point(12);
			It->Choose();
			It->Point(28);
			It->Choose();
		}
	});
	Later(6.f, []
	{
		for (TActorIterator<AChessTable> It(PlayedWorld()); It; ++It)
		{
			It->Point(6); // the knight on g1, to see where it may go
			It->Choose();
		}
	});
	Picture(1.f, TEXT("Chess1.png"));
	return true;
}

/** Walks a camera around the town: Saved/Pictures/Town01.png and so on, and the cat on the quay. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownScreenTest, "LimanScreen.Town", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FTownScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, []
	{
		SkipStory();
		Player()->SetViewTarget(PlayedWorld()->SpawnActor<ACameraActor>());
	});
	struct FSight { FVector From, At; float Field; };
	const FSight Sights[] = {
		{ FVector(-1250.f, -950.f, 75.f), FVector(300.f, -350.f, 230.f), 80.f },      // where the game begins, as low as the cat
		{ FVector(-1180.f, 5000.f, 160.f), FVector(-950.f, -2000.f, 190.f), 70.f },   // along the quay
		{ FVector(850.f, -4350.f, 110.f), FVector(1050.f, 0.f, 190.f), 75.f },        // the bazaar
		{ FVector(1130.f, -2850.f, 95.f), FVector(1440.f, -2740.f, 105.f), 80.f },    // a stall
		{ FVector(2000.f, 2100.f, 440.f), FVector(3500.f, -500.f, 480.f), 75.f },     // the square
		{ FVector(2180.f, -2980.f, 365.f), FVector(3000.f, -1900.f, 345.f), 70.f },   // the tea garden
		{ FVector(-4600.f, -1100.f, 150.f), FVector(-1000.f, -300.f, 300.f), 70.f },  // the town from the pier
		{ FVector(-7500.f, -4500.f, 2600.f), FVector(1200.f, -300.f, 0.f), 60.f },    // from above
		{ FVector(-1430.f, 900.f, 70.f), FVector(-3200.f, -1500.f, -60.f), 75.f },    // the water by the quay
		{ FVector(-640.f, -2850.f, 130.f), FVector(-300.f, -2320.f, 215.f), 75.f },   // a wall and its window
		{ FVector(2720.f, 1280.f, 400.f), FVector(3130.f, 1730.f, 365.f), 70.f },     // the fountain
		{ FVector(520.f, 1500.f, 40.f), FVector(500.f, 3400.f, 200.f), 75.f },        // the shops behind the houses
		{ FVector(780.f, -3820.f, 70.f), FVector(-900.f, -3960.f, 190.f), 75.f },     // an alley to the sea, against the sun
		{ FVector(700.f, 2620.f, 60.f), FVector(1000.f, 2600.f, 430.f), 85.f }        // umbrellas from below
	};
	int32 Number = 0;
	for (const FSight& Sight : Sights)
	{
		Later(0.f, [Sight]
		{
			ACameraActor* Eye = CastChecked<ACameraActor>(Player()->GetViewTarget());
			Eye->SetActorLocationAndRotation(Sight.From, (Sight.At - Sight.From).Rotation());
			Eye->GetCameraComponent()->SetFieldOfView(Sight.Field);
		});
		Picture(2.f, FString::Printf(TEXT("Town%02d.png"), ++Number), false);
	}

	// The cat on the quay, for the first page of the project.
	const auto Pose = [](const FVector& Cat, float Yaw, const FVector& From, const FVector& At, float Field)
	{
		Later(0.f, [=]
		{
			ACameraActor* Eye = CastChecked<ACameraActor>(Player()->GetViewTarget());
			Player()->GetPawn()->TeleportTo(Cat, FRotator(0.f, Yaw, 0.f));
			Eye->SetActorLocationAndRotation(From, (At - From).Rotation());
			Eye->GetCameraComponent()->SetFieldOfView(Field);
		});
	};
	Pose(FVector(-1290.f, 4150.f, 20.f), 50.f, FVector(-1215.f, 4270.f, 42.f), FVector(-1262.f, 4150.f, 36.f), 62.f);
	Picture(2.f, TEXT("Quay1.png"), false);
	Pose(FVector(-1290.f, 4150.f, 20.f), 20.f, FVector(-1200.f, 4300.f, 60.f), FVector(-1240.f, 4150.f, 48.f), 62.f);
	Picture(2.f, TEXT("Quay2.png"), false);
	return true;
}

/**
 * Pictures of any places, drawn by the game itself. The editor mends materials the game cannot use, so its pictures
 * (LimanVisual.Look) can show what nobody playing sees. Saved/look.txt has a line for each picture, x y z x y z degrees:
 * where the camera is, what it looks at and how wide it sees. "cat x y z yaw" moves the cat, "wait seconds" waits, "hold W"
 * and "release W" press keys, "play" looks through the player's own camera, "turn yaw pitch" turns that, and "cmd ..." is
 * typed into the console. "hide Traffic" and "show Traffic" are for everything whose class or mesh is called something like
 * that, and "speed words" measures how fast it is now. All in the order they stand. The pictures are Saved/Pictures/Look01.png and on.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLookScreenTest, "LimanScreen.Look", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FLookScreenTest::RunTest(const FString& Parameters)
{
	TArray<FString> Lines;
	// Not ProjectSavedDir: the game has a folder of its own when it is tested.
	FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectDir() / TEXT("Saved/look.txt")));
	if (Lines.IsEmpty())
	{
		AddWarning(TEXT("Saved/look.txt says where to look. There is none, so no pictures."));
		return true;
	}
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, []
	{
		SkipStory();
		Player()->SetViewTarget(PlayedWorld()->SpawnActor<ACameraActor>());
	});
	int32 Number = 0;
	const TSharedRef<FString> Speeds = MakeShared<FString>();
	for (const FString& Line : Lines)
	{
		TArray<FString> Words;
		Line.ParseIntoArrayWS(Words);
		if (Words.IsEmpty() || Words[0].StartsWith(TEXT("#")))
		{
			continue;
		}
		const auto At = [Words](int32 Index) { return Words.IsValidIndex(Index) ? FCString::Atof(*Words[Index]) : 0.f; };
		if (Words[0] == TEXT("cmd"))
		{
			Later(0.f, [Line] { GEngine->Exec(PlayedWorld(), *Line.RightChop(4)); });
		}
		else if (Words[0] == TEXT("cat"))
		{
			Later(0.f, [At] { Player()->GetPawn()->TeleportTo(FVector(At(1), At(2), At(3)), FRotator(0.f, At(4), 0.f), false, true); });
		}
		else if ((Words[0] == TEXT("hide") || Words[0] == TEXT("show")) && Words.Num() > 1)
		{
			Later(0.f, [Words]
			{
				for (TActorIterator<AActor> It(PlayedWorld()); It; ++It)
				{
					const UStaticMeshComponent* Shape = It->FindComponentByClass<UStaticMeshComponent>();
					if (It->GetClass()->GetName().Contains(Words[1]) || (Shape && Shape->GetStaticMesh() && Shape->GetStaticMesh()->GetName().Contains(Words[1])))
					{
						It->SetActorHiddenInGame(Words[0] == TEXT("hide"));
					}
				}
			});
		}
		else if (Words[0] == TEXT("speed"))
		{
			Measure(Line.RightChop(6), Speeds);
		}
		else if (Words[0] == TEXT("wait"))
		{
			Later(At(1), [] {});
		}
		else if (Words[0] == TEXT("hold") || Words[0] == TEXT("release"))
		{
			Later(0.f, [Words] { Press(FKey(*Words[1]), Words[0] == TEXT("hold")); });
		}
		else if (Words[0] == TEXT("turn"))
		{
			Later(0.f, [At] { Player()->SetControlRotation(FRotator(At(2), At(1), 0.f)); });
		}
		else if (Words[0] == TEXT("play"))
		{
			Later(0.f, [] { Player()->SetViewTarget(Player()->GetPawn()); });
			Picture(FMath::Max(At(1), 0.1f), FString::Printf(TEXT("Look%02d.png"), ++Number), false);
		}
		else if (Words.Num() >= 7)
		{
			Later(0.f, [At]
			{
				ACameraActor* Eye = Cast<ACameraActor>(Player()->GetViewTarget());
				if (!Eye)
				{
					Eye = PlayedWorld()->SpawnActor<ACameraActor>();
					Player()->SetViewTarget(Eye);
				}
				const FVector From(At(0), At(1), At(2)), To(At(3), At(4), At(5));
				Eye->SetActorLocationAndRotation(From, (To - From).Rotation());
				Eye->GetCameraComponent()->SetFieldOfView(At(6));
			});
			Picture(Words.IsValidIndex(7) ? At(7) : 3.f, FString::Printf(TEXT("Look%02d.png"), ++Number), false);
		}
	}
	Later(0.f, [this, Speeds] { if (!Speeds->IsEmpty()) { AddInfo(*Speeds); } });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeaScreenTest, "LimanScreen.Sea", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FSeaScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, []
	{
		SkipStory();
		Player()->SetViewTarget(PlayedWorld()->SpawnActor<ACameraActor>());
	});
	const auto Look = [](const FVector& From, const FVector& At, float Field)
	{
		Later(0.f, [=]
		{
			ACameraActor* Eye = CastChecked<ACameraActor>(Player()->GetViewTarget());
			Eye->SetActorLocationAndRotation(From, (At - From).Rotation());
			Eye->GetCameraComponent()->SetFieldOfView(Field);
		});
	};
	// The sun in the sea: towards it, from the quay, from the end of the pier, and from as low as the cat.
	Look(FVector(-1420.f, 1500.f, 170.f), FVector(-4200.f, 376.f, -420.f), 80.f);
	Picture(2.f, TEXT("Sun1.png"), false);
	Look(FVector(-5060.f, -1500.f, 60.f), FVector(-7850.f, -2624.f, -260.f), 80.f);
	Picture(2.f, TEXT("Sun2.png"), false);
	Look(FVector(-1300.f, 3550.f, 45.f), FVector(-4081.f, 2426.f, -140.f), 80.f);
	Picture(2.f, TEXT("Sun3.png"), false);
	// Waves that hit the quay, over a few seconds, as close as the cat gets.
	Look(FVector(-1440.f, 3180.f, 45.f), FVector(-1590.f, 3700.f, 10.f), 75.f);
	// Only now and then a wave hits the quay, so watch for a while.
	for (int32 Number = 1; Number <= 14; ++Number)
	{
		Picture(Number == 1 ? 2.f : 0.9f, FString::Printf(TEXT("Wave%d.png"), Number), false);
	}
	// The cat falls into the sea, and paddles.
	Look(FVector(-1640.f, 2120.f, 45.f), FVector(-1950.f, 1900.f, -60.f), 70.f);
	Later(0.f, [] { Player()->GetPawn()->TeleportTo(FVector(-1950.f, 1900.f, 90.f), FRotator(0.f, 180.f, 0.f)); });
	Picture(0.75f, TEXT("Splash1.png"), false);
	Picture(0.4f, TEXT("Splash2.png"), false);
	Picture(0.6f, TEXT("Splash3.png"), false); // rings, just before the cat is back on shore
	return true;
}

/** Up a vine onto a roof, down again, and up the old tree: as the player sees it, and from the side. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClimbScreenTest, "LimanScreen.Climb", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FClimbScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	const auto Place = [](const FVector& Where, float Yaw, float Pitch)
	{
		Later(0.f, [=]
		{
			Player()->GetPawn()->TeleportTo(Where, FRotator(0.f, Yaw, 0.f));
			Player()->SetControlRotation(FRotator(Pitch, Yaw, 0.f));
		});
	};
	const auto Start = []
	{
		Later(0.8f, [] { Press(EKeys::W, true); });
		Later(0.4f, [] { Tap(EKeys::SpaceBar); });
	};
	/** From beside the cat, a little out from the wall. */
	const auto Aside = [](const FVector& Off, float Field)
	{
		Later(0.f, [=]
		{
			const FVector Cat = Player()->GetPawn()->GetActorLocation();
			ACameraActor* Eye = PlayedWorld()->SpawnActor<ACameraActor>(Cat + Off, (-Off).Rotation());
			Eye->GetCameraComponent()->SetFieldOfView(Field);
			Player()->SetViewTarget(Eye);
		});
	};
	const auto Back = [] { Later(0.f, [] { Player()->SetViewTarget(Player()->GetPawn()); }); };
	Later(1.f, [] { Tap(EKeys::Enter); });
	Later(0.2f, [] { SkipStory(); });
	Place(FVector(-372.f, -2137.f, 20.f), 0.f, -8.f);
	Picture(1.5f, TEXT("Climb01-Hint.png"));
	Start();
	Picture(0.75f, TEXT("Climb02-Caught.png"));
	Picture(1.2f, TEXT("Climb03-Up.png"));
	Picture(3.f, TEXT("Climb04-NearTheTop.png"));
	Later(2.f, [this]
	{
		Press(EKeys::W, false);
		TestTrue(TEXT("It is on the roof"), Player()->GetPawn()->GetActorLocation().Z > 600.f);
	});
	Picture(0.8f, TEXT("Climb05-Roof.png"));
	Later(0.f, [] { Player()->SetControlRotation(FRotator(-14.f, 180.f, 0.f)); });
	Picture(1.f, TEXT("Climb06-View.png"));
	Place(FVector(-289.f, -2137.f, 700.f), 180.f, -20.f);
	Later(0.8f, [] { Press(EKeys::W, true); });
	for (int32 Number = 1; Number <= 8; ++Number)
	{
		Aside(FVector(-120.f, -150.f, 50.f), 45.f);
		Picture(Number == 1 ? 0.5f : 0.05f, FString::Printf(TEXT("ClimbDown%d.png"), Number), false);
	}
	Later(0.f, [] { Press(EKeys::W, false); });
	Back();
	Place(FVector(3265.f, -150.f, 350.f), 0.f, -5.f);
	Start();
	Picture(1.8f, TEXT("Climb07-Tree.png"));
	for (int32 Number = 1; Number <= 6; ++Number)
	{
		Aside(FVector(-45.f, -120.f, 30.f), 58.f);
		Picture(0.03f, FString::Printf(TEXT("ClimbSide%d.png"), Number), false);
	}
	Back();
	Later(0.f, [] { Press(EKeys::W, false); });
	Later(0.5f, [] { Player()->SetControlRotation(FRotator(-10.f, 200.f, 0.f)); });
	Picture(1.f, TEXT("Climb09-Fork.png"));
	Place(FVector(-225.f, 4250.f, 640.f), 60.f, -15.f);
	Picture(1.2f, TEXT("Climb10-Trinket.png"));
	return true;
}

/** The story as a player meets it, with real keys: the opening, Kaptan and his offer, a broken glass, a warm cushion and the house. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryScreenTest, "LimanScreen.Story", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FStoryScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	const auto Kaptan = [] { return *TActorIterator<AMissionGiver>(PlayedWorld()); };
	const auto Events = [] { return PlayedWorld()->GetGameInstance()->GetSubsystem<UGameEventSubsystem>(); };
	const auto Missions = [] { return PlayedWorld()->GetGameInstance()->GetSubsystem<UMissionSubsystem>(); };
	Later(9.f, [] { Tap(EKeys::Enter); });
	Later(0.5f, [this] { TestTrue(TEXT("New Game tells the story"), Talk().IsOpen()); });
	Picture(0.3f, TEXT("Story01-Intro.png"));
	for (int32 Page = 0; Page < 4; ++Page) { Later(0.2f, [] { Tap(EKeys::SpaceBar); }); }
	Later(2.5f, [this] { TestFalse(TEXT("Space reads it to the end"), Talk().IsOpen()); });
	Picture(0.f, TEXT("Story02-Start.png"));
	Later(0.f, [] { Press(EKeys::W, true); });
	Later(3.4f, [] { Press(EKeys::W, false); });
	Picture(0.6f, TEXT("Story03-Near.png"));
	Later(0.f, [] { Press(EKeys::T, true); });
	Later(0.1f, [this] { Press(EKeys::T, false); TestTrue(TEXT("T talks"), Talk().IsOpen()); });
	Picture(2.f, TEXT("Story04-Greeting.png"));
	for (int32 Page = 0; Page < 5; ++Page) { Later(0.2f, [] { Tap(EKeys::T); }); }
	Picture(1.f, TEXT("Story05-Offer.png"));
	Later(0.f, [this, Missions] { Tap(EKeys::Enter); TestEqual(TEXT("Accepted"), int32(Missions()->GetStatus(Missions()->GetMissions()[0]->MissionTag) == EMissionStatus::Active), 1); });
	Picture(1.5f, TEXT("Story06-Accepted.png"));

	// Up close, him and his good eye.
	Later(0.f, [Kaptan]
	{
		ACameraActor* Eye = PlayedWorld()->SpawnActor<ACameraActor>();
		const FVector Head = Kaptan()->GetActorLocation() + FVector(0.f, 0.f, 12.f);
		const FVector From = Head + Kaptan()->GetActorForwardVector() * 105.f + Kaptan()->GetActorRightVector() * -22.f + FVector(0.f, 0.f, 8.f);
		Eye->SetActorLocationAndRotation(From, (Head - From).Rotation());
		Eye->GetCameraComponent()->SetFieldOfView(32.f);
		Player()->SetViewTarget(Eye);
	});
	Picture(1.5f, TEXT("Story07-Kaptan.png"), false);

	// A glass over the edge.
	const TSharedRef<int32> Broken = MakeShared<int32>(0);
	Later(0.f, [=]
	{
		Player()->SetViewTarget(Player()->GetPawn());
		Events()->Subscribe(FGameplayTag::RequestGameplayTag(TEXT("World.Event.Broken.Glass")), FOnLimanEvent::FDelegate::CreateLambda([Broken](const FLimanGameEvent&) { ++*Broken; }));
		for (TActorIterator<ABreakable> It(PlayedWorld()); It; ++It)
		{
			if (It->EventTag == FGameplayTag::RequestGameplayTag(TEXT("World.Event.Broken.Glass")))
			{
				const FVector Glass = It->GetActorLocation();
				Player()->GetPawn()->TeleportTo(Glass + FVector(-36.f, 0.f, 16.f), FRotator::ZeroRotator);
				Player()->SetControlRotation(FRotator(-25.f, 20.f, 0.f));
				break;
			}
		}
	});
	Picture(1.f, TEXT("Story08-Glass.png"));
	for (int32 Swipe = 0; Swipe < 4; ++Swipe)
	{
		Later(0.7f, [] { Press(EKeys::LeftMouseButton, true); });
		Later(0.1f, [] { Press(EKeys::LeftMouseButton, false); });
	}
	Later(0.6f, [this, Broken] { AddInfo(FString::Printf(TEXT("%d glasses broken with a paw"), *Broken)); });
	Later(0.f, [this]
	{
		for (TActorIterator<ABreakable> It(PlayedWorld()); It; ++It)
		{
			if (It->IsBroken())
			{
				TArray<UStaticMeshComponent*> Parts;
				It->GetComponents(Parts);
				ACameraActor* Eye = PlayedWorld()->SpawnActor<ACameraActor>();
				const FVector At = Parts.Last()->GetComponentLocation(), From = At + FVector(-60.f, -50.f, 55.f);
				Eye->SetActorLocationAndRotation(From, (At - From).Rotation());
				Eye->GetCameraComponent()->SetFieldOfView(50.f);
				Player()->SetViewTarget(Eye);
				return;
			}
		}
		AddError(TEXT("No glass broke"));
	});
	Picture(0.4f, TEXT("Story09-Broken.png"));
	Later(0.f, [] { Player()->SetViewTarget(Player()->GetPawn()); });

	// A cushion in the sun.
	Later(0.f, []
	{
		const ASunnySpot* Spot = *TActorIterator<ASunnySpot>(PlayedWorld());
		Player()->GetPawn()->TeleportTo(Spot->GetActorLocation() + FVector(0.f, 0.f, 24.f), FRotator(0.f, 150.f, 0.f));
		Player()->SetControlRotation(FRotator(-18.f, 60.f, 0.f));
	});
	Picture(1.2f, TEXT("Story10-Cushion.png"));
	Later(0.f, [this]
	{
		const AActor* Spot = *TActorIterator<ASunnySpot>(PlayedWorld());
		const UPosedMeshComponent* Body = Player()->GetPawn()->FindComponentByClass<UPosedMeshComponent>();
		AddInfo(FString::Printf(TEXT("On the cushion: capsule bottom %.1f, paw %.1f, away from the middle %.1f"), Player()->GetPawn()->GetActorLocation().Z - Player()->GetPawn()->GetSimpleCollisionHalfHeight(),
			Body->GetBoneLocation(TEXT("toes_l")).Z, FVector::Dist2D(Spot->GetActorLocation(), Player()->GetPawn()->GetActorLocation())));
	});
	Picture(5.f, TEXT("Story11-Loaf.png"));

	// Everything done: the house stands.
	Later(0.f, [=]
	{
		const auto Tell = [&](const TCHAR* What, int32 Times) { while (Times-- > 0) { Events()->Broadcast({ FGameplayTag::RequestGameplayTag(What), nullptr, nullptr }); } };
		PlayedWorld()->GetGameInstance()->GetSubsystem<ULimanSaveSubsystem>()->Get().GiftedPeople = { TEXT("Kemal"), TEXT("Osman") };
		Tell(TEXT("World.Event.Pet"), 10);
		for (int32 Next = 1; Next < 4; ++Next) { Missions()->StartMission(Missions()->GetMissions()[Next]); Tell(TEXT("World.Event.Broken.Glass"), 8); }
		for (TActorIterator<ASunnySpot> It(PlayedWorld()); It; ++It) { Tell(*It->EventTag.ToString(), 1); }
		Player()->GetPawn()->TeleportTo(Kaptan()->GetActorLocation() + FVector(-190.f, -60.f, 10.f), FRotator(0.f, 0.f, 0.f));
		Player()->SetControlRotation(FRotator(-12.f, 5.f, 0.f));
	});
	Picture(2.f, TEXT("Story12-House.png"));
	return true;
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
	Later(0.2f, [] { SkipStory(); });
	Picture(3.f, TEXT("Screen1-Start.png"));
	Later(0.f, [this]
	{
		Tap(EKeys::Escape);
	});
	Later(0.2f, [this] { TestTrue(TEXT("Escape pauses"), Page() == EMenuPage::Paused && PlayedWorld()->IsPaused()); });
	Picture(0.3f, TEXT("Menu4-Paused.png"));
	Later(0.f, [this] { Tap(EKeys::Escape); });
	Later(0.2f, [this] { TestTrue(TEXT("and again plays on"), Page() == EMenuPage::None && !PlayedWorld()->IsPaused()); });

	// How the game looks and runs on weaker PCs, up to how it is meant to be.
	const int32 Picked = ULimanSettings::Get().GetQuality();
	for (int32 Quality = 0; Quality < 4; ++Quality)
	{
		Later(0.f, [Quality] { Visit(TEXT("Zeynep"), 420.f); ULimanSettings::Get().SetQuality(Quality); });
		const TSharedRef<TPair<double, uint64>> Timer = MakeShared<TPair<double, uint64>>(0.0, 0);
		Later(3.f, [Timer] { *Timer = { FPlatformTime::Seconds(), GFrameCounter }; });
		Later(2.f, [this, Timer, Quality]
		{
			AddInfo(FString::Printf(TEXT("Graphics quality %d: %.0f frames per second"), Quality, (GFrameCounter - Timer->Value) / (FPlatformTime::Seconds() - Timer->Key)));
		});
		Picture(0.f, *FString::Printf(TEXT("Quality%d.png"), Quality));
	}
	Later(0.f, [Picked] { ULimanSettings::Get().SetQuality(Picked); });

	Later(0.f, [] { Visit(TEXT("Elif"), 230.f); });
	Later(1.f, [] { Press(EKeys::E, true); });
	Picture(0.25f, TEXT("Screen2-Meow.png"));
	Later(0.f, [] { Press(EKeys::E, false); });
	Later(1.f, [] { Visit(TEXT("Elif"), 75.f); });
	Later(0.5f, [] { Press(EKeys::F, true); });
	Picture(1.5f, TEXT("Screen3-Rub.png"));
	Until(12.f, [] { return Pets() == TEXT("1 / 10"); });
	Picture(1.2f, TEXT("Screen4-Pet.png"));
	Later(0.f, [this]
	{
		TestEqual(TEXT("Rubbing Elif's legs with real keys earns a pet"), Pets(), FString(TEXT("1 / 10")));
		Press(EKeys::F, false);
		Visit(TEXT("Kemal"), 200.f);
	});
	Picture(1.f, TEXT("Screen5-Grumpy.png"));
	Later(0.f, []
	{
		Visit(TEXT("Osman"), 260.f);
		for (int32 Pet = 1; Pet < 10; ++Pet)
		{
			PlayedWorld()->GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast({ LimanTags::World_Event_Pet, nullptr, nullptr });
		}
	});
	Picture(1.f, TEXT("Screen6-Complete.png"));
	return true;
}

/** The book, opened with its own keys: both pages early on, and later when more is going on. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBookScreenTest, "LimanScreen.Book", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI)
bool FBookScreenTest::RunTest(const FString& Parameters)
{
	UTEST_NOT_NULL("The game is running", PlayedWorld());
	FAssetCompilingManager::Get().FinishAllCompilation();
	const auto Book = []() -> FLimanBook& { return CastChecked<ALimanPlayerController>(Player())->GetBook(); };
	const auto Missions = [] { return PlayedWorld()->GetGameInstance()->GetSubsystem<UMissionSubsystem>(); };
	const auto Tell = [](const TCHAR* Event) { PlayedWorld()->GetGameInstance()->GetSubsystem<UGameEventSubsystem>()->Broadcast({ FGameplayTag::RequestGameplayTag(Event), nullptr, nullptr }); };
	Later(9.f, [] { Tap(EKeys::Enter); });
	Later(0.5f, [] { while (Talk().IsOpen()) { Talk().Handle(EMenuInput::Choose); } });
	Later(1.f, [] { Tap(EKeys::Q); });
	Later(0.3f, [this, Book] { TestTrue(TEXT("Q opens the missions"), Book().GetPage() == EBookPage::Missions); });
	Picture(0.3f, TEXT("Book1-New.png"));
	Later(0.2f, [] { Tap(EKeys::Q); });
	Later(0.3f, [this, Book, Missions, Tell]
	{
		TestFalse(TEXT("Q closes it"), Book().IsOpen() || PlayedWorld()->IsPaused());
		for (const int32 Which : { 0, 1 }) { TestTrue(TEXT("Accepted"), Missions()->StartMission(Missions()->GetMissions()[Which])); }
		for (int32 Pet = 0; Pet < 4; ++Pet) { Tell(TEXT("World.Event.Pet")); }
	});
	Picture(0.5f, TEXT("Book2-Play.png"));
	Later(0.2f, [] { Tap(EKeys::Q); });
	Picture(0.5f, TEXT("Book3-Missions.png"));
	Later(0.2f, [] { Tap(EKeys::Down); });
	Later(0.2f, [this, Book] { TestEqual(TEXT("Down goes to the next"), Book().GetSelected(), 1); });
	Picture(0.3f, TEXT("Book4-Second.png"));
	Later(0.2f, [] { Tap(EKeys::Enter); });
	Later(0.2f, [this, Missions] { TestTrue(TEXT("Enter shows it while playing"), Missions()->GetFocusedMission() == Missions()->GetMissions()[1]->MissionTag); Tap(EKeys::M); });
	Later(0.2f, [this, Book] { TestTrue(TEXT("M turns to the map"), Book().GetPage() == EBookPage::Map); });
	Picture(0.5f, TEXT("Book5-Map.png"));
	Later(0.2f, [] { Tap(EKeys::Enter); });
	Picture(0.5f, TEXT("Book5-WholeMap.png"));
	Later(0.2f, [] { Tap(EKeys::Escape); });
	Later(0.3f, [this, Book, Missions, Tell]
	{
		TestFalse(TEXT("Escape closes the book, and does not pause"), Book().IsOpen() || CastChecked<ALimanPlayerController>(Player())->IsMenuOpen());
		for (int32 Pet = 0; Pet < 8; ++Pet) { Tell(TEXT("World.Event.Pet")); }
		for (int32 Which = 2; Which < Missions()->GetMissions().Num(); ++Which)
		{
			if (Missions()->CanStart(*Missions()->GetMissions()[Which])) { Missions()->StartMission(Missions()->GetMissions()[Which]); Missions()->Follow(Missions()->GetMissions()[Which]->MissionTag); }
		}
	});
	Later(0.5f, [] { Tap(EKeys::M); });
	Picture(0.5f, TEXT("Book6-MapLater.png"));
	Later(0.2f, [] { Tap(EKeys::Q); });
	Picture(0.5f, TEXT("Book7-Later.png"));
	Later(0.2f, [] { Tap(EKeys::Escape); });
	return true;
}

#endif
