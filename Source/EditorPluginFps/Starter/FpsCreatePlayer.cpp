#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorFramework/Assets/AssetCurator.h>
#include <EditorPluginFps/Starter/FpsCreatePlayer.h>
#include <Foundation/Configuration/Plugin.h>
#include <Foundation/IO/FileSystem/FileSystem.h>
#include <Foundation/IO/OSFile.h>
#include <Foundation/Utilities/ConversionUtils.h>
#include <GameEngine/Configuration/StartupConfig.h>
#include <GuiFoundation/Action/ActionManager.h>
#include <GuiFoundation/Action/ActionMapManager.h>
#include <GuiFoundation/Action/BaseActions.h>
#include <GuiFoundation/UIServices/UIServices.h>
#include <ToolsFoundation/Project/ToolsProject.h>

#include <cstdlib>

namespace FpsCreatePlayerDetail
{
  using Language = plFpsCreatePlayer::Language;

  constexpr const char* s_szMenuPath = "G.Tools.Document";
  // A single name is looked up to the full path of the mapped menu. A path with a '/' is taken as the full path, which
  // "G.Tools.Document/..." is not, and mapping into it asserts.
  constexpr const char* s_szSubMenuPath = "Fps.CreatePlayer.Menu";

  /// The line in the C++ starter that becomes the project plugin's precompiled header include.
  constexpr const char* s_szPchMarker = "// FPS-STARTER-PCH (Create FPS Player puts your plugin's precompiled header here)";

  /// The menus of the other starters, by plFpsCreatePlayer::Starter - 1.
  constexpr const char* s_szStarterMenus[3] = {"Fps.CreateEnemy.Menu", "Fps.CreateObjective.Menu", "Fps.CreateRules.Menu"};

  /// The starter file names, by plFpsCreatePlayer::Starter: the scripts are <Name>.cs/.as, the C++ <Name>Component.
  constexpr const char* s_szStarterNames[4] = {"FpsStarterPlayer", "FpsStarterEnemy", "FpsStarterObjective", "FpsStarterRules"};

  constexpr const char* s_szStarterTitles[4] = {"Create FPS Player", "Create FPS Enemy", "Create FPS Objective", "Create FPS Rules"};

  plActionDescriptorHandle s_hMenu;
  plActionDescriptorHandle s_hLanguages[4];
  plActionDescriptorHandle s_hStarterMenus[3];
  plActionDescriptorHandle s_hStarterLanguages[3][4];

  /// Where Create FPS Player puts the starter input map, relative to the project.
  constexpr const char* s_szInputMapTarget = "FpsStarter/FpsStarterInput.plInputActionMapAsset";

  struct CopyItem
  {
    plString m_sSource; ///< relative to Samples/FpsStarter
    plString m_sTarget; ///< relative to the project
  };

  plResult ReadText(plStringView sFile, plStringBuilder& out_sText)
  {
    plOSFile file;
    if (file.Open(sFile, plFileOpenMode::Read).Failed())
      return PL_FAILURE;

    plDynamicArray<plUInt8> bytes;
    file.ReadAll(bytes);
    bytes.PushBack(0);
    out_sText = reinterpret_cast<const char*>(bytes.GetData());
    return PL_SUCCESS;
  }

  plResult WriteText(plStringView sFile, plStringView sText)
  {
    plStringBuilder sDir = sFile;
    sDir.PathParentDirectory();
    if (plOSFile::CreateDirectoryStructure(sDir).Failed())
      return PL_FAILURE;

    plOSFile file;
    if (file.Open(sFile, plFileOpenMode::Write).Failed())
      return PL_FAILURE;

    return file.Write(sText.GetStartPointer(), sText.GetElementCount());
  }

  /// The project's C++ plugin: the first folder under CppSource with a <Name>PCH.h, preferring one named like a plugin.
  /// Empty when the project has no C++ code.
  plString FindCppPlugin(plStringView sProjectDir, plString& out_sPchInclude)
  {
    plStringBuilder sCppSource = sProjectDir;
    sCppSource.AppendPath("CppSource");

    plString sFound;
    plFileSystemIterator it;
    it.StartSearch(sCppSource, plFileSystemIteratorFlags::ReportFolders);
    for (; it.IsValid(); it.Next())
    {
      const plString sName = it.GetStats().m_sName;

      plStringBuilder sPch = it.GetCurrentPath();
      sPch.AppendPath(sName);
      sPch.AppendFormat("/{}PCH.h", sName);
      if (!plOSFile::ExistsFile(sPch))
        continue;

      const bool bPlugin = sName.EndsWith_NoCase("Plugin");
      if (sFound.IsEmpty() || bPlugin)
      {
        plStringBuilder sDir = it.GetCurrentPath();
        sDir.AppendPath(sName);
        sFound = sDir;

        plStringBuilder sInclude;
        sInclude.SetFormat("#include <{0}/{0}PCH.h>", sName);
        out_sPchInclude = sInclude;

        if (bPlugin)
          break;
      }
    }

    return sFound;
  }

