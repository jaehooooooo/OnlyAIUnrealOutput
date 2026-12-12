using UnrealBuildTool;
public class AfterpressEditorTarget : TargetRules
{
    public AfterpressEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("Afterpress");
    }
}
