using UnrealBuildTool;

public class LoneSniper : ModuleRules
{
	public LoneSniper(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "PhysicsCore", "AnimationCore", "Landscape"
		});
		PrivateDependencyModuleNames.Add("AssetRegistry"); // the enemies' looks
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "MeshDescription" }); // TerrainBuilder
		}
	}
}
