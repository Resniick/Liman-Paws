#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animals/Butterflies.h"
#include "Animals/WildAnimal.h"
#include "Cat/CatTracksComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "World/Undergrowth.h"

namespace LimanWildTest
{
	AWildAnimal* Put(FCatGame& Game, const FVector& At, EWildFear Fear)
	{
		AWildAnimal* Animal = Game.Spawn<AWildAnimal>(At);
		Animal->HeadAt = FVector(8.f, 0.f, 11.f);
		Animal->FrontLegAt = FVector(5.f, 3.f, 7.f);
		Animal->HindLegAt = FVector(-6.f, 4.f, 6.f);
		Animal->Fear = Fear;
		return Animal;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWildFleesTest, "LimanPaws.Animals.Wild.FleesAndCalmsDown", LimanTestFlags)
bool FWildFleesTest::RunTest(const FString&)
{
	FCatGame Game;
	AWildAnimal* Rabbit = LimanWildTest::Put(Game, FVector(1500.f, 0.f, 5.f), EWildFear::Runs);
	Game.Run(3.f);
	TestTrue(TEXT("Far from the cat it lives its life"), Rabbit->GetState() != AWildAnimal::EState::Fleeing);
	TestTrue(TEXT("near its place"), FVector::Dist2D(Rabbit->GetActorLocation(), Rabbit->GetHome()) < Rabbit->Roam + 20.f);

	Game.Cat->SetActorLocation(Rabbit->GetActorLocation() - FVector(300.f, 0.f, -15.f));
	Game.Run(0.4f, [&Game] { Game.Cat->AddMovementInput(FVector::ForwardVector); });
	TestTrue(TEXT("It flees from a cat that walks up to it"), Rabbit->GetState() == AWildAnimal::EState::Fleeing);
	const float Before = FVector::Dist2D(Rabbit->GetActorLocation(), Game.Cat->GetActorLocation());
	Game.Run(2.f);
	TestTrue(TEXT("away"), FVector::Dist2D(Rabbit->GetActorLocation(), Game.Cat->GetActorLocation()) > Before + 300.f);
	Game.Run(9.f);
	TestTrue(TEXT("and calms down"), Rabbit->GetState() != AWildAnimal::EState::Fleeing);
	TestTrue(TEXT("on the ground"), FMath::Abs(Rabbit->GetActorLocation().Z) < 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWildStalkTest, "LimanPaws.Animals.Wild.LetsACreepingCatComeCloser", LimanTestFlags)
bool FWildStalkTest::RunTest(const FString&)
{
	FCatGame Game;
	AWildAnimal* Deer = LimanWildTest::Put(Game, FVector(1000.f, 0.f, 5.f), EWildFear::Runs);
	Game.Cat->GetCatMovement()->bWantsToStalk = true;
	Game.Run(0.5f, [&Game] { Game.Cat->AddMovementInput(FVector::ForwardVector); });
	const float Creeping = Deer->GetShyOf(*Game.Cat);
	Game.Cat->GetCatMovement()->bWantsToStalk = false;
	Game.Run(1.f, [&Game] { Game.Cat->AddMovementInput(FVector::ForwardVector); });
	const float Walking = Deer->GetShyOf(*Game.Cat);
	TestTrue(TEXT("A creeping cat may come more than twice as close"), Creeping * 2.f < Walking);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWildRollsUpTest, "LimanPaws.Animals.Wild.AHedgehogRollsUp", LimanTestFlags)
bool FWildRollsUpTest::RunTest(const FString&)
{
	FCatGame Game;
	AWildAnimal* Hedgehog = LimanWildTest::Put(Game, FVector(400.f, 0.f, 5.f), EWildFear::RollsUp);
	Hedgehog->Shy = 200.f;
	Hedgehog->Roam = 10.f;
	Game.Cat->SetActorLocation(FVector(330.f, 0.f, 20.f));
	Game.Run(0.5f);
	TestTrue(TEXT("Close by, it is a ball"), Hedgehog->GetState() == AWildAnimal::EState::RolledUp);
	const FVector There = Hedgehog->GetActorLocation();
	Game.Run(2.f);
	TestEqual(TEXT("that stays where it is"), Hedgehog->GetActorLocation(), There);
	Game.Cat->SetActorLocation(FVector(-600.f, 0.f, 20.f));
	Game.Run(1.f);
	TestTrue(TEXT("until the cat has gone"), Hedgehog->GetState() != AWildAnimal::EState::RolledUp);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FButterfliesTest, "LimanPaws.Animals.Wild.ButterfliesStayWhereTheFlowersAre", LimanTestFlags)
bool FButterfliesTest::RunTest(const FString&)
{
	FCatGame Game;
	const AButterflies* Some = Game.Spawn<AButterflies>(FVector(300.f, 0.f, 0.f));
	Game.Run(20.f);
	for (int32 Index = 0; Index < AButterflies::Count; ++Index)
	{
		const FVector At = Some->GetPlace(Index);
		TestTrue(*FString::Printf(TEXT("Butterfly %d (%s)"), Index, *At.ToCompactString()), FVector::Dist2D(At, Some->GetActorLocation()) < Some->Roam + 150.f && At.Z > -30.f && At.Z < Some->High + 120.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUndergrowthTest, "LimanPaws.World.Undergrowth.GrowsAroundThePlayer", LimanTestFlags)
bool FUndergrowthTest::RunTest(const FString&)
{
	FCatGame Game;
	for (const TActorIterator<AStaticMeshActor> It(Game.Instance->GetWorld()); AStaticMeshActor* Floor = *It;)
	{
		Floor->Tags.Add(AUndergrowth::OnlyOn);
		break;
	}
	AActor* Rock = Game.SpawnBox(FVector(700.f, 300.f, 20.f), FVector(300.f, 300.f, 60.f));

	AUndergrowth* Grows = Game.Instance->GetWorld()->SpawnActorDeferred<AUndergrowth>(AUndergrowth::StaticClass(), FTransform::Identity);
	FUndergrowthKind Grass;
	Grass.Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	Grass.Ground = 1;
	Grass.Seen = 1500.f;
	Grows->Kinds = { Grass };
	// Meadow where X is above 0, nothing below.
	Grows->Corner = FVector2D(-3000.f, -3000.f);
	Grows->Columns = 30;
	Grows->Ground.Init(0, 900);
	for (int32 Index = 450; Index < 900; ++Index) { Grows->Ground[Index] = 1; }
	Grows->FinishSpawning(FTransform::Identity);
	Grows->GrowAll(FVector::ZeroVector);

	const TArray<FTransform> There = Grows->GetPlants(0);
	TestTrue(FString::Printf(TEXT("There is grass (%d)"), There.Num()), There.Num() > 80);
	int32 Wrong = 0;
	for (const FTransform& Plant : There)
	{
		const FVector At = Plant.GetLocation();
		Wrong += At.X < 0.f || FMath::Abs(At.Z) > 3.f || Rock->GetComponentsBoundingBox().ExpandBy(-5.f).IsInsideXY(At);
	}
	TestEqual(TEXT("only on the meadow, on the ground, and not on or under the rock"), Wrong, 0);

	Grows->GrowAll(FVector(2500.f, 0.f, 0.f));
	Grows->GrowAll(FVector::ZeroVector);
	const TArray<FTransform> Again = Grows->GetPlants(0);
	int32 Moved = 0;
	for (const FTransform& Plant : There)
	{
		Moved += !Again.ContainsByPredicate([&Plant](const FTransform& Other) { return Other.GetLocation().Equals(Plant.GetLocation(), 0.5); });
	}
	TestEqual(TEXT("When one comes back it all stands where it stood"), Moved, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTracksTest, "LimanPaws.Cat.Tracks.PrintsStayInSandForAWhile", LimanTestFlags)
bool FTracksTest::RunTest(const FString&)
{
	FCatGame Game;
	for (const TActorIterator<AStaticMeshActor> It(Game.Instance->GetWorld()); AStaticMeshActor* Floor = *It;)
	{
		Floor->Tags.Add(AUndergrowth::OnlyOn);
		break;
	}
	const UCatTracksComponent& Tracks = *Game.Cat->FindComponentByClass<UCatTracksComponent>();
	const auto Walk = [&Game] { Game.Cat->AddMovementInput(FVector::ForwardVector); };
	Game.Run(1.f, Walk);
	TestEqual(TEXT("None on hard ground"), Tracks.GetCount(), 0);

	// Sand from X = 0 on.
	AUndergrowth* Sand = Game.Spawn<AUndergrowth>(FVector::ZeroVector);
	Sand->Corner = FVector2D(0.f, -3000.f);
	Sand->Columns = 30;
	Sand->Ground.Init(6, 450);
	Game.Run(3.f, Walk);
	const int32 Made = Tracks.GetCount();
	TestTrue(FString::Printf(TEXT("Every step in the sand leaves one (%d)"), Made), Made > 12 && Made < 60);
	Game.Run(2.f);
	TestTrue(TEXT("Standing still makes no more than the last steps"), Tracks.GetCount() <= Made + 4);
	Game.Run(UCatTracksComponent::Stay + 1.f, [] {}, 10.f);
	TestEqual(TEXT("The wind has filled them up"), Tracks.GetCount(), 0);
	return true;
}

#endif
