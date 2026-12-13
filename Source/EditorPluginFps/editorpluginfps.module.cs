using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class EditorPluginFpsModule : ModuleRules
{
    public EditorPluginFpsModule(BuildContext context) : base(context)
    {
        PlasmaPackageSdk.ConfigurePackageModule(this, context, "Source/EditorPluginFps", "EditorPluginFpsPCH.h",
            "BUILDSYSTEM_BUILDING_EDITORPLUGINFPS_LIB");

        PlasmaPackageSdk.ConfigureEditorSdkConsumer(this, context);
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/FpsPlugin", "plFpsPlugin");
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/FpsGameFramework", "plFpsGameFramework");
        PlasmaPackageSdk.ConfigureJoltSibling(this, context);
        PlasmaPackageSdk.ConfigureCamerasSibling(this, context);
        PlasmaPackageSdk.ConfigureAiSibling(this, context);

        // the package's icon folder is registered with the engine-drawn editor UI
        PlasmaPackageSdk.AddImportLibrary(this, context, "plEditorUi");

        // the tool panels draw with GameUi's elements and draw lists; the Damage Trace messages are declared by the
        // engine-process plugin
        PlasmaPackageSdk.AddImportLibrary(this, context, "plGameUiPlugin");
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/EnginePluginFps", "plEnginePluginFps");
    }
}
