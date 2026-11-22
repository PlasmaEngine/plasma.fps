using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class EnginePluginFpsModule : ModuleRules
{
    public EnginePluginFpsModule(BuildContext context) : base(context)
    {
        PlasmaPackageSdk.ConfigurePackageModule(this, context, "Source/EnginePluginFps", "EnginePluginFpsPCH.h",
            "BUILDSYSTEM_BUILDING_ENGINEPLUGINFPS_LIB");

        // the editor <-> engine process messages and the document contexts
        PlasmaPackageSdk.AddImportLibrary(this, context, "EditorEngineProcessFramework");
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/FpsPlugin", "plFpsPlugin");
        PlasmaPackageSdk.ConfigureJoltSibling(this, context);
        PlasmaPackageSdk.ConfigureCamerasSibling(this, context);
    }
}
