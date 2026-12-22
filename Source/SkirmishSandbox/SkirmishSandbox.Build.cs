using UnrealBuildTool;

public class SkirmishSandbox : ModuleRules
{
    public SkirmishSandbox(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Json", "DeveloperSettings", "ProceduralMeshComponent", "UMG", "Slate", "SlateCore" });
    }
}
