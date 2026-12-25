#include "Cat/CatStaminaComponent.h"

void UCatStaminaComponent::Advance(float Seconds, bool bSprinting, bool bResting)
{
	const float Change = bSprinting ? -SprintCost : bResting ? RestingRecovery : Recovery;
	Spend(-Change * Seconds);
}

void UCatStaminaComponent::Spend(float Amount)
{
	Current = FMath::Clamp(Current - Amount, 0.f, Max);
	if (Current <= 0.f)
	{
		bExhausted = true;
	}
	else if (Current >= SprintAgainAt)
	{
		bExhausted = false;
	}
}
