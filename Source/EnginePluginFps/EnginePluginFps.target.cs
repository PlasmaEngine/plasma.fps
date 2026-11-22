using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

/// The engine-process side of the FPS editor tools: answers the editor's Damage Trace panel. Loaded only by the
/// editor's engine process (Package.plPackage %EditorEnginePlugins); the editor plugin links it for the message types.
public class EnginePluginFpsTarget : TargetRules
{
    public EnginePluginFpsTarget(BuildContext context) : base(context)
    {
        Type = TargetType.SharedLibrary;
        OutputName = "plEnginePluginFps";
        OutputDirectory = PlasmaPackageSdk.PackageBinaryDirectory(context);
        UsePCHFiles = true;
        UseUnityBuild = true;
        UseAdaptiveUnityBuild = true;
        UseIncrementalLinking = true;
        TargetDependencies.Add("FpsPlugin");
        ExtraModules.Add("EnginePluginFpsModule");
    }
}
