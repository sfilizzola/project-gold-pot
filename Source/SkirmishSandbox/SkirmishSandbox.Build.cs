using UnrealBuildTool;

public class SkirmishSandbox : ModuleRules
{
    public SkirmishSandbox(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // Project headers are included with their area: "Map/MapPlan.h".
        PublicIncludePaths.Add(ModuleDirectory);
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Json", "DeveloperSettings", "ProceduralMeshComponent", "UMG", "Slate", "SlateCore" });
        PrivateDependencyModuleNames.Add("Sockets");   // the host's addresses
        // SkirmishController turns off a mouse setting of the Mac application.
        if (Target.Platform == UnrealTargetPlatform.Mac) { PrivateDependencyModuleNames.Add("ApplicationCore"); }
    }
}
