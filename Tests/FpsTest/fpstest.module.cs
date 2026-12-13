using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class FpsTestModule : ModuleRules
{
    public FpsTestModule(BuildContext context) : base(context)
    {
        PlasmaPackageSdk.ConfigurePackageModule(this, context, "Tests/FpsTest", "FpsTestPCH.h", "BUILDSYSTEM_BUILDING_FPSTEST_LIB");
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/FpsPlugin", "plFpsPlugin");
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/FpsGameFramework", "plFpsGameFramework");
        PlasmaPackageSdk.AddImportLibrary(this, context, "plGameUiPlugin");
        PlasmaPackageSdk.ConfigureJoltSibling(this, context);
        PlasmaPackageSdk.ConfigureCamerasSibling(this, context);
        PlasmaPackageSdk.ConfigureAiSibling(this, context);
    }
}
