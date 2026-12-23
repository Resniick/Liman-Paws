#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameplayTagContainer.h"
#include "LimanHud.generated.h"

class SLimanHud;
enum class EMissionStatus : uint8;

/** Puts the play screen up while a level runs. What it shows is decided in HudView. */
UCLASS()
class LIMANPAWS_API ALimanHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void HandleMissionChanged(FGameplayTag Mission, EMissionStatus Status);

	TSharedPtr<SLimanHud> Screen;
	FDelegateHandle MissionHandle;
};
