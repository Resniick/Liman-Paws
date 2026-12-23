#include "Mission/Objective_EachOf.h"

#include "Core/EventSource.h"
#include "Core/GameEventSubsystem.h"

bool UObjective_EachOf::Has(const FGameplayTag& EventTag) const
{
	const int32 Index = EventTags.IndexOfByKey(EventTag);
	return Index != INDEX_NONE && (Done & (1 << Index)) != 0;
}

void UObjective_EachOf::HandleEvent(const FLimanGameEvent& Event)
{
	for (int32 Index = 0; Index < EventTags.Num(); ++Index)
	{
		if (Event.Tag.MatchesTag(EventTags[Index]))
		{
			Done |= 1 << Index;
		}
	}
}

bool UObjective_EachOf::IsComplete() const
{
	return FMath::CountBits(Done) >= EventTags.Num();
}

void UObjective_EachOf::RestoreProgress(int32 Progress)
{
	Done = Progress & ((1 << EventTags.Num()) - 1);
}

FText UObjective_EachOf::GetProgressText() const
{
	return FText::Format(NSLOCTEXT("LimanPaws", "CountProgress", "{0} / {1}"), FMath::CountBits(Done), EventTags.Num());
}

bool UObjective_EachOf::Wants(const AActor& Thing) const
{
	const IEventSource* Source = Cast<IEventSource>(&Thing);
	return Source && EventTags.Contains(Source->GetPossibleEvent()) && !Has(Source->GetPossibleEvent());
}
