using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class FpsGameFrameworkModule : ModuleRules
{
    public FpsGameFrameworkModule(BuildContext context) : base(context)
    {
        PlasmaPackageSdk.ConfigurePackageModule(this, context, "Source/FpsGameFramework", "FpsGameFrameworkPCH.h", "BUILDSYSTEM_BUILDING_FPSGAMEFRAMEWORK_LIB");

        // the building blocks this layer plays with
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/FpsPlugin", "plFpsPlugin");
        PlasmaPackageSdk.ConfigureJoltSibling(this, context);
        PlasmaPackageSdk.ConfigureCamerasSibling(this, context);

        // the AI walks plasma.ai navmesh paths, avoids other agents through its crowd and fights from its cover points
        PlasmaPackageSdk.ConfigureAiSibling(this, context);

        // the HUD and the menus draw through GameUi; the GameUi runtime ships with the engine
        PlasmaPackageSdk.AddImportLibrary(this, context, "plGameUiPlugin");
        PlasmaPackageSdk.AddImportLibrary(this, context, "plUiCore");
    }
}
