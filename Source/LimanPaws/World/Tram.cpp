#include "World/Tram.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"

#define LOCTEXT_NAMESPACE "Tram"

ATram::ATram()
{
	Prompt = LOCTEXT("Get", "Ride the tram");
	Near = 330.f;
	Seat = FVector(-20.f, 0.f, -25.f);
	Hull->SetBoxExtent(FVector(200.f, 80.f, 100.f));
	Hull->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); // It moves come what may, so it must not push anyone about.
	Body->SetRelativeLocation(FVector(0.f, 0.f, -100.f));
}

bool ATram::CanInteract(const AActor* By) const
{
	return IsStopped() && Super::CanInteract(By);
}

float ATram::DistanceToStop() const
{
	float Far = FVector::Dist(GetActorLocation(), Route[Next]);
	for (int32 At = Next; !Stops.Contains(At) && Route.IsValidIndex(At + Way); At += Way)
	{
		Far += FVector::Dist(Route[At], Route[At + Way]);
	}
	return Far;
}

void ATram::Drive(float DeltaSeconds, const FVector& Want)
{
	if (Waiting > 0.f)
	{
		Waiting -= DeltaSeconds;
		return;
	}
	if (!Route.IsValidIndex(Next))
	{
		return;
	}
	// As fast as it may go and still be able to halt at the next stop.
	const float Braking = FMath::Sqrt(2.f * Acceleration * DistanceToStop());
	Speed = FMath::Max(FMath::Min3(Speed + Acceleration * DeltaSeconds, TopSpeed, Braking), 30.f);

	float Step = Speed * DeltaSeconds;
	FVector Here = GetActorLocation();
	while (Step > 0.f)
	{
		const float Left = FVector::Dist(Here, Route[Next]);
		if (Step < Left)
		{
			Here += (Route[Next] - Here).GetSafeNormal() * Step;
			break;
		}
		Here = Route[Next];
		Step -= Left;
		const bool bStop = Stops.Contains(Next);
		if (!Route.IsValidIndex(Next + Way))
		{
			Way = -Way;
		}
		Next += Way;
		if (bStop)
		{
			Waiting = Wait;
			Speed = 0.f;
			break;
		}
	}
	const FVector Moved = Here - GetActorLocation();
	SetActorLocation(Here);
	if (!Moved.IsNearlyZero())
	{
		// The same end stays in front on the way back.
		const float Yaw = (Moved * Way).Rotation().Yaw;
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Yaw, 0.f), DeltaSeconds, 4.f));
	}
}

#undef LOCTEXT_NAMESPACE
