#include "Update/UpdateManifest.h"

#include "Async/ParallelFor.h"
#include "Compression/OodleDataCompression.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace LimanUpdate
{
	constexpr uint32 Magic = 0x554D494C; // "LIMU"

	static FArchive& operator<<(FArchive& Ar, FUpdateBlock& Block)
	{
		return Ar << Block.Hash << Block.Offset << Block.Packed << Block.Size;
	}

	static FArchive& operator<<(FArchive& Ar, FUpdateFile& File);

	/** Like the engine's, but does not trust the number of elements. */
	template <typename T>
	static void Serialize(FArchive& Ar, TArray<T>& List)
	{
		int32 Num = List.Num();
		Ar << Num;
		if (Ar.IsLoading())
		{
			if (Ar.IsError() || Num < 0 || Num > Ar.TotalSize() - Ar.Tell())
			{
				Ar.SetError();
				return;
			}
			List.SetNum(Num);
		}
		for (int32 Index = 0; Index < Num && !Ar.IsError(); ++Index)
		{
			Ar << List[Index];
		}
	}

	static FArchive& operator<<(FArchive& Ar, FUpdateFile& File)
	{
		Ar << File.Path;
		Serialize(Ar, File.Blocks);
		return Ar;
	}

	static void Serialize(FArchive& Ar, FUpdateManifest& Manifest)
	{
		Ar << Manifest.Version;
		Serialize(Ar, Manifest.Blocks);
		Serialize(Ar, Manifest.Files);
	}

	/** One random number for each byte. Must never change, or every piece looks new to everyone. */
	struct FGears
	{
		uint64 Of[256];

		constexpr FGears() : Of()
		{
			uint64 State = 0x4C696D616E506177; // "LimanPaw"
			for (uint64& Gear : Of)
			{
				State += 0x9E3779B97F4A7C15;
				uint64 Z = State;
				Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9;
				Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EB;
				Gear = Z ^ (Z >> 31);
			}
		}
	};
	static constexpr FGears Gears;

	TArray<int64> Split(TConstArrayView64<uint8> Bytes)
	{
		constexpr int32 Window = 64;     // bytes the rolling number depends on
		constexpr uint64 Mask = 0x1FFFF; // one place in 128 K is a cut
		TArray<int64> Ends;
		for (int64 From = 0; From < Bytes.Num();)
		{
			const int64 Last = FMath::Min<int64>(From + LargestPiece, Bytes.Num());
			int64 At = FMath::Min<int64>(From + SmallestPiece, Last);
			uint64 Rolling = 0;
			for (int64 Before = FMath::Max(From, At - Window); Before < At; ++Before)
			{
				Rolling = (Rolling << 1) + Gears.Of[Bytes[Before]];
			}
			while (At < Last && ((Rolling >> 47) & Mask) != 0) // The highest bits, which all bytes of the window have reached.
			{
				Rolling = (Rolling << 1) + Gears.Of[Bytes[At++]];
			}
			Ends.Add(At);
			From = At;
		}
		return Ends;
	}

	bool IsSafePath(const FString& Path)
	{
		TArray<FString> Names;
		Path.ParseIntoArray(Names, TEXT("/"), false);
		for (const FString& Name : Names)
		{
			// A dot or space at the end includes "." and "..". Windows drops them, which would make it another name.
			if (Name.IsEmpty() || Name.EndsWith(TEXT(".")) || Name.EndsWith(TEXT(" ")))
			{
				return false;
			}
			for (const TCHAR Letter : Name)
			{
				if (Letter < 32 || FCString::Strchr(TEXT("\\:*?\"<>|"), Letter))
				{
					return false;
				}
			}
		}
		return !Names.IsEmpty();
	}

	static TArray<int32> Numbers(const FString& Version)
	{
		TArray<FString> Parts;
		Version.ParseIntoArray(Parts, TEXT("."), false);
		TArray<int32> Result;
		for (const FString& Part : Parts)
		{
			if (Part.IsEmpty() || Part.Len() > 6 || Part.FindLastCharByPredicate([](TCHAR Letter) { return Letter < '0' || Letter > '9'; }) != INDEX_NONE)
			{
				return {};
			}
			Result.Add(FCString::Atoi(*Part));
		}
		return Result;
	}

	bool IsVersion(const FString& Text)
	{
		return !Numbers(Text).IsEmpty();
	}

	bool IsNewer(const FString& Version, const FString& Than)
	{
		const TArray<int32> A = Numbers(Version), B = Numbers(Than);
		for (int32 Index = 0; !A.IsEmpty() && Index < FMath::Max(A.Num(), B.Num()); ++Index)
		{
			const int32 Left = A.IsValidIndex(Index) ? A[Index] : 0, Right = B.IsValidIndex(Index) ? B[Index] : 0;
			if (Left != Right)
			{
				return Left > Right;
			}
		}
		return false;
	}

	FString GetFolderName(const FString& Version)
	{
		return TEXT("Game-") + Version;
	}

	static TArray<uint8> Pack(TConstArrayView64<uint8> Bytes)
	{
		using namespace FOodleDataCompression;
		TArray<uint8> Packed;
		Packed.SetNumUninitialized(int32(CompressedBufferSizeNeeded(Bytes.Num())));
		const int64 Size = Compress(Packed.GetData(), Packed.Num(), Bytes.GetData(), Bytes.Num(), ECompressor::Kraken, ECompressionLevel::Optimal2);
		if (Size > 0 && Size < Bytes.Num())
		{
			Packed.SetNum(int32(Size));
			return Packed;
		}
		return TArray<uint8>(Bytes.GetData(), int32(Bytes.Num()));
	}

	TArray<uint8> Unpack(const FUpdateBlock& Block, TConstArrayView<uint8> Packed)
	{
		TArray<uint8> Bytes;
		if (Packed.Num() != Block.Packed)
		{
			return Bytes;
		}
		if (Block.Packed == Block.Size)
		{
			Bytes = Packed;
		}
		else
		{
			Bytes.SetNumUninitialized(Block.Size);
			if (!FOodleDataCompression::Decompress(Bytes.GetData(), Bytes.Num(), Packed.GetData(), Packed.Num()))
			{
				return {};
			}
		}
		return FBlake3::HashBuffer(Bytes.GetData(), Bytes.Num()) == Block.Hash ? Bytes : TArray<uint8>();
	}

	bool Make(const FString& Folder, const FString& Version, const FString& PartsFile, FUpdateManifest& Out)
	{
		Out = FUpdateManifest();
		Out.Version = Version;
		IFileManager& Disk = IFileManager::Get();
		TArray<FString> Paths;
		Disk.FindFilesRecursive(Paths, *Folder, TEXT("*"), true, false);
		for (FString& Path : Paths)
		{
			FPaths::MakePathRelativeTo(Path, *(Folder / TEXT("")));
		}
		Paths.Remove(ManifestName);
		Paths.Sort();
		const TUniquePtr<FArchive> Parts(Disk.CreateFileWriter(*PartsFile));
		if (!IsVersion(Version) || Paths.IsEmpty() || !Parts)
		{
			return false;
		}

		TMap<FBlake3Hash, int32> Known;
		for (const FString& Path : Paths)
		{
			TArray64<uint8> Bytes;
			if (!IsSafePath(Path) || !FFileHelper::LoadFileToArray(Bytes, *(Folder / Path)))
			{
				return false;
			}
			FUpdateFile& File = Out.Files.Add_GetRef({ Path });
			struct FNew { TConstArrayView64<uint8> Bytes; int32 Block; TArray<uint8> Packed; };
			TArray<FNew> New;
			const auto WriteNew = [&]
			{
				ParallelFor(New.Num(), [&New](int32 Index) { New[Index].Packed = Pack(New[Index].Bytes); });
				for (FNew& Piece : New)
				{
					Out.Blocks[Piece.Block].Offset = Parts->Tell();
					Out.Blocks[Piece.Block].Packed = Piece.Packed.Num();
					Parts->Serialize(Piece.Packed.GetData(), Piece.Packed.Num());
				}
				New.Reset();
			};
			int64 From = 0;
			for (const int64 End : Split(Bytes))
			{
				const TConstArrayView64<uint8> Piece(Bytes.GetData() + From, End - From);
				const FBlake3Hash Hash = FBlake3::HashBuffer(Piece.GetData(), Piece.Num());
				int32& Block = Known.FindOrAdd(Hash, INDEX_NONE);
				if (Block == INDEX_NONE)
				{
					Block = Out.Blocks.Add({ Hash, 0, 0, int32(Piece.Num()) });
					New.Add({ Piece, Block });
				}
				File.Blocks.Add(Block);
				From = End;
				if (New.Num() == 256) // So that a large file is not in memory twice.
				{
					WriteNew();
				}
			}
			WriteNew();
		}
		return Parts->Close();
	}
}

