using UnrealBuildTool;
public class AfterpressTarget : TargetRules
{
    public AfterpressTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("Afterpress");
    }
}
