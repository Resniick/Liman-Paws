#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "MakeUpdateCommandlet.generated.h"

/** Makes what the updater downloads from a packaged version. Run by Tools/package.ps1: -run=MakeUpdate -Folder= -Version= -Out= */
UCLASS()
class UMakeUpdateCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Parameters) override;
};
