#include "Tests/Snapshot.h"
#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cat/CatCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "Cat/CatPoseComponent.h"
#include "Cat/CatSteps.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Core/LimanGameMode.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "NPC/HumanCharacter.h"
#include "NPC/HumanPoseComponent.h"
#include "NPC/MissionGiver.h"
#include "World/TrinketPickup.h"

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
			LimanSnapshot::AddSun(World, FRotator(-42.f, 165.f, 0.f), 7.f);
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
			return World.SpawnActor<T>(LoadClass<T>(nullptr, Blueprint), At, FRotator(0.f, Yaw, 0.f), Always);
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
	for (const float Speed : { 100.f, 300.f, 750.f })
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
	for (const float VerticalSpeed : { 500.f, -500.f })
	{
		FCatPoseInput& Jump = Poses.AddDefaulted_GetRef();
		Jump.Air = 1.f;
		Jump.VerticalSpeed = VerticalSpeed;
	}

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPeopleLookTest, "LimanVisual.People", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FPeopleLookTest::RunTest(const FString& Parameters)
{
	FStudio Studio;
	struct FLook { const TCHAR* Head; FLinearColor Shirt, Trousers; FHumanPoseInput Pose; };
	const auto Pose = [](float Speed, float Stride, float Look, float Pet, float Huff)
	{
		FHumanPoseInput In;
		In.Speed = Speed; In.Stride = Stride; In.Look = Look; In.Pet = Pet; In.Huff = Huff;
		In.Reach[1] = 1.f;
		return In;
	};
	const FLook Looks[] = {
		{ TEXT("Ayse"), FLinearColor(0.35f, 0.42f, 0.2f), FLinearColor(0.25f, 0.12f, 0.16f), Pose(110.f, 0.1f, 0.f, 0.f, 0.f) },
		{ TEXT("Kemal"), FLinearColor(0.05f, 0.12f, 0.25f), FLinearColor(0.16f, 0.13f, 0.08f), Pose(0.f, 0.f, 0.f, 0.f, 1.f) },
		{ TEXT("Elif"), FLinearColor(0.75f, 0.45f, 0.08f), FLinearColor(0.06f, 0.12f, 0.28f), Pose(0.f, 0.f, 0.f, 1.f, 0.f) },
		{ TEXT("Osman"), FLinearColor(0.5f, 0.47f, 0.4f), FLinearColor(0.07f, 0.06f, 0.06f), Pose(110.f, 0.6f, 0.f, 0.f, 0.f) },
		{ TEXT("Zeynep"), FLinearColor(0.1f, 0.35f, 0.33f), FLinearColor(0.5f, 0.45f, 0.35f), Pose(0.f, 0.f, 1.f, 0.f, 0.f) },
		{ TEXT("Deniz"), FLinearColor(0.8f, 0.78f, 0.72f), FLinearColor(0.12f, 0.25f, 0.4f), Pose(0.f, 0.f, 0.f, 0.f, 0.f) }
	};
	const FIntPoint Size(320, 540);
	TArray<TArray<FColor>> Pictures;
	for (const FLook& Look : Looks)
	{
		AHumanCharacter* Person = Studio.Add<AHumanCharacter>(TEXT("/Game/NPC/BP_Person.BP_Person_C"), FVector(0.f, 0.f, 90.f));
		UTEST_NOT_NULL("BP_Person", Person);
		UHumanPoseComponent* Body = Person->FindComponentByClass<UHumanPoseComponent>();
		Body->HeadMesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/NPC/SM_Head%s"), Look.Head));
		UTEST_NOT_NULL("Head", Body->HeadMesh.Get());
		Body->Shirt = Look.Shirt;
		Body->Trousers = Look.Trousers;
		Body->Apply(HumanPose::Compute(Look.Pose));
		AActor* Extra = nullptr;
		if (Look.Pose.Pet > 0.f)
		{
			ACatCharacter* Cat = Studio.Add<ACatCharacter>(CatBlueprint, FVector(46.f, 4.f, 14.f), 90.f);
			FCatPoseInput Happy;
			Happy.Purr = 1.f;
			Cat->FindComponentByClass<UCatPoseComponent>()->Apply(CatPose::Compute(Happy));
			Extra = Cat;
		}
		else if (Look.Pose.Look > 0.f)
		{
			Extra = Studio.Add<ATrinketPickup>(TEXT("/Game/NPC/BP_Trinket.BP_Trinket_C"), FVector(90.f, -45.f, 30.f), -40.f);
		}
		Pictures.Add(LimanSnapshot::Take(Studio.World, FVector(360.f, -190.f, 130.f), FVector(10.f, 0.f, 90.f), Size, 27.f));
		Person->Destroy();
		if (Extra)
		{
			Extra->Destroy();
		}
	}
	TestTrue(TEXT("Saved/Pictures/People.png"), LimanSnapshot::SaveSheet(TEXT("People"), Pictures, Size, 6));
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
	FTestGame Game(TEXT("MapLook"));
	UTEST_TRUE("The map opens", Game.OpenMap(TEXT("/Game/Maps/L_Harbor?Play")));
	Game.Run(1.f);
	UWorld& World = *Game.Instance->GetWorld();
	const ALimanGameMode* Mode = World.GetAuthGameMode<ALimanGameMode>();
	UTEST_TRUE("The map has a size", Mode->MapWidth > 0.f);
	for (TActorIterator<APawn> It(&World); It; ++It) { It->SetActorHiddenInGame(true); }
	for (TActorIterator<AMissionGiver> It(&World); It; ++It) { It->SetActorHiddenInGame(true); }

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