TArray<uint8> FUpdateManifest::Save() const
{
	TArray<uint8> Bytes;
	FMemoryWriter Ar(Bytes);
	uint32 Magic = LimanUpdate::Magic;
	int32 Format = LimanUpdate::Format;
	Ar << Magic << Format;
	LimanUpdate::Serialize(Ar, const_cast<FUpdateManifest&>(*this)); // Saving only reads.
	return Bytes;
}

TOptional<FUpdateManifest> FUpdateManifest::Load(const TArray<uint8>& Bytes)
{
	FMemoryReader Ar(Bytes);
	uint32 Magic = 0;
	int32 Format = 0;
	if (Bytes.Num() < 8)
	{
		return {};
	}
	Ar << Magic << Format;
	if (Magic != LimanUpdate::Magic || Format != LimanUpdate::Format)
	{
		return {};
	}
	FUpdateManifest Manifest;
	LimanUpdate::Serialize(Ar, Manifest);
	if (Ar.IsError() || !Ar.AtEnd() || !LimanUpdate::IsVersion(Manifest.Version))
	{
		return {};
	}
	for (const FUpdateBlock& Block : Manifest.Blocks)
	{
		if (Block.Offset < 0 || Block.Size <= 0 || Block.Size > LimanUpdate::LargestPiece || Block.Packed <= 0 || Block.Packed > Block.Size)
		{
			return {};
		}
	}
	for (const FUpdateFile& File : Manifest.Files)
	{
		if (!LimanUpdate::IsSafePath(File.Path) || File.Blocks.ContainsByPredicate([&](int32 Block) { return !Manifest.Blocks.IsValidIndex(Block); }))
		{
			return {};
		}
	}
	return Manifest;
}

int64 FUpdateManifest::GetSize() const
{
	int64 Size = 0;
	for (const FUpdateFile& File : Files)
	{
		for (const int32 Block : File.Blocks)
		{
			Size += Blocks[Block].Size;
		}
	}
	return Size;
}
