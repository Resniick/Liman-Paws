#pragma once

#include "CoreMinimal.h"

/**
 * The old game of a dondurma seller: the cone is held out, and is gone again as it is reached for, a few times, and in
 * the end it is given. Whoever is quick enough can take it in the moment it is held out.
 */
struct FConeTease
{
	enum class EPhase : uint8 { Rest, Offer, Hold, Snatch, Give, Caught };

	static constexpr float OfferSeconds = 0.7f, HoldSeconds = 0.45f, SnatchSeconds = 0.6f, GiveSeconds = 2.2f, CaughtSeconds = 2.5f;

	EPhase Phase = EPhase::Rest;
	float Time = 0.f; // seconds into the phase
	int32 Round = 0;
	int32 Rounds = 0;

	bool IsPlaying() const { return Phase != EPhase::Rest; }

	void Start(int32 HowManyTeases)
	{
		Phase = EPhase::Offer;
		Time = 0.f;
		Round = 0;
		Rounds = HowManyTeases;
	}

	void Stop() { Phase = EPhase::Rest; }

	void Update(float DeltaSeconds)
	{
		if (!IsPlaying())
		{
			return;
		}
		Time += DeltaSeconds;
		while (IsPlaying() && Time >= Length())
		{
			Time -= Length();
			switch (Phase)
			{
			case EPhase::Offer: Phase = Round < Rounds ? EPhase::Hold : EPhase::Give; break;
			case EPhase::Hold: Phase = EPhase::Snatch; break;
			case EPhase::Snatch: Phase = EPhase::Offer; ++Round; break;
			default: Phase = EPhase::Rest; break;
			}
		}
	}

	/** A swipe for the cone. True if it was quick enough. */
	bool Grab()
	{
		if (Phase != EPhase::Hold && Phase != EPhase::Give)
		{
			return false;
		}
		Phase = EPhase::Caught;
		Time = 0.f;
		return true;
	}

	/** How far out the cone is, 0 to 1. */
	float GetReach() const
	{
		switch (Phase)
		{
		case EPhase::Offer: return FMath::SmoothStep(0.f, 1.f, Time / OfferSeconds);
		case EPhase::Hold: case EPhase::Give: case EPhase::Caught: return 1.f;
		case EPhase::Snatch: return 1.f - FMath::SmoothStep(0.f, 0.3f, Time / SnatchSeconds);
		default: return 0.f;
		}
	}

	/** How far the paddle has twirled in a snatch, in degrees. */
	float GetTwirl() const { return Phase == EPhase::Snatch ? 360.f * FMath::SmoothStep(0.f, 1.f, Time / SnatchSeconds) : 0.f; }

	/** Whether the cone is still on the paddle. */
	bool HasCone() const { return Phase != EPhase::Caught && !(Phase == EPhase::Give && Time > 1.f); }

private:
	float Length() const
	{
		switch (Phase)
		{
		case EPhase::Offer: return OfferSeconds;
		case EPhase::Hold: return HoldSeconds;
		case EPhase::Snatch: return SnatchSeconds;
		case EPhase::Give: return GiveSeconds;
		default: return CaughtSeconds;
		}
	}
};
