using UnrealBuildTool;

public class DockKit : ModuleRules
{
    public DockKit(ReadOnlyTargetRules Target) : base(Target)
    {
        // Keep authoring failures inside this commandlet instead of a fatal editor assertion.
        bEnableExceptions = true;
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "BlueprintGraph",
            "KismetCompiler", "Kismet", "AssetRegistry", "PortEcho", "ShadeWatch"
        });
    }
}
