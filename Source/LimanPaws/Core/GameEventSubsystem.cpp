#include "Core/GameEventSubsystem.h"

void UGameEventSubsystem::Broadcast(const FLimanGameEvent& Event)
{
	// The tag itself comes first, then its parents.
	for (const FGameplayTag& Tag : Event.Tag.GetGameplayTagParents())
	{
		Send(Tag, Event);
	}
	Send(FGameplayTag(), Event);
}

FDelegateHandle UGameEventSubsystem::Subscribe(FGameplayTag Tag, FOnLimanEvent::FDelegate Delegate)
{
	TSharedRef<FOnLimanEvent>* Found = Listeners.Find(Tag);
	if (!Found)
	{
		Found = &Listeners.Add(Tag, MakeShared<FOnLimanEvent>());
	}
	return (*Found)->Add(MoveTemp(Delegate));
}

void UGameEventSubsystem::Unsubscribe(FDelegateHandle Handle)
{
	for (const TPair<FGameplayTag, TSharedRef<FOnLimanEvent>>& Entry : Listeners)
	{
		if (Entry.Value->Remove(Handle))
		{
			return;
		}
	}
}

void UGameEventSubsystem::Send(FGameplayTag Tag, const FLimanGameEvent& Event)
{
	if (const TSharedRef<FOnLimanEvent>* Found = Listeners.Find(Tag))
	{
		const TSharedRef<FOnLimanEvent> KeepAlive = *Found;
		KeepAlive->Broadcast(Event);
	}
}
