#include "Tests/Snapshot.h"
#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cat/CatCharacter.h"
#include "Cat/CatMovementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatSteps.h"
#include "Components/BoxComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Core/LimanGameMode.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NPC/HumanCharacter.h"
#include "NPC/HumanPoseComponent.h"
#include "NPC/MissionGiver.h"
#include "World/TrinketPickup.h"
#include "World/WaterReturnVolume.h"

// Pictures for a person to look at. Not part of the normal run: see Tools/run-tests.ps1.

namespace
{
	/** A plain floor in the sun of the harbor. */
	struct FStudio : FTestGame
	{
		FStudio()
			: FTestGame(TEXT("Studio"))
			, World(*Instance->GetWorld())
		{
			AStaticMeshActor* Floor = SpawnBox(FVector(0.f, 0.f, -50.f), FVector(4000.f, 4000.f, 100.f));
			Floor->GetStaticMeshComponent()->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial")));
			LimanSnapshot::AddSun(World, FRotator(-42.f, 165.f, 0.f), 5.f);
			World.SpawnActor<ASkyAtmosphere>();
			USkyLightComponent* Sky = World.SpawnActor<ASkyLight>()->GetLightComponent();
			Sky->SetMobility(EComponentMobility::Movable);
			Sky->bRealTimeCapture = true;
			Sky->SetIntensity(1.3f);
			Sky->MarkRenderStateDirty();
		}

		template <typename T>
		T* Add(const TCHAR* Blueprint, const FVector& At, float Yaw = 0.f) const
		{
			FActorSpawnParameters Always;
			Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return World.SpawnActor<T>(Blueprint ? LoadClass<T>(nullptr, Blueprint) : T::StaticClass(), At, FRotator(0.f, Yaw, 0.f), Always);
		}

		UWorld& World;
	};

