#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Club.generated.h"

class UAudioComponent;
class UPointLightComponent;
class USoundBase;

/**
 * The cats' nightclub. Plays its own music, changes its lights on the beat, and tells the town when the cat comes in
 * and goes out, so that whoever plays other music can stop.
 */
UCLASS()
class LIMANPAWS_API AClub : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float Tempo = 128.f; // beats a minute, as Tools/make_music.py has it

	AClub();

	/** How near the middle counts as inside. */
	UPROPERTY(EditAnywhere, Category = "Club")
	float Radius = 700.f; // cm

	UPROPERTY(EditAnywhere, Category = "Club")
	TObjectPtr<USoundBase> Music;

	/** Beats since the music began. */
	static float BeatNow(const UWorld& World);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<UAudioComponent> Player;

	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lights;

	bool bInside = false;
};
