using UnrealBuildTool;
using System.Collections.Generic;

public class HarmonyTarget : TargetRules
{
	public HarmonyTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Harmony");
	}
}
