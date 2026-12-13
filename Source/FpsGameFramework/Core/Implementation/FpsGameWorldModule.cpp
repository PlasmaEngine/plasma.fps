#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <AiPlugin/UtilityAI/Perception/AiPerceptionWorldModule.h>
#include <Foundation/Configuration/Startup.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <Foundation/Utilities/Stats.h>
#include <FpsGameFramework/Core/FpsGameWorldModule.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/GameMode/FpsObjectiveComponents.h>
#include <FpsGameFramework/Menu/FpsMenuComponent.h>
#include <FpsPlugin/Core/FpsScriptedInput.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <GameEngine/GameState/GameState.h>
#include <GameUiPlugin/Components/UiCanvasComponent.h>

// clang-format off
PL_IMPLEMENT_WORLD_MODULE(plFpsGameWorldModule);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGameWorldModule, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_SUBSYSTEM_DECLARATION(Fps, GameWorldModule)

  BEGIN_SUBSYSTEM_DEPENDENCIES
    "Foundation",
    "Core"
  END_SUBSYSTEM_DEPENDENCIES

  ON_CORESYSTEMS_STARTUP
  {
    plFpsWorldModule::s_ModuleCreated.AddEventHandler(&plFpsGameWorldModule::OnFpsModuleCreated);
  }

  ON_CORESYSTEMS_SHUTDOWN
  {
    plFpsWorldModule::s_ModuleCreated.RemoveEventHandler(&plFpsGameWorldModule::OnFpsModuleCreated);
  }

PL_END_SUBSYSTEM_DECLARATION;
// clang-format on

namespace
{
  void AddHandle(plDynamicArray<plComponentHandle>& ref_handles, plComponentHandle hComponent)
  {
    if (!ref_handles.Contains(hComponent))
      ref_handles.PushBack(hComponent);
  }

  plGameState* GetActiveGameState()
  {
    plGameApplication* pApp = plGameApplication::GetGameApplicationInstance();
    return pApp != nullptr ? plDynamicCast<plGameState*>(pApp->GetActiveGameState()) : nullptr;
  }
} // namespace

plFpsGameWorldModule::plFpsGameWorldModule(plWorld* pWorld)
  : plWorldModule(pWorld)
{
}

plFpsGameWorldModule::~plFpsGameWorldModule()
{
  // a world destroyed without deactivating its level first still leaves the session
  plFpsGameSession::Get().LeaveLevel(GetWorld());
}

void plFpsGameWorldModule::OnFpsModuleCreated(plFpsWorldModule& ref_module)
{
  // the core module is still initializing and not yet in the world's module list, so it is handed over rather than
  // looked up
  ref_module.GetWorld()->GetOrCreateModule<plFpsGameWorldModule>()->Subscribe(ref_module);
}

void plFpsGameWorldModule::Subscribe(plFpsWorldModule& ref_module)
{
  if (m_bSubscribed)
    return;

  // the session keeps the players' records and passes every game event on to the level's scripts
  ref_module.m_Events.AddEventHandler(plMakeDelegate(&plFpsGameWorldModule::OnGameEvent, this));
  m_bSubscribed = true;
}

void plFpsGameWorldModule::Initialize()
{
  SUPER::Initialize();

  auto desc = PL_CREATE_MODULE_UPDATE_FUNCTION_DESC(plFpsGameWorldModule::Update, this);
  desc.m_Phase = UpdateFunctionDesc::Phase::PostTransform;
  desc.m_bOnlyUpdateWhenSimulating = true;
  RegisterUpdateFunction(desc);

  // created after the core module: subscribe now; created first: the core module's creation subscribes it
  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    Subscribe(*pModule);
}

void plFpsGameWorldModule::Deinitialize()
{
  if (m_bSubscribed)
  {
    if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
      pModule->m_Events.RemoveEventHandler(plMakeDelegate(&plFpsGameWorldModule::OnGameEvent, this));

    m_bSubscribed = false;
  }

  SUPER::Deinitialize();
}

plFpsGameMode* plFpsGameWorldModule::GetActiveMode() const
{
  return plFpsGameSession::Get().GetMode(GetWorld());
}

void plFpsGameWorldModule::RegisterCaptureZone(plFpsCaptureZoneComponent* pZone)
{
  AddHandle(m_CaptureZones, pZone->GetHandle());
}

void plFpsGameWorldModule::UnregisterCaptureZone(plFpsCaptureZoneComponent* pZone)
{
  m_CaptureZones.RemoveAndSwap(pZone->GetHandle());
}

