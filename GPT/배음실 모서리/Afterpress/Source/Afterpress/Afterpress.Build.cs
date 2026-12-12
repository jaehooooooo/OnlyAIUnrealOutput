using UnrealBuildTool;
public class Afterpress : ModuleRules
{
    public Afterpress(ReadOnlyTargetRules Target) : base(Target)
    {
        PublicDependencyModuleNames.AddRange(new[] {"Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "ImageCore", "ProceduralMeshComponent"});
    }
}
