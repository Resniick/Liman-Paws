#include "NPC/AffectionRules.h"

#include "Core/LimanTags.h"

// How people warm to a cat. Change the numbers or the rules here; nothing else depends on how they work.
float ScoreAffection(const FAffectionInput& Input)
{
	constexpr float PerSecondOfRubbing = 25.f;
	constexpr float LostToNoise = 30.f;

	if (Input.Action == LimanTags::Cat_Action_Meow_Yowl || Input.Action == LimanTags::Cat_Action_Meow_Hiss)
	{
		return -LostToNoise;
	}
	if (Input.Action == LimanTags::Cat_Action_Purr && Input.Mood == EHumanMood::Curious)
	{
		return PerSecondOfRubbing * Input.Seconds;
	}
	return 0.f;
}