  /// The C++ starters go into the project's plugin, else into CppSource/FpsStarter.
  plString GetCppTargetDir(plStringView sProjectDir, plString& out_sCppPlugin, plString& out_sPchInclude)
  {
    out_sCppPlugin = FindCppPlugin(sProjectDir, out_sPchInclude);

    plStringBuilder sTargetDir = "CppSource/FpsStarter";
    if (!out_sCppPlugin.IsEmpty())
    {
      sTargetDir = out_sCppPlugin;
      sTargetDir.MakeRelativeTo(sProjectDir).IgnoreResult();
      sTargetDir.AppendPath("FpsStarter");
    }

    return sTargetDir;
  }

  /// The enemy, objective and rules starters: one script, or a C++ component, named after the starter.
  plDynamicArray<CopyItem> GatherScriptItems(plStringView sName, Language language, plStringView sProjectDir, plString& out_sCppPlugin, plString& out_sPchInclude)
  {
    plDynamicArray<CopyItem> items;
    plStringBuilder sSource, sTarget;

    auto Add = [&](plStringView sSourceFile, plStringView sTargetFile)
    { items.PushBack({sSourceFile, sTargetFile}); };

    switch (language)
    {
      case Language::CSharp:
        sSource.SetFormat("CSharp/{}.cs", sName);
        sTarget.SetFormat("Scripts/FpsStarter/{}.cs", sName);
        Add(sSource, sTarget);
        break;

      case Language::AngelScript:
        sSource.SetFormat("AngelScript/{}.as", sName);
        sTarget.SetFormat("Scripts/FpsStarter/{}.as", sName);
        Add(sSource, sTarget);
        sSource.SetFormat("AngelScript/{}.plAngelScriptAsset", sName);
        sTarget.SetFormat("Scripts/FpsStarter/{}.plAngelScriptAsset", sName);
        Add(sSource, sTarget);
        break;

      case Language::VisualScript:
        sSource.SetFormat("VisualScript/{}.plVisualScriptClassAsset", sName);
        sTarget.SetFormat("Scripts/FpsStarter/{}.plVisualScriptClassAsset", sName);
        Add(sSource, sTarget);
        break;

      case Language::Cpp:
      {
        const plString sTargetDir = GetCppTargetDir(sProjectDir, out_sCppPlugin, out_sPchInclude);

        for (const char* szExt : {"h", "cpp"})
        {
          sSource.SetFormat("Cpp/{}Component.{}", sName, szExt);
          sTarget.SetFormat("{}/{}Component.{}", sTargetDir, sName, szExt);
          Add(sSource, sTarget);
        }
        break;
      }
    }

    return items;
  }

  plDynamicArray<CopyItem> GatherItems(Language language, plStringView sProjectDir, plString& out_sCppPlugin, plString& out_sPchInclude)
  {
    plDynamicArray<CopyItem> items;

    // every language gets the input map and the player
    items.PushBack({"Input/FpsStarterInput.plInputActionMapAsset", s_szInputMapTarget});
    items.PushBack({"Prefabs/FpsStarterPlayer.plPrefab", "FpsStarter/FpsStarterPlayer.plPrefab"});

    switch (language)
    {
      case Language::CSharp:
        items.PushBack({"CSharp/FpsStarterPlayer.cs", "Scripts/FpsStarter/FpsStarterPlayer.cs"});
        items.PushBack({"CSharp/FpsDoubleJump.cs", "Scripts/FpsStarter/FpsDoubleJump.cs"});
        break;

      case Language::AngelScript:
        items.PushBack({"AngelScript/FpsStarterPlayer.as", "Scripts/FpsStarter/FpsStarterPlayer.as"});
        items.PushBack({"AngelScript/FpsStarterPlayer.plAngelScriptAsset", "Scripts/FpsStarter/FpsStarterPlayer.plAngelScriptAsset"});
        break;

      case Language::VisualScript:
        items.PushBack({"VisualScript/FpsStarterPlayer.plVisualScriptClassAsset", "Scripts/FpsStarter/FpsStarterPlayer.plVisualScriptClassAsset"});
        break;

      case Language::Cpp:
      {
        const plString sTargetDir = GetCppTargetDir(sProjectDir, out_sCppPlugin, out_sPchInclude);

        plStringBuilder sTarget;
        sTarget.SetPath(sTargetDir, "FpsStarterPlayerComponent.h");
        items.PushBack({"Cpp/FpsStarterPlayerComponent.h", sTarget});
        sTarget.SetPath(sTargetDir, "FpsStarterPlayerComponent.cpp");
        items.PushBack({"Cpp/FpsStarterPlayerComponent.cpp", sTarget});
        break;
      }
    }

    return items;
  }

