#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "LimanSettings.generated.h"

/** What the player chose in the settings menu. Kept by Unreal in GameUserSettings.ini, apart from the save. */
UCLASS(Config = GameUserSettings)
class LIMANPAWS_API ULimanSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static constexpr float MinSensitivity = 0.2f;
	static constexpr float MaxSensitivity = 3.f;

	static ULimanSettings& Get();

	float GetMusicVolume() const { return MusicVolume; }
	float GetEffectsVolume() const { return EffectsVolume; }
	float GetMouseSensitivity() const { return MouseSensitivity; }
	bool IsLookInverted() const { return bInvertY; }

	/** 0 low, 1 medium, 2 high, 3 highest. */
	int32 GetQuality() const;

	// Each keeps its value within limits.
	void SetMusicVolume(float Value);
	void SetEffectsVolume(float Value);
	void SetMouseSensitivity(float Value);
	void SetLookInverted(bool bInverted) { bInvertY = bInverted; }
	void SetQuality(int32 Value);

	/** How loud to play. Hearing is not linear, so half way on the slider is a quarter of the strength. */
	float GetMusicGain() const { return FMath::Square(MusicVolume); }
	float GetEffectsGain() const { return FMath::Square(EffectsVolume); }

	/** Whether the graphics quality was measured or chosen for how the game looks now. */
	bool IsQualityPicked() const { return LookPicked == Look; }

	/** Measures this PC and picks the graphics quality, the first time the game is started on it. Takes a second. */
	void PickQualityOnFirstLaunch();

	virtual void SetToDefaults() override;
	virtual void LoadSettings(bool bForceReload = false) override;

private:
	static constexpr float DefaultVolume = 0.8f;

	UPROPERTY(Config) float MusicVolume = DefaultVolume;
	UPROPERTY(Config) float EffectsVolume = DefaultVolume;
	UPROPERTY(Config) float MouseSensitivity = 1.f;
	UPROPERTY(Config) bool bInvertY = false;

	/** Raise this when the game gets much heavier or lighter to draw, and every PC is measured again. 0.1 had none. */
	static constexpr int32 Look = 2;

	/** The look that the quality was picked for. */
	UPROPERTY(Config) int32 LookPicked = 0;
};
