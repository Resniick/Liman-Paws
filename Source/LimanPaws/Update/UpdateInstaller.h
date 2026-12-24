#pragma once

#include "CoreMinimal.h"
#include "Update/UpdateManifest.h"
#include <atomic>

class IFileHandle;

/** Some bytes of the parts file, fetched in one go. */
struct FUpdatePart
{
	int64 Offset = 0;
	int64 Size = 0;
	TArray<int32> Blocks;
};

/** Puts a new version together in a folder of its own. Never writes to the version that is running. */
class LIMANPAWS_API FUpdateInstaller
{
public:
	/** Root is the folder with LimanPaws.exe. */
	FUpdateInstaller(const FUpdateManifest& InManifest, const FString& InRoot);

	UE_NONCOPYABLE(FUpdateInstaller);

	/** Removes what was not finished. */
	~FUpdateInstaller();

	/** Bytes to download for someone who has Old. */
	static int64 GetDownloadSize(const FUpdateManifest& Manifest, const FUpdateManifest& Old);

	/** Makes the folder, and takes over every piece the installed version still has intact. False if it cannot write or was stopped. */
	bool CopyOld(const FUpdateManifest& Old, const std::atomic<bool>& bStop);

	/** What still has to be downloaded. */
	TArray<FUpdatePart> PlanParts() const;

	/** False if these are not the right bytes, or cannot be written. */
	bool AddPart(const FUpdatePart& Part, const TArray<uint8>& Bytes);

	/** Gives the folder its real name. False if something is still missing. */
	bool Finish();

private:
	struct FPlace { int32 File; int64 Offset; };

	bool Write(int32 Block, TConstArrayView<uint8> Bytes);
	static TArray<FUpdatePart> Plan(const FUpdateManifest& Manifest, TFunctionRef<bool(int32)> IsMissing);

	FUpdateManifest Manifest;
	FString Root;
	FString Folder; // while it is not finished
	TArray<TArray<FPlace>> Places; // of each piece
	TBitArray<> Have;
	TArray<TUniquePtr<IFileHandle>> Files; // Open until all is there, so nobody else changes them.
};

namespace LimanUpdate
{
	/** The small program people start, and the copy of it that comes inside a version. */
	inline const TCHAR* const StartName = TEXT("LimanPaws.exe");
	inline const TCHAR* const StartInside = TEXT("LimanPaws.start");

	/** From now on LimanPaws.exe starts this version. If that fails, it still starts the one before. */
	LIMANPAWS_API bool Switch(const FString& Root, const FString& Version);

	/** Removes older versions and leftovers beside this version. Files it does not know stay. */
	LIMANPAWS_API void Tidy(const FString& Root, const FString& Version);

	/** Removes a version's files, and folders that are empty then. Does nothing while it is running. */
	LIMANPAWS_API bool Remove(const FString& Folder);
}
