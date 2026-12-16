using UnrealBuildTool;

public class BetterCallYosypEditorTarget : TargetRules
{
	public BetterCallYosypEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("BetterCallYosyp");
	}
}
