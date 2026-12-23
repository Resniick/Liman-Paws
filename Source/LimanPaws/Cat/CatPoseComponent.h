#pragma once

#include "CoreMinimal.h"
#include "Cat/CatPose.h"
#include "Components/SceneComponent.h"
#include "CatPoseComponent.generated.h"

class UCatBehaviorComponent;
class UCatMovementComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Shows the placeholder cat: rigid parts posed by code from what the cat is doing. */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatPoseComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UCatPoseComponent();

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<UStaticMesh> FrontMesh;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<UStaticMesh> BackMesh;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<UStaticMesh> HeadMesh;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<UStaticMesh> UpperLegMesh;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<UStaticMesh> LowerLegMesh;

	UPROPERTY(EditAnywhere, Category = "Cat")
	TObjectPtr<UStaticMesh> TailMesh;

	/** Puts every part where the pose says. */
	void Apply(const FCatPose& Pose);

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleSwipe(FGameplayTag Action, AActor* Target);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY()
	TObjectPtr<UCatMovementComponent> Movement;

	UPROPERTY()
	TObjectPtr<UCatBehaviorComponent> Behavior;

	FCatPoseInput Input;
	float LastYaw = 0.f;
	float SwipeLeft = 0.f; // seconds
};
