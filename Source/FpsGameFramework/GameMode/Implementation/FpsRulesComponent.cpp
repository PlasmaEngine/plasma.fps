#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/GameMode/FpsRulesComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsRulesComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(SetFriendlyFire, In, "On"),
    PL_SCRIPT_FUNCTION_PROPERTY(ClearFriendlyFire),
    PL_SCRIPT_FUNCTION_PROPERTY(SetDamageEnabled, In, "Enabled"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetAiGoal, In, "Team", In, "Position"),
    PL_SCRIPT_FUNCTION_PROPERTY(ClearAiGoal, In, "Team"),
    PL_SCRIPT_FUNCTION_PROPERTY(IsDamageEnabled),
    PL_SCRIPT_FUNCTION_PROPERTY(AddScore, In, "Object", In, "Points"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetScore, In, "Object"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetTimeLeft),
    PL_SCRIPT_FUNCTION_PROPERTY(SetTimeLimit, In, "Seconds"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetObjectiveText, In, "Text"),
    PL_SCRIPT_FUNCTION_PROPERTY(RespawnPlayer, In, "Player"),
    PL_SCRIPT_FUNCTION_PROPERTY(EndMatch, In, "Winner", In, "Reason"),
    PL_SCRIPT_FUNCTION_PROPERTY(IsMatchRunning),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsRulesComponent::plFpsRulesComponent() = default;
plFpsRulesComponent::~plFpsRulesComponent() = default;

void plFpsRulesComponent::SetFriendlyFire(bool bOn)
{
  m_iFriendlyFire = bOn ? 1 : 0;
}

void plFpsRulesComponent::ClearFriendlyFire()
{
  m_iFriendlyFire = -1;
}

void plFpsRulesComponent::SetDamageEnabled(bool bEnabled)
{
  m_bDamageEnabled = bEnabled;
}

void plFpsRulesComponent::SetAiGoal(plUInt16 uiTeam, const plVec3& vPosition)
{
  m_AiGoals[uiTeam] = vPosition;
}

void plFpsRulesComponent::ClearAiGoal(plUInt16 uiTeam)
{
  m_AiGoals.Remove(uiTeam);
}

namespace
{
  plFpsMatchMode* GetMatch(const plWorld* pWorld)
  {
    return plDynamicCast<plFpsMatchMode*>(plFpsGameSession::Get().GetMode(pWorld));
  }
} // namespace

void plFpsRulesComponent::AddScore(plGameObjectHandle hObject, plInt32 iPoints)
{
  plGameObject* pObject = nullptr;
  if (plFpsMatchMode* pMatch = GetMatch(GetWorld()); pMatch != nullptr && GetWorld()->TryGetObject(hObject, pObject))
    pMatch->AddScore(pObject, iPoints);
}

plInt32 plFpsRulesComponent::GetScore(plGameObjectHandle hObject) const
{
  const plGameObject* pObject = nullptr;
  if (!GetWorld()->TryGetObject(hObject, pObject))
    return 0;

  const plFpsActorComponent* pActor = plFpsActorComponent::FindActor(pObject);
  return pActor ? pActor->GetScore() : 0;
}

double plFpsRulesComponent::GetTimeLeft() const
{
  const plFpsMatchMode* pMatch = GetMatch(GetWorld());
  return pMatch ? pMatch->GetTimeLeft().GetSeconds() : -1.0;
}

void plFpsRulesComponent::SetTimeLimit(double fSeconds)
{
  if (plFpsMatchMode* pMatch = GetMatch(GetWorld()))
    pMatch->SetTimeLimit(plTime::MakeFromSeconds(plMath::Max(0.0, fSeconds)));
}

void plFpsRulesComponent::SetObjectiveText(plStringView sText)
{
  if (plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld()))
    pMode->SetObjectiveTextOverride(sText);
}

bool plFpsRulesComponent::RespawnPlayer(plGameObjectHandle hPlayer)
{
  plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  plGameObject* pObject = nullptr;
  if (pMode == nullptr || !GetWorld()->TryGetObject(hPlayer, pObject))
    return false;

  plFpsActorComponent* pPlayer = plFpsActorComponent::FindPlayerActor(pObject);
  if (pPlayer == nullptr)
    return false;

  pMode->RespawnPlayer(pPlayer);
  return true;
}

