#include "NPC/HumanPoseComponent.h"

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
	Apply(HumanPose::Compute(Input));
}
