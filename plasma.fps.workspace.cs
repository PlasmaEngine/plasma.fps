// #pl-version 1

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class PlasmaFpsWorkspace : WorkspaceRules
{
    public PlasmaFpsWorkspace(BuildContext context) : base(context)
    {
        TargetNames.Add("FpsPlugin");
        TargetNames.Add("FpsGameFramework");
        TargetNames.Add("EnginePluginFps");
        TargetNames.Add("EditorPluginFps");
        TargetNames.Add("FpsTest");
        TargetNames.Add("FpsScriptCheck");
    }
}
