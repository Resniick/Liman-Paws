#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Core/GameEventSubsystem.h"
#include "Core/LimanSaveSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"

inline constexpr EAutomationTestFlags LimanTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

/** A real game instance with its subsystems, on its own save slot. Cleans up after itself. */
struct FTestGame
{
	explicit FTestGame(const FString& InSlot)
		: Slot(TEXT("AutomationTest_") + InSlot)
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

	/** Runs the level at 60 frames per second. EachFrame is called before every frame. */
	void Run(float Seconds, TFunctionRef<void()> EachFrame = [] {}) const
	{
		constexpr float Frame = 1.f / 60.f;
		for (int32 Left = FMath::RoundToInt(Seconds / Frame); Left > 0; --Left)
		{
			EachFrame();
			++GFrameCounter;
			Instance->GetWorld()->Tick(LEVELTICK_All, Frame);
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

private:
	void Start()
	{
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
	}

	void DeleteFiles() const
	{
		IFileManager::Get().Delete(*SavePath());
		IFileManager::Get().Delete(*(SavePath() + TEXT(".bak")));
	}

	FString Slot;
};

#endif
