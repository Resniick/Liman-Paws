#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSaveSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "InputKeyEventArgs.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Tickable.h"
#include "UObject/GarbageCollection.h"
#include "Widgets/SOverlay.h"

inline constexpr EAutomationTestFlags LimanTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

/** A real game instance with its subsystems, on its own save slot. Cleans up after itself. */
struct FTestGame
{
	explicit FTestGame(const FString& InSlot)
		: Slot(FString::Printf(TEXT("AutomationTest_%s_%u"), *InSlot, FPlatformProcess::GetCurrentProcessId())) // Several test runs can go on at once.
	{
		DeleteFiles();
		Start();
	}

	~FTestGame()
	{
		Stop();
		DeleteFiles();
	}

	/** Quits and starts the game again, keeping only what was saved. */
	void Relaunch()
	{
		Stop();
		Start();
	}

	template <typename T>
	T& Get() const { return *Instance->GetSubsystem<T>(); }

	/** Starts the level, so actors behave as they do in play. */
	void BeginPlay() const
	{
		UWorld* World = Instance->GetWorld();
		World->InitializeActorsForPlay(FURL());
		World->GetWorldSettings()->NotifyBeginPlay();
	}

	/** Loads a real map with its game mode, player, screen and missions, as the game does. */
	bool OpenMap(const TCHAR* Map)
	{
		FString Error;
		FWorldContext& Context = *Instance->GetWorldContext();
		if (!Context.GameViewport)
		{
			Context.GameViewport = NewObject<UGameViewportClient>(GEngine, GEngine->GameViewportClientClass);
			Context.GameViewport->Init(Context, Instance, false);
			Screen = SNew(SOverlay);
			// The newer way needs a real window, which these tests do without.
			PRAGMA_DISABLE_DEPRECATION_WARNINGS
			Context.GameViewport->SetViewportOverlayWidget(nullptr, Screen.ToSharedRef());
			PRAGMA_ENABLE_DEPRECATION_WARNINGS
			Instance->CreateLocalPlayer(IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser(), Error, false);
		}
		return GEngine->LoadMap(Context, FURL(nullptr, Map, TRAVEL_Absolute), nullptr, Error);
	}

	/** Presses or releases a key, taking the same path as a real one from the window onwards. */
	void Key(const FKey& Which, bool bDown) const
	{
		Instance->GetFirstLocalPlayerController()->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),
			Which, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
	}

	/** What Windows sends over and over while a key is held. */
	void RepeatKey(const FKey& Which) const
	{
		Instance->GetFirstLocalPlayerController()->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),
			Which, IE_Repeat, 1.f, false, FPlatformTime::Cycles64()));
	}

	/** Moves the mouse, in pixels. */
	void MoveMouse(const FVector2D& Pixels) const
	{
		for (const TPair<FKey, double>& Axis : { TPair<FKey, double>(EKeys::MouseX, Pixels.X), TPair<FKey, double>(EKeys::MouseY, Pixels.Y) })
		{
			Instance->GetFirstLocalPlayerController()->InputKey(FInputKeyEventArgs(nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),
				Axis.Key, float(Axis.Value), 1.f / 60.f, 1, FPlatformTime::Cycles64()));
		}
	}

	/** Changes level if the game asked for it, as the engine does between frames. */
	bool Travel() const
	{
		const TWeakObjectPtr<UWorld> Before = Instance->GetWorld(); // The new level can lie where the old one was in memory.
		GEngine->TickWorldTravel(*Instance->GetWorldContext(), 1.f);
		return Instance->GetWorld() != Before.Get();
	}

	/** Runs the level. EachFrame is called before every frame. */
	void Run(float Seconds, TFunctionRef<void()> EachFrame = [] {}, float FramesPerSecond = 60.f) const
	{
		const float Frame = 1.f / FramesPerSecond;
		for (int32 Left = FMath::RoundToInt(Seconds / Frame); Left > 0; --Left)
		{
			EachFrame();
			++GFrameCounter;
			Instance->GetWorld()->Tick(LEVELTICK_All, Frame);
			FTickableGameObject::TickObjects(nullptr, LEVELTICK_All, false, Frame); // Outside any level, such as key mappings.
		}
	}

	template <typename T>
	T* Spawn(const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator) const
	{
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return Instance->GetWorld()->SpawnActor<T>(T::StaticClass(), Location, Rotation, Always);
	}

	/** A box from the engine's basic shapes. Size and location in cm; location is its middle. */
	AStaticMeshActor* SpawnBox(const FVector& Location, const FVector& Size, bool bMovable = false) const
	{
		AStaticMeshActor* Box = Spawn<AStaticMeshActor>(Location);
		Box->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Box->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Box->SetActorScale3D(Size / 100.f);
		Box->GetStaticMeshComponent()->SetCollisionProfileName(bMovable ? TEXT("PhysicsActor") : TEXT("BlockAll"));
		Box->GetStaticMeshComponent()->SetSimulatePhysics(bMovable);
		return Box;
	}

	/** Counts events with a tag from now on. The count must outlive this game. */
	void CountEvents(const FGameplayTag& Tag, int32& Count) const
	{
		Get<UGameEventSubsystem>().Subscribe(Tag, FOnLimanEvent::FDelegate::CreateLambda([&Count](const FLimanGameEvent&) { ++Count; }));
	}

	FString SavePath() const { return ULimanSaveSubsystem::GetSlotPath(Slot); }

	UGameInstance* Instance = nullptr;

	/** What is drawn over the level. Only there once a map was opened. */
	TSharedPtr<SOverlay> Screen;

private:
	void Start()
	{
		EditorWorld = GWorld;
		Instance = NewObject<UGameInstance>(GEngine);
		Instance->AddToRoot();
		Instance->InitializeStandalone();
		Get<ULimanSaveSubsystem>().LoadSlot(Slot);
	}

	void Stop()
	{
		UWorld* World = Instance->GetWorld();
		if (World && World->HasBegunPlay())
		{
			World->EndPlay(EEndPlayReason::Quit);
		}
		Instance->Shutdown();
		if (World)
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
		Instance->RemoveFromRoot();
		Instance = nullptr;
		GWorld = EditorWorld; // Opening a map changes it, and the editor stops if it is not its own.
		if (Screen)
		{
			Screen.Reset();
			CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS); // So the next test loads the map afresh.
		}
	}

	void DeleteFiles() const
	{
		for (const TCHAR* Kind : { TEXT(""), TEXT(".bak"), TEXT(".old"), TEXT(".tmp") })
		{
			IFileManager::Get().Delete(*(SavePath() + Kind));
		}
	}

	FString Slot;
	UWorld* EditorWorld = nullptr;
};

#endif
