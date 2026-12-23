#include "NPC/HumanPoseComponent.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Core/PosedMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "NPC/HumanCharacter.h"
#include "NPC/MoodTrustComponent.h"

UHumanPoseComponent::UHumanPoseComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // After the person has moved this frame.
}

void UHumanPoseComponent::BeginPlay()
{
	Super::BeginPlay();
	Person = Cast<AHumanCharacter>(GetOwner());
	Input.Time = FMath::FRandRange(0.f, 10.f); // So a crowd does not breathe as one.
	Input.Front = Front;
	UntilBlink = FMath::FRandRange(0.5f, 5.f);
	Apply(HumanPose::Compute(Input));
	ShowLegs();
}

void UHumanPoseComponent::ShowLegs() const
{
	constexpr float Shin = 14.f; // cm above the ground, as high as a cat's side
	if (UCatInterestComponent* Interest = GetOwner()->FindComponentByClass<UCatInterestComponent>())
	{
		Interest->Legs.Reset();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FVector Knee = Shown.Bones[Side == 0 ? HumanBone::shin_l : HumanBone::shin_r].GetLocation();
			const FVector Ankle = Shown.Bones[Side == 0 ? HumanBone::foot_l : HumanBone::foot_r].GetLocation();
			const float Share = FMath::Clamp((Knee.Z - Shin) / FMath::Max(Knee.Z - Ankle.Z, 1.f), 0.f, 1.f);
			Interest->Legs.Add(GetComponentTransform().TransformPosition(FMath::Lerp(Knee, Ankle, Share)));
		}
	}
}

void UHumanPoseComponent::FollowCat(float DeltaTime)
{
	const ACatCharacter* Cat = Input.Pet > 0.f ? Cast<ACatCharacter>(Person->GetMoodTrust()->GetCat()) : nullptr;
	int32 Wanted = INDEX_NONE;
	float Twist = 0.f;
	if (Cat)
	{
		// From the neck to the tail with the fur, then lifted a little on the way back.
		constexpr float StrokeSeconds = 1.5f, Down = 0.65f, Fur = 0.4f;
		const float Beat = FMath::Frac(Input.Time / StrokeSeconds);
		const float Along = Beat < Down ? FMath::SmoothStep(0.f, Down, Beat) : 1.f - FMath::SmoothStep(Down, 1.f, Beat);
		const float Lift = Beat < Down ? 0.f : FMath::Sin((Beat - Down) / (1.f - Down) * UE_PI) * 2.f;
		const FVector Spot = GetComponentTransform().InverseTransformPosition(Cat->GetPose()->GetBackSpot(Along)) + FVector(0.f, 0.f, Fur + Lift);
		Twist = HumanPose::TwistFor(Spot);
		Wanted = HumanPose::HandFor(Spot, Hand, Input.Twist);
		if (Wanted != INDEX_NONE)
		{
			Input.Cat = Spot; // Otherwise the hands let go where the cat was, rather than chase it behind the back.
		}
	}
	Hand = Wanted;
	Input.Twist = FMath::FInterpTo(Input.Twist, Twist, DeltaTime, 5.f);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Input.Reach[Side] = FMath::FInterpConstantTo(Input.Reach[Side], Side == Hand ? 1.f : 0.f, DeltaTime, 3.5f);
	}
}

void UHumanPoseComponent::MoveFace(float DeltaTime)
{
	const EHumanMood Mood = Person->GetMoodTrust()->GetMood();
	const ACatCharacter* Cat = Cast<ACatCharacter>(Person->GetMoodTrust()->GetCat());

	// A cat nearby is worth a look. Otherwise the eyes wander over the harbor.
	constexpr float WorthALook = 450.f; // cm
	const float Slow = Input.Time * 0.21f;
	FVector Seen(400.f, 260.f * FMath::Sin(Slow) + 120.f * FMath::Sin(Slow * 2.7f), 140.f + 40.f * FMath::Sin(Slow * 1.3f));
	float Look = 0.7f;
	if (Cat && FVector::Dist(Cat->GetActorLocation(), Person->GetActorLocation()) < WorthALook)
	{
		Seen = GetComponentTransform().InverseTransformPosition(Cat->GetActorLocation() + FVector(0.f, 0.f, 6.f));
		Look = 1.f;
	}
	Input.Seen = FMath::VInterpTo(Input.Seen, Seen, DeltaTime, 6.f);
	Input.Look = FMath::FInterpTo(Input.Look, Look, DeltaTime, 4.f);

	struct FFace { float Smile, Brows; };
	const FFace Face = [&]() -> FFace
	{
		if (Person->IsPetting()) { return { 1.f, 0.4f }; }
		switch (Mood)
		{
		case EHumanMood::Curious: return { 0.4f, 0.9f };
		case EHumanMood::Charmed: return { 0.9f, 0.3f };
		case EHumanMood::Wary: return { -0.4f, -0.5f };
		case EHumanMood::Annoyed: return { -1.f, -1.f };
		default: return { 0.12f, 0.f };
		}
	}();
	Input.Smile = FMath::FInterpTo(Input.Smile, Face.Smile, DeltaTime, 4.f);
	Input.Brows = FMath::FInterpTo(Input.Brows, Face.Brows, DeltaTime, 5.f);

	constexpr float BlinkSeconds = 0.17f;
	UntilBlink -= DeltaTime;
	if (UntilBlink < -BlinkSeconds)
	{
		UntilBlink = FMath::FRandRange(1.5f, 5.5f);
	}
	Input.Blink = UntilBlink < 0.f ? FMath::Sin(-UntilBlink / BlinkSeconds * UE_PI) : 0.f;
}

void UHumanPoseComponent::Apply(const FHumanPose& Pose)
{
	if (!Body)
	{
		Body = NewObject<UPosedMeshComponent>(GetOwner());
		Body->SetSkeletalMesh(Mesh);
		Body->SetupAttachment(this);
		Body->RegisterComponent();
		Body->Grow(Hair, HairBinding);
	}
	Body->SetPose(HumanPose::Names(), Pose.Bones);
	Shown = Pose;
}

FVector UHumanPoseComponent::GetHand(int32 Side) const
{
	return GetComponentTransform().TransformPosition(HumanPose::Palm(Shown, Side));
}

void UHumanPoseComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Person)
	{
		return;
	}
	const auto Blend = [DeltaTime](float& Value, bool bOn, float Speed) { Value = FMath::FInterpTo(Value, bOn ? 1.f : 0.f, DeltaTime, Speed); };
	const EHumanMood Mood = Person->GetMoodTrust()->GetMood();
	Blend(Input.Pet, Person->IsPetting(), 5.f);
	Blend(Input.Huff, Mood == EHumanMood::Annoyed || (Mood == EHumanMood::Wary && Person->GetVelocity().IsNearlyZero()), 6.f);

	const float Size = FMath::Max(float(GetComponentScale().X), 0.1f); // Short legs take more steps.
	Input.Speed = FMath::FInterpTo(Input.Speed, float(Person->GetVelocity().Size2D()) / Size, DeltaTime, 8.f);
	Input.Stride = FMath::Frac(Input.Stride + Input.Speed / HumanPose::CmPerCycle(Input.Speed) * DeltaTime);
	Input.Time += DeltaTime;
	FollowCat(DeltaTime);
	MoveFace(DeltaTime);
	constexpr float HairsSeen = 900.f; // cm
	Body->ShowHairs(HairsSeen);
	Apply(HumanPose::Compute(Input));
	ShowLegs();
}
