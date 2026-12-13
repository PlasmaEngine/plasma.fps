using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

/// Compiles the starter scripts against the engine's script bindings: a console program without a window. Needs
/// plasma.angelscript built beside this package. Run it with the package root as its argument.
public class FpsScriptCheckTarget : TargetRules
{
    public FpsScriptCheckTarget(BuildContext context) : base(context)
    {
        Type = TargetType.Executable;
        OutputName = "FpsScriptCheck";
        OutputDirectory = PlasmaPackageSdk.PackageBinaryDirectory(context);
        UsePCHFiles = false;
        UseUnityBuild = false;
        TargetDependencies.Add("FpsPlugin");
        TargetDependencies.Add("FpsGameFramework");
        ExtraModules.Add("FpsScriptCheckModule");
    }
}
