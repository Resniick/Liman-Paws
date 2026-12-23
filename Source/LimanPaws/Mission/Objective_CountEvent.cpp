#include "Mission/Objective_CountEvent.h"

#include "Core/GameEventSubsystem.h"

void UObjective_CountEvent::HandleEvent(const FLimanGameEvent& Event)
{
	if (Event.Tag.MatchesTag(EventTag))
	{
		RestoreProgress(Count + 1);
	}
}

bool UObjective_CountEvent::IsComplete() const
{
	return Count >= RequiredCount;
}

int32 UObjective_CountEvent::GetProgress() const
{
	return Count;
}

void UObjective_CountEvent::RestoreProgress(int32 Progress)
{
	Count = FMath::Clamp(Progress, 0, RequiredCount);
}

FText UObjective_CountEvent::GetProgressText() const
{
	return FText::Format(NSLOCTEXT("LimanPaws", "CountProgress", "{0} / {1}"), Count, RequiredCount);
}
