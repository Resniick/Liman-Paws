#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMeshActor.h"
#include "GameplayTagContainer.h"
#include "ShownAfter.generated.h"

/** Something that is only there once some missions are finished, such as the cat house. */
UCLASS()
class LIMANPAWS_API AShownAfter : public AStaticMeshActor
{
	GENERATED_BODY()

public:
	/** All of these have to be finished. */
	UPROPERTY(EditAnywhere, Category = "Mission", meta = (Categories = "Mission"))
	FGameplayTagContainer Missions;

	void Refresh();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	FDelegateHandle MissionHandle;
	FDelegateHandle SaveHandle;
};
