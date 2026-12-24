#include "Update/UpdateSubsystem.h"

#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "LimanPaws.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Update/Updater.h"

namespace LimanUpdate
{
	static const TCHAR* const Releases = TEXT("https://github.com/Resniick/Liman-Paws/releases");

	/** GitHub sends every request on to another server. That address stays good for a while, which saves asking again for every part. */
	using FDetours = TMap<FString, FString>;

	static void Fetch(const TSharedRef<FDetours>& Detours, const FString& Url, int64 Offset, int64 Size, FUpdateAnswer Answer)
	{
		const FString* Detour = Detours->Find(Url);
		const FHttpRequestRef Request = FHttpModule::Get().CreateRequest();
		Request->SetVerb(TEXT("GET"));
		Request->SetURL(Detour ? *Detour : Url);
		if (Size > 0)
		{
			Request->SetHeader(TEXT("Range"), FString::Printf(TEXT("bytes=%lld-%lld"), Offset, Offset + Size - 1));
		}
		Request->OnProcessRequestComplete().BindLambda([Detours, Url, Size, Answer = MoveTemp(Answer)](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
		{
			const int32 Code = bConnected && Response ? Response->GetResponseCode() : 0;
			const bool bWorked = Size > 0 ? Code == EHttpResponseCodes::PartialContent && Response->GetContent().Num() == Size : Code == EHttpResponseCodes::Ok;
			if (!bWorked)
			{
				UE_LOG(LogLimanPaws, Log, TEXT("Update: no answer that helps (%d)"), Code);
				Detours->Remove(Url);
			}
			else if (Size > 0)
			{
				Detours->Add(Url, Response->GetEffectiveURL());
			}
			Answer(bWorked, bWorked ? Response->GetContent() : TArray<uint8>());
		});
		Request->ProcessRequest();
	}
}

void UUpdateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// A download looks like this: Liman Paws/LimanPaws.exe and Liman Paws/Game-0.2.1/Engine, LimanPaws, update.manifest.
	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::RootDir()).TrimChar(TEXT('/'));
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *(Folder / LimanUpdate::ManifestName), FILEREAD_Silent))
	{
		return;
	}
	const TOptional<FUpdateManifest> Installed = FUpdateManifest::Load(Bytes);
	Root = FPaths::GetPath(Folder);
	if (!Installed || FPaths::GetCleanFilename(Folder) != LimanUpdate::GetFolderName(Installed->Version) || !IFileManager::Get().FileExists(*(Root / LimanUpdate::StartName)))
	{
		return;
	}
	FString Address = LimanUpdate::Releases;
	int32 Port = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("UpdatePort="), Port)) // For trying an update out before it is published.
	{
		Address = FString::Printf(TEXT("http://127.0.0.1:%d"), Port);
	}
	Updater = MakeShared<FUpdater>(*Installed, Root, Address,
		[Detours = MakeShared<LimanUpdate::FDetours>()](const FString& Url, int64 Offset, int64 Size, FUpdateAnswer Answer)
		{
			LimanUpdate::Fetch(Detours, Url, Offset, Size, MoveTemp(Answer));
		});
	Updater->OnChanged.AddUObject(this, &UUpdateSubsystem::HandleChanged);
}

void UUpdateSubsystem::Deinitialize()
{
	Updater.Reset(); // Waits for files being written.
	Super::Deinitialize();
}

void UUpdateSubsystem::Begin()
{
	if (bBegun || !Updater)
	{
		return;
	}
	bBegun = true;
	Updater->Tidy();
	Updater->Check();
}

void UUpdateSubsystem::HandleChanged()
{
	if (Updater->GetState() != EUpdateState::Done)
	{
		return;
	}
	const FString Start = Root / LimanUpdate::StartName;
	UE_LOG(LogLimanPaws, Log, TEXT("Update: starting version %s"), *Updater->GetVersion());
	FString Options = FCommandLine::GetOriginal();
	Options.TrimStartInline();
	Options.RemoveFromStart(FString(FApp::GetProjectName()) + TEXT(" ")); // LimanPaws.exe puts this in front every time.
	FPlatformProcess::CreateProc(*Start, *Options, true, false, false, nullptr, 0, *Root, nullptr);
	LeaveNow();
}

void UUpdateSubsystem::LeaveNow()
{
	// Unreal's own way out first prepares every graphics program still waiting in line, for minutes and without a window.
	// Meanwhile a new version could not remove this one. Progress and settings are on disk as soon as they change.
	FPlatformMisc::RequestExit(true);
}

void UUpdateSubsystem::OpenDownloads()
{
	FPlatformProcess::LaunchURL(LimanUpdate::Releases, nullptr, nullptr);
}
