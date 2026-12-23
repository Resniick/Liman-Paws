#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/LimanSaveSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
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
