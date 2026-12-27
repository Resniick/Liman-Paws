#pragma once

#include "Components/SphereComponent.h"
#include "CoreMinimal.h"

namespace LimanTouch
{
	/** What the cat's button finds: it looks for things that move, so a thing that stands still needs one of these. */
	inline USphereComponent* Add(AActor& Owner, USceneComponent* Root, float Radius, const FVector& At = FVector::ZeroVector)
	{
		USphereComponent* Touch = Owner.CreateDefaultSubobject<USphereComponent>(TEXT("Touch"));
		Touch->SetupAttachment(Root);
		Touch->InitSphereRadius(Radius);
		Touch->SetRelativeLocation(At);
		Touch->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
		return Touch;
	}
}
