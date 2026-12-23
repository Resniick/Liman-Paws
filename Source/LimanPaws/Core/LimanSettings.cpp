#include "Core/LimanSettings.h"

#include "Engine/Engine.h"
#include "Misc/App.h"

ULimanSettings& ULimanSettings::Get()
{
	return *CastChecked<ULimanSettings>(GEngine->GetGameUserSettings());
}

int32 ULimanSettings::GetQuality() const
{
	return FMath::Clamp(ScalabilityQuality.GetMinQualityLevel(), 0, 3);
}

void ULimanSettings::SetMusicVolume(float Value)
{
	MusicVolume = FMath::Clamp(Value, 0.f, 1.f);
}

void ULimanSettings::SetEffectsVolume(float Value)
{
	EffectsVolume = FMath::Clamp(Value, 0.f, 1.f);
}

void ULimanSettings::SetMouseSensitivity(float Value)
{
	MouseSensitivity = FMath::Clamp(Value, MinSensitivity, MaxSensitivity);
}

void ULimanSettings::SetQuality(int32 Value)
{
	SetOverallScalabilityLevel(FMath::Clamp(Value, 0, 3));
	Scalability::SetQualityLevels(ScalabilityQuality);
	LookPicked = Look;
}

void ULimanSettings::PickQualityOnFirstLaunch()
{
	if (IsQualityPicked() || !FApp::CanEverRender())
	{
		return;
	}
	RunHardwareBenchmark();
	SetQuality(GetQuality()); // The weakest part decides, so everything has one level that the menu can show.
	SaveSettings();
}

void ULimanSettings::SetToDefaults()
{
	Super::SetToDefaults();
	// Written out, because Unreal copies what is saved into the class's default object.
	MusicVolume = EffectsVolume = DefaultVolume;
	MouseSensitivity = 1.f;
	bInvertY = false;
	LookPicked = 0;
}

void ULimanSettings::LoadSettings(bool bForceReload)
{
	Super::LoadSettings(bForceReload);
	// The file can be edited by hand or damaged.
	SetMusicVolume(MusicVolume);
	SetEffectsVolume(EffectsVolume);
	SetMouseSensitivity(MouseSensitivity);
}