bool plFpsRulesComponent::EndMatch(plGameObjectHandle hWinner, plStringView sReason)
{
  plFpsMatchMode* pMatch = GetMatch(GetWorld());
  if (pMatch == nullptr || pMatch->IsMatchOver())
    return false;

  pMatch->EndMatch(hWinner, sReason);
  return true;
}

bool plFpsRulesComponent::IsMatchRunning() const
{
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  return pMode != nullptr && pMode->GetPhase() == plFpsMatchPhase::InProgress;
}

bool plFpsRulesComponent::GetFriendlyFire(bool& out_bOn) const
{
  if (m_iFriendlyFire < 0)
    return false;

  out_bOn = m_iFriendlyFire > 0;
  return true;
}

bool plFpsRulesComponent::GetAiGoal(plUInt16 uiTeam, plVec3& out_vPosition) const
{
  return m_AiGoals.TryGetValue(uiTeam, out_vPosition);
}

const plFpsRulesComponent* plFpsRulesComponent::FindInWorld(const plWorld* pWorld)
{
  if (pWorld == nullptr)
    return nullptr;

  const plFpsRulesComponentManager* pManager = pWorld->GetComponentManager<plFpsRulesComponentManager>();
  if (pManager == nullptr)
    return nullptr;

  for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
  {
    if (it->IsActiveAndInitialized())
      return it;
  }

  return nullptr;
}

void plFpsRulesComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  // spawned into a running match (the Scripted Rules mode's Rules Prefab): it missed the start
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  if (pMode != nullptr && pMode->GetPhase() == plFpsMatchPhase::InProgress)
    PostMatchStarted(pMode->m_sDisplayName);
}

void plFpsRulesComponent::PostMatchStarted(plStringView sMode)
{
  if (m_bMatchStartedPosted)
    return;

  m_bMatchStartedPosted = true;

  // posted, not sent: scripts that start this frame get it too
  plMsgFpsMatchStarted msg;
  msg.m_sMode = sMode;
  GetOwner()->PostMessage(msg, plTime::MakeZero());
}

void plFpsRulesComponent::RaiseMatchStarted(plWorld* pWorld, plStringView sMode)
{
  if (pWorld == nullptr)
    return;

  if (plFpsRulesComponentManager* pManager = pWorld->GetComponentManager<plFpsRulesComponentManager>())
  {
    for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
    {
      // one that has not started posts it when it does
      if (it->IsActiveAndInitialized() && it->IsSimulationStarted())
        it->PostMatchStarted(sMode);
    }
  }
}

void plFpsRulesComponent::RaiseMatchEnded(plWorld* pWorld, bool bPlayersWon, plStringView sReason)
{
  if (pWorld == nullptr)
    return;

  // a mode that starts again in this level (SetMode) starts a new match
  if (plFpsRulesComponentManager* pManager = pWorld->GetComponentManager<plFpsRulesComponentManager>())
  {
    for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
      it->m_bMatchStartedPosted = false;
  }

  plMsgFpsMatchEnded msg;
  msg.m_bPlayersWon = bPlayersWon;
  msg.m_sReason = sReason;
  SendToAll(pWorld, msg);
}

void plFpsRulesComponent::SendToAll(plWorld* pWorld, plMessage& ref_msg, plGameObjectHandle hSkip)
{
  if (pWorld == nullptr)
    return;

  plFpsRulesComponentManager* pManager = pWorld->GetComponentManager<plFpsRulesComponentManager>();
  if (pManager == nullptr)
    return;

  // the objects first: a handler may add or remove rules components
  plHybridArray<plGameObjectHandle, 4> objects;
  for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
  {
    const plGameObjectHandle hObject = it->GetOwner()->GetHandle();
    if (it->IsActiveAndInitialized() && hObject != hSkip && !objects.Contains(hObject))
      objects.PushBack(hObject);
  }

  for (const plGameObjectHandle& hObject : objects)
  {
    plGameObject* pObject = nullptr;
    if (pWorld->TryGetObject(hObject, pObject))
      pObject->SendMessage(ref_msg);
  }
}
