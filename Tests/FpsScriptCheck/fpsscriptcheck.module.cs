using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class FpsScriptCheckModule : ModuleRules
{
    public FpsScriptCheckModule(BuildContext context) : base(context)
    {
        PlasmaPackageSdk.ConfigurePackageModule(this, context, "Tests/FpsScriptCheck", "FpsScriptCheckPCH.h", "BUILDSYSTEM_BUILDING_FPSSCRIPTCHECK_LIB");
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/FpsPlugin", "plFpsPlugin");
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/FpsGameFramework", "plFpsGameFramework");
        PlasmaPackageSdk.AddImportLibrary(this, context, "plGameUiPlugin");
        PlasmaPackageSdk.ConfigureJoltSibling(this, context);
        PlasmaPackageSdk.ConfigureCamerasSibling(this, context);
        PlasmaPackageSdk.ConfigureAiSibling(this, context);

        // test only: the starter scripts are compiled against the AngelScript package's bindings
        var asRoot = PlasmaPackageSdk.AddSiblingPluginImport(this, context, "plasma.angelscript", "plAngelScriptPlugin");
        PublicIncludePaths.Add(System.IO.Path.Combine(asRoot, "ThirdParty"));
    }
}
