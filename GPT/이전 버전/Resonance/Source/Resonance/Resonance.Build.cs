using UnrealBuildTool;
public class Resonance : ModuleRules
{
    public Resonance(ReadOnlyTargetRules Target) : base(Target)
    {
        PublicDependencyModuleNames.AddRange(new[] {"Core","CoreUObject","Engine","Slate","SlateCore","WebBrowser"});
    }
}
