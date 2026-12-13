using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

/// Headless checks for the FPS framework's rules: damage, spread and recoil maths, ammo, inventory, health and game
/// mode bookkeeping. A console program without a window: run it with the SDK's Binaries/<platform>_<config> directory
/// and the jolt and cameras packages' Bin directories on PATH.
public class FpsTestTarget : TargetRules
{
    public FpsTestTarget(BuildContext context) : base(context)
    {
        Type = TargetType.Executable;
        OutputName = "FpsTest";
        OutputDirectory = PlasmaPackageSdk.PackageBinaryDirectory(context);
        UsePCHFiles = false;
        UseUnityBuild = false;
        TargetDependencies.Add("FpsPlugin");
        TargetDependencies.Add("FpsGameFramework");
        ExtraModules.Add("FpsTestModule");
    }
}
