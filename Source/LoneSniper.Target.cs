using UnrealBuildTool;

public class LoneSniperTarget : TargetRules
{
	public LoneSniperTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("LoneSniper");
	}
}
