#include "Update/UpdateInstaller.h"

#include "GenericPlatform/GenericPlatformFile.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace LimanUpdate
{
	/** The disk itself, without the game's packages in front of it. */
	static IPlatformFile& Disk()
	{
		return IPlatformFile::GetPlatformPhysical();
	}

	/** Virus scanners look at new files for a moment, and nobody can rename them until they are done. */
	static bool Move(const FString& From, const FString& To, float Patience /* s */)
	{
		constexpr float Pause = 0.25f; // s
		while (!Disk().MoveFile(*To, *From))
		{
			if (Patience <= 0.f)
			{
				return false;
			}
			Patience -= Pause;
			FPlatformProcess::Sleep(Pause);
		}
		return true;
	}

	static TOptional<FUpdateManifest> LoadManifest(const FString& Folder)
	{
		TArray<uint8> Bytes;
		return FFileHelper::LoadFileToArray(Bytes, *(Folder / ManifestName), FILEREAD_Silent) ? FUpdateManifest::Load(Bytes) : TOptional<FUpdateManifest>();
	}

	static bool DeleteFile(const FString& Path)
	{
		if (!Disk().FileExists(*Path))
		{
			return true;
		}
		Disk().SetReadOnly(*Path, false);
		return Disk().DeleteFile(*Path);
	}

	bool Switch(const FString& Root, const FString& Version)
	{
		const FString Start = Root / StartName, Old = Root / TEXT("LimanPaws.old.exe"), New = Root / TEXT("LimanPaws.new.exe");
		constexpr float Patience = 2.f; // s
		// Copied first, so that a full disk is noticed while everything is still as it was.
		if (!DeleteFile(New) || !Disk().CopyFile(*New, *(Root / GetFolderName(Version) / StartInside)) || !DeleteFile(Old) || !Move(Start, Old, Patience))
		{
			DeleteFile(New);
			return false;
		}
		if (!Move(New, Start, Patience))
		{
			Move(Old, Start, Patience);
			DeleteFile(New);
			return false;
		}
		return true;
	}

	bool Remove(const FString& Folder)
	{
		const TOptional<FUpdateManifest> Manifest = LoadManifest(Folder);
		if (!Manifest)
		{
			return false;
		}
		for (const FUpdateFile& File : Manifest->Files)
		{
			// Nobody can write to a program that is running.
			const FString Path = Folder / File.Path;
			if (Path.EndsWith(TEXT(".exe")) && Disk().FileExists(*Path) && !TUniquePtr<IFileHandle>(Disk().OpenWrite(*Path, true)))
			{
				return false;
			}
		}
		bool bAll = true;
		TSet<FString> Folders;
		for (const FUpdateFile& File : Manifest->Files)
		{
			bAll &= DeleteFile(Folder / File.Path);
			for (FString Above = FPaths::GetPath(File.Path); !Above.IsEmpty(); Above = FPaths::GetPath(Above))
			{
				Folders.Add(Above);
			}
		}
		if (!bAll || !DeleteFile(Folder / ManifestName)) // The list goes last, so that another try knows what is left.
		{
			return false;
		}
		TArray<FString> Deepest = Folders.Array();
		Deepest.Sort([](const FString& A, const FString& B) { return A.Len() > B.Len(); });
		for (const FString& Inside : Deepest)
		{
			Disk().DeleteDirectory(*(Folder / Inside)); // Only works when it is empty.
		}
		Disk().DeleteDirectory(*Folder);
		return true;
	}

	void Tidy(const FString& Root, const FString& Version)
	{
		TArray<FString> Folders;
		Disk().IterateDirectory(*Root, [&Folders](const TCHAR* Path, bool bFolder)
		{
			if (bFolder)
			{
				Folders.Add(FPaths::GetCleanFilename(Path));
			}
			return true;
		});
		for (const FString& Folder : Folders)
		{
			FString Which = Folder;
			if (!Which.RemoveFromStart(GetFolderName(FString())))
			{
				continue;
			}
			if (Which.RemoveFromEnd(TEXT(".part")) && IsVersion(Which))
			{
				Disk().DeleteDirectoryRecursively(*(Root / Folder)); // Only ever made and filled by the installer.
			}
			else if (IsNewer(Version, Which) && IsVersion(Which))
			{
				Remove(Root / Folder);
			}
		}
		DeleteFile(Root / TEXT("LimanPaws.old.exe"));
		DeleteFile(Root / TEXT("LimanPaws.new.exe"));
	}
}

FUpdateInstaller::FUpdateInstaller(const FUpdateManifest& InManifest, const FString& InRoot)
	: Manifest(InManifest)
	, Root(InRoot)
	, Folder(InRoot / LimanUpdate::GetFolderName(InManifest.Version) + TEXT(".part"))
	, Have(false, InManifest.Blocks.Num())
{
	Places.SetNum(Manifest.Blocks.Num());
	for (int32 File = 0; File < Manifest.Files.Num(); ++File)
	{
		int64 Offset = 0;
		for (const int32 Block : Manifest.Files[File].Blocks)
		{
			Places[Block].Add({ File, Offset });
			Offset += Manifest.Blocks[Block].Size;
		}
	}
}

FUpdateInstaller::~FUpdateInstaller()
{
	Files.Empty();
	if (LimanUpdate::Disk().DirectoryExists(*Folder))
	{
		LimanUpdate::Disk().DeleteDirectoryRecursively(*Folder);
	}
}

