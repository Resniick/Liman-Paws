#include "Update/Updater.h"

#include "Async/Async.h"
#include "Containers/Ticker.h"
#include "HAL/PlatformMisc.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

FString LimanUpdate::Describe(const FUpdateManifest& Manifest)
{
	const TArray<uint8> Bytes = Manifest.Save();
	return FString::Printf(TEXT("{ \"version\": \"%s\", \"format\": %d, \"manifest\": \"%s\" }\n"),
		*Manifest.Version, Format, *LexToString(FBlake3::HashBuffer(Bytes.GetData(), Bytes.Num())));
}

FUpdater::FUpdater(const FUpdateManifest& InInstalled, const FString& InRoot, const FString& InAddress, FFetch InFetch)
	: Installed(InInstalled)
	, Root(InRoot)
	, Address(InAddress)
	, FetchBytes(MoveTemp(InFetch))
{
	Later = [](float Seconds, TFunction<void()> What)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([What = MoveTemp(What)](float) { What(); return false; }), Seconds);
	};
	GetFreeSpace = [this]
	{
		uint64 Total = 0, Free = 0;
		return FPlatformMisc::GetDiskTotalAndFreeSpace(Root, Total, Free) ? int64(Free) : MAX_int64;
	};
}

FUpdater::~FUpdater()
{
	DropRun();
	Pipe.WaitUntilEmpty();
}

void FUpdater::SetState(EUpdateState NewState, EUpdateProblem NewProblem)
{
	State = NewState;
	Problem = NewProblem;
	OnChanged.Broadcast();
}

FString FUpdater::GetUrl(const TCHAR* Extension) const
{
	return FString::Printf(TEXT("%s/download/v%s/LimanPaws-%s.%s"), *Address, *Version, *Version, Extension);
}

void FUpdater::Check()
{
	if (State != EUpdateState::None)
	{
		return;
	}
	FetchBytes(Address + TEXT("/latest/download/update.json"), 0, 0, [Weak = AsWeak()](bool bWorked, const TArray<uint8>& Bytes)
	{
		const TSharedPtr<FUpdater> Self = Weak.Pin();
		if (Self && bWorked && Self->State == EUpdateState::None)
		{
			Self->HandleNewest(Bytes);
		}
	});
}

void FUpdater::HandleNewest(const TArray<uint8>& Bytes)
{
	const FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
	TSharedPtr<FJsonObject> Newest;
	int32 Format = 0;
	FString Found;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(Text.Length(), Text.Get())), Newest) || !Newest
		|| !Newest->TryGetStringField(TEXT("version"), Found) || !Newest->TryGetNumberField(TEXT("format"), Format)
		|| !LimanUpdate::IsNewer(Found, Installed.Version))
	{
		return;
	}
	Version = Found;
	if (Format > LimanUpdate::Format)
	{
		SetState(EUpdateState::ByHand);
		return;
	}
	if (!Newest->TryGetStringField(TEXT("manifest"), ManifestHash))
	{
		return;
	}
	FetchBytes(GetUrl(TEXT("manifest")), 0, 0, [Weak = AsWeak()](bool bWorked, const TArray<uint8>& Bytes)
	{
		const TSharedPtr<FUpdater> Self = Weak.Pin();
		if (Self && bWorked && Self->State == EUpdateState::None)
		{
			Self->HandleManifest(Bytes);
		}
	});
}

void FUpdater::HandleManifest(const TArray<uint8>& Bytes)
{
	if (LexToString(FBlake3::HashBuffer(Bytes.GetData(), Bytes.Num())) != ManifestHash)
	{
		return;
	}
	TOptional<FUpdateManifest> Loaded = FUpdateManifest::Load(Bytes);
	if (!Loaded || Loaded->Version != Version)
	{
		return;
	}
	New = MoveTemp(*Loaded);
	DownloadSize = FUpdateInstaller::GetDownloadSize(New, Installed);
	SetState(EUpdateState::Available);
}