  const char* GetNextStep(Language language, bool bCppPluginFound)
  {
    switch (language)
    {
      case Language::CSharp:
        return "Build the C# project, then open the player prefab FpsStarter/FpsStarterPlayer, add a Script component with FpsStarterPlayer to its root object and place the prefab in a scene.";
      case Language::AngelScript:
        return "Open the player prefab FpsStarter/FpsStarterPlayer, add a Script component with Scripts/FpsStarter/FpsStarterPlayer to its root object and place the prefab in a scene.";
      case Language::VisualScript:
        return "Open the player prefab FpsStarter/FpsStarterPlayer, add a Script component with Scripts/FpsStarter/FpsStarterPlayer to its root object and place the prefab in a scene.";
      case Language::Cpp:
        return bCppPluginFound ? "Build the project's C++ plugin, then open the player prefab FpsStarter/FpsStarterPlayer, add the Fps Starter Player component to its root object and place the prefab in a scene."
                               : "The project has no C++ plugin: the files are in CppSource/FpsStarter. Add them to a plugin and build it, then add the Fps Starter Player component to the root object of the player prefab FpsStarter/FpsStarterPlayer.";
    }

    return "";
  }

  const char* GetObjectiveNextStep(Language language, bool bCppPluginFound)
  {
    // the object needs an interactable to use and an objective for the mission to name
    switch (language)
    {
      case Language::CSharp:
        return "Build the C# project, then on an object with an Fps Interactable (Single Use off), an Fps Objective component and a Global Key add a Script component with Scripts/FpsStarter/FpsStarterObjective.cs, and add a Script objective naming the key to the mission.";
      case Language::AngelScript:
        return "On an object with an Fps Interactable (Single Use off), an Fps Objective component and a Global Key add a Script component with Scripts/FpsStarter/FpsStarterObjective, and add a Script objective naming the key to the mission.";
      case Language::VisualScript:
        return "On an object with an Fps Interactable (Single Use off), an Fps Objective component and a Global Key add a Script component with Scripts/FpsStarter/FpsStarterObjective, and add a Script objective naming the key to the mission.";
      case Language::Cpp:
        return bCppPluginFound ? "Build the project's C++ plugin, then on an object with an Fps Interactable, an Fps Objective component and a Global Key add the Fps Starter Objective component, and add a Script objective naming the key to the mission."
                               : "The project has no C++ plugin: the files are in CppSource/FpsStarter. Add them to a plugin, build it, then add the Fps Starter Objective component next to an Fps Objective component.";
    }

    return "";
  }

  const char* GetRulesNextStep(Language language, bool bCppPluginFound)
  {
    // the prefab is spawned by a Scripted Rules game mode
    switch (language)
    {
      case Language::CSharp:
        return "Build the C# project, then make a prefab with an Fps Rules component and a Script component with Scripts/FpsStarter/FpsStarterRules.cs, and name it as Rules Prefab in a Game Mode asset of class Fps Scripted Rules Mode.";
      case Language::AngelScript:
        return "Make a prefab with an Fps Rules component and a Script component with Scripts/FpsStarter/FpsStarterRules, and name it as Rules Prefab in a Game Mode asset of class Fps Scripted Rules Mode.";
      case Language::VisualScript:
        return "Make a prefab with an Fps Rules component and a Script component with Scripts/FpsStarter/FpsStarterRules, and name it as Rules Prefab in a Game Mode asset of class Fps Scripted Rules Mode.";
      case Language::Cpp:
        return bCppPluginFound ? "Build the project's C++ plugin, then make a prefab with an Fps Rules component and the Fps Starter Rules component, and name it as Rules Prefab in a Game Mode asset of class Fps Scripted Rules Mode."
                               : "The project has no C++ plugin: the files are in CppSource/FpsStarter. Add them to a plugin, build it, then put the Fps Starter Rules component on a Rules Prefab with an Fps Rules component.";
    }

    return "";
  }

