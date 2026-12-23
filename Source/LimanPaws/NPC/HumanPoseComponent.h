#pragma once

#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "NPC/HumanPose.h"
#include "HumanPoseComponent.generated.h"

class AHumanCharacter;
class UStaticMesh;
class UStaticMeshComponent;

/** Shows a person: rigid parts posed by code from their mood and walking. */
UCLASS(ClassGroup = "People", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UHumanPoseComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UHumanPoseComponent();

	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<UStaticMesh> HeadMesh;

	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<UStaticMesh> TorsoMesh;

	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<UStaticMesh> UpperArmMesh;

	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<UStaticMesh> LowerArmMesh;

	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<UStaticMesh> UpperLegMesh;

	UPROPERTY(EditAnywhere, Category = "People")
	TObjectPtr<UStaticMesh> LowerLegMesh;

	UPROPERTY(EditAnywhere, Category = "People")
	FLinearColor Shirt = FLinearColor(0.5f, 0.1f, 0.05f);

	UPROPERTY(EditAnywhere, Category = "People")
	FLinearColor Trousers = FLinearColor(0.05f, 0.07f, 0.12f);

	UPROPERTY(EditAnywhere, Category = "People")
	FLinearColor Skin = FLinearColor(0.55f, 0.3f, 0.18f);

	void Apply(const FHumanPose& Pose);

	const FHumanPoseInput& GetInput() const { return Input; }

	/** The palm of the left (0) or right (1) hand, in the world. */
	FVector GetHand(int32 Side) const;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Decides which hand is on the cat and where. */
	void FollowCat(float DeltaTime);

	/** Tells the cat where the legs are. */
	void ShowLegs() const;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY()
	TObjectPtr<AHumanCharacter> Person;

	int32 Hand = INDEX_NONE; // on the cat
	FHumanPose Shown;
	FHumanPoseInput Input;
};
