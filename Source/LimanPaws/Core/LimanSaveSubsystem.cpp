#include "Core/LimanSaveSubsystem.h"

#include "Core/LimanSaveGame.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "LimanPaws.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const TCHAR* ULimanSaveSubsystem::DefaultSlot = TEXT("LimanPaws");

namespace LimanSave
{
	// File layout: marker, checksum of the rest, then Unreal's own save data.
	// The checksum matters because Unreal's loader trusts whatever it is given.
	constexpr uint32 Marker = 0x31574150; // "PAW1"
	constexpr int32 HeaderSize = 2 * sizeof(uint32);

	ULimanSaveGame* Unpack(const TArray<uint8>& File)
	{
		if (File.Num() <= HeaderSize)
		{
			return nullptr;
		}
		uint32 Header[2];
		FMemory::Memcpy(Header, File.GetData(), HeaderSize);
		const TArray<uint8> Data(File.GetData() + HeaderSize, File.Num() - HeaderSize);
		if (Header[0] != Marker || Header[1] != FCrc::MemCrc32(Data.GetData(), Data.Num()))
		{
			return nullptr;
		}
		return Cast<ULimanSaveGame>(UGameplayStatics::LoadGameFromMemory(Data));
	}

	bool Pack(ULimanSaveGame& Save, TArray<uint8>& OutFile)
	{
		TArray<uint8> Data;
		if (!UGameplayStatics::SaveGameToMemory(&Save, Data))
		{
			return false;
		}
		const uint32 Header[2] = { Marker, FCrc::MemCrc32(Data.GetData(), Data.Num()) };
		OutFile.Append(reinterpret_cast<const uint8*>(Header), HeaderSize);
		OutFile.Append(Data);
		return true;
	}
}

void ULimanSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadSlot(DefaultSlot);
}

void ULimanSaveSubsystem::LoadSlot(const FString& Slot)
{
	CurrentSlot = Slot;
	Current = nullptr;

	const FString Path = GetSlotPath(Slot);
	if (IFileManager::Get().FileExists(*Path))
	{
		TArray<uint8> File;
		if (FFileHelper::LoadFileToArray(File, *Path))
		{
			Current = LimanSave::Unpack(File);
		}
		if (!Current)
		{
			UE_LOG(LogLimanPaws, Warning, TEXT("The save file is damaged. Starting a new game and keeping it as %s.bak"), *Path);
			IFileManager::Get().Move(*(Path + TEXT(".bak")), *Path);
		}
	}

	if (!Current)
	{
		Current = NewObject<ULimanSaveGame>(this);
	}
	OnSaveReplaced.Broadcast();
}

void ULimanSaveSubsystem::StartNewGame()
{
	Current = NewObject<ULimanSaveGame>(this);
	Write();
	OnSaveReplaced.Broadcast();
}

bool ULimanSaveSubsystem::Write() const
{
	TArray<uint8> File;
	const FString Path = GetSlotPath(CurrentSlot);
	const FString Temporary = Path + TEXT(".tmp");

	// Written beside the old save and then swapped in, so a crash or power cut never leaves half a file.
	const bool bWritten = LimanSave::Pack(*Current, File)
		&& FFileHelper::SaveArrayToFile(File, *Temporary)
		&& IFileManager::Get().Move(*Path, *Temporary);
	if (!bWritten)
	{
		UE_LOG(LogLimanPaws, Error, TEXT("Could not save the game to %s"), *Path);
	}
	return bWritten;
}

bool ULimanSaveSubsystem::HasSaveFile() const
{
	return IFileManager::Get().FileExists(*GetSlotPath(CurrentSlot));
}

FString ULimanSaveSubsystem::GetSlotPath(const FString& Slot)
{
	return FPaths::ProjectSavedDir() / TEXT("SaveGames") / Slot + TEXT(".sav");
}
