#include "World/ClimbArea.h"

#include "Components/SceneComponent.h"
#include "EngineUtils.h"

AClimbArea::AClimbArea()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

FClimbHold AClimbArea::At(const FVector& Place) const
{
	const FVector Local = GetActorRotation().UnrotateVector(Place - GetActorLocation());
	FClimbHold Hold;
	Hold.Up = Local.Z;
	FVector Point, Out;
	if (IsRound())
	{
		Out = FVector(Local.X, Local.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, FVector::BackwardVector);
		Point = Out * FMath::Lerp(Radius, RadiusAtTop, FMath::Clamp(Hold.Up / FMath::Max(Height, 1.f), 0.f, 1.f));
	}
	else
	{
		Hold.Aside = Local.Y;
		Out = FVector::BackwardVector;
		Point = FVector(-Depth, Local.Y, 0.f);
	}
	Point.Z = Local.Z;
	Hold.Point = GetActorLocation() + GetActorRotation().RotateVector(Point);
	Hold.Normal = GetActorRotation().RotateVector(Out);
	return Hold;
}

bool AClimbArea::Holds(const FClimbHold& Hold, float Margin) const
{
	return Hold.Up >= Lowest - Margin && Hold.Up <= Height + Margin && FMath::Abs(Hold.Aside) <= HalfWidth + Margin;
}

const AClimbArea* AClimbArea::FindNear(const UWorld& World, const FVector& Place, float Reach, float Margin)
{
	const AClimbArea* Nearest = nullptr;
	for (TActorIterator<AClimbArea> It(&World); It; ++It)
	{
		const FClimbHold Hold = It->At(Place);
		const float Away = FVector::DotProduct(Place - Hold.Point, Hold.Normal);
		if (Away > -(It->IsRound() ? 5.f : It->Depth + 1.f) && // Among the leaves is fine, behind the wall is not.
			 Away <= Reach && It->Holds(Hold, Margin))
		{
			Reach = Away;
			Nearest = *It;
		}
	}
	return Nearest;
}
