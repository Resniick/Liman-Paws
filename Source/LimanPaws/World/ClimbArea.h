#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ClimbArea.generated.h"

/** A spot on something that claws hold on to. */
struct FClimbHold
{
	FVector Point = FVector::ZeroVector;    // on the surface, as close as it gets
	FVector Normal = FVector::ForwardVector; // away from it, flat
	float Up = 0.f;                          // cm above the foot of the area
	float Aside = 0.f;                       // cm from the middle; always 0 on something round
};

/**
 * Bark, or a plant on a wall: claws hold here. It knows its own shape, because behind a plant there may be a door or a window.
 * Stands at the foot of it. A flat one faces backwards (-X), as the plants do; a round one is a trunk around its own axis.
 */
UCLASS()
class LIMANPAWS_API AClimbArea : public AActor
{
	GENERATED_BODY()

public:
	AClimbArea();

	/** The highest and lowest that the middle of the cat gets, in cm above the foot. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	float Height = 400.f;

	UPROPERTY(EditAnywhere, Category = "Climb")
	float Lowest = 0.f;

	/** Half the width of a flat one, in cm. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	float HalfWidth = 100.f;

	/** How far the leaves stand out from the wall, in cm. The cat climbs on them, not inside them. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	float Depth = 14.f;

	/** Of a trunk, at its foot and at Height, in cm. 0 is a flat area. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	float Radius = 0.f;

	UPROPERTY(EditAnywhere, Category = "Climb")
	float RadiusAtTop = 0.f;

	/** There is a place to go at the top. Otherwise there is only the view. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	bool bLeadsUp = true;

	bool IsRound() const { return Radius > 0.f; }

	/** The closest place on the surface, also for a place outside of it. */
	FClimbHold At(const FVector& Place) const;

	/** Whether a hold is within its edges, give or take so many cm. */
	bool Holds(const FClimbHold& Hold, float Margin = 0.f) const;

	/** The one whose surface is closest to a place, seen from its front and no further away than Reach, or null. */
	static const AClimbArea* FindNear(const UWorld& World, const FVector& Place, float Reach, float Margin = 0.f);
};
