using UnrealBuildTool;
public class ResonanceEditorTarget : TargetRules
{
    public ResonanceEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("Resonance");
    }
}

