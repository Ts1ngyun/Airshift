using UnrealBuildTool;

public class Airshift : ModuleRules
{
    public Airshift(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        bUseUnity = false;
        bEnableExceptions = true;
        PublicDependencyModuleNames.AddRange(new [] {
            "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent"
        });
        PrivateDependencyModuleNames.AddRange(new [] { "RenderCore", "RHI", "ImageWrapper", "Slate", "SlateCore", "AudioMixer" });
        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            PublicSystemLibraries.Add("dxgi.lib");
        }
        // Geometry, validated tables and the PCM bank are read through native
        // streams. PNG inputs are already cooked by the editor into /Game/Frost.
        string Data = System.IO.Path.GetFullPath(System.IO.Path.Combine(ModuleDirectory, "../../Content/Flight"));
        foreach (string File in new [] { "audio.dat", "impacts.dat", "gunnery.dat", "coast.grid", "curves.dat", "profile.dat", "keys.dat", "ordnance.dat", "range.txt" })
        {
            RuntimeDependencies.Add("$(ProjectDir)/Content/Flight/" + File, StagedFileType.NonUFS);
        }
        foreach (string Bake in System.IO.Directory.EnumerateFiles(System.IO.Path.Combine(Data, "Lighting"), "*.dat"))
        {
            if (!System.IO.Path.GetFileName(Bake).StartsWith("."))
                RuntimeDependencies.Add("$(ProjectDir)/Content/Flight/Lighting/" + System.IO.Path.GetFileName(Bake), StagedFileType.NonUFS);
        }
        foreach (string Mesh in System.IO.Directory.EnumerateFiles(System.IO.Path.Combine(Data, "Models"), "*.as*"))
        {
            if (!System.IO.Path.GetFileName(Mesh).StartsWith(".") && (Mesh.EndsWith(".asmesh") || Mesh.EndsWith(".aspose")))
                RuntimeDependencies.Add("$(ProjectDir)/Content/Flight/Models/" + System.IO.Path.GetFileName(Mesh), StagedFileType.NonUFS);
        }
    }
}
