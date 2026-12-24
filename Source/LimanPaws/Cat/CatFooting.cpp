#include "Cat/CatFooting.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace LimanFooting
{
	constexpr float Step = 2.f;       // cm between two touches
	constexpr float Far = 16.f;       // cm that it feels to each side
	constexpr float Narrow = 14.f;    // cm: on less than this a cat has to balance
	constexpr float Long = 15.f;      // cm: anything shorter is the top of a post
	constexpr float Astray = 5.f;     // cm the place may be beside the ground
	constexpr float Above = 10.f;     // cm the ground may rise from one touch to the next
	constexpr float Below = 6.f;      // cm it may fall, and still be the same ground

	/** How far the ground goes on from a place. What stands in the way holds the cat as well as ground does. */
	float Extent(const FVector& From, const FVector& Way, FCatProbe Probe)
	{
		FVector Place = From;
		for (float Ahead = Step; Ahead <= Far; Ahead += Step)
		{
			Place = FVector(From.X + Way.X * Ahead, From.Y + Way.Y * Ahead, Place.Z);
			float Height = Place.Z;
			const ECatGround Found = Probe(Place, Height);
			if (Found == ECatGround::Blocked)
			{
				return Far;
			}
			if (Found == ECatGround::Nothing)
			{
				float On = Ahead - Step, Off = Ahead;
				for (int32 Try = 0; Try < 5; ++Try)
				{
					const float Half = (On + Off) / 2.f;
					(Probe(FVector(From.X + Way.X * Half, From.Y + Way.Y * Half, Place.Z), Height) == ECatGround::Nothing ? Off : On) = Half;
				}
				return (On + Off) / 2.f;
			}
			Place.Z = Height;
		}
		return Far;
	}

	enum class EAcross : uint8 { Nothing, Narrow, Wide };

	/** Moves a place to the middle of the ground across a beam there. Ground that is wide there is fine as it is. */
	EAcross MiddleNear(FVector& Place, const FVector& Across, FCatProbe Probe)
	{
		for (const float Aside : { 0.f, 3.f, -3.f, 6.f, -6.f })
		{
			FVector On = Place + Across * Aside;
			float Height;
			if (Probe(On, Height) != ECatGround::Ground)
			{
				continue;
			}
			On.Z = Height;
			const float Right = Extent(On, Across, Probe), Left = Extent(On, -Across, Probe);
			const bool bNarrow = Right + Left < Narrow * 1.6f;
			Place = bNarrow ? On + Across * ((Right - Left) / 2.f) : On;
			return bNarrow ? EAcross::Narrow : EAcross::Wide;
		}
		return EAcross::Nothing;
	}
}

