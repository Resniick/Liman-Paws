#include "GameMapsSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"

#if WITH_DEV_AUTOMATION_TESTS

// Breaks when the map the game starts on is renamed, moved or never saved.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLimanStartMapExistsTest, "LimanPaws.Smoke.StartMapExists",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FLimanStartMapExistsTest::RunTest(const FString& Parameters)
{
	const FString Map = FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap());
	return TestTrue(FString::Printf(TEXT("Start map '%s' exists"), *Map), FPackageName::DoesPackageExist(Map));
}

#endif
