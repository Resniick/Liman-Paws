#include "Tests/TestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/GameEventSubsystem.h"
#include "Core/LimanTags.h"
#include "Misc/AutomationTest.h"

namespace
{
	FLimanGameEvent MakeEvent(const FGameplayTag& Tag)
	{
		FLimanGameEvent Event;
		Event.Tag = Tag;
		return Event;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEventParentHearsChildTest, "LimanPaws.Core.Events.ParentTagHearsItsChildren", LimanTestFlags)
bool FEventParentHearsChildTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Events"));
	UGameEventSubsystem& Events = Game.Get<UGameEventSubsystem>();
	int32 Meows = 0, Purrs = 0, Everything = 0;
	Events.Subscribe(LimanTags::Cat_Action_Meow, FOnLimanEvent::FDelegate::CreateLambda([&](const FLimanGameEvent&) { ++Meows; }));
	Events.Subscribe(LimanTags::Cat_Action_Purr, FOnLimanEvent::FDelegate::CreateLambda([&](const FLimanGameEvent&) { ++Purrs; }));
	Events.Subscribe(FGameplayTag(), FOnLimanEvent::FDelegate::CreateLambda([&](const FLimanGameEvent&) { ++Everything; }));

	Events.Broadcast(MakeEvent(LimanTags::Cat_Action_Meow_Chirp));

	TestEqual(TEXT("A chirp reaches the meow listener once"), Meows, 1);
	TestEqual(TEXT("A chirp does not reach the purr listener"), Purrs, 0);
	TestEqual(TEXT("The listener for everything hears it once"), Everything, 1);

	Events.Broadcast(MakeEvent(LimanTags::Cat_Action));
	TestEqual(TEXT("A parent event does not reach a child listener"), Meows, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEventChangeWhileSendingTest, "LimanPaws.Core.Events.ListenersCanChangeDuringAnEvent", LimanTestFlags)
bool FEventChangeWhileSendingTest::RunTest(const FString& Parameters)
{
	FTestGame Game(TEXT("Events"));
	UGameEventSubsystem& Events = Game.Get<UGameEventSubsystem>();
	int32 Once = 0, Always = 0, Late = 0;
	FDelegateHandle Handle;
	Handle = Events.Subscribe(LimanTags::Cat_Action_Purr, FOnLimanEvent::FDelegate::CreateLambda([&](const FLimanGameEvent&)
	{
		++Once;
		Events.Unsubscribe(Handle);
		// New tags force the listener table to grow while it is in use.
		for (const FGameplayTag& Tag : { LimanTags::World_Event_Pet.GetTag(), LimanTags::Cat_Action_Swipe.GetTag(),
			LimanTags::Cat_Action_Loaf.GetTag(), LimanTags::Cat_Action_Groom.GetTag(), LimanTags::Cat_Action.GetTag() })
		{
			Events.Subscribe(Tag, FOnLimanEvent::FDelegate::CreateLambda([&](const FLimanGameEvent&) { ++Late; }));
		}
	}));
	Events.Subscribe(LimanTags::Cat_Action_Purr, FOnLimanEvent::FDelegate::CreateLambda([&](const FLimanGameEvent&) { ++Always; }));

	Events.Broadcast(MakeEvent(LimanTags::Cat_Action_Purr));
	Events.Broadcast(MakeEvent(LimanTags::Cat_Action_Purr));

	TestEqual(TEXT("The listener that left heard one event"), Once, 1);
	TestEqual(TEXT("The other listener heard both"), Always, 2);
	TestTrue(TEXT("A listener added during the first event hears the second"), Late >= 1);
	return true;
}

#endif
