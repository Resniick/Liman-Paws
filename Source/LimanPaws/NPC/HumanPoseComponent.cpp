#include "NPC/HumanPoseComponent.h"

#include "Cat/CatCharacter.h"
#include "Cat/CatInterestComponent.h"
#include "Cat/CatPoseComponent.h"
#include "Components/StaticMeshComponent.h"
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
			const FTransform& Lower = Shown.Parts[HumanPart::LowerLeg0 + Side];
			const FVector Knee = Lower.GetLocation(), Ankle = Lower.TransformPosition(FVector(0.f, 0.f, -HumanPose::LegHalf));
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
		constexpr float StrokeSeconds = 1.5f, Down = 0.65f, Palm = 1.5f;
		const float Beat = FMath::Frac(Input.Time / StrokeSeconds);
		const float Along = Beat < Down ? FMath::SmoothStep(0.f, Down, Beat) : 1.f - FMath::SmoothStep(Down, 1.f, Beat);
		const float Lift = Beat < Down ? 0.f : FMath::Sin((Beat - Down) / (1.f - Down) * UE_PI) * 2.f;
		const FVector Spot = GetComponentTransform().InverseTransformPosition(Cat->GetPose()->GetBackSpot(Along)) + FVector(0.f, 0.f, Palm + Lift);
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

void UHumanPoseComponent::Apply(const FHumanPose& Pose)
{
	if (Parts.IsEmpty())
	{
		struct FPart { UStaticMesh* Mesh; const FLinearColor& Color; };
		const FPart Look[HumanPart::Count] = {
			{ TorsoMesh, Shirt }, { HeadMesh, Skin },
			{ UpperArmMesh, Shirt }, { UpperArmMesh, Shirt }, { LowerArmMesh, Skin }, { LowerArmMesh, Skin },
			{ UpperLegMesh, Trousers }, { UpperLegMesh, Trousers }, { LowerLegMesh, Trousers }, { LowerLegMesh, Trousers }
		};
		for (const FPart& Part : Look)
		{
			UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(GetOwner());
			Component->SetStaticMesh(Part.Mesh);
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Component->SetGenerateOverlapEvents(false);
			Component->SetCustomPrimitiveDataVector4(0, FVector4(Part.Color));
			Component->SetupAttachment(this);
			Component->RegisterComponent();
			Parts.Add(Component);
		}
	}
	for (int32 Part = 0; Part < HumanPart::Count; ++Part)
	{
		Parts[Part]->SetRelativeTransform(Pose.Parts[Part]);
	}
	Shown = Pose;
}

FVector UHumanPoseComponent::GetHand(int32 Side) const
{
	return GetComponentTransform().TransformPosition(Shown.Parts[HumanPart::LowerArm0 + Side].TransformPosition(FVector(0.f, 0.f, -HumanPose::ArmHalf)));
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
	Blend(Input.Look, Mood == EHumanMood::Curious, 5.f);
	Blend(Input.Huff, Mood == EHumanMood::Annoyed || (Mood == EHumanMood::Wary && Person->GetVelocity().IsNearlyZero()), 6.f);

	constexpr float CmPerCycle = 125.f;
	Input.Speed = FMath::FInterpTo(Input.Speed, float(Person->GetVelocity().Size2D()), DeltaTime, 8.f);
	Input.Stride = FMath::Frac(Input.Stride + Input.Speed / CmPerCycle * DeltaTime);
	Input.Time += DeltaTime;
	FollowCat(DeltaTime);
	Apply(HumanPose::Compute(Input));
	ShowLegs();
}
