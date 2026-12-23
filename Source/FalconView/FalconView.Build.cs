using UnrealBuildTool;

public class FalconView : ModuleRules
{
    public FalconView(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore",
            "DreamSFXRuntime", "DreamSFXCore", "ProceduralMeshComponent", "MeshConversion","MeshDescription","StaticMeshDescription","SlateCore","ApplicationCore","RHI", "RenderCore", "Renderer" });
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "AssetRegistry" });
        }
    }
}
