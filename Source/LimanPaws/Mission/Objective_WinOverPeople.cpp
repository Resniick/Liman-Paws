#include "Mission/Objective_WinOverPeople.h"

#include "Core/LimanSaveGame.h"
#include "Core/LimanSaveSubsystem.h"
#include "Engine/GameInstance.h"

void UObjective_WinOverPeople::Begin()
{
	const UGameInstance* Game = GetTypedOuter<UGameInstance>();
	Count = Game ? FMath::Min(Game->GetSubsystem<ULimanSaveSubsystem>()->Get().GiftedPeople.Num(), RequiredCount) : 0;
}

void UObjective_WinOverPeople::HandleEvent(const FLimanGameEvent& Event)
{
	Begin();
}

FText UObjective_WinOverPeople::GetProgressText() const
{
	return FText::Format(NSLOCTEXT("LimanPaws", "CountProgress", "{0} / {1}"), Count, RequiredCount);
}
