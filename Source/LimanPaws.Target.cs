using UnrealBuildTool;

public class LimanPawsTarget : TargetRules
{
	public LimanPawsTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("LimanPaws");
	}
}
