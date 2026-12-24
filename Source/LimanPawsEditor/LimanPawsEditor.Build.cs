using UnrealBuildTool;

/** Helpers for the scripts in Tools/. Only in the editor, never in the game people download. */
public class LimanPawsEditor : ModuleRules
{
	public LimanPawsEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "HairStrandsCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "AssetRegistry", "LimanPaws", "MeshDescription", "Niagara", "NiagaraCore", "NiagaraEditor" });
	}
}
