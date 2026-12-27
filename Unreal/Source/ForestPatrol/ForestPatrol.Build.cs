using UnrealBuildTool;

public class ForestPatrol : ModuleRules
{
    public ForestPatrol(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // Each procedural art file owns a local palette. Keep compilation
        // independent of how Unreal groups edited files into unity builds.
        bUseUnity = false;
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("AudioMixer");
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "EngineSettings", "ProceduralMeshComponent", "MeshDescription", "StaticMeshDescription", "MeshConversion", "SlateCore", "Sockets", "ApplicationCore", "NetCore", "WebSockets" });
    }
}
