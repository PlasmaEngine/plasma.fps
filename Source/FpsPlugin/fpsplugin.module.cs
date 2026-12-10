using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class FpsPluginModule : ModuleRules
{
    public FpsPluginModule(BuildContext context) : base(context)
    {
        PlasmaPackageSdk.ConfigurePackageModule(this, context, "Source/FpsPlugin", "FpsPCH.h", "BUILDSYSTEM_BUILDING_FPSPLUGIN_LIB");

        // The FPS character extends the Jolt character controller; weapons and movement push impulses into the
        // gameplay camera modifiers. Both packages must be built (same platform and configuration) beside this one.
        PlasmaPackageSdk.ConfigureJoltSibling(this, context);
        PlasmaPackageSdk.ConfigureCamerasSibling(this, context);

        // the AI walks plasma.ai navmesh paths, avoids other agents through its crowd and fights from its cover points
        PlasmaPackageSdk.ConfigureAiSibling(this, context);

        // the HUD draws through GameUi's draw lists; the GameUi runtime ships with the engine
        PlasmaPackageSdk.AddImportLibrary(this, context, "plGameUiPlugin");
        PlasmaPackageSdk.AddImportLibrary(this, context, "plUiCore");
    }
}
