#pragma once

#include "CoreMinimal.h"
#include "Hash/Blake3.h"
#include "Misc/Optional.h"

/** A piece of a file. The same piece can be in several files, and in several versions. */
struct FUpdateBlock
{
	FBlake3Hash Hash; // of the unpacked bytes
	int64 Offset = 0; // where it starts in the parts file
	int32 Packed = 0; // bytes there. As many as Size when packing did not help.
	int32 Size = 0;   // bytes in the game's files
};

struct FUpdateFile
{
	FString Path; // from the version's folder, with /
	TArray<int32> Blocks;
};

/** Everything a version consists of. */
class LIMANPAWS_API FUpdateManifest
{
public:
	TArray<uint8> Save() const;

	/** Nothing if the bytes are damaged, or would write outside the version's folder. */
	static TOptional<FUpdateManifest> Load(const TArray<uint8>& Bytes);

	/** Bytes on disk once installed. */
	int64 GetSize() const;

	FString Version;
	TArray<FUpdateFile> Files;
	TArray<FUpdateBlock> Blocks;
};

namespace LimanUpdate
{
	/** What this version of the game can read. A release with a higher number has to be downloaded by hand. */
	inline constexpr int32 Format = 1;

	inline constexpr int32 SmallestPiece = 32 * 1024; // bytes
	inline constexpr int32 LargestPiece = 512 * 1024; // bytes

	/** The manifest inside a version's own folder. */
	inline const TCHAR* const ManifestName = TEXT("update.manifest");

	/** Where each piece ends. The content decides, so the same content gives the same pieces wherever it is. */
	LIMANPAWS_API TArray<int64> Split(TConstArrayView64<uint8> Bytes);

	/** Stays inside the folder it is added to. */
	LIMANPAWS_API bool IsSafePath(const FString& Path);

	/** Numbers with dots between them, such as 0.2.1. */
	LIMANPAWS_API bool IsVersion(const FString& Text);
	LIMANPAWS_API bool IsNewer(const FString& Version, const FString& Than);

	/** The folder a version lives in, beside LimanPaws.exe. */
	LIMANPAWS_API FString GetFolderName(const FString& Version);

	/** Describes a version's folder, and writes all its pieces into one file. */
	LIMANPAWS_API bool Make(const FString& Folder, const FString& Version, const FString& PartsFile, FUpdateManifest& Out);

	/** The bytes of a piece as they are in the parts file, unpacked and checked. Empty if they are not what they should be. */
	LIMANPAWS_API TArray<uint8> Unpack(const FUpdateBlock& Block, TConstArrayView<uint8> Packed);
}
