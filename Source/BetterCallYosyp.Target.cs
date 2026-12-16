using UnrealBuildTool;

public class BetterCallYosypTarget : TargetRules
{
	public BetterCallYosypTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("BetterCallYosyp");
	}
}
