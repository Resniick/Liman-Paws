#pragma once

#include "NativeGameplayTags.h"

/** Tags the code itself refers to. Mission tags are data and live in Config/DefaultGameplayTags.ini. */
namespace LimanTags
{
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Meow);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Meow_Chirp);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Meow_Yowl);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Meow_Hiss);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Purr);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Groom);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Loaf);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Swipe);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Arch);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cat_Action_Climb); // It got to the top of something, so many meters.

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Pet);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Trinket_Collected);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Trinket_Given);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Caught_Mouse);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Dog_Bark);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Standoff_Won);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Standoff_Began);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Standoff_Over);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Chess_Won);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_OtherMusic);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_OtherMusic_Began);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_OtherMusic_Over);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Cone_Caught);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Caught_Fish);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Feather_Quay);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Feather_Beach);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Feather_Wood);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Feather_Sea);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(World_Event_Feather_Summit);

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Music_Mood_Ambient);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Music_Mood_Combat);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Music_Mood_Elsewhere); // Someone else's music: the town's is silent.
}
