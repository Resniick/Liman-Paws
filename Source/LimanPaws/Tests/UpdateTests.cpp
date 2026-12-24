#include "Tests/UpdateGround.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	TSet<FBlake3Hash> PiecesOf(const TArray<uint8>& Bytes)
	{
		TSet<FBlake3Hash> Pieces;
		int64 From = 0;
		for (const int64 End : LimanUpdate::Split(Bytes))
		{
			Pieces.Add(FBlake3::HashBuffer(Bytes.GetData() + From, End - From));
			From = End;
		}
		return Pieces;
	}

	const std::atomic<bool> GoOn = false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateSplitTest, "LimanPaws.Update.SplitFindsTheSamePiecesAfterAnInsertion", LimanTestFlags)
bool FUpdateSplitTest::RunTest(const FString& Parameters)
{
	TArray<uint8> Bytes = FUpdateGround::Noise(7, 6'000'000);
	const TArray<int64> Ends = LimanUpdate::Split(Bytes);
	UTEST_TRUE(FString::Printf(TEXT("6 MB become a good number of pieces (%d)"), Ends.Num()), Ends.Num() > 20 && Ends.Num() < 100);
	TestEqual("which cover everything", Ends.Last(), int64(Bytes.Num()));
	int64 From = 0;
	for (const int64 End : Ends)
	{
		TestTrue("No piece is too small, except the last, or too large", (End - From >= LimanUpdate::SmallestPiece || End == Bytes.Num()) && End - From <= LimanUpdate::LargestPiece);
		From = End;
	}
	const TSet<FBlake3Hash> Before = PiecesOf(Bytes);
	Bytes.Insert(FUpdateGround::Noise(8, 11), 2'000'000);
	const int32 New = PiecesOf(Bytes).Difference(Before).Num();
	TestTrue(FString::Printf(TEXT("Eleven bytes more change only the pieces around them (%d new)"), New), New >= 1 && New <= 3);
	TestEqual("Nothing has no pieces", LimanUpdate::Split(TArray<uint8>()).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateManifestTest, "LimanPaws.Update.ManifestSurvivesSaving", LimanTestFlags)
bool FUpdateManifestTest::RunTest(const FString& Parameters)
{
	const FUpdateGround Ground(TEXT("Manifest"));
	UTEST_EQUAL("Every file is in it", Ground.New.Files.Num(), 7);
	const TOptional<FUpdateManifest> Loaded = FUpdateManifest::Load(Ground.New.Save());
	UTEST_TRUE("It can be read again", Loaded.IsSet());
	TestEqual("with its version", Loaded->Version, FString(TEXT("1.1")));
	TestEqual("its size", Loaded->GetSize(), Ground.New.GetSize());
	TestTrue("which is that of all files", Loaded->GetSize() > 3'700'000 && Loaded->GetSize() < 3'800'000);
	TestTrue("and the same bytes when saved again", Loaded->Save() == Ground.New.Save());
	TestTrue("A file that is there twice is described twice but stored once", IFileManager::Get().FileSize(*(Ground.Web / TEXT("download/v1.1/LimanPaws-1.1.parts"))) < 3'600'000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateBrokenManifestTest, "LimanPaws.Update.BrokenManifestsAreRefused", LimanTestFlags)
bool FUpdateBrokenManifestTest::RunTest(const FString& Parameters)
{
	const FUpdateGround Ground(TEXT("Broken"));
	const TArray<uint8> Good = Ground.New.Save();
	UTEST_TRUE("The good one is fine", FUpdateManifest::Load(Good).IsSet());
	TestFalse("Nothing", FUpdateManifest::Load({}).IsSet());
	for (int32 Length = 1; Length < Good.Num(); Length += 7)
	{
		if (FUpdateManifest::Load(TArray<uint8>(Good.GetData(), Length)).IsSet()) { AddError(FString::Printf(TEXT("Cut off after %d bytes"), Length)); }
	}
	TestFalse("A web page", FUpdateManifest::Load(TArray<uint8>(reinterpret_cast<const uint8*>("<!DOCTYPE html><html><body>Not Found</body></html>"), 50)).IsSet());

	const auto Refused = [&](const TCHAR* What, TFunctionRef<void(FUpdateManifest&)> Break)
	{
		FUpdateManifest Bad = Ground.New;
		Break(Bad);
		TestFalse(What, FUpdateManifest::Load(Bad.Save()).IsSet());
	};
	Refused(TEXT("A file outside the folder"), [](FUpdateManifest& Bad) { Bad.Files[0].Path = TEXT("../LimanPaws.exe"); });
	Refused(TEXT("A piece that does not exist"), [](FUpdateManifest& Bad) { Bad.Files[0].Blocks.Add(Bad.Blocks.Num()); });
	Refused(TEXT("A piece before the first"), [](FUpdateManifest& Bad) { Bad.Files[0].Blocks.Add(-1); });
	Refused(TEXT("A piece of negative size"), [](FUpdateManifest& Bad) { Bad.Blocks[0].Size = -5; });
	Refused(TEXT("A huge piece"), [](FUpdateManifest& Bad) { Bad.Blocks[0].Size = MAX_int32; });
	Refused(TEXT("A piece from before the start"), [](FUpdateManifest& Bad) { Bad.Blocks[0].Offset = -1; });
	Refused(TEXT("A version that is a path"), [](FUpdateManifest& Bad) { Bad.Version = TEXT("1/../.."); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdatePathTest, "LimanPaws.Update.UnsafePathsAreRefused", LimanTestFlags)
bool FUpdatePathTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Good : { TEXT("a.txt"), TEXT("Engine/Binaries/Win64/x.dll"), TEXT("A folder/..b/c..d.txt") })
	{
		TestTrue(Good, LimanUpdate::IsSafePath(Good));
	}
	for (const TCHAR* Bad : { TEXT(""), TEXT(".."), TEXT("../a"), TEXT("a/../../b"), TEXT("a/.."), TEXT("/a"), TEXT("\\a"), TEXT("a\\..\\..\\b"), TEXT("C:/a"), TEXT("C:a"),
		TEXT("a.txt:hidden"), TEXT("//server/share"), TEXT("a//b"), TEXT("a/"), TEXT("./a"), TEXT("a/. ./b "), TEXT("a/.. /b"), TEXT("a/b."), TEXT("a\nb"), TEXT("a*b") })
	{
		TestFalse(Bad, LimanUpdate::IsSafePath(Bad));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateVersionTest, "LimanPaws.Update.KnowsWhichVersionIsNewer", LimanTestFlags)
bool FUpdateVersionTest::RunTest(const FString& Parameters)
{
	TestTrue("0.2.1 after 0.2.0", LimanUpdate::IsNewer(TEXT("0.2.1"), TEXT("0.2.0")));
	TestTrue("0.10 after 0.9", LimanUpdate::IsNewer(TEXT("0.10"), TEXT("0.9")));
	TestTrue("0.3 after 0.2.9", LimanUpdate::IsNewer(TEXT("0.3"), TEXT("0.2.9")));
	TestTrue("1.0.1 after 1.0", LimanUpdate::IsNewer(TEXT("1.0.1"), TEXT("1.0")));
	TestFalse("The same", LimanUpdate::IsNewer(TEXT("0.2.1"), TEXT("0.2.1")));
	TestFalse("The same with a zero more", LimanUpdate::IsNewer(TEXT("0.3.0"), TEXT("0.3")));
	TestFalse("An older one", LimanUpdate::IsNewer(TEXT("0.2.0"), TEXT("0.2.1")));
	for (const TCHAR* Bad : { TEXT(""), TEXT("v1"), TEXT("1."), TEXT(".1"), TEXT("1..2"), TEXT("1/2"), TEXT("-1"), TEXT("1.2-beta"), TEXT("99999999999") })
	{
		TestFalse(FString::Printf(TEXT("'%s' is not a version"), Bad), LimanUpdate::IsVersion(Bad));
		TestFalse(FString::Printf(TEXT("and '%s' is never newer"), Bad), LimanUpdate::IsNewer(Bad, TEXT("0.1")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateInstallTest, "LimanPaws.Update.BuildsTheNewVersionFromOldAndDownloadedPieces", LimanTestFlags)
bool FUpdateInstallTest::RunTest(const FString& Parameters)
{
	const FUpdateGround Ground(TEXT("Install"));
	const TMap<FString, uint32> Before = FUpdateGround::Contents(Ground.Root / TEXT("Game-1.0"));
	{
		FUpdateInstaller Installer(Ground.New, Ground.Root);
		UTEST_TRUE("What is already here is copied", Installer.CopyOld(Ground.Old, GoOn));
		TestFalse("That is not all", Installer.Finish());
		TestFalse("and has no real name yet", FUpdateGround::Exists(Ground.Root / TEXT("Game-1.1")));
		int64 Size = 0;
		for (const FUpdatePart& Part : Installer.PlanParts())
		{
			Size += Part.Size;
			UTEST_TRUE("A downloaded part fits", Installer.AddPart(Part, Ground.Download(Part)));
		}
		TestTrue(FString::Printf(TEXT("Only what changed was needed (%lld bytes)"), Size), Size > 350'000 && Size < 1'100'000);
		TestEqual("as said before", FUpdateInstaller::GetDownloadSize(Ground.New, Ground.Old), Size);
		TestEqual("Nothing is missing", Installer.PlanParts().Num(), 0);
		UTEST_TRUE("It is finished", Installer.Finish());
	}
	TestTrue("The new version is exactly as it was made", Ground.HasNewVersion());
	TestTrue("and carries its manifest", FUpdateManifest::Load([&] { TArray<uint8> Bytes; FFileHelper::LoadFileToArray(Bytes, *(Ground.Root / TEXT("Game-1.1/update.manifest"))); return Bytes; }()).IsSet());
	TestFalse("No leftovers", FUpdateGround::Exists(Ground.Root / TEXT("Game-1.1.part")));
	TestTrue("The old version is untouched", FUpdateGround::Contents(Ground.Root / TEXT("Game-1.0")).OrderIndependentCompareEqual(Before));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateRepairTest, "LimanPaws.Update.RepairsBrokenOldFiles", LimanTestFlags)
bool FUpdateRepairTest::RunTest(const FString& Parameters)
{
	const FUpdateGround Ground(TEXT("Repair"));
	const FString World = Ground.Root / TEXT("Game-1.0/LimanPaws/Content/World.ucas");
	TArray<uint8> Bytes;
	FFileHelper::LoadFileToArray(Bytes, *World);
	Bytes[2'500'000] ^= 1; // One bit fell over,
	Bytes.SetNum(2'900'000); // the end is missing,
	FFileHelper::SaveArrayToFile(Bytes, *World);
	IFileManager::Get().Delete(*(Ground.Root / TEXT("Game-1.0/Engine/Same.dll"))); // and a file is gone. There is a copy of it.

	FUpdateInstaller Installer(Ground.New, Ground.Root);
	UTEST_TRUE("What is still good is copied", Installer.CopyOld(Ground.Old, GoOn));
	int64 Size = 0;
	for (const FUpdatePart& Part : Installer.PlanParts())
	{
		Size += Part.Size;
		UTEST_TRUE("A downloaded part fits", Installer.AddPart(Part, Ground.Download(Part)));
	}
	TestTrue("More is downloaded than someone with good files needs", Size > FUpdateInstaller::GetDownloadSize(Ground.New, Ground.Old));
	UTEST_TRUE("It is finished", Installer.Finish());
	TestTrue("and right", Ground.HasNewVersion());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateWrongBytesTest, "LimanPaws.Update.RefusesWrongBytes", LimanTestFlags)
bool FUpdateWrongBytesTest::RunTest(const FString& Parameters)
{
	const FUpdateGround Ground(TEXT("Wrong"));
	{
		FUpdateInstaller Installer(Ground.New, Ground.Root);
		UTEST_TRUE("The old version is copied", Installer.CopyOld(Ground.Old, GoOn));
		const TArray<FUpdatePart> Parts = Installer.PlanParts();
		UTEST_TRUE("Something is missing", Parts.Num() > 0);
		for (const FUpdatePart& Part : Parts)
		{
			TArray<uint8> Bytes = Ground.Download(Part);
			UTEST_TRUE("The website has it", Bytes.Num() > 0);
			Bytes.Last() ^= 1;
			TestFalse("One wrong bit is noticed", Installer.AddPart(Part, Bytes));
			Bytes.Pop();
			TestFalse("so is a missing byte", Installer.AddPart(Part, Bytes));
			TestFalse("and nothing at all", Installer.AddPart(Part, {}));
		}
		TestFalse("It never counts as finished", Installer.Finish());
	}
	TestFalse("Giving up leaves nothing behind", FUpdateGround::Exists(Ground.Root / TEXT("Game-1.1.part")) || FUpdateGround::Exists(Ground.Root / TEXT("Game-1.1")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateSwitchTest, "LimanPaws.Update.SwitchKeepsTheOldStartUntilTheNewIsThere", LimanTestFlags)
bool FUpdateSwitchTest::RunTest(const FString& Parameters)
{
	const FUpdateGround Ground(TEXT("Switch"));
	const FString Start = Ground.Root / LimanUpdate::StartName;
	TestFalse("A version that is not there cannot be started", LimanUpdate::Switch(Ground.Root, TEXT("1.1")));
	TestEqual("so the old one still is", FUpdateGround::Read(Start), FString(TEXT("starts 1.0")));

	FUpdateGround::Put(Ground.Root / TEXT("Game-1.1") / LimanUpdate::StartInside, TEXT("starts 1.1"));
	{
		const TUniquePtr<FArchive> InUse(IFileManager::Get().CreateFileReader(*Start));
		TestFalse("If the start program cannot be replaced", LimanUpdate::Switch(Ground.Root, TEXT("1.1")));
	}
	TestEqual("it stays", FUpdateGround::Read(Start), FString(TEXT("starts 1.0")));
	TestTrue("Otherwise it is replaced", LimanUpdate::Switch(Ground.Root, TEXT("1.1")));
	TestEqual("and starts the new version", FUpdateGround::Read(Start), FString(TEXT("starts 1.1")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateTidyTest, "LimanPaws.Update.TidyRemovesOnlyItsOwnFiles", LimanTestFlags)
bool FUpdateTidyTest::RunTest(const FString& Parameters)
{
	const FUpdateGround Ground(TEXT("Tidy"));
	const FString Old = Ground.Root / TEXT("Game-1.0");
	for (const TCHAR* Other : { TEXT("My pictures/cat.png"), TEXT("Game-1.0/Engine/mine.txt"), TEXT("Game-0.9/unknown.txt"), TEXT("Game-night/plan.txt"), TEXT("Game-2.0/newer.txt") })
	{
		FUpdateGround::Put(Ground.Root / Other, TEXT("mine"));
	}
	FUpdateGround::Put(Ground.Root / TEXT("Game-1.1/a.txt"), TEXT("running"));
	FUpdateGround::Put(Ground.Root / TEXT("Game-1.2.part/half.txt"), TEXT("half"));
	FUpdateGround::Put(Ground.Root / TEXT("LimanPaws.old.exe"), TEXT("starts 1.0"));
	{
		const TUniquePtr<FArchive> Running(IFileManager::Get().CreateFileReader(*(Old / TEXT("LimanPaws/Game.exe"))));
		LimanUpdate::Tidy(Ground.Root, TEXT("1.1"));
		TestTrue("A version that is still running keeps all its files", FUpdateGround::Exists(Old / TEXT("LimanPaws/Content/World.ucas")) && FUpdateGround::Exists(Old / LimanUpdate::ManifestName));
	}
	LimanUpdate::Tidy(Ground.Root, TEXT("1.1"));
	TestFalse("Later its files go", FUpdateGround::Exists(Old / TEXT("LimanPaws")) || FUpdateGround::Exists(Old / LimanUpdate::ManifestName) || FUpdateGround::Exists(Old / TEXT("Engine/Same.dll")));
	TestFalse("So does what an interrupted update left", FUpdateGround::Exists(Ground.Root / TEXT("Game-1.2.part")));
	TestFalse("and the old start program", FUpdateGround::Exists(Ground.Root / TEXT("LimanPaws.old.exe")));
	for (const TCHAR* Other : { TEXT("My pictures/cat.png"), TEXT("Game-1.0/Engine/mine.txt"), TEXT("Game-0.9/unknown.txt"), TEXT("Game-night/plan.txt"), TEXT("Game-2.0/newer.txt"), TEXT("Game-1.1/a.txt"), TEXT("LimanPaws.exe") })
	{
		TestTrue(FString::Printf(TEXT("%s stays"), Other), FUpdateGround::Exists(Ground.Root / Other));
	}
	return true;
}

#endif
