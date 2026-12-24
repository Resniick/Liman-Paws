#include "Tests/UpdateGround.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdaterOffersTest, "LimanPaws.Update.OffersANewerVersion", LimanTestFlags)
bool FUpdaterOffersTest::RunTest(const FString& Parameters)
{
	FUpdaterGround Ground(TEXT("Offers"));
	Ground.Updater->Check();
	TestEqual("It is offered", Ground.Updater->GetState(), EUpdateState::Available);
	TestEqual("by name", Ground.Updater->GetVersion(), FString(TEXT("1.1")));
	TestEqual("with the size of the download", Ground.Updater->GetDownloadSize(), FUpdateInstaller::GetDownloadSize(Ground.New, Ground.Old));
	TestEqual("The menu hears of it once", Ground.States.Num(), 1);
	TestTrue("Nothing is installed without being asked", Ground.IsUntouched());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdaterQuietTest, "LimanPaws.Update.SaysNothingWhenThereIsNothingNewOrNoInternet", LimanTestFlags)
bool FUpdaterQuietTest::RunTest(const FString& Parameters)
{
	FUpdaterGround Ground(TEXT("Quiet"));
	const FString Newest = Ground.Web / TEXT("latest/download/update.json");
	const auto IsQuiet = [&](const TCHAR* When)
	{
		Ground.Reopen();
		Ground.Updater->Check();
		TestTrue(When, Ground.Settle() && Ground.Updater->GetState() == EUpdateState::None && Ground.States.IsEmpty());
		Ground.Updater->Start();
		TestTrue("and nothing can be started", Ground.Updater->GetState() == EUpdateState::None && Ground.IsUntouched());
	};
	Ground.bOnline = false;
	IsQuiet(TEXT("No internet"));
	Ground.bOnline = true;
	FUpdateGround::Put(Newest, *LimanUpdate::Describe(Ground.Old));
	IsQuiet(TEXT("The same version"));
	for (const TCHAR* Odd : { TEXT(""), TEXT("<html>"), TEXT("{}"), TEXT("[1]"), TEXT("{\"version\":\"../../x\",\"format\":1,\"manifest\":\"00\"}"), TEXT("{\"version\":\"9.9\",\"format\":1,\"manifest\":\"00\"}") })
	{
		FUpdateGround::Put(Newest, Odd);
		IsQuiet(Odd);
	}
	FUpdateGround::Put(Newest, *LimanUpdate::Describe(Ground.New));
	FFileHelper::SaveArrayToFile(Ground.Old.Save(), *(Ground.Web / TEXT("download/v1.1/LimanPaws-1.1.manifest")));
	IsQuiet(TEXT("A list of files that is not the announced one"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdaterInstallsTest, "LimanPaws.Update.InstallsAndAsksToRestart", LimanTestFlags)
bool FUpdaterInstallsTest::RunTest(const FString& Parameters)
{
	FUpdaterGround Ground(TEXT("Installs"));
	Ground.Updater->Check();
	UTEST_EQUAL("There is something new", Ground.Updater->GetState(), EUpdateState::Available);
	Ground.Updater->Start();
	Ground.Updater->Start(); // Twice is once.
	UTEST_TRUE("It comes to an end", Ground.Settle());
	TestTrue("in this order", Ground.States == TArray<EUpdateState>({ EUpdateState::Available, EUpdateState::Preparing, EUpdateState::Downloading, EUpdateState::Installing, EUpdateState::Done }));
	TestEqual("Everything was downloaded", Ground.Updater->GetDownloaded(), Ground.Updater->GetDownloadSize());
	TestTrue("The new version is there", Ground.HasNewVersion());
	TestEqual("and is what starts next", FUpdateGround::Read(Ground.Root / TEXT("LimanPaws.exe")), FString(TEXT("starts 1.1")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdaterTriesTest, "LimanPaws.Update.TriesAgainThenSaysSo", LimanTestFlags)
bool FUpdaterTriesTest::RunTest(const FString& Parameters)
{
	FUpdaterGround Ground(TEXT("Tries"));
	Ground.Updater->Check();
	Ground.Trouble = MAX_int32 - 1;
	Ground.Asked = 0;
	Ground.Updater->Start();
	UTEST_TRUE("It gives up at some point", Ground.Settle());
	TestTrue("and says what is wrong", Ground.Updater->GetState() == EUpdateState::Failed && Ground.Updater->GetProblem() == EUpdateProblem::Connection);
	TestTrue(FString::Printf(TEXT("after trying for a while (%d times, %.0f s)"), Ground.Asked, Ground.Waited), Ground.Asked >= 4 && Ground.Waited > 5.f);
	Ground.Updater->Cancel();
	TestTrue("The game is as before", Ground.BecomesUntouched());

	Ground.Trouble = 3; // Broken off, wrong bytes, broken off, and then fine.
	Ground.Updater->Start();
	UTEST_TRUE("Another try comes to an end", Ground.Settle());
	TestEqual("and gets over a bad moment", Ground.Updater->GetState(), EUpdateState::Done);
	TestTrue("with everything right", Ground.HasNewVersion());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdaterCancelTest, "LimanPaws.Update.CancelLeavesNothingBehind", LimanTestFlags)
bool FUpdaterCancelTest::RunTest(const FString& Parameters)
{
	FUpdaterGround Ground(TEXT("Cancel"));
	Ground.Updater->Check();
	Ground.Updater->Start();
	Ground.Updater->Cancel();
	TestEqual("The offer stays", Ground.Updater->GetState(), EUpdateState::Available);
	Ground.Settle();
	FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
	TestEqual("also when the work that was going on is over", Ground.Updater->GetState(), EUpdateState::Available);

	Ground.Trouble = 1; // It waits before the next try, which is when the player gives up, and then the game is closed.
	Ground.Updater->Start();
	while (Ground.Waiting.IsEmpty() && Ground.Updater->IsWorking()) { FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread); FPlatformProcess::Sleep(0.002f); }
	TestEqual("It was downloading", Ground.Updater->GetState(), EUpdateState::Downloading);
	Ground.Updater->Cancel();
	Ground.Settle();
	TestEqual("A late try does nothing", Ground.Updater->GetState(), EUpdateState::Available);
	Ground.Updater->Start();
	Ground.Updater.Reset();
	TestTrue("Nothing is left", Ground.IsUntouched());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdaterRoomTest, "LimanPaws.Update.SaysWhenItCannotWrite", LimanTestFlags)
bool FUpdaterRoomTest::RunTest(const FString& Parameters)
{
	FUpdaterGround Ground(TEXT("Room"));
	Ground.Updater->Check();
	Ground.Updater->GetFreeSpace = [] { return int64(1'000'000); };
	Ground.Asked = 0;
	Ground.Updater->Start();
	TestTrue("A full disk", Ground.Settle() && Ground.Updater->GetState() == EUpdateState::Failed && Ground.Updater->GetProblem() == EUpdateProblem::NoRoom);
	Ground.Updater->GetFreeSpace = [] { return int64(1'000'000'000); };
	FUpdateGround::Put(Ground.Root / TEXT("Game-1.1.part"), TEXT("in the way"));
	Ground.Updater->Start();
	TestTrue("A folder it cannot make", Ground.Settle() && Ground.Updater->GetState() == EUpdateState::Failed && Ground.Updater->GetProblem() == EUpdateProblem::CannotWrite);
	TestEqual("Both are said before downloading anything", Ground.Asked, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdaterFormatTest, "LimanPaws.Update.OffersNewerFormatsByHand", LimanTestFlags)
bool FUpdaterFormatTest::RunTest(const FString& Parameters)
{
	FUpdaterGround Ground(TEXT("Format"));
	FUpdateGround::Put(Ground.Web / TEXT("latest/download/update.json"), TEXT("{\"version\":\"2.0\",\"format\":2,\"something\":[\"else\"]}"));
	Ground.Updater->Check();
	TestTrue("It is mentioned", Ground.Updater->GetState() == EUpdateState::ByHand && Ground.Updater->GetVersion() == TEXT("2.0"));
	Ground.Updater->Start();
	TestTrue("but not tried", Ground.Updater->GetState() == EUpdateState::ByHand && Ground.IsUntouched());
	return true;
}

#endif
