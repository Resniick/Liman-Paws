#include "Tests/CatGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cat/CatBehaviorComponent.h"
#include "Core/LimanTags.h"
#include "Interaction/InteractionComponent.h"
#include "NPC/ConeTease.h"
#include "NPC/HumanCharacter.h"
#include "NPC/IceCreamSeller.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConeTeaseTest, "LimanPaws.NPC.IceCream.TeasesAndThenGives", LimanTestFlags)

bool FConeTeaseTest::RunTest(const FString&)
{
	FConeTease Tease;
	TestFalse(TEXT("Nothing to grab before it starts"), Tease.Grab());
	Tease.Start(3);
	int32 Snatched = 0;
	bool bGiven = false;
	FConeTease::EPhase Before = Tease.Phase;
	for (int32 Frame = 0; Frame < 1200 && Tease.IsPlaying(); ++Frame)
	{
		Tease.Update(1.f / 60.f);
		Snatched += Tease.Phase == FConeTease::EPhase::Snatch && Before != Tease.Phase;
		bGiven |= Tease.Phase == FConeTease::EPhase::Give;
		Before = Tease.Phase;
	}
	TestEqual(TEXT("Snatched away as often as asked"), Snatched, 3);
	TestTrue(TEXT("and given in the end"), bGiven && !Tease.IsPlaying());

	Tease.Start(3);
	Tease.Update(FConeTease::OfferSeconds / 2.f);
	TestFalse(TEXT("Too early"), Tease.Grab());
	Tease.Update(FConeTease::OfferSeconds / 2.f + 0.1f);
	TestTrue(TEXT("Held out: a quick paw gets it"), Tease.Grab());
	TestFalse(TEXT("and the paddle is empty"), Tease.HasCone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIceCreamCatTest, "LimanPaws.NPC.IceCream.TheCatCanCatchTheCone", LimanTestFlags)

bool FIceCreamCatTest::RunTest(const FString&)
{
	FCatGame Game;
	AHumanCharacter* Seller = Game.Spawn<AHumanCharacter>(FVector(110.f, 0.f, 90.f), FRotator(0.f, 180.f, 0.f));
	AIceCreamSeller* Stand = Game.Spawn<AIceCreamSeller>(FVector(90.f, 0.f, 0.f));
	Stand->Seller = Seller;
	int32 Caught = 0;
	Game.CountEvents(LimanTags::World_Event_Cone_Caught, Caught);
	Game.Run(0.2f);
	TestTrue(TEXT("The cat can ask, with the button"), Game.Cat->GetInteraction()->Interact());
	TestTrue(TEXT("and is teased"), Stand->IsTeasingCat());
	TestFalse(TEXT("Once at a time"), Stand->CanInteract(Game.Cat));
	for (int32 Frame = 0; Frame < 300 && Caught == 0; ++Frame)
	{
		Game.Run(1.f / 60.f);
		if (Stand->GetTease().Phase == FConeTease::EPhase::Hold)
		{
			Game.Cat->GetBehavior()->RequestAction(ECatAction::Swipe);
		}
	}
	TestEqual(TEXT("Caught it"), Caught, 1);
	Game.Run(4.f);
	TestTrue(TEXT("The game is over and can be had again"), Stand->CanInteract(Game.Cat));
	return true;
}

#endif