void plFpsGameWorldModule::RegisterCarryObjective(plFpsCarryObjectiveComponent* pObjective)
{
  AddHandle(m_CarryObjectives, pObjective->GetHandle());
}

void plFpsGameWorldModule::UnregisterCarryObjective(plFpsCarryObjectiveComponent* pObjective)
{
  m_CarryObjectives.RemoveAndSwap(pObjective->GetHandle());
}

void plFpsGameWorldModule::OnGameEvent(const plFpsGameEvent& e)
{
  plFpsGameSession::Get().OnGameEvent(GetWorld(), e);

  ForwardToAiPerception(e);
}

void plFpsGameWorldModule::ForwardToAiPerception(const plFpsGameEvent& e)
{
  // plasma.ai agents and state machines hear gunfire and feel damage like the FPS AI blocks do
  if (e.m_Type != plFpsGameEvent::Type::WeaponFired && e.m_Type != plFpsGameEvent::Type::Damaged)
    return;

  plAiPerceptionWorldModule* pPerception = GetWorld()->GetModule<plAiPerceptionWorldModule>();
  if (pPerception == nullptr)
    return;

  plAiStimulus stimulus;

  const plGameObject* pSource = nullptr;

  if (e.m_Type == plFpsGameEvent::Type::WeaponFired)
  {
    // the shooter makes the noise, heard as far as the weapon is loud
    stimulus.m_Type = plAiStimulusType::Sound;
    stimulus.m_vGlobalPosition = e.m_vPosition;
    stimulus.m_fRadius = plMath::Max(e.m_fValue, 1.0f);
    stimulus.m_hSource = e.m_hObject;
    GetWorld()->TryGetObject(e.m_hObject, pSource);
  }
  else
  {
    // the one hit feels it; the attacker is the source
    const plGameObject* pVictim = nullptr;
    if (!GetWorld()->TryGetObject(e.m_hObject, pVictim))
      return;

    stimulus.m_Type = plAiStimulusType::Damage;
    stimulus.m_vGlobalPosition = pVictim->GetGlobalPosition();
    stimulus.m_fRadius = 2.0f;
    stimulus.m_hSource = e.m_hInstigator;
    GetWorld()->TryGetObject(e.m_hInstigator, pSource);

    if (pSource != nullptr)
    {
      stimulus.m_vEventPosition = pSource->GetGlobalPosition();
      stimulus.m_bHasEventPosition = true;
    }
  }

  if (pSource != nullptr)
    stimulus.m_sSourceTeam = plFpsAiTeamName(pSource->GetTeamID());

  pPerception->PostStimulus(stimulus);
}

void plFpsGameWorldModule::Update(const plWorldModule::UpdateContext& context)
{
  PL_IGNORE_UNUSED(context);

  plFpsGameSession::Get().UpdateWorld(GetWorld());

  HostPauseMenu();

  if (plFpsScriptedInput::PublishesStats())
    PublishDebugStats();
}

void plFpsGameWorldModule::HostPauseMenu()
{
  const plGameState* pState = GetActiveGameState();
  if (pState == nullptr || !pState->IsPaused())
    return;

  // the engine names the object it builds its pause document on "ScreenUi"
  plUiCanvasComponentManager* pCanvases = GetWorld()->GetComponentManager<plUiCanvasComponentManager>();
  if (pCanvases == nullptr)
    return;

  for (auto it = pCanvases->GetComponents(); it.IsValid(); ++it)
  {
    plGameObject* pOwner = it->GetOwner();
    if (pOwner->GetName() != "ScreenUi")
      continue;

    plFpsMenuComponent* pMenu = nullptr;
    if (pOwner->TryGetComponentOfBaseType(pMenu))
      continue;

    plFpsMenuComponent::CreateComponent(pOwner, pMenu);
    pMenu->SetHosted(true);
  }
}

void plFpsGameWorldModule::PublishDebugStats() const
{
  if (const plFpsGameMode* pMode = GetActiveMode())
  {
    plStats::SetStat("Fps/Mode/Name", pMode->m_sDisplayName.GetData());
    plStats::SetStat("Fps/Mode/Phase", (int)pMode->GetPhase());
    plStats::SetStat("Fps/Mode/EnemiesAlive", pMode->GetEnemiesAlive());
    plStats::SetStat("Fps/Mode/Objective", pMode->GetDisplayedObjectiveText());
  }
}