template <typename T>
void FUpdater::Do(TFunction<T(FRun&)> Work, TFunction<void(T)> Next)
{
	Pipe.Launch(TEXT("LimanUpdate"), [Work = MoveTemp(Work), Next = MoveTemp(Next), Run = Run, Weak = AsWeak()]() mutable
	{
		T Result = Work(*Run);
		const TWeakPtr<FRun> Same = Run;
		Run.Reset(); // If it was cancelled, the files go here and not on the game thread.
		AsyncTask(ENamedThreads::GameThread, [Next = MoveTemp(Next), Result = MoveTemp(Result), Same, Weak]() mutable
		{
			const TSharedPtr<FUpdater> Self = Weak.Pin();
			if (Self && Self->Run && Self->Run == Same.Pin())
			{
				Next(MoveTemp(Result));
			}
		});
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void FUpdater::Tidy()
{
	Pipe.Launch(TEXT("LimanUpdateTidy"), [InRoot = Root, Current = Installed.Version] { LimanUpdate::Tidy(InRoot, Current); }, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void FUpdater::Start()
{
	if (State != EUpdateState::Available && State != EUpdateState::Failed)
	{
		return;
	}
	constexpr int64 Spare = 200'000'000; // bytes, so that Windows and saved games still have some
	if (GetFreeSpace() < New.GetSize() + Spare * (New.GetSize() > Spare))
	{
		SetState(EUpdateState::Failed, EUpdateProblem::NoRoom);
		return;
	}
	Downloaded = 0;
	Run = MakeShared<FRun>(New, Root);
	SetState(EUpdateState::Preparing);
	struct FPrepared { bool bWorked; TArray<FUpdatePart> Parts; };
	Do<FPrepared>([Old = Installed](FRun& Work)
	{
		const bool bWorked = Work.Installer.CopyOld(Old, Work.bStop);
		return FPrepared{ bWorked, Work.Installer.PlanParts() };
	},
	[this](FPrepared Prepared) { HandlePrepared(Prepared.bWorked, MoveTemp(Prepared.Parts)); });
}

void FUpdater::HandlePrepared(bool bWorked, TArray<FUpdatePart> InParts)
{
	if (!bWorked)
	{
		DropRun();
		SetState(EUpdateState::Failed, EUpdateProblem::CannotWrite);
		return;
	}
	Parts = MoveTemp(InParts);
	NextPart = 0;
	PartsLeft = Parts.Num();
	DownloadSize = 0; // Known exactly now that the old files were looked at.
	for (const FUpdatePart& Part : Parts)
	{
		DownloadSize += Part.Size;
	}
	SetState(EUpdateState::Downloading);
	constexpr int32 AtOnce = 4;
	for (int32 Index = 0; Index < AtOnce; ++Index)
	{
		FetchMore();
	}
	if (Parts.IsEmpty())
	{
		HandlePart({}, 0, true);
	}
}

void FUpdater::FetchMore()
{
	if (Parts.IsValidIndex(NextPart))
	{
		Fetch(Parts[NextPart++], 0);
	}
}

void FUpdater::Fetch(const FUpdatePart& Part, int32 Try)
{
	FetchBytes(GetUrl(TEXT("parts")), Part.Offset, Part.Size, [this, Part, Try, Weak = AsWeak(), Same = TWeakPtr<FRun>(Run)](bool bWorked, const TArray<uint8>& Bytes)
	{
		const TSharedPtr<FUpdater> Self = Weak.Pin();
		if (!Self || !Run || Run != Same.Pin())
		{
			return;
		}
		if (!bWorked)
		{
			HandlePart(Part, Try, false);
			return;
		}
		Do<bool>([Part, Bytes](FRun& Work) { return Work.Installer.AddPart(Part, Bytes); }, [this, Part, Try](bool bRight) { HandlePart(Part, Try, bRight); });
	});
}

void FUpdater::HandlePart(const FUpdatePart& Part, int32 Try, bool bWorked)
{
	if (!bWorked)
	{
		constexpr int32 Tries = 5;
		if (Try + 1 == Tries)
		{
			DropRun();
			SetState(EUpdateState::Failed, EUpdateProblem::Connection);
			return;
		}
		Later(float(1 << Try), [this, Part, Try, Weak = AsWeak(), Same = TWeakPtr<FRun>(Run)]
		{
			const TSharedPtr<FUpdater> Self = Weak.Pin();
			if (Self && Run && Run == Same.Pin())
			{
				Fetch(Part, Try + 1);
			}
		});
		return;
	}
	Downloaded += Part.Size;
	if (--PartsLeft > 0)
	{
		FetchMore();
		return;
	}
	SetState(EUpdateState::Installing);
	Do<bool>([InRoot = Root, InVersion = Version](FRun& Work)
	{
		if (!Work.Installer.Finish())
		{
			return false;
		}
		if (Work.bStop || !LimanUpdate::Switch(InRoot, InVersion))
		{
			LimanUpdate::Remove(InRoot / LimanUpdate::GetFolderName(InVersion));
			return false;
		}
		return true;
	},
	[this](bool bDone) { HandleFinished(bDone); });
}

void FUpdater::HandleFinished(bool bWorked)
{
	DropRun();
	SetState(bWorked ? EUpdateState::Done : EUpdateState::Failed, bWorked ? EUpdateProblem::None : EUpdateProblem::CannotWrite);
}

void FUpdater::DropRun()
{
	if (Run)
	{
		Run->bStop = true;
		Pipe.Launch(TEXT("LimanUpdateStop"), [Last = MoveTemp(Run)]() mutable { Last.Reset(); }, UE::Tasks::ETaskPriority::BackgroundNormal);
		Run.Reset();
	}
}

void FUpdater::Cancel()
{
	if (CanCancel() || State == EUpdateState::Failed)
	{
		DropRun();
		SetState(EUpdateState::Available);
	}
}
