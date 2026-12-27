#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "NPC/HumanPose.h"
#include "HumanPoseComponent.generated.h"

class AHumanCharacter;
class UGroomAsset;
class UGroomBindingAsset;
class UPosedMeshComponent;
class UMaterialInterface;
class USkeletalMesh;

/** Shows a person, and moves body and face from their mood and walking. Its scale makes some taller than others. */
UCLASS(ClassGroup = "People", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UHumanPoseComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UHumanPoseComponent();

	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<USkeletalMesh> Mesh;

	/** Hair, brows, lashes and beard. Drawn near the camera; what is painted under it shows otherwise. */
	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<UGroomAsset> Hair;

	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<UGroomBindingAsset> HairBinding;

	/** Worn instead of what the mesh wears, if set. */
	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<UMaterialInterface> Clothes;

	/** How far belly and clothes stand out, in cm. Crossed arms go around them. */
	UPROPERTY(EditAnywhere, Category = "People")
	float Front = 0.f;

	void Apply(const FHumanPose& Pose);

	const FHumanPoseInput& GetInput() const { return Input; }

	/** The palm of the left (0) or right (1) hand, in the world. */
	FVector GetHand(int32 Side) const;

	UPosedMeshComponent* GetBody() const { return Body; }

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Decides which hand is on the cat and where. */
	void FollowCat(float DeltaTime);

	/** Decides what to look at, and shows the mood. */
	void MoveFace(float DeltaTime);

	/** Tells the cat where legs, body and shoes are. */
	void ShowBody() const;

	/** Tells the clothes where the cat is, so that they give way to it. The material moves them. */
	void PressClothes(float DeltaTime);

	UPROPERTY()
	TObjectPtr<UPosedMeshComponent> Body;

	UPROPERTY()
	TObjectPtr<AHumanCharacter> Person;

	int32 Hand = INDEX_NONE; // on the cat
	float UntilBlink = 2.f;  // seconds; below zero while blinking
	FVector Pressed = FVector::ZeroVector; // from the legs to a cat close by, flat
	FHumanPose Shown;
	FHumanPoseInput Input;
};
