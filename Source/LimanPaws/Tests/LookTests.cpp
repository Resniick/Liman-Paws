#include "Tests/Snapshot.h"
#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cat/CatCharacter.h"
#include "Cat/CatPoseComponent.h"

// Pictures for a person to look at. Not part of the normal run: see Tools/run-tests.ps1.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatLookTest, "LimanVisual.CatPoses", LimanTestFlags | EAutomationTestFlags::NonNullRHI)
bool FCatLookTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("CatLook"));
	UWorld& World = *Game.Instance->GetWorld();
	Game.SpawnBox(FVector(0.f, 0.f, -50.f), FVector(2000.f, 2000.f, 100.f));
	LimanSnapshot::AddSun(World, FRotator(-45.f, 150.f, 0.f), 4.f);
	LimanSnapshot::AddSun(World, FRotator(-25.f, -60.f, 0.f), 1.5f);
	LimanSnapshot::AddSun(World, FRotator(60.f, 0.f, 0.f), 1.f); // light bouncing up from the ground

	UClass* CatClass = LoadClass<ACatCharacter>(nullptr, TEXT("/Game/Cat/BP_Cat.BP_Cat_C"));
	UTEST_NOT_NULL("BP_Cat", CatClass);
	ACatCharacter* Cat = World.SpawnActor<ACatCharacter>(CatClass, FVector(0.f, 0.f, 14.f), FRotator::ZeroRotator);
	UCatPoseComponent* Body = Cat->FindComponentByClass<UCatPoseComponent>();

	const auto Moving = [](float Speed, float Stride) { FCatPoseInput In; In.Speed = Speed; In.Stride = Stride; return In; };
	TArray<FCatPoseInput> Poses;
	Poses.Add(FCatPoseInput());
	Poses.Add(Moving(300.f, 0.1f));
	Poses.Add(Moving(300.f, 0.6f));
	Poses.Add(Moving(650.f, 0.25f));
	Poses.Add(Moving(650.f, 0.75f));
	Poses.Add(Moving(100.f, 0.2f));
	Poses.Last().Crouch = 1.f;
	Poses.AddDefaulted_GetRef().Loaf = 1.f;
	Poses.AddDefaulted_GetRef().Groom = 1.f;
	Poses.AddDefaulted_GetRef().Purr = 1.f;
	Poses.AddDefaulted_GetRef().Swipe = 1.f;
	Poses.Add(Moving(300.f, 0.f));
	Poses.Last().Air = 1.f;
	Poses.Last().VerticalSpeed = 500.f;
	Poses.Add(Moving(300.f, 0.f));
	Poses.Last().Air = 1.f;
	Poses.Last().VerticalSpeed = -500.f;

	const FIntPoint Size(480, 360);
	const auto Photograph = [&](float Side) { return LimanSnapshot::Take(World, FVector(75.f, 120.f * Side, 45.f), FVector(-2.f, 0.f, 15.f), Size, 32.f); };
	TArray<TArray<FColor>> Pictures;
	for (const FCatPoseInput& Pose : Poses)
	{
		Body->Apply(CatPose::Compute(Pose));
		Pictures.Add(Photograph(Pose.Groom + Pose.Swipe > 0.f ? 1.f : -1.f)); // from the side of the busy paw
	}
	TestTrue(TEXT("Saved/Pictures/CatPoses.png"), LimanSnapshot::SaveSheet(TEXT("CatPoses"), Pictures, Size, 4));
	return true;
}

#endif
