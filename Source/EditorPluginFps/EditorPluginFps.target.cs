using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class EditorPluginFpsTarget : TargetRules
{
    public EditorPluginFpsTarget(BuildContext context) : base(context)
    {
        Type = TargetType.SharedLibrary;
        OutputName = "plEditorPluginFps";
        OutputDirectory = PlasmaPackageSdk.PackageBinaryDirectory(context);
        UsePCHFiles = true;
        // No unity build: each tool panel keeps its layout helpers file-local, and those names collide once the files
        // are compiled together.
        UseUnityBuild = false;
        UseAdaptiveUnityBuild = false;
        UseIncrementalLinking = true;
        TargetDependencies.Add("FpsPlugin");
        TargetDependencies.Add("FpsGameFramework");
        TargetDependencies.Add("EnginePluginFps");
        ExtraModules.Add("EditorPluginFpsModule");
    }
}
