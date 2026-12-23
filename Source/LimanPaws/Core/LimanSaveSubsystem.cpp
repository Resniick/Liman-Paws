#include "Core/LimanSaveSubsystem.h"

#include "Core/LimanSaveGame.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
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

	/** Reads a file. Backup programs and virus scanners hold files for a moment, so it tries a few times. */
	bool Read(const FString& Path, TArray<uint8>& OutFile)
	{
		for (int32 Try = 0; Try < 5; ++Try)
		{
			if (FFileHelper::LoadFileToArray(OutFile, *Path, FILEREAD_Silent))
			{
				return true;
			}
			FPlatformProcess::Sleep(0.1f);
		}
		return false;
	}

	bool Pack(ULimanSaveGame& Save, TArray<uint8>& OutFile)
	{
		Save.Version = FMath::Max(Save.Version, ULimanSaveGame::CurrentVersion);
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
	bFileInTheWay = false;

	const FString Path = GetSlotPath(Slot), Temporary = Path + TEXT(".tmp");
	IPlatformFile& Files = FPlatformFileManager::Get().GetPlatformFile();
	TArray<uint8> File;
	if (!Files.FileExists(*Path) && LimanSave::Read(Temporary, File) && LimanSave::Unpack(File))
	{
		Files.MoveFile(*Path, *Temporary); // The game was stopped in the middle of putting a new save in place.
	}
	if (Files.FileExists(*Path))
	{
		if (!LimanSave::Read(Path, File))
		{
			UE_LOG(LogLimanPaws, Warning, TEXT("The save file cannot be read right now. Another program may be using %s"), *Path);
			bFileInTheWay = true;
		}
		else
		{
			Current = LimanSave::Unpack(File);
			if (!Current)
			{
				UE_LOG(LogLimanPaws, Warning, TEXT("The save file is damaged. Starting a new game and keeping it as %s.bak"), *Path);
				bFileInTheWay = !KeepAside();
			}
			else if (Current->Version > ULimanSaveGame::CurrentVersion)
			{
				UE_LOG(LogLimanPaws, Warning, TEXT("The save file is from a newer version of the game. Starting a new game and keeping it as %s.bak"), *Path);
				Current = nullptr;
				bFileInTheWay = !KeepAside();
			}
		}
	}

	if (!Current)
	{
		Current = NewObject<ULimanSaveGame>(this);
	}
	else if (Current->Version < 1)
	{
		// 0.1 had one mission, which began by itself. It must go on, also if nobody had petted the cat yet.
		Current->Missions.FindOrAdd(FGameplayTag::RequestGameplayTag(TEXT("Mission.HarborCharm")));
	}
	OnSaveReplaced.Broadcast();
}

bool ULimanSaveSubsystem::KeepAside()
{
	// Not through IFileManager, which stops the game for five seconds if a file is in use.
	const FString Path = GetSlotPath(CurrentSlot), Aside = Path + TEXT(".bak");
	IPlatformFile& Files = FPlatformFileManager::Get().GetPlatformFile();
	Files.DeleteFile(*Aside);
	return Files.MoveFile(*Aside, *Path);
}

void ULimanSaveSubsystem::StartNewGame()
{
	const FString Path = GetSlotPath(CurrentSlot);
	if (HasSaveFile() && !bFileInTheWay)
	{
		IFileManager::Get().Copy(*(Path + TEXT(".old")), *Path);
	}
	Current = NewObject<ULimanSaveGame>(this);
	Write();
	OnSaveReplaced.Broadcast();
}

bool ULimanSaveSubsystem::Write()
{
	TArray<uint8> File;
	const FString Path = GetSlotPath(CurrentSlot);
	const FString Temporary = Path + TEXT(".tmp");
	if (bFileInTheWay && HasSaveFile())
	{
		bFileInTheWay = !KeepAside();
	}

	// Written beside the old save and then swapped in, so a crash or power cut never leaves half a file.
	const bool bWritten = !bFileInTheWay && LimanSave::Pack(*Current, File)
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