FCatFooting FCatFooting::Feel(const FVector& Place, FCatProbe Probe)
{
	FCatFooting Made;
	const auto Way = [](float Degrees) { return FVector::ForwardVector.RotateAngleAxis(Degrees, FVector::UpVector); };
	FVector On = Place;
	float Height = Place.Z;
	ECatGround Under = Probe(On, Height);
	for (float Away = 1.5f; Under == ECatGround::Nothing && Away <= LimanFooting::Astray; Away += 1.5f)
	{
		for (int32 Turn = 0; Turn < 12 && Under == ECatGround::Nothing; ++Turn)
		{
			On = Place + Way(Turn * 30.f) * Away;
			Under = Probe(On, Height);
		}
	}
	if (Under == ECatGround::Nothing)
	{
		return Made;
	}
	Made.Kind = EKind::Wide;
	Made.Middle = Place;
	Made.Width = 2.f * LimanFooting::Far;
	if (Under == ECatGround::Blocked)
	{
		return Made;
	}
	On.Z = Height;

	// Most ground is wide. That is quick to tell.
	bool bAround = true;
	for (int32 Turn = 0; Turn < 16 && bAround; ++Turn)
	{
		bAround = Probe(On + Way(Turn * 22.5f) * (LimanFooting::Narrow / 2.f), Height) != ECatGround::Nothing;
	}
	if (bAround)
	{
		return Made;
	}

	// The way across is the one with the least ground.
	float Best = 0.f, Least = 2.f * LimanFooting::Far + 1.f, Shift = 0.f;
	const auto Try = [&](float Degrees)
	{
		const float Ahead = LimanFooting::Extent(On, Way(Degrees), Probe), Behind = LimanFooting::Extent(On, -Way(Degrees), Probe);
		if (Ahead + Behind < Least - 0.01f)
		{
			Best = Degrees;
			Least = Ahead + Behind;
			Shift = (Ahead - Behind) / 2.f;
		}
	};
	for (int32 Turn = 0; Turn < 8; ++Turn)
	{
		Try(Turn * 22.5f);
	}
	if (Least > LimanFooting::Narrow * 1.1f)
	{
		return Made;
	}
	for (const float Finer : { 11.25f, 5.6f })
	{
		const float Around = Best;
		Try(Around - Finer);
		Try(Around + Finer);
	}
	if (Least > LimanFooting::Narrow)
	{
		return Made;
	}
	const FVector Across = Way(Best);
	const FVector Center = On + Across * Shift;
	// The thinner a beam, the less its width tells which way it runs. The longest way over it does: the middle one, if there are several.
	float Longest = 0.f, First = 0.f, Last = 0.f;
	for (float Off = -22.5f; Off < 23.f; Off += 7.5f)
	{
		const float Long = LimanFooting::Extent(Center, Way(Best + 90.f + Off), Probe) + LimanFooting::Extent(Center, -Way(Best + 90.f + Off), Probe);
		if (Long > Longest + 0.5f)
		{
			Longest = Long;
			First = Off;
		}
		Last = Long > Longest - 0.5f ? Off : Last;
	}
	FVector Along = Way(Best + 90.f + (First + Last) / 2.f);
	const float Ahead = LimanFooting::Extent(Center, Along, Probe), Behind = LimanFooting::Extent(Center, -Along, Probe);
	if (Ahead + Behind < LimanFooting::Long)
	{
		Made.Kind = EKind::Post;
		Made.Middle = Center + Along * ((Ahead - Behind) / 2.f);
		Made.Along = Along;
		Made.Width = Least;
		return Made;
	}
	// Two places further along show the way it runs better than its width does.
	FVector Ends[2] = { Center + Along * FMath::Min(Ahead * 0.8f, 11.f), Center - Along * FMath::Min(Behind * 0.8f, 11.f) };
	const FVector Sideways(-Along.Y, Along.X, 0.f);
	const LimanFooting::EAcross Found[2] = { LimanFooting::MiddleNear(Ends[0], Sideways, Probe), LimanFooting::MiddleNear(Ends[1], Sideways, Probe) };
	if (Found[0] == LimanFooting::EAcross::Wide || Found[1] == LimanFooting::EAcross::Wide)
	{
		return Made; // The corner of something large.
	}
	const FVector Run = (Found[0] == LimanFooting::EAcross::Nothing ? Center : Ends[0]) - (Found[1] == LimanFooting::EAcross::Nothing ? Center : Ends[1]);
	if (Run.Size2D() > 5.f && FMath::Abs(FVector::DotProduct(Run.GetSafeNormal2D(), Along)) > 0.8f)
	{
		Along = Run.GetSafeNormal2D();
	}
	Made.Kind = EKind::Beam;
	Made.Width = Least;
	Made.Along = Along;
	Made.Middle = Center + Along * FVector::DotProduct(Place - Center, Along);
	Made.Middle.Z = Center.Z;
	return Made;
}

bool FCatFooting::GoesOn(const FVector& Middle, const FVector& Along, float Distance, FCatProbe Probe)
{
	constexpr float Leg = 8.f;
	FVector Place = Middle, Way = Along;
	for (float Gone = 0.f; Gone < Distance; Gone += Leg)
	{
		FVector Next = Place + Way * Leg;
		if (LimanFooting::MiddleNear(Next, FVector::CrossProduct(FVector::UpVector, Way), Probe) == LimanFooting::EAcross::Nothing)
		{
			return false;
		}
		Way = FMath::Lerp(Way, (Next - Place).GetSafeNormal2D(), 0.6f).GetSafeNormal2D();
		Place = Next;
	}
	return true;
}

ECatGround FCatFooting::Look(const AActor& Cat, const FVector& Place, float& OutHeight)
{
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CatFooting), false, &Cat);
	if (!Cat.GetWorld()->LineTraceSingleByObjectType(Hit, Place + FVector(0.f, 0.f, LimanFooting::Above), Place - FVector(0.f, 0.f, LimanFooting::Below), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		return ECatGround::Nothing;
	}
	if (Hit.bStartPenetrating)
	{
		return ECatGround::Blocked;
	}
	OutHeight = Hit.ImpactPoint.Z;
	return ECatGround::Ground;
}
