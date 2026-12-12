using UnrealBuildTool;
using System.Collections.Generic;

public class HarmonyEditorTarget : TargetRules
{
	public HarmonyEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Harmony");
	}
}
