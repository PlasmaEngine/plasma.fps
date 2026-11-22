using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class FpsPluginTarget : TargetRules
{
    public FpsPluginTarget(BuildContext context) : base(context)
    {
        Type = TargetType.SharedLibrary;
        OutputName = "plFpsPlugin";
        OutputDirectory = PlasmaPackageSdk.PackageBinaryDirectory(context);
        UsePCHFiles = true;
        UseUnityBuild = true;
        UseAdaptiveUnityBuild = true;
        UseIncrementalLinking = true;
        ExtraModules.Add("FpsPluginModule");
    }
}
