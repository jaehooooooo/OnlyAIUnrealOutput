using UnrealBuildTool;
public class ResonanceTarget : TargetRules
{
    public ResonanceTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("Resonance");
    }
}