  const char* GetEnemyNextStep(Language language, bool bCppPluginFound)
  {
    // the enemy object needs the AI blocks the brain commands, and no ready-made shooter brain
    switch (language)
    {
      case Language::CSharp:
        return "Build the C# project, then on an enemy with Fps Ai Senses, Mover, Gunner and Cover components (and no Fps Ai Shooter) add a Script component with Scripts/FpsStarter/FpsStarterEnemy.cs.";
      case Language::AngelScript:
        return "On an enemy with Fps Ai Senses, Mover, Gunner and Cover components (and no Fps Ai Shooter) add a Script component with Scripts/FpsStarter/FpsStarterEnemy.";
      case Language::VisualScript:
        return "On an enemy with Fps Ai Senses, Mover, Gunner and Cover components (and no Fps Ai Shooter) add a Script component with Scripts/FpsStarter/FpsStarterEnemy.";
      case Language::Cpp:
        return bCppPluginFound ? "Build the project's C++ plugin, then on an enemy with Fps Ai Senses, Mover, Gunner and Cover components (and no Fps Ai Shooter) add the Fps Starter Enemy component."
                               : "The project has no C++ plugin: the files are in CppSource/FpsStarter. Add them to a plugin, build it, then add the Fps Starter Enemy component to an enemy with the FPS AI blocks.";
    }

    return "";
  }

  /// The asset GUID of a copied asset document, read from its header (the copy keeps the starter's GUID).
  plString ReadDocumentGuid(plStringView sFile)
  {
    plStringBuilder sText;
    if (ReadText(sFile, sText).Failed())
      return {};

    const char* szId = sText.FindSubString("%DocumentID{u4{");
    if (szId == nullptr)
      return {};

    plStringBuilder sValues = plStringView(szId + plStringUtils::GetStringElementCount("%DocumentID{u4{"), sText.GetData() + sText.GetElementCount());
    plHybridArray<plStringView, 4> parts;
    sValues.Split(false, parts, ",", "}");
    if (parts.GetCount() < 2)
      return {};

    // the two halves are unsigned 64 bit numbers, beyond what plConversionUtils parses
    plUInt64 uiValues[2] = {};
    for (plUInt32 i = 0; i < 2; ++i)
    {
      const plStringBuilder sPart = parts[i];
      char* szEnd = nullptr;
      uiValues[i] = std::strtoull(sPart.GetData(), &szEnd, 10);
      if (szEnd == sPart.GetData() || *szEnd != '\0')
        return {};
    }
    const plUInt64 uiLow = uiValues[0];
    const plUInt64 uiHigh = uiValues[1];

    plStringBuilder sGuid;
    plConversionUtils::ToString(plUuid(uiLow, uiHigh), sGuid);
    return sGuid;
  }

  /// The starter reads the actions of the starter input map: the project uses it at startup unless it already names
  /// one. Returns what the user has to know about it, or nothing.
  plString UseStarterInputMap(plStringView sProjectDir)
  {
    plStringBuilder sStartup = sProjectDir;
    sStartup.AppendPath("RuntimeConfigs/Startup.ddl");

    plGameStartupConfig startup;
    startup.Load(sStartup);

    plStringBuilder sMap = sProjectDir;
    sMap.AppendPath(s_szInputMapTarget);
    const plString sGuid = ReadDocumentGuid(sMap);

    if (sGuid.IsEmpty() || startup.m_sInputActionMap == sGuid)
      return {};

    if (!startup.m_sInputActionMap.IsEmpty())
      return "The project starts with another Input Action Map: the controller reads the Gameplay actions of FpsStarter/FpsStarterInput, so select that map in the project's startup settings or add those actions to yours.";

    startup.m_sInputActionMap = sGuid;
    if (startup.Save(sStartup).Failed())
    {
      plLog::Error("Create FPS Player: RuntimeConfigs/Startup.ddl could not be written.");
      return "Select FpsStarter/FpsStarterInput as the Input Action Map in the project's startup settings: the controller reads its actions.";
    }

    plLog::Success("Create FPS Player: the project now starts with the Input Action Map FpsStarter/FpsStarterInput.");
    return "The project now starts with the Input Action Map FpsStarter/FpsStarterInput, whose actions the controller reads.";
  }
} // namespace FpsCreatePlayerDetail

