using UnrealBuildTool;

public class SkirmishSandboxEditorTarget : TargetRules
{
    public SkirmishSandboxEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.AddRange(new string[] { "SkirmishSandbox", "SkirmishSandboxUIGen" });
    }
}
