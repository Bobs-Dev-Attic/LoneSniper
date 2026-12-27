using UnrealBuildTool;

public class LoneSniperEditorTarget : TargetRules
{
	public LoneSniperEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("LoneSniper");
	}
}
