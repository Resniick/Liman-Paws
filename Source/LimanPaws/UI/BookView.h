#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class ACatCharacter;
enum class EHumanMood : uint8;

/** One mission in the book. */
struct FBookMission
{
	enum class EGroup : uint8 { Active, Available, Done };

	EGroup Group = EGroup::Available;
	FGameplayTag Tag;
	FText Title;
	FText Summary;
	FText Purpose;

	/** What to do now, and how far it is: "Get petted around the harbor", "3 / 10". Only while active. */
	FText Step;
	FText Progress;

	/** Where to get it: "Talk to Kaptan", "The old cat on the quay". Only while available. */
	FText Giver;
	FText Whereabouts;

	bool bFollowed = false;
};

/** Which part of the world the map picture shows. Up on the map is +X in the world, and right is +Y. */
struct FMapArea
{
	FVector2D Middle = FVector2D::ZeroVector;
	float Width = 10000.f; // cm, the same both ways

	/** From a place in the world to one on the picture: 0, 0 is its top left corner and 1, 1 its bottom right. */
	LIMANPAWS_API FVector2D Place(const FVector& World) const;
};

/** Something on the map. */
struct FMapPlace
{
	enum class EKind : uint8 { Cat, Giver, Person, Wanted };

	EKind Kind = EKind::Wanted;
	FText Name;
	FVector2D At = FVector2D::ZeroVector; // on the picture, see FMapArea
	float Turn = 0.f;                     // degrees clockwise from up, for the cat
	EHumanMood Mood = EHumanMood(0);      // for people

	/** The followed mission needs this, or someone has news. */
	bool bMarked = false;
};

/** Everything in the book, worked out apart from how it is drawn. */
struct FBookView
{
	TArray<FBookMission> Missions; // active first, then available, then done
	int32 Later = 0;               // missions that something else has to be finished for
	TArray<FMapPlace> Places;
};

LIMANPAWS_API FBookView ReadBook(const ACatCharacter& Cat, const FMapArea& Area);
