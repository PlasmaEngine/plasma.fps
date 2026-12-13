using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

/// The optional game layer of plasma.fps: game modes, missions, waves, the AI shooter, the HUD and the menus. It is
/// built on the building blocks of plFpsPlugin; a project that writes its own game leaves it out.
public class FpsGameFrameworkTarget : TargetRules
{
    public FpsGameFrameworkTarget(BuildContext context) : base(context)
    {
        Type = TargetType.SharedLibrary;
        OutputName = "plFpsGameFramework";
        OutputDirectory = PlasmaPackageSdk.PackageBinaryDirectory(context);
        UsePCHFiles = true;
        UseUnityBuild = true;
        UseAdaptiveUnityBuild = true;
        UseIncrementalLinking = true;
        TargetDependencies.Add("FpsPlugin");
        ExtraModules.Add("FpsGameFrameworkModule");
    }
}
