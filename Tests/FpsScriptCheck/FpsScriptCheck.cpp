#include <AngelScript/include/angelscript.h>
#include <AngelScriptPlugin/Runtime/AsEngineSingleton.h>
#include <Foundation/Configuration/Startup.h>
#include <Foundation/IO/OSFile.h>
#include <Foundation/Logging/ConsoleWriter.h>
#include <Foundation/Logging/Log.h>
#include <FpsGameFramework/Hud/FpsHudComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>

#include <cstdio>

// Compiles the AngelScript starter controller against the engine's live AngelScript bindings, with the FPS building
// blocks registered, so a renamed or removed scriptable function breaks this check instead of a user's project.
//
// Usage: FpsScriptCheck <package root>

namespace
{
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

  bool CompileStarter(plStringView sPackageRoot, plStringView sRelativeFile, plStringView sClass)
  {
    plStringBuilder sFile = sPackageRoot;
    sFile.AppendPath(sRelativeFile);

    plStringBuilder sCode;
    if (ReadText(sFile, sCode).Failed())
    {
      std::printf("FAIL  %s: cannot read the script\n", sFile.GetData());
      return false;
    }

    plAngelScriptEngineSingleton* pEngine = plAngelScriptEngineSingleton::GetOrCreate();
    asIScriptModule* pModule = pEngine->CompileModule(sClass, sClass, sFile, sCode, nullptr, nullptr);

    std::printf("%s  %s compiles against the AngelScript bindings\n", pModule != nullptr ? "PASS" : "FAIL", sFile.GetData());
    return pModule != nullptr;
  }
} // namespace

int main(int argc, const char** argv)
{
  if (argc < 2)
  {
    std::printf("Usage: FpsScriptCheck <package root>\n");
    return 2;
  }

  plGlobalLog::AddLogWriter(plLogWriter::Console::LogMessageHandler);
  plStartup::StartupCoreSystems();

  // the FPS blocks and the game layer must be registered before the AngelScript engine binds the reflected types
  PL_IGNORE_UNUSED(plGetStaticRTTI<plFpsActorComponent>());
  PL_IGNORE_UNUSED(plGetStaticRTTI<plFpsHudComponent>());

  bool bOk = true;

  // the blocks and the game layer are bound: a type the bindings stopped at (an assert while registering) is missing
  for (const char* szType : {"plFpsActorComponent", "plFpsCharacterComponent", "plFpsViewFeedbackComponent", "plFpsEquipmentComponent",
         "plFpsInteractorComponent", "plFpsAimAssistComponent", "plFpsLeanAbilityComponent", "plFpsHudComponent", "plFpsMenuComponent",
         "plFpsAiShooterComponent", "plFpsAiSensesComponent", "plFpsAiMoverComponent", "plFpsAiGunnerComponent", "plFpsAiCoverComponent",
         "plFpsLevelComponent", "plFpsObjectiveComponent", "plFpsRulesComponent", "plFpsWaveSpawnerComponent", "plMsgFpsAiTargetSpotted",
         "plMsgFpsObjectiveFinished", "plMsgFpsMatchStarted", "plMsgFpsMatchEnded", "plMsgFpsWaveCleared", "plMsgFpsGameEvent"})
  {
    const bool bBound = plAngelScriptEngineSingleton::GetOrCreate()->GetEngine()->GetTypeInfoByName(szType) != nullptr;
    std::printf("%s  %s is bound to AngelScript\n", bBound ? "PASS" : "FAIL", szType);
    bOk &= bBound;
  }

  bOk &= CompileStarter(argv[1], "Samples/FpsStarter/AngelScript/FpsStarterPlayer.as", "FpsStarterPlayer");
  bOk &= CompileStarter(argv[1], "Samples/FpsStarter/AngelScript/FpsStarterEnemy.as", "FpsStarterEnemy");
  bOk &= CompileStarter(argv[1], "Samples/FpsStarter/AngelScript/FpsStarterObjective.as", "FpsStarterObjective");
  bOk &= CompileStarter(argv[1], "Samples/FpsStarter/AngelScript/FpsStarterRules.as", "FpsStarterRules");

  // scriptable FPS functions the bindings had to skip (an argument type scripts can not pass)
  plUInt32 uiSkipped = 0;
  for (const plString& sName : plAngelScriptEngineSingleton::GetOrCreate()->GetNotRegistered())
  {
    if (sName.FindSubString("Fps") != nullptr)
    {
      std::printf("FAIL  not bound to AngelScript: %s\n", sName.GetData());
      ++uiSkipped;
    }
  }
  bOk &= uiSkipped == 0;

  plStartup::ShutdownCoreSystems();
  return bOk ? 0 : 1;
}
