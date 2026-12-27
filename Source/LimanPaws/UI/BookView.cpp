#include "UI/BookView.h"

#include "Cat/CatCharacter.h"
#include "Core/EventSource.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Mission/MissionDataAsset.h"
#include "Mission/MissionObjective.h"
#include "Mission/MissionSubsystem.h"
#include "NPC/HumanCharacter.h"
#include "Animals/RivalCat.h"
#include "NPC/MissionGiver.h"
#include "NPC/MoodTrustComponent.h"

FVector2D FMapArea::Place(const FVector& World) const
{
	return FVector2D(FMath::Clamp(0.5 + (World.Y - Middle.Y) / Width, 0.0, 1.0), FMath::Clamp(0.5 - (World.X - Middle.X) / Width, 0.0, 1.0));
}

namespace LimanBookView
{
	static void AddMissions(FBookView& View, const UMissionSubsystem& Missions, const AMissionGiver* Giver)
	{
		for (const UMissionDataAsset* Mission : Missions.GetMissions())
		{
			const EMissionStatus Status = Missions.GetStatus(Mission->MissionTag);
			if (Status == EMissionStatus::NotStarted && !Missions.CanStart(*Mission))
			{
				++View.Later;
				continue;
			}
			FBookMission& Line = View.Missions.AddDefaulted_GetRef();
			Line.Tag = Mission->MissionTag;
			Line.Title = Mission->Title;
			Line.Summary = Mission->Description;
			Line.Purpose = Mission->Purpose;
			if (Status == EMissionStatus::Complete)
			{
				Line.Group = FBookMission::EGroup::Done;
			}
			else if (const UMissionObjectiveBase* Step = Missions.GetCurrentObjective(Mission->MissionTag))
			{
				Line.Group = FBookMission::EGroup::Active;
				Line.Step = Step->Description;
				Line.Progress = Step->GetProgressText();
				Line.bFollowed = Missions.GetFocusedMission() == Mission->MissionTag;
			}
			else if (Giver)
			{
				Line.Giver = Giver->GetPrompt();
				Line.Whereabouts = Giver->Whereabouts;
			}
		}
		View.Missions.StableSort([](const FBookMission& A, const FBookMission& B) { return A.Group < B.Group; });
	}

	static void AddPlaces(FBookView& View, const ACatCharacter& Cat, const FMapArea& Area, const UMissionObjectiveBase* Step)
	{
		constexpr float OneMark = 250.f; // cm: glasses on the same table share a mark
		TArray<FVector> Small;
		for (TActorIterator<AActor> It(Cat.GetWorld()); It; ++It)
		{
			FMapPlace Place;
			Place.At = Area.Place(It->GetActorLocation());
			if (const AMissionGiver* Giver = Cast<AMissionGiver>(*It))
			{
				Place.Kind = FMapPlace::EKind::Giver;
				Place.Name = Giver->DisplayName;
				Place.bMarked = Giver->HasNews();
			}
			else if (const ARivalCat* Rival = Cast<ARivalCat>(*It))
			{
				Place.Kind = FMapPlace::EKind::Giver;
				Place.Name = Rival->DisplayName;
				Place.bMarked = Rival->HasNews();
			}
			else if (const AHumanCharacter* Person = Cast<AHumanCharacter>(*It))
			{
				Place.Kind = FMapPlace::EKind::Person;
				Place.Name = Person->DisplayName;
				Place.Mood = Person->GetMoodTrust()->GetMood();
				Place.bMarked = Step && Step->Wants(*Person);
			}
			else if (Step && Step->Wants(**It))
			{
				const IEventSource* Source = Cast<IEventSource>(*It);
				Place.Name = Source ? Source->GetPlaceName() : FText::GetEmpty();
				Place.bMarked = true;
				if (Place.Name.IsEmpty())
				{
					const FVector Here = It->GetActorLocation();
					if (Small.ContainsByPredicate([&Here](const FVector& Other) { return FVector::Dist(Here, Other) < OneMark; }))
					{
						continue;
					}
					Small.Add(Here);
				}
			}
			else
			{
				continue;
			}
			View.Places.Add(MoveTemp(Place));
		}
		FMapPlace& Me = View.Places.AddDefaulted_GetRef(); // Last, so it is drawn over the others.
		Me.Kind = FMapPlace::EKind::Cat;
		Me.At = Area.Place(Cat.GetActorLocation());
		Me.Turn = Cat.GetActorRotation().Yaw;
	}
}

FBookView ReadBook(const ACatCharacter& Cat, const FMapArea& Area)
{
	FBookView View;
	const UGameInstance* Game = Cat.GetGameInstance();
	if (!Game)
	{
		return View;
	}
	const UMissionSubsystem& Missions = *Game->GetSubsystem<UMissionSubsystem>();
	const TActorIterator<AMissionGiver> Giver(Cat.GetWorld());
	LimanBookView::AddMissions(View, Missions, Giver ? *Giver : nullptr);
	LimanBookView::AddPlaces(View, Cat, Area, Missions.GetCurrentObjective(Missions.GetFocusedMission()));
	return View;
}
