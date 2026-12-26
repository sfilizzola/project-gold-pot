using UnrealBuildTool;

public class SkirmishSandbox : ModuleRules
{
    public SkirmishSandbox(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Json", "DeveloperSettings", "ProceduralMeshComponent", "UMG", "Slate", "SlateCore" });
        // SandboxController turns off a mouse setting of the Mac application.
        if (Target.Platform == UnrealTargetPlatform.Mac) { PrivateDependencyModuleNames.Add("ApplicationCore"); }
    }
}