bool FUpdateInstaller::CopyOld(const FUpdateManifest& Old, const std::atomic<bool>& bStop)
{
	IPlatformFile& Disk = LimanUpdate::Disk();
	Disk.DeleteDirectoryRecursively(*Folder);
	for (const FUpdateFile& File : Manifest.Files)
	{
		const FString Path = Folder / File.Path;
		Disk.CreateDirectoryTree(*FPaths::GetPath(Path));
		if (bStop || !Files.Add_GetRef(TUniquePtr<IFileHandle>(Disk.OpenWrite(*Path))))
		{
			return false;
		}
	}

	TMap<FBlake3Hash, int32> Wanted;
	for (int32 Block = 0; Block < Manifest.Blocks.Num(); ++Block)
	{
		Wanted.Add(Manifest.Blocks[Block].Hash, Block);
	}
	TArray<uint8> Bytes;
	for (const FUpdateFile& File : Old.Files)
	{
		const TUniquePtr<IFileHandle> Reader(Disk.OpenRead(*(Root / LimanUpdate::GetFolderName(Old.Version) / File.Path)));
		int64 Offset = 0;
		for (const int32 OldBlock : File.Blocks)
		{
			if (bStop)
			{
				return false;
			}
			const FUpdateBlock& Piece = Old.Blocks[OldBlock];
			const int32* Block = Wanted.Find(Piece.Hash);
			if (Reader && Block && !Have[*Block] && Offset + Piece.Size <= Reader->Size())
			{
				Bytes.SetNumUninitialized(Piece.Size, EAllowShrinking::No);
				// What is not as it should be is downloaded like something new.
				if (Reader->Seek(Offset) && Reader->Read(Bytes.GetData(), Piece.Size) && FBlake3::HashBuffer(Bytes.GetData(), Piece.Size) == Piece.Hash
					&& !Write(*Block, Bytes))
				{
					return false;
				}
			}
			Offset += Piece.Size;
		}
	}
	return true;
}

bool FUpdateInstaller::Write(int32 Block, TConstArrayView<uint8> Bytes)
{
	for (const FPlace& Place : Places[Block])
	{
		IFileHandle* File = Files.IsValidIndex(Place.File) ? Files[Place.File].Get() : nullptr;
		if (!File || !File->Seek(Place.Offset) || !File->Write(Bytes.GetData(), Bytes.Num()))
		{
			return false;
		}
	}
	Have[Block] = true;
	return true;
}

TArray<FUpdatePart> FUpdateInstaller::Plan(const FUpdateManifest& Manifest, TFunctionRef<bool(int32)> IsMissing)
{
	constexpr int64 WorthReadingOver = 64 * 1024; // bytes. Cheaper than asking again.
	constexpr int64 LargestPart = 2 * 1024 * 1024; // bytes. Small enough to see it move on a slow connection.
	TArray<int32> Missing;
	for (int32 Block = 0; Block < Manifest.Blocks.Num(); ++Block)
	{
		if (IsMissing(Block))
		{
			Missing.Add(Block);
		}
	}
	Missing.Sort([&](int32 A, int32 B) { return Manifest.Blocks[A].Offset < Manifest.Blocks[B].Offset; });

	TArray<FUpdatePart> Parts;
	for (const int32 Block : Missing)
	{
		const FUpdateBlock& Piece = Manifest.Blocks[Block];
		if (Parts.IsEmpty() || Piece.Offset - (Parts.Last().Offset + Parts.Last().Size) > WorthReadingOver
			|| Piece.Offset + Piece.Packed - Parts.Last().Offset > LargestPart)
		{
			Parts.Add({ Piece.Offset });
		}
		FUpdatePart& Part = Parts.Last();
		Part.Size = FMath::Max(Part.Size, Piece.Offset + Piece.Packed - Part.Offset);
		Part.Blocks.Add(Block);
	}
	return Parts;
}

TArray<FUpdatePart> FUpdateInstaller::PlanParts() const
{
	return Plan(Manifest, [this](int32 Block) { return !Have[Block]; });
}

int64 FUpdateInstaller::GetDownloadSize(const FUpdateManifest& Manifest, const FUpdateManifest& Old)
{
	TSet<FBlake3Hash> Known;
	for (const FUpdateBlock& Piece : Old.Blocks)
	{
		Known.Add(Piece.Hash);
	}
	int64 Size = 0;
	for (const FUpdatePart& Part : Plan(Manifest, [&](int32 Block) { return !Known.Contains(Manifest.Blocks[Block].Hash); }))
	{
		Size += Part.Size;
	}
	return Size;
}

bool FUpdateInstaller::AddPart(const FUpdatePart& Part, const TArray<uint8>& Bytes)
{
	if (Bytes.Num() != Part.Size)
	{
		return false;
	}
	for (const int32 Block : Part.Blocks)
	{
		const FUpdateBlock& Piece = Manifest.Blocks[Block];
		const TArray<uint8> Unpacked = LimanUpdate::Unpack(Piece, MakeArrayView(Bytes.GetData() + (Piece.Offset - Part.Offset), Piece.Packed));
		if (Unpacked.IsEmpty() || !Write(Block, Unpacked))
		{
			return false;
		}
	}
	return true;
}

bool FUpdateInstaller::Finish()
{
	if (Files.Num() != Manifest.Files.Num() || Have.Contains(false))
	{
		return false;
	}
	for (const TUniquePtr<IFileHandle>& File : Files)
	{
		if (!File->Flush())
		{
			return false;
		}
	}
	Files.Empty();
	if (!FFileHelper::SaveArrayToFile(Manifest.Save(), *(Folder / LimanUpdate::ManifestName)))
	{
		return false;
	}
	const FString Final = Root / LimanUpdate::GetFolderName(Manifest.Version);
	if (LimanUpdate::Disk().DirectoryExists(*Final))
	{
		LimanUpdate::Remove(Final); // Finished once before, but never started.
	}
	constexpr float Patience = 20.f; // s
	return LimanUpdate::Move(Folder, Final, Patience);
}
