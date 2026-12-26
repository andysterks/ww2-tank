using UnrealBuildTool;

public class ForestPatrolEditorTarget : TargetRules
{
    public ForestPatrolEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("ForestPatrol");
    }
}
