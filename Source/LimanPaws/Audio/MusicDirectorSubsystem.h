#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Math/RandomStream.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MusicDirectorSubsystem.generated.h"

class UAudioComponent;
class USoundBase;
enum class EMissionStatus : uint8;

/** How each layer of the music should sound for a mood. */
struct FMusicPlan
{
	bool bCombatTrack = false;
	bool bTensionLayer = false;
	float AmbientVolume = 1.f;

	/** Muffles the ambient track above this frequency, in Hz. 0 leaves it clear. */
	float AmbientLowPass = 0.f;
};

struct FLimanGameEvent;

/**
 * Plays the music. Shuffles the ambient tracks, and for tense moments plays a combat track if there is one.
 * Without one it quietens and muffles the ambient track and adds a synthesized tension layer.
 * Tracks are found by folder, so adding one needs no code.
 */
UCLASS()
class LIMANPAWS_API UMusicDirectorSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Starts the music, or carries on if it is already playing. Call when a level has loaded. */
	void Play();

	/** Changes the mood, fading over a few seconds. */
	void SetMood(FGameplayTag NewMood);

	/** Takes over the volume from the settings. */
	void UpdateVolume();

	FGameplayTag GetMood() const { return Mood; }

	/** Picks the next track at random, never the same one twice in a row unless it is the only one. */
	static int32 PickNextTrack(int32 Count, int32 Last, FRandomStream& Random);

	static FMusicPlan ResolveMood(FGameplayTag Mood, int32 CombatTrackCount);

private:
	void PlayNextAmbientTrack();
	void ApplyMood(float FadeSeconds);
	void HandleAmbientFinished(UAudioComponent* Component);
	void HandleMissionChanged(FGameplayTag Mission, EMissionStatus Status);
	void HandleStandoff(const FLimanGameEvent& Event);
	void HandleOtherMusic(const FLimanGameEvent& Event);
	UAudioComponent* MakePlayer(USoundBase* Sound) const;
	static void FindTracks(const TCHAR* Folder, TArray<TObjectPtr<USoundBase>>& OutTracks);

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> AmbientTracks;

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> CombatTracks;

	UPROPERTY()
	TObjectPtr<UAudioComponent> AmbientPlayer;

	UPROPERTY()
	TObjectPtr<UAudioComponent> CombatPlayer;

	UPROPERTY()
	TObjectPtr<UAudioComponent> TensionPlayer;

	FGameplayTag Mood;
	FRandomStream Random;
	int32 LastAmbient = INDEX_NONE;
	int32 LastCombat = INDEX_NONE;
	FDelegateHandle MissionHandle;
	FDelegateHandle StandoffHandle;
	bool bStandoff = false; // Sounds like a fight, whatever the mission says.
	bool bOtherMusic = false; // A club or a radio is playing.
	FDelegateHandle OtherMusicHandle;
};