/// Tools > Create FPS Player > <language>
class plFpsCreatePlayerAction : public plButtonAction
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsCreatePlayerAction, plButtonAction);

public:
  plFpsCreatePlayerAction(const plActionContext& context, const char* szName, plFpsCreatePlayer::Language language, plFpsCreatePlayer::Starter starter)
    : plButtonAction(context, szName, false, "")
    , m_Language(language)
    , m_Starter(starter)
  {
  }

  virtual void Execute(const plVariant& value) override
  {
    PL_IGNORE_UNUSED(value);

    if (!plToolsProject::IsProjectOpen())
      return;

    const plString sStarterDir = plFpsCreatePlayer::FindStarterDir();
    if (sStarterDir.IsEmpty())
    {
      plEditorUiServices::MessageBoxWarning("The FPS starters were not found: the plasma.fps package has no Samples/FpsStarter folder.");
      return;
    }

    const plFpsCreatePlayer::Result result = plFpsCreatePlayer::CopyStarter(m_Language, sStarterDir, plToolsProject::GetSingleton()->GetProjectDirectory(), m_Starter);
    plAssetCurator::GetSingleton()->CheckFileSystem();

    const char* szTitle = FpsCreatePlayerDetail::s_szStarterTitles[(int)m_Starter];

    if (result.m_bFailed)
    {
      plEditorUiServices::MessageBoxWarning(plFmt("{} could not write every file. See the log for which.", szTitle));
      return;
    }

    plStringBuilder sMessage;
    sMessage.SetFormat("{}: {} {} copied", szTitle, result.m_Copied.GetCount(), result.m_Copied.GetCount() == 1 ? "file" : "files");
    if (!result.m_Kept.IsEmpty())
      sMessage.AppendFormat(", {} already in the project and kept", result.m_Kept.GetCount());
    sMessage.Append(".\n\n", result.m_sNextStep);

    plEditorUiServices::MessageBoxInformation(plFmt("{}", sMessage));
  }

private:
  plFpsCreatePlayer::Language m_Language;
  plFpsCreatePlayer::Starter m_Starter;
};

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsCreatePlayerAction, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

plFpsCreatePlayer::Result plFpsCreatePlayer::CopyStarter(Language language, plStringView sStarterDir, plStringView sProjectDir, Starter starter)
{
  using namespace FpsCreatePlayerDetail;

  Result result;
  plString sCppPlugin;
  plString sPchInclude;
  const plDynamicArray<CopyItem> items = starter == Starter::Player ? GatherItems(language, sProjectDir, sCppPlugin, sPchInclude) : GatherScriptItems(s_szStarterNames[(int)starter], language, sProjectDir, sCppPlugin, sPchInclude);
  const char* szTitle = s_szStarterTitles[(int)starter];

  for (const CopyItem& item : items)
  {
    plStringBuilder sSource;
    sSource.SetPath(sStarterDir, item.m_sSource);
    plStringBuilder sTarget;
    sTarget.SetPath(sProjectDir, item.m_sTarget);

    if (!plOSFile::ExistsFile(sSource))
    {
      plLog::Error("{}: the starter file '{}' is missing from the package.", szTitle, sSource);
      result.m_bFailed = true;
      result.m_Missing.PushBack(item.m_sSource);
      continue;
    }

    // the copies are the project's: never overwrite what is there
    if (plOSFile::ExistsFile(sTarget))
    {
      plLog::Info("{}: '{}' is already in the project and was kept.", szTitle, item.m_sTarget);
      result.m_Kept.PushBack(item.m_sTarget);
      continue;
    }

    plResult res = PL_FAILURE;
    if (item.m_sSource.EndsWith(".cpp"))
    {
      // the C++ starter includes the project plugin's precompiled header first
      plStringBuilder sCode;
      if (ReadText(sSource, sCode).Succeeded())
      {
        if (!sPchInclude.IsEmpty())
          sCode.ReplaceFirst(s_szPchMarker, sPchInclude);

        res = WriteText(sTarget, sCode);
      }
    }
    else
    {
      plStringBuilder sDir = sTarget;
      sDir.PathParentDirectory();
      if (plOSFile::CreateDirectoryStructure(sDir).Succeeded())
        res = plOSFile::CopyFile(sSource, sTarget);
    }

    if (res.Failed())
    {
      plLog::Error("{}: '{}' could not be written.", szTitle, sTarget);
      result.m_bFailed = true;
      continue;
    }

    plLog::Success("{}: copied '{}'.", szTitle, item.m_sTarget);
    result.m_Copied.PushBack(item.m_sTarget);
  }

  const bool bCppPlugin = !sCppPlugin.IsEmpty();
  switch (starter)
  {
    case Starter::Player:
    {
      plStringBuilder sNextStep = GetNextStep(language, bCppPlugin);
      if (!result.m_bFailed)
      {
        const plString sInputMap = UseStarterInputMap(sProjectDir);
        if (!sInputMap.IsEmpty())
          sNextStep.Append("\n\n", sInputMap);
      }
      result.m_sNextStep = sNextStep;
      break;
    }
    case Starter::Enemy:
      result.m_sNextStep = GetEnemyNextStep(language, bCppPlugin);
      break;
    case Starter::Objective:
      result.m_sNextStep = GetObjectiveNextStep(language, bCppPlugin);
      break;
    case Starter::Rules:
      result.m_sNextStep = GetRulesNextStep(language, bCppPlugin);
      break;
  }

  return result;
}

