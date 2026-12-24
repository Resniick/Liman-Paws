#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Math/RandomStream.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"
#include "Tests/TestGame.h"
#include "Update/UpdateInstaller.h"

/** A folder with a game in it, version 1.0, and a website with version 1.1. The files are only bytes. */
struct FUpdateGround
{
	explicit FUpdateGround(const TCHAR* Name)
		: Base(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()) / FString::Printf(TEXT("AutomationTest_Update_%s_%u"), Name, FPlatformProcess::GetCurrentProcessId()))
		, Root(Base / TEXT("Liman Paws"))
		, Web(Base / TEXT("Web"))
	{
		IFileManager::Get().DeleteDirectory(*Base, false, true);
		TArray<uint8> Program = Noise(1, 300'000), World = Noise(2, 3'000'000), Same = Noise(3, 200'000);

		Put(Root / TEXT("LimanPaws.exe"), TEXT("starts 1.0"));
		PutVersion(TEXT("1.0"), Program, World, Same, Root / TEXT("Game-1.0"));
		LimanUpdate::Make(Root / TEXT("Game-1.0"), TEXT("1.0"), Base / TEXT("old.parts"), Old);
		FFileHelper::SaveArrayToFile(Old.Save(), *(Root / TEXT("Game-1.0/update.manifest")));

		// The new version: another program, something new in the middle of the world, one file gone and one more.
		Program = Noise(4, 310'000);
		World.Insert(Noise(5, 50'000), 1'000'000);
		PutVersion(TEXT("1.1"), Program, World, Same, Base / TEXT("Made"));
		Put(Base / TEXT("Made/Notes/New.txt"), TEXT("new"));
		LimanUpdate::Make(Base / TEXT("Made"), TEXT("1.1"), Web / TEXT("download/v1.1/LimanPaws-1.1.parts"), New);
	}

	~FUpdateGround() { IFileManager::Get().DeleteDirectory(*Base, false, true); }

	static TArray<uint8> Noise(int32 Seed, int32 Size)
	{
		FRandomStream Random(Seed);
		TArray<uint8> Bytes;
		Bytes.SetNumUninitialized(Size);
		for (uint8& Byte : Bytes) { Byte = uint8(Random.GetUnsignedInt() >> 13); }
		return Bytes;
	}

	static void Put(const FString& Path, const TCHAR* Text) { FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); }

	static FString Read(const FString& Path)
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *Path, FFileHelper::EHashOptions::None, FILEREAD_Silent);
		return Text;
	}

	static bool Exists(const FString& Path) { return IFileManager::Get().FileExists(*Path) || IFileManager::Get().DirectoryExists(*Path); }

	/** Every file below a folder except the manifest, with what is in it. */
	static TMap<FString, uint32> Contents(const FString& Folder)
	{
		TArray<FString> Found;
		IFileManager::Get().FindFilesRecursive(Found, *Folder, TEXT("*"), true, false);
		TMap<FString, uint32> All;
		for (const FString& File : Found)
		{
			TArray<uint8> Bytes;
			FFileHelper::LoadFileToArray(Bytes, *File);
			if (!File.EndsWith(LimanUpdate::ManifestName)) { All.Add(File.RightChop(Folder.Len()), FCrc::MemCrc32(Bytes.GetData(), Bytes.Num())); }
		}
		All.KeySort(TLess<FString>());
		return All;
	}

	bool HasNewVersion() const { return Contents(Root / TEXT("Game-1.1")).OrderIndependentCompareEqual(Contents(Base / TEXT("Made"))); }

	/** What the website gives for these bytes of the parts file. */
	TArray<uint8> Download(const FUpdatePart& Part) const
	{
		TArray<uint8> All;
		FFileHelper::LoadFileToArray(All, *(Web / TEXT("download/v1.1/LimanPaws-1.1.parts")));
		return All.IsValidIndex(int32(Part.Offset + Part.Size - 1)) ? TArray<uint8>(All.GetData() + Part.Offset, int32(Part.Size)) : TArray<uint8>();
	}

	FString Base, Root, Web;
	FUpdateManifest Old, New;

private:
	void PutVersion(const TCHAR* Version, const TArray<uint8>& Program, const TArray<uint8>& World, const TArray<uint8>& Same, const FString& Folder) const
	{
		FFileHelper::SaveArrayToFile(Program, *(Folder / TEXT("LimanPaws/Game.exe")));
		FFileHelper::SaveArrayToFile(World, *(Folder / TEXT("LimanPaws/Content/World.ucas")));
		FFileHelper::SaveArrayToFile(Same, *(Folder / TEXT("Engine/Same.dll")));
		FFileHelper::SaveArrayToFile(Same, *(Folder / TEXT("Engine/Copy/Same.dll")));
		FFileHelper::SaveArrayToFile(TArray<uint8>(), *(Folder / TEXT("Engine/Empty.txt")));
		Put(Folder / LimanUpdate::StartInside, *FString::Printf(TEXT("starts %s"), Version));
		if (FCString::Strcmp(Version, TEXT("1.0")) == 0) { Put(Folder / TEXT("Gone.txt"), TEXT("only in 1.0")); }
	}
};

#endif
