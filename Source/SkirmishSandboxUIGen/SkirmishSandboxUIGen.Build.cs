using UnrealBuildTool;

public class SkirmishSandboxUIGen : ModuleRules
{
    public SkirmishSandboxUIGen(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "SlateCore", "Slate",
            "UMG", "UMGEditor", "UnrealEd", "AssetRegistry", "SkirmishSandbox" });
    }
}