plString plFpsCreatePlayer::FindStarterDir()
{
  // the plugin binary lives in <package>/Bin/<configuration>
  plStringBuilder sPluginFile, sCopiedFile;
  plPlugin::GetPluginPaths("plEditorPluginFps", sPluginFile, sCopiedFile, 0);

  plStringBuilder sDir = sPluginFile.GetFileDirectory();
  sDir.AppendPath("..", "..", "Samples", "FpsStarter");
  sDir.MakeCleanPath();
  if (plOSFile::ExistsDirectory(sDir))
    return sDir;

  // otherwise beside the package's Assets folder, which it mounts as ':plasma.fps'
  const plDataDirectoryInfo* pInfo = plFileSystem::FindDataDirectoryWithRoot("plasma.fps");
  if (pInfo == nullptr || pInfo->m_pDataDirType == nullptr)
    return {};

  sDir = pInfo->m_pDataDirType->GetRedirectedDataDirectoryPath();
  sDir.PathParentDirectory();
  sDir.AppendPath("Samples/FpsStarter");

  return plOSFile::ExistsDirectory(sDir) ? plString(sDir) : plString();
}

void plFpsCreatePlayer::RegisterActions()
{
  using namespace FpsCreatePlayerDetail;

  using Language = plFpsCreatePlayer::Language;

  using Starter = plFpsCreatePlayer::Starter;

  s_hMenu = PL_REGISTER_MENU("Fps.CreatePlayer.Menu");
  s_hLanguages[0] = PL_REGISTER_ACTION_2("Fps.CreatePlayer.CSharp", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::CSharp, Starter::Player);
  s_hLanguages[1] = PL_REGISTER_ACTION_2("Fps.CreatePlayer.Cpp", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::Cpp, Starter::Player);
  s_hLanguages[2] = PL_REGISTER_ACTION_2("Fps.CreatePlayer.AngelScript", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::AngelScript, Starter::Player);
  s_hLanguages[3] = PL_REGISTER_ACTION_2("Fps.CreatePlayer.VisualScript", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::VisualScript, Starter::Player);

  // Enemy, Objective, Rules: "Fps.Create<Kind>.Menu" with one action per language (the names must be literals: the
  // action factory can not capture)
  s_hStarterMenus[0] = PL_REGISTER_MENU("Fps.CreateEnemy.Menu");
  s_hStarterMenus[1] = PL_REGISTER_MENU("Fps.CreateObjective.Menu");
  s_hStarterMenus[2] = PL_REGISTER_MENU("Fps.CreateRules.Menu");

  s_hStarterLanguages[0][0] = PL_REGISTER_ACTION_2("Fps.CreateEnemy.CSharp", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::CSharp, Starter::Enemy);
  s_hStarterLanguages[0][1] = PL_REGISTER_ACTION_2("Fps.CreateEnemy.Cpp", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::Cpp, Starter::Enemy);
  s_hStarterLanguages[0][2] = PL_REGISTER_ACTION_2("Fps.CreateEnemy.AngelScript", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::AngelScript, Starter::Enemy);
  s_hStarterLanguages[0][3] = PL_REGISTER_ACTION_2("Fps.CreateEnemy.VisualScript", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::VisualScript, Starter::Enemy);

  s_hStarterLanguages[1][0] = PL_REGISTER_ACTION_2("Fps.CreateObjective.CSharp", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::CSharp, Starter::Objective);
  s_hStarterLanguages[1][1] = PL_REGISTER_ACTION_2("Fps.CreateObjective.Cpp", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::Cpp, Starter::Objective);
  s_hStarterLanguages[1][2] = PL_REGISTER_ACTION_2("Fps.CreateObjective.AngelScript", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::AngelScript, Starter::Objective);
  s_hStarterLanguages[1][3] = PL_REGISTER_ACTION_2("Fps.CreateObjective.VisualScript", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::VisualScript, Starter::Objective);

  s_hStarterLanguages[2][0] = PL_REGISTER_ACTION_2("Fps.CreateRules.CSharp", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::CSharp, Starter::Rules);
  s_hStarterLanguages[2][1] = PL_REGISTER_ACTION_2("Fps.CreateRules.Cpp", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::Cpp, Starter::Rules);
  s_hStarterLanguages[2][2] = PL_REGISTER_ACTION_2("Fps.CreateRules.AngelScript", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::AngelScript, Starter::Rules);
  s_hStarterLanguages[2][3] = PL_REGISTER_ACTION_2("Fps.CreateRules.VisualScript", plActionScope::Document, "FPS", "", plFpsCreatePlayerAction, Language::VisualScript, Starter::Rules);
}

