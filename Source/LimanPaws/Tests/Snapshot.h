#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AssetCompilingManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "ContentStreaming.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/UObjectIterator.h"

/** Takes pictures of a level without a window, so looks can be checked by looking. */
namespace LimanSnapshot
{
	inline void AddSun(UWorld& World, const FRotator& Direction, float Strength)
	{
		ADirectionalLight* Sun = World.SpawnActor<ADirectionalLight>();
		Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Sun->SetActorRotation(Direction); // Spawning with a rotation would add it to the light's own tilt.
		Sun->GetLightComponent()->SetIntensity(Strength);
		Sun->GetLightComponent()->SetCastShadows(Direction.Pitch < 0.f);
		Cast<UDirectionalLightComponent>(Sun->GetLightComponent())->SetAtmosphereSunLight(true);
	}

	/** bLevelExposure uses the brightness set in the level; otherwise it is fixed, for levels without any. */
	inline TArray<FColor> Take(UWorld& World, const FVector& From, const FVector& At, FIntPoint Size, float FieldOfView = 35.f, bool bLevelExposure = false)
	{
		UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>();
		Target->RenderTargetFormat = RTF_RGBA8;
		Target->InitAutoFormat(Size.X, Size.Y);
		ASceneCapture2D* Camera = World.SpawnActor<ASceneCapture2D>(From, (At - From).Rotation());
		USceneCaptureComponent2D* Capture = Camera->GetCaptureComponent2D();
		Capture->bCaptureEveryFrame = false;
		Capture->bAlwaysPersistRenderingState = true;
		Capture->CaptureSource = SCS_FinalColorLDR;
		Capture->TextureTarget = Target;
		Capture->FOVAngle = FieldOfView;
		if (!bLevelExposure)
		{
			Capture->PostProcessSettings.bOverride_AutoExposureMethod = true;
			Capture->PostProcessSettings.AutoExposureMethod = AEM_Manual;
			Capture->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
			Capture->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
		}
		// Meshes and shaders are prepared in the background, and are not drawn until they are ready.
		// Drawing once asks for the shaders that are missing.
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			FAssetCompilingManager::Get().FinishAllCompilation();
			World.SendAllEndOfFrameUpdates();
			Capture->CaptureScene();
			FlushRenderingCommands();
		}
		FAssetCompilingManager::Get().FinishAllCompilation();
		// Textures come in blurry at first, and nobody asks for the rest without a player.
		for (TObjectIterator<UTexture2D> It; It; ++It)
		{
			It->SetForceMipLevelsToBeResident(60.f);
		}
		IStreamingManager::Get().StreamAllResources(10.f);
		// Lighting and anti-aliasing settle over several frames.
		for (int32 Frame = 0; Frame < 24; ++Frame)
		{
			Capture->CaptureScene();
			FlushRenderingCommands();
		}
		TArray<FColor> Pixels;
		Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
		for (FColor& Pixel : Pixels)
		{
			Pixel.A = 255;
		}
		Camera->Destroy();
		return Pixels;
	}

	/** Puts equally sized pictures side by side in one file: Saved/Pictures/<Name>.png. */
	inline bool SaveSheet(const FString& Name, const TArray<TArray<FColor>>& Pictures, FIntPoint Size, int32 Columns)
	{
		const int32 Rows = FMath::DivideAndRoundUp(Pictures.Num(), Columns);
		TArray<FColor> Sheet;
		Sheet.Init(FColor::Black, Size.X * Columns * Size.Y * Rows);
		for (int32 Index = 0; Index < Pictures.Num(); ++Index)
		{
			for (int32 Row = 0; Row < Size.Y; ++Row)
			{
				const int32 To = ((Index / Columns) * Size.Y + Row) * Size.X * Columns + (Index % Columns) * Size.X;
				FMemory::Memcpy(&Sheet[To], &Pictures[Index][Row * Size.X], Size.X * sizeof(FColor));
			}
		}
		return FImageUtils::SaveImageByExtension(*(FPaths::ProjectSavedDir() / TEXT("Pictures") / Name + TEXT(".png")),
			FImageView(Sheet.GetData(), Size.X * Columns, Size.Y * Rows));
	}
}

#endif