	const TCHAR* CatBlueprint = TEXT("/Game/Cat/BP_Cat.BP_Cat_C");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatLookTest, "LimanVisual.CatPoses", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FCatLookTest::RunTest(const FString& Parameters)
{
	FStudio Studio;
	UWorld& World = Studio.World;
	ACatCharacter* Cat = Studio.Add<ACatCharacter>(CatBlueprint, FVector(0.f, 0.f, 14.f));
	UTEST_NOT_NULL("BP_Cat", Cat);
	UCatPoseComponent* Body = Cat->FindComponentByClass<UCatPoseComponent>();

	// Eight moments of each gait, then everything else a cat does.
	const auto Moving = [](float Speed, float Stride)
	{
		FCatSteps Steps;
		FTransform Ground = FTransform::Identity;
		Steps.Stand(Ground);
		for (int32 Frame = 0; Frame < 600 && (Frame < 240 || FMath::Abs(Steps.Stride - Stride) > 0.02f); ++Frame)
		{
			Ground.AddToTranslation(FVector(Speed / 240.f, 0.f, 0.f));
			Steps.Advance(1.f / 240.f, Ground, FVector(Speed, 0.f, 0.f), 0.f, [](const FVector&) { return 0.f; });
		}
		FCatPoseInput In;
		In.Speed = Speed;
		In.Time = Stride;
		Steps.Tell(In, Ground);
		return In;
	};
	TArray<FCatPoseInput> Poses;
	for (const float Speed : { 100.f, 240.f, 420.f })
	{
		for (int32 Moment = 0; Moment < 8; ++Moment)
		{
			Poses.Add(Moving(Speed, Moment / 8.f + 0.03f));
		}
	}
	Poses.Add(FCatPoseInput());
	Poses.Add(Moving(60.f, 0.2f));
	Poses.Last().Crouch = 1.f;
	Poses.AddDefaulted_GetRef().Loaf = 1.f;
	Poses.AddDefaulted_GetRef().Groom = 1.f;
	Poses.AddDefaulted_GetRef().Purr = 1.f;
	Poses.AddDefaulted_GetRef().Swipe = 1.f;
	Poses.AddDefaulted_GetRef().Gather = 1.f;
	Poses.Last().Look.Pitch = 45.f;
	Poses.AddDefaulted_GetRef().Gather = 0.8f; // looking down over an edge
	Poses.Last().Look.Pitch = -34.f;

	const FIntPoint Size(360, 230);
	const auto Photograph = [&](float Side) { return LimanSnapshot::Take(World, FVector(25.f, 200.f * Side, 30.f), FVector(-6.f, 0.f, 16.f), Size, 24.f); };
	TArray<TArray<FColor>> Pictures;
	for (const FCatPoseInput& Pose : Poses)
	{
		Body->Apply(CatPose::Compute(Pose));
		Pictures.Add(Photograph(Pose.Groom + Pose.Swipe > 0.f ? 1.f : -1.f)); // from the side of the busy paw
	}
	TestTrue(TEXT("Saved/Pictures/CatPoses.png"), LimanSnapshot::SaveSheet(TEXT("CatPoses"), Pictures, Size, 8));
	return true;
}

// Eyes from open to closed, then a walk of some length from where the player sees it, and last someone to greet.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatMoodLookTest, "LimanVisual.CatMoods", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FCatMoodLookTest::RunTest(const FString& Parameters)
{
	FStudio Studio;
	ACatCharacter* Cat = Studio.Add<ACatCharacter>(CatBlueprint, FVector(0.f, 0.f, 14.f));
	UTEST_NOT_NULL("BP_Cat", Cat);
	UCatPoseComponent* Body = Cat->FindComponentByClass<UCatPoseComponent>();
	const FIntPoint Size(420, 340);
	TArray<TArray<FColor>> Pictures;
	for (const float Time : { -1.f, 0.f, 0.13f, 2.6f, 0.75f }) // awake, starting to close, half, content, closed
	{
		FCatPoseInput Mood;
		Mood.Purr = Time < 0.f ? 0.f : 1.f;
		Mood.Time = FMath::Max(Time, 0.f);
		const FCatPose Pose = CatPose::Compute(Mood);
		Body->Apply(Pose);
		const FVector Head = Body->GetComponentTransform().TransformPosition(Pose.Bones[CatBone::head].GetLocation());
		Pictures.Add(LimanSnapshot::Take(Studio.World, Head + FVector(62.f, -16.f, 2.f), Head + FVector(4.f, 0.f, 0.f), Size, 14.f));
	}
	FCatSteps Steps;
	FCatTail Tail(3);
	FTransform Ground = FTransform::Identity;
	Steps.Stand(Ground);
	FCatPoseInput In;
	In.Speed = 100.f;
	for (int32 Shot = 0; Shot < 15; ++Shot)
	{
		for (int32 Frame = 0; Frame < 67; ++Frame)
		{
			Ground.AddToTranslation(FVector(In.Speed / 60.f, 0.f, 0.f));
			Steps.Advance(1.f / 60.f, Ground, FVector(In.Speed, 0.f, 0.f), 0.f, [](const FVector&) { return 0.f; });
			Tail.Advance(1.f / 60.f, 0.f, Shot >= 13);
			In.Time += 1.f / 60.f;
		}
		Steps.Tell(In, Ground);
		In.TailRaise = Tail.Raise;
		In.TailSwing = Tail.Swing;
		Body->Apply(CatPose::Compute(In));
		Pictures.Add(LimanSnapshot::Take(Studio.World, FVector(-150.f, Shot < 5 ? -170.f : -60.f, 62.f), FVector(-6.f, 0.f, 18.f), Size, 26.f));
	}
	TestTrue(TEXT("Saved/Pictures/CatMoods.png"), LimanSnapshot::SaveSheet(TEXT("CatMoods"), Pictures, Size, 5));
	return true;
}

// Real jumps, one row each: up a table, a hop, out of a sprint, at the water when the player keeps pushing, and onto a boat.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatJumpLookTest, "LimanVisual.CatJumps", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FCatJumpLookTest::RunTest(const FString& Parameters)
{
	struct FTry { float Table; bool bWater, bSprint; float Run, Between; FVector Camera; };
	const FTry Tries[] = {
		{ 71.f, false, false, 0.f, 0.13f, FVector(30.f, -330.f, 60.f) },
		{ 0.f, false, false, 0.f, 0.11f, FVector(30.f, -330.f, 60.f) },
		{ 0.f, false, true, 0.9f, 0.08f, FVector(60.f, -330.f, 45.f) },
		{ 0.f, true, false, 1.f, 0.27f, FVector(20.f, -330.f, 50.f) },
		{ 50.f, true, false, 1.2f, 0.16f, FVector(110.f, -620.f, 60.f) }
	};
	const FIntPoint Size(360, 300);
	TArray<TArray<FColor>> Pictures;
	for (const FTry& Try : Tries)
	{
		FStudio Studio;
		const UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
		if (Try.Table > 0.f && Try.bWater) // a boat, two metres off and lower than the quay
		{
			Studio.SpawnBox(FVector(400.f, 0.f, Try.Table / 2.f), FVector(200.f, 200.f, Try.Table))->GetStaticMeshComponent()->SetMaterial(0, const_cast<UMaterialInterface*>(Plain));
		}
		else if (Try.Table > 0.f)
		{
			Studio.SpawnBox(FVector(85.f, 0.f, Try.Table - 2.f), FVector(80.f, 90.f, 4.f))->GetStaticMeshComponent()->SetMaterial(0, const_cast<UMaterialInterface*>(Plain));
		}
		FVector From(0.f, 0.f, 14.f);
		if (Try.bWater)
		{
			Studio.SpawnBox(FVector(-300.f, 0.f, 60.f), FVector(800.f, 400.f, 120.f))->GetStaticMeshComponent()->SetMaterial(0, const_cast<UMaterialInterface*>(Plain));
			Studio.Add<AWaterReturnVolume>(nullptr, FVector(700.f, 0.f, 10.f))->FindComponentByClass<UBoxComponent>()->SetBoxExtent(FVector(600.f, 600.f, 10.f));
			From = FVector(0.f, 0.f, 134.f);
		}
		ACatCharacter* Cat = Studio.Add<ACatCharacter>(CatBlueprint, From);
		UTEST_NOT_NULL("BP_Cat", Cat);
		Cat->GetCatMovement()->bRunPhysicsWithNoController = true;
		Cat->GetCatMovement()->bWantsToSprint = Try.bSprint;
		Studio.BeginPlay();
		const auto Push = [&] { if (Try.Run > 0.f) { Cat->AddMovementInput(FVector::ForwardVector); } };
		Studio.Run(0.3f);
		Studio.Run(Try.Run, Push);
		const FVector Here = Try.bWater ? FVector(90.f, 0.f, 120.f) : FVector(Cat->GetActorLocation().X, 0.f, 0.f);
		if (!Try.bWater) { Cat->Jump(); }
		for (int32 Shot = 0; Shot < 10; ++Shot)
		{
			const FVector At = Here + (Try.bSprint ? FVector(110.f, 0.f, 30.f) : Try.bWater ? FVector(Try.Table > 0.f ? 110.f : 0.f, 0.f, 5.f) : FVector(35.f, 0.f, 45.f));
			Pictures.Add(LimanSnapshot::Take(Studio.World, Here + Try.Camera + (Try.bSprint ? FVector(50.f, -120.f, 0.f) : FVector::ZeroVector), At, Size, 34.f));
			Studio.Run(Try.Between, Push);
		}
	}
	TestTrue(TEXT("Saved/Pictures/CatJumps.png"), LimanSnapshot::SaveSheet(TEXT("CatJumps"), Pictures, Size, 10));
	return true;
}

namespace
{
	const TCHAR* Townspeople[] = { TEXT("Ayse"), TEXT("Kemal"), TEXT("Elif"), TEXT("Osman"), TEXT("Zeynep"), TEXT("Deniz") };

