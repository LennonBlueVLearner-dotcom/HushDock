using UnrealBuildTool;

public class HushDock : ModuleRules
{
    public HushDock(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent", "PortEcho", "ShadeWatch", "AudioMixer", "SlateCore" });
    }
}