void plFpsCreatePlayer::MapActions(plStringView sMapping)
{
  using namespace FpsCreatePlayerDetail;

  plActionMap* pMap = plActionMapManager::GetActionMap(sMapping);
  if (pMap == nullptr)
    return;

  pMap->MapAction(s_hMenu, s_szMenuPath, 5.0f);
  for (plUInt32 i = 0; i < PL_ARRAY_SIZE(s_hLanguages); ++i)
    pMap->MapAction(s_hLanguages[i], s_szSubMenuPath, 1.0f + i);

  for (plUInt32 s = 0; s < 3; ++s)
  {
    pMap->MapAction(s_hStarterMenus[s], s_szMenuPath, 5.5f + 0.1f * s);
    for (plUInt32 i = 0; i < 4; ++i)
      pMap->MapAction(s_hStarterLanguages[s][i], s_szStarterMenus[s], 1.0f + i);
  }
}

void plFpsCreatePlayer::UnmapActions(plStringView sMapping)
{
  using namespace FpsCreatePlayerDetail;

  plActionMap* pMap = plActionMapManager::GetActionMap(sMapping);
  if (pMap == nullptr)
    return;

  // the entries go before their actions, so the scene's menu bar never holds an entry without an action
  for (plUInt32 s = 0; s < 3; ++s)
  {
    for (plUInt32 i = 0; i < 4; ++i)
      pMap->UnmapAction(s_hStarterLanguages[s][i], s_szStarterMenus[s]).IgnoreResult();
    pMap->UnmapAction(s_hStarterMenus[s], s_szMenuPath).IgnoreResult();
  }

  for (plUInt32 i = 0; i < PL_ARRAY_SIZE(s_hLanguages); ++i)
    pMap->UnmapAction(s_hLanguages[i], s_szSubMenuPath).IgnoreResult();
  pMap->UnmapAction(s_hMenu, s_szMenuPath).IgnoreResult();
}

void plFpsCreatePlayer::UnregisterActions()
{
  using namespace FpsCreatePlayerDetail;

  for (plUInt32 s = 0; s < 3; ++s)
  {
    for (plUInt32 i = 0; i < 4; ++i)
      plActionManager::UnregisterAction(s_hStarterLanguages[s][i]);
    plActionManager::UnregisterAction(s_hStarterMenus[s]);
  }

  for (plUInt32 i = 0; i < PL_ARRAY_SIZE(s_hLanguages); ++i)
    plActionManager::UnregisterAction(s_hLanguages[i]);
  plActionManager::UnregisterAction(s_hMenu);
}
