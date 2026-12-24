#pragma once

#include "CoreMinimal.h"
#include "Tasks/Pipe.h"
#include "Update/UpdateInstaller.h"

enum class EUpdateState : uint8
{
	None,        // nothing newer, or not known yet
	Available,
	ByHand,      // newer, but this version cannot install it
	Preparing,   // copies what is already here
	Downloading,
	Installing,
	Failed,
	Done         // the next start is the new version
};

enum class EUpdateProblem : uint8
{
	None,
	Connection,
	NoRoom,
	CannotWrite
};

using FUpdateAnswer = TFunction<void(bool bWorked, const TArray<uint8>& Bytes)>;

/** Finds a newer version, downloads what is missing and installs it. Lives on the game thread; the work with files does not. */
class LIMANPAWS_API FUpdater : public TSharedFromThis<FUpdater>
{
public:
	/** Fetches Size bytes from Offset, or everything if Size is 0. Answers on the game thread. */
	using FFetch = TFunction<void(const FString& Url, int64 Offset, int64 Size, FUpdateAnswer Answer)>;

	/** Root is the folder with LimanPaws.exe, Address the page with all releases. */
	FUpdater(const FUpdateManifest& InInstalled, const FString& InRoot, const FString& InAddress, FFetch InFetch);

	/** Stops, and waits until no file is being written. */
	~FUpdater();

	/** Asks for the newest version. Says nothing if there is none, or no internet. */
	void Check();

	/** Removes the versions before this one, and leftovers, in the background. */
	void Tidy();

	void Start();

	/** Goes back to the offer. Too late once it is installing. */
	void Cancel();
	bool CanCancel() const { return State == EUpdateState::Preparing || State == EUpdateState::Downloading; }

	EUpdateState GetState() const { return State; }
	EUpdateProblem GetProblem() const { return Problem; }
	bool IsWorking() const { return State == EUpdateState::Preparing || State == EUpdateState::Downloading || State == EUpdateState::Installing; }

	/** The newer one. */
	const FString& GetVersion() const { return Version; }

	int64 GetDownloadSize() const { return DownloadSize; } // bytes
	int64 GetDownloaded() const { return Downloaded; }     // bytes

	FSimpleMulticastDelegate OnChanged;

	/** The player has been told. */
	bool bSeen = false;

	/** Runs something a little later. */
	TFunction<void(float Seconds, TFunction<void()>)> Later;

	TFunction<int64()> GetFreeSpace; // bytes

private:
	struct FRun
	{
		FRun(const FUpdateManifest& Manifest, const FString& Root) : Installer(Manifest, Root) {}
		FUpdateInstaller Installer;
		std::atomic<bool> bStop = false;
	};

	void HandleNewest(const TArray<uint8>& Bytes);
	void HandleManifest(const TArray<uint8>& Bytes);
	void HandlePrepared(bool bWorked, TArray<FUpdatePart> InParts);
	void FetchMore();
	void Fetch(const FUpdatePart& Part, int32 Try);
	void HandlePart(const FUpdatePart& Part, int32 Try, bool bWorked);
	void HandleFinished(bool bWorked);
	void SetState(EUpdateState NewState, EUpdateProblem NewProblem = EUpdateProblem::None);
	void DropRun();

	/** Does Work with the installer away from the game thread, and then Next here, unless it was cancelled by then. */
	template <typename T>
	void Do(TFunction<T(FRun&)> Work, TFunction<void(T)> Next);

	/** Where a file of the new version is. */
	FString GetUrl(const TCHAR* Extension) const;

	const FUpdateManifest Installed;
	const FString Root;
	const FString Address;
	const FFetch FetchBytes;

	EUpdateState State = EUpdateState::None;
	EUpdateProblem Problem = EUpdateProblem::None;
	FString Version;
	FString ManifestHash;
	FUpdateManifest New;
	int64 DownloadSize = 0;
	int64 Downloaded = 0;

	TSharedPtr<FRun> Run;
	TArray<FUpdatePart> Parts;
	int32 NextPart = 0;
	int32 PartsLeft = 0;

	UE::Tasks::FPipe Pipe{ TEXT("LimanUpdate") }; // One thing after another.
};

namespace LimanUpdate
{
	/** What update.json says about the newest version. */
	LIMANPAWS_API FString Describe(const FUpdateManifest& Manifest);
}
