using UnrealBuildTool;

public class LimanPawsEditorTarget : TargetRules
{
	public LimanPawsEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.AddRange(new string[] { "LimanPaws", "LimanPawsEditor" });
	}
}