	UHumanPoseComponent* AddPerson(const FStudio& Studio, const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/NPC/BP_%s.BP_%s_C"), Name, Name);
		const AHumanCharacter* Person = Studio.Add<AHumanCharacter>(*Path, FVector(0.f, 0.f, 90.f));
		return Person ? Person->FindComponentByClass<UHumanPoseComponent>() : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPeopleLookTest, "LimanVisual.People", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FPeopleLookTest::RunTest(const FString& Parameters)
{
	FStudio Studio;
	FHumanPoseInput Poses[6];
	Poses[0].Speed = 110.f; Poses[0].Stride = 0.02f;
	Poses[1].Huff = 1.f; Poses[1].Brows = Poses[1].Smile = -1.f;
	Poses[2].Pet = 1.f; Poses[2].Reach[1] = 1.f; Poses[2].Smile = 1.f; Poses[2].Look = 1.f; Poses[2].Seen = FVector(42.f, 6.f, 30.f);
	Poses[3].Speed = 110.f; Poses[3].Stride = 0.3f;
	Poses[4].Look = 1.f; Poses[4].Seen = FVector(90.f, -45.f, 30.f); Poses[4].Smile = 0.5f; Poses[4].Brows = 1.f;
	const FIntPoint Size(460, 780);
	TArray<TArray<FColor>> Pictures;
	for (int32 Who = 0; Who < 6; ++Who)
	{
		UHumanPoseComponent* Body = AddPerson(Studio, Townspeople[Who]);
		UTEST_NOT_NULL("A person", Body);
		Poses[Who].Front = Body->Front;
		Body->Apply(HumanPose::Compute(Poses[Who]));
		AActor* Extra = nullptr;
		if (Poses[Who].Pet > 0.f)
		{
			ACatCharacter* Cat = Studio.Add<ACatCharacter>(CatBlueprint, FVector(46.f, 4.f, 14.f), 90.f);
			FCatPoseInput Happy;
			Happy.Purr = 1.f;
			Cat->FindComponentByClass<UCatPoseComponent>()->Apply(CatPose::Compute(Happy));
			Extra = Cat;
		}
		else if (Poses[Who].Look > 0.f)
		{
			Extra = Studio.Add<ATrinketPickup>(TEXT("/Game/NPC/BP_Trinket.BP_Trinket_C"), FVector(90.f, -45.f, 30.f), -40.f);
		}
		Pictures.Add(LimanSnapshot::Take(Studio.World, FVector(360.f, -190.f, 130.f), FVector(10.f, 0.f, 88.f), Size, 27.f));
		Body->GetOwner()->Destroy();
		if (Extra)
		{
			Extra->Destroy();
		}
	}
	TestTrue(TEXT("Saved/Pictures/People.png"), LimanSnapshot::SaveSheet(TEXT("People"), Pictures, Size, 6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPeoplePosesTest, "LimanVisual.PeoplePoses", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FPeoplePosesTest::RunTest(const FString& Parameters)
{
	FStudio Studio;
	TArray<FHumanPoseInput> Poses;
	for (int32 Step = 0; Step < 8; ++Step)
	{
		FHumanPoseInput& In = Poses.AddDefaulted_GetRef();
		In.Speed = 110.f;
		In.Stride = Step / 8.f;
	}
	Poses.AddDefaulted(8);
	Poses[9].Huff = Poses[10].Huff = 1.f;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FHumanPoseInput& In = Poses[11 + Side];
		In.Pet = In.Reach[Side] = 1.f;
		In.Cat = FVector(42.f, Side == 0 ? -10.f : 6.f, 27.f);
	}
	Poses[13].Pet = 0.5f;
	Poses[14].Pet = 1.f;
	Poses[15].Pet = Poses[15].Reach[1] = 1.f;
	Poses[15].Cat = FVector(18.f, 44.f, 27.f);
	Poses[15].Twist = HumanPose::TwistFor(Poses[15].Cat);
	const FIntPoint Size(360, 560);
	TArray<TArray<FColor>> Pictures;
	UHumanPoseComponent* Body = AddPerson(Studio, TEXT("Kemal"));
	UTEST_NOT_NULL("A person", Body);
	for (int32 Index = 0; Index < Poses.Num(); ++Index)
	{
		Poses[Index].Front = Body->Front;
		Body->Apply(HumanPose::Compute(Poses[Index]));
		const bool bAhead = Index == 8 || Index == 9 || Index == 11 || Index == 12;
		Pictures.Add(LimanSnapshot::Take(Studio.World, bAhead ? FVector(330.f, 170.f, 120.f) : FVector(60.f, 400.f, 110.f), FVector(0.f, 0.f, 88.f), Size, 28.f));
	}
	TestTrue(TEXT("Saved/Pictures/PeoplePoses.png"), LimanSnapshot::SaveSheet(TEXT("PeoplePoses"), Pictures, Size, 8));
	return true;
}

/** Everyone bending down to a cat, step by step, where one piece of clothing could come through another. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBendingLookTest, "LimanVisual.Bending", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FBendingLookTest::RunTest(const FString& Parameters)
{
	FStudio Studio;
	const FIntPoint Size(330, 330);
	TArray<TArray<FColor>> Pictures;
	for (const TCHAR* Name : Townspeople)
	{
		UHumanPoseComponent* Body = AddPerson(Studio, Name);
		UTEST_NOT_NULL("A person", Body);
		for (const float Pet : { 0.f, 0.2f, 0.4f, 0.6f, 0.8f, 1.f })
		{
			FHumanPoseInput In;
			In.Front = Body->Front;
			In.Pet = Pet;
			Body->Apply(HumanPose::Compute(In));
			const float Hips = FMath::Lerp(88.f, 52.f, Pet);
			Pictures.Add(LimanSnapshot::Take(Studio.World, FVector(330.f, -190.f, Hips), FVector(8.f, 0.f, Hips), Size, 17.f));
		}
		Body->GetOwner()->Destroy();
	}
	TestTrue(TEXT("Saved/Pictures/Bending.png"), LimanSnapshot::SaveSheet(TEXT("Bending"), Pictures, Size, 6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFacesLookTest, "LimanVisual.Faces", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FFacesLookTest::RunTest(const FString& Parameters)
{
	FStudio Studio;
	FHumanPoseInput Moods[2];
	Moods[1].Look = 1.f; Moods[1].Smile = 1.f; Moods[1].Brows = 0.4f; Moods[1].Seen = FVector(100.f, -60.f, 60.f);
	const FIntPoint Size(460, 520);
	TArray<TArray<FColor>> Pictures;
	for (const FHumanPoseInput& Mood : Moods)
	{
		for (const TCHAR* Name : Townspeople)
		{
			UHumanPoseComponent* Body = AddPerson(Studio, Name);
			UTEST_NOT_NULL("A person", Body);
			Body->Apply(HumanPose::Compute(Mood));
			const float Face = 161.f * Body->GetComponentScale().Z;
			Pictures.Add(LimanSnapshot::Take(Studio.World, FVector(120.f, -52.f, Face - 4.f), FVector(4.f, 0.f, Face), Size, 18.f));
			Body->GetOwner()->Destroy();
		}
	}
	TestTrue(TEXT("Saved/Pictures/Faces.png"), LimanSnapshot::SaveSheet(TEXT("Faces"), Pictures, Size, 6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarborLookTest, "LimanVisual.Harbor", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FHarborLookTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("HarborLook"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(1.f);
	UWorld& World = *Game.Instance->GetWorld();
	const APlayerCameraManager* Camera = Game.Instance->GetFirstLocalPlayerController()->PlayerCameraManager;
	const FVector Eye = Camera->GetCameraLocation();

	struct FView { FVector From, At; float Field; };
	const FView Views[] = {
		{ Eye, Eye + Camera->GetCameraRotation().Vector() * 100.f, 80.f }, // what the player sees first
		{ FVector(-7500.f, -4500.f, 2600.f), FVector(1200.f, -300.f, 0.f), 60.f },
		{ FVector(850.f, -4300.f, 170.f), FVector(1000.f, 0.f, 120.f), 75.f },
		{ FVector(1950.f, 2100.f, 520.f), FVector(3600.f, -1200.f, 380.f), 75.f },
		{ FVector(-4600.f, -1100.f, 170.f), FVector(-1000.f, -600.f, 250.f), 75.f },
		{ FVector(-600.f, 5200.f, 220.f), FVector(-1100.f, 0.f, 60.f), 75.f }
	};
	const FIntPoint Size(800, 450);
	TArray<TArray<FColor>> Pictures;
	for (const FView& View : Views)
	{
		Pictures.Add(LimanSnapshot::Take(World, View.From, View.At, Size, View.Field, /*bLevelExposure*/ true));
	}
	TestTrue(TEXT("Saved/Pictures/Harbor.png"), LimanSnapshot::SaveSheet(TEXT("Harbor"), Pictures, Size, 2));
	return true;
}

/** The harbor from straight above, as colors and as heights, for Tools/blender/paint_map.py to paint the map from. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapLookTest, "LimanVisual.Map", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FMapLookTest::RunTest(const FString& Parameters)
{
	// Seen from this high, Nanite would leave out details of 15 cm, and the tiles sink into the roofs.
	IConsoleVariable* Nanite = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite"));
	Nanite->Set(0, ECVF_SetByCode);
	ON_SCOPE_EXIT { Nanite->Set(1, ECVF_SetByCode); };
	FTestGame Game(TEXT("MapLook"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(1.f);
	UWorld& World = *Game.Instance->GetWorld();
	const ALimanGameMode* Mode = World.GetAuthGameMode<ALimanGameMode>();
	UTEST_TRUE("The map has a size", Mode->MapWidth > 0.f);
	for (TActorIterator<APawn> It(&World); It; ++It) { It->SetActorHiddenInGame(true); }
	for (TActorIterator<AMissionGiver> It(&World); It; ++It) { It->SetActorHiddenInGame(true); }
	bool bCalm = false; // A crest of a wave would be painted as an island.
	for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
	{
		const FString Piece = GetNameSafe(It->GetStaticMeshComponent()->GetStaticMesh());
		if (Piece == TEXT("SM_Umbrella") || Piece == TEXT("SM_Wires") || Piece == TEXT("SM_MosaicLamps")) // They would cover the bazaar.
		{
			It->SetActorHiddenInGame(true);
		}
		if (Piece == TEXT("SM_Sea"))
		{
			It->GetStaticMeshComponent()->CreateDynamicMaterialInstance(0)->SetScalarParameterValue(TEXT("Height"), 0.f);
			bCalm = true;
		}
	}
	UTEST_TRUE("The sea lies still", bCalm);

	constexpr int32 Size = 2048;
	const FVector Above(Mode->MapMiddle.X, Mode->MapMiddle.Y, 20000.f);
	const auto Look = [&](ESceneCaptureSource Source, ETextureRenderTargetFormat Format)
	{
		UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>();
		Target->RenderTargetFormat = Format;
		Target->InitAutoFormat(Size, Size);
		ASceneCapture2D* Camera = World.SpawnActor<ASceneCapture2D>(Above, FRotator(-90.f, 0.f, 0.f));
		USceneCaptureComponent2D* Capture = Camera->GetCaptureComponent2D();
		Capture->bCaptureEveryFrame = false;
		Capture->ProjectionType = ECameraProjectionMode::Orthographic;
		Capture->OrthoWidth = Mode->MapWidth;
		Capture->bAutoCalculateOrthoPlanes = false;
		Capture->CaptureSource = Source;
		Capture->TextureTarget = Target;
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			FAssetCompilingManager::Get().FinishAllCompilation();
			World.SendAllEndOfFrameUpdates();
			Capture->CaptureScene();
			FlushRenderingCommands();
		}
		Camera->Destroy();
		return Target;
	};
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Map");
	TArray<FColor> Colors;
	Look(SCS_BaseColor, RTF_RGBA8_SRGB)->GameThread_GetRenderTargetResource()->ReadPixels(Colors);
	TArray<FLinearColor> Depths;
	Look(SCS_SceneDepth, RTF_RGBA32f)->GameThread_GetRenderTargetResource()->ReadLinearColorPixels(Depths);
	UTEST_EQUAL("Every place has a height", Depths.Num(), Size * Size);
	TArray<FColor> Heights;
	Heights.Reserve(Depths.Num());
	float Lowest = MAX_flt, Highest = -MAX_flt;
	for (int32 Index = 0; Index < Depths.Num(); ++Index)
	{
		Colors[Index].A = 255;
		const float Height = Above.Z - Depths[Index].R;
		Lowest = FMath::Min(Lowest, Height);
		Highest = FMath::Max(Highest, Height);
		const int32 Steps = FMath::Clamp(FMath::RoundToInt((Height + 2000.f) * 10.f), 0, 65535); // mm above -20 m, in red and green
		Heights.Add(FColor(uint8(Steps >> 8), uint8(Steps & 255), 0, 255));
	}
	AddInfo(FString::Printf(TEXT("From %.0f to %.0f cm high"), Lowest, Highest));
	TestTrue(TEXT("Not all at one height"), Highest - Lowest > 100.f);
	TestTrue(TEXT("Saved/Map/Colors.png"), FImageUtils::SaveImageByExtension(*(Folder / TEXT("Colors.png")), FImageView(Colors.GetData(), Size, Size)));
	TestTrue(TEXT("Saved/Map/Heights.png"), FImageUtils::SaveImageByExtension(*(Folder / TEXT("Heights.png")), FImageView(Heights.GetData(), Size, Size)));
	return true;
}

#endif
