#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CatTracksComponent.generated.h"

class UCatPoseComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;

/** Prints in the sand where the cat has walked. They stay for a while, and waves wash away those by the water. */
UCLASS(ClassGroup = "Cat", meta = (BlueprintSpawnableComponent))
class LIMANPAWS_API UCatTracksComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 Most = 600;          // prints at once. The oldest make room.
	static constexpr float Stay = 150.f;        // seconds
	static constexpr float StayInWaves = 5.f;   // seconds

	UCatTracksComponent();

	/** One print, with X forward. */
	UPROPERTY(EditAnywhere, Category = "Tracks")
	TObjectPtr<UStaticMesh> Print;

	/** How many there are now. */
	int32 GetCount() const { return Prints.Num() - Gone; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FPrint
	{
		FTransform At;
		float Left = 0.f; // seconds
	};

	void Press(const FVector& Place);
	void Fade(float DeltaTime);

	UPROPERTY()
	TObjectPtr<UCatPoseComponent> Pose;

	/** On an actor of its own, because prints stay behind. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Marks;

	TArray<FPrint> Prints;
	int32 Next = 0;
	int32 Gone = 0;
	bool bWasDown[4] = { true, true, true, true };
	float SinceFade = 0.f; // seconds
};
