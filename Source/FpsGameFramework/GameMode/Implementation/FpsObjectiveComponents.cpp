#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsGameFramework/Core/FpsGameWorldModule.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsGameFramework/GameMode/FpsObjectiveComponents.h>
#include <FpsPlugin/Core/FpsActorComponent.h>

// clang-format off
PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsCarryState, 1)
  PL_ENUM_CONSTANTS(plFpsCarryState::AtHome, plFpsCarryState::Carried, plFpsCarryState::Dropped)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_COMPONENT_TYPE(plFpsCaptureZoneComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("ZoneName", m_sZoneName)->AddAttributes(new plDefaultValueAttribute("A")),
    PL_MEMBER_PROPERTY("Radius", m_fRadius)->AddAttributes(new plDefaultValueAttribute(4.0f), new plClampValueAttribute(0.25f, 100.0f)),
    PL_MEMBER_PROPERTY("Height", m_fHeight)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.25f, 50.0f)),
    PL_MEMBER_PROPERTY("CaptureTime", m_fCaptureTime)->AddAttributes(new plDefaultValueAttribute(5.0f), new plClampValueAttribute(0.1f, 120.0f)),
    PL_MEMBER_PROPERTY("DecayRate", m_fDecayRate)->AddAttributes(new plDefaultValueAttribute(0.25f), new plClampValueAttribute(0.0f, 10.0f)),
    PL_MEMBER_PROPERTY("InitialTeam", m_uiInitialTeam)->AddAttributes(new plDefaultValueAttribute(plFpsCaptureZoneComponent::NeutralTeam)),
    PL_MEMBER_PROPERTY("ZoneActive", m_bActive)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("PointsPerSecond", m_fPointsPerSecond)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(GetOwnerTeam),
    PL_SCRIPT_FUNCTION_PROPERTY(GetCapturingTeam),
    PL_SCRIPT_FUNCTION_PROPERTY(GetCaptureProgress),
    PL_SCRIPT_FUNCTION_PROPERTY(IsContested),
    PL_SCRIPT_FUNCTION_PROPERTY(IsActiveZone),
    PL_SCRIPT_FUNCTION_PROPERTY(SetActiveZone, In, "Active"),
    PL_SCRIPT_FUNCTION_PROPERTY(ResetZone),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plCylinderVisualizerAttribute(plBasisAxis::PositiveZ, "Height", "Radius", plColorScheme::LightUI(plColorScheme::Cyan)),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsCarryObjectiveComponent, 1, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("ObjectiveName", m_sObjectiveName)->AddAttributes(new plDefaultValueAttribute("Flag")),
    PL_MEMBER_PROPERTY("OwnerTeam", m_uiOwnerTeam),
    PL_MEMBER_PROPERTY("PickupRadius", m_fPickupRadius)->AddAttributes(new plDefaultValueAttribute(1.5f), new plClampValueAttribute(0.25f, 20.0f)),
    PL_MEMBER_PROPERTY("CaptureRadius", m_fCaptureRadius)->AddAttributes(new plDefaultValueAttribute(2.5f), new plClampValueAttribute(0.25f, 20.0f)),
    PL_MEMBER_PROPERTY("AutoReturnTime", m_AutoReturnTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(15.0))),
    PL_MEMBER_PROPERTY("ReturnOnOwnerTouch", m_bReturnOnOwnerTouch)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("CarrierOffset", m_vCarrierOffset)->AddAttributes(new plDefaultValueAttribute(plVec3(0.0f, 0.0f, 1.8f))),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(Drop),
    PL_SCRIPT_FUNCTION_PROPERTY(ReturnHome),
    PL_SCRIPT_FUNCTION_PROPERTY(IsAtHome),
    PL_SCRIPT_FUNCTION_PROPERTY(IsCarried),
    PL_SCRIPT_FUNCTION_PROPERTY(IsDropped),
    PL_SCRIPT_FUNCTION_PROPERTY(GetCarrier),
    PL_SCRIPT_FUNCTION_PROPERTY(GetOwnerTeam),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plSphereVisualizerAttribute("PickupRadius", plColorScheme::LightUI(plColorScheme::Yellow)),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

namespace
{
  const plGameObject* GetRootObject(const plGameObject* pObj)
  {
    while (pObj != nullptr && pObj->GetParent() != nullptr)
      pObj = pObj->GetParent();
    return pObj;
  }
} // namespace

//////////////////////////////////////////////////////////////////////////
// plFpsCaptureZoneComponent

plFpsCaptureZoneComponent::plFpsCaptureZoneComponent() = default;
plFpsCaptureZoneComponent::~plFpsCaptureZoneComponent() = default;

void plFpsCaptureZoneComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_sZoneName;
  s << m_fRadius;
  s << m_fHeight;
  s << m_fCaptureTime;
  s << m_fDecayRate;
  s << m_uiInitialTeam;
  s << m_bActive;
  s << m_fPointsPerSecond;
}

void plFpsCaptureZoneComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_sZoneName;
  s >> m_fRadius;
  s >> m_fHeight;
  s >> m_fCaptureTime;
  s >> m_fDecayRate;
  s >> m_uiInitialTeam;
  s >> m_bActive;
  s >> m_fPointsPerSecond;
}

void plFpsCaptureZoneComponent::OnActivated()
{
  SUPER::OnActivated();
  GetWorld()->GetOrCreateModule<plFpsGameWorldModule>()->RegisterCaptureZone(this);
}

void plFpsCaptureZoneComponent::OnDeactivated()
{
  if (plFpsGameWorldModule* pModule = GetWorld()->GetModule<plFpsGameWorldModule>())
    pModule->UnregisterCaptureZone(this);

  SUPER::OnDeactivated();
}

void plFpsCaptureZoneComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();
  ResetZone();
}

void plFpsCaptureZoneComponent::SetActiveZone(bool bActive)
{
  m_bActive = bActive;
  if (!m_bActive)
    m_bContested = false;
}

void plFpsCaptureZoneComponent::ResetZone()
{
  m_uiOwnerTeam = m_uiInitialTeam;
  m_uiCapturingTeam = m_uiInitialTeam;
  m_fProgress = (m_uiInitialTeam == NeutralTeam) ? 0.0f : 1.0f;
  m_bContested = false;
}

bool plFpsCaptureZoneComponent::StepCapture(float fDeltaSeconds, plArrayPtr<const plUInt16> presentTeams)
{
  if (!m_bActive || fDeltaSeconds <= 0.0f)
    return false;

  const float fCaptureRate = 1.0f / plMath::Max(0.05f, m_fCaptureTime);
  const plUInt16 uiPrevOwner = m_uiOwnerTeam;

  plUInt16 uiTeamA = NeutralTeam;
  bool bMultipleTeams = false;
  for (plUInt16 uiTeam : presentTeams)
  {
    if (uiTeamA == NeutralTeam)
      uiTeamA = uiTeam;
    else if (uiTeam != uiTeamA)
    {
      bMultipleTeams = true;
      break;
    }
  }

  if (bMultipleTeams)
  {
    m_bContested = true;
    return false;
  }

  m_bContested = false;

  if (uiTeamA == NeutralTeam)
  {
    if (m_fDecayRate > 0.0f)
    {
      if (m_uiOwnerTeam != NeutralTeam)
      {
        m_fProgress = plMath::Min(1.0f, m_fProgress + m_fDecayRate * fDeltaSeconds);
      }
      else if (m_fProgress > 0.0f)
      {
        m_fProgress = plMath::Max(0.0f, m_fProgress - m_fDecayRate * fDeltaSeconds);
        if (m_fProgress <= 0.0f)
          m_uiCapturingTeam = NeutralTeam;
      }
    }
    return false;
  }

  // Exactly one team is inside the zone.
  if (m_uiOwnerTeam == uiTeamA)
  {
    m_uiCapturingTeam = uiTeamA;
    m_fProgress = plMath::Min(1.0f, m_fProgress + fCaptureRate * fDeltaSeconds);
    return false;
  }

  if (m_uiOwnerTeam != NeutralTeam)
  {
    // Neutralize opposing team's ownership first.
    m_fProgress -= fCaptureRate * fDeltaSeconds;
    if (m_fProgress <= 0.0f)
    {
      const float fOverflow = -m_fProgress;
      m_uiOwnerTeam = NeutralTeam;
      m_uiCapturingTeam = uiTeamA;
      m_fProgress = plMath::Clamp(fOverflow, 0.0f, 1.0f);
      if (m_fProgress >= 1.0f)
      {
        m_uiOwnerTeam = uiTeamA;
        m_fProgress = 1.0f;
      }
    }
  }
  else
  {
    // Zone is neutral.
    if (m_uiCapturingTeam != NeutralTeam && m_uiCapturingTeam != uiTeamA && m_fProgress > 0.0f)
    {
      m_fProgress -= fCaptureRate * fDeltaSeconds;
      if (m_fProgress <= 0.0f)
      {
        const float fOverflow = -m_fProgress;
        m_uiCapturingTeam = uiTeamA;
        m_fProgress = plMath::Clamp(fOverflow, 0.0f, 1.0f);
      }
    }
    else
    {
      m_uiCapturingTeam = uiTeamA;
      m_fProgress = plMath::Min(1.0f, m_fProgress + fCaptureRate * fDeltaSeconds);
    }

    if (m_fProgress >= 1.0f)
    {
      m_uiOwnerTeam = uiTeamA;
      m_fProgress = 1.0f;
    }
  }

  return m_uiOwnerTeam != uiPrevOwner;
}

void plFpsCaptureZoneComponent::Update()
{
  if (!m_bActive)
    return;

  plWorld* pWorld = GetWorld();
  plFpsWorldModule* pModule = pWorld->GetModule<plFpsWorldModule>();
  if (pModule == nullptr)
    return;

  const plVec3 vCenter = GetOwner()->GetGlobalPosition();
  const float fRadiusSq = m_fRadius * m_fRadius;
  const float fHalfHeight = m_fHeight * 0.5f;

  plHybridArray<plUInt16, 8> presentTeams;
  for (const plComponentHandle& h : pModule->GetHealthComponents())
  {
    const plFpsHealthComponent* pHealth = nullptr;
    if (!pWorld->TryGetComponent(h, pHealth) || pHealth->IsDead())
      continue;

    const plVec3 vPos = pHealth->GetOwner()->GetGlobalPosition();
    const float fDz = vPos.z - vCenter.z;
    if (fDz < -0.5f || fDz > m_fHeight + fHalfHeight)
      continue;

    const plVec2 vDeltaXY(vPos.x - vCenter.x, vPos.y - vCenter.y);
    if (vDeltaXY.GetLengthSquared() <= fRadiusSq)
    {
      const plGameObject* pRoot = GetRootObject(pHealth->GetOwner());
      presentTeams.PushBack(pRoot->GetTeamID());
    }
  }

  const float fDt = (float)pWorld->GetClock().GetTimeDiff().GetSeconds();
  const bool bWasContested = m_bContested;
  const bool bOwnerChanged = StepCapture(fDt, presentTeams);

  if (bOwnerChanged && m_uiOwnerTeam != NeutralTeam)
  {
    plFpsGameEvent e;
    e.m_Type = plFpsGameEvent::Type::ObjectiveCaptured;
    e.m_hObject = GetOwner()->GetHandle();
    e.m_fValue = (float)m_uiOwnerTeam;
    e.m_sText = m_sZoneName;
    e.m_vPosition = vCenter;
    pModule->RaiseEvent(e);
  }

  // scripts on the zone's object
  if (bOwnerChanged)
  {
    plMsgFpsZoneCaptured msg;
    msg.m_sZone = m_sZoneName;
    msg.m_uiTeam = m_uiOwnerTeam;
    GetOwner()->SendMessage(msg);
  }

  if (m_bContested != bWasContested)
  {
    plMsgFpsZoneContested msg;
    msg.m_sZone = m_sZoneName;
    msg.m_bContested = m_bContested;
    GetOwner()->SendMessage(msg);
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsCarryObjectiveComponent

plFpsCarryObjectiveComponent::plFpsCarryObjectiveComponent() = default;
plFpsCarryObjectiveComponent::~plFpsCarryObjectiveComponent() = default;

void plFpsCarryObjectiveComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_sObjectiveName;
  s << m_uiOwnerTeam;
  s << m_fPickupRadius;
  s << m_fCaptureRadius;
  s << m_AutoReturnTime;
  s << m_bReturnOnOwnerTouch;
  s << m_vCarrierOffset;
}

void plFpsCarryObjectiveComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_sObjectiveName;
  s >> m_uiOwnerTeam;
  s >> m_fPickupRadius;
  s >> m_fCaptureRadius;
  s >> m_AutoReturnTime;
  s >> m_bReturnOnOwnerTouch;
  s >> m_vCarrierOffset;
}

void plFpsCarryObjectiveComponent::OnActivated()
{
  SUPER::OnActivated();
  GetWorld()->GetOrCreateModule<plFpsGameWorldModule>()->RegisterCarryObjective(this);
}

void plFpsCarryObjectiveComponent::OnDeactivated()
{
  if (plFpsGameWorldModule* pModule = GetWorld()->GetModule<plFpsGameWorldModule>())
    pModule->UnregisterCarryObjective(this);

  SUPER::OnDeactivated();
}

void plFpsCarryObjectiveComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();
  m_HomeTransform = GetOwner()->GetGlobalTransform();
  m_bHomeRecorded = true;
  m_State = plFpsCarryState::AtHome;
  m_hCarrier.Invalidate();
}

void plFpsCarryObjectiveComponent::RaiseStateEvent()
{
  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
  {
    plFpsGameEvent e;
    e.m_Type = plFpsGameEvent::Type::ObjectiveStateChanged;
    e.m_hObject = GetOwner()->GetHandle();
    e.m_hInstigator = m_hCarrier;
    e.m_fValue = (float)m_State;
    e.m_sText = m_sObjectiveName;
    e.m_vPosition = GetOwner()->GetGlobalPosition();
    pModule->RaiseEvent(e);
  }

  // scripts on the objective's object
  plMsgFpsCarryStateChanged msg;
  msg.m_sObjective = m_sObjectiveName;
  msg.m_uiState = static_cast<plUInt8>(m_State);
  msg.m_hCarrier = m_hCarrier;
  GetOwner()->SendMessage(msg);
}

bool plFpsCarryObjectiveComponent::PickUp(plGameObject* pCarrier)
{
  if (pCarrier == nullptr || m_State == plFpsCarryState::Carried)
    return false;

  const plGameObject* pRoot = GetRootObject(pCarrier);
  if (m_uiOwnerTeam != NeutralTeam && pRoot->GetTeamID() == m_uiOwnerTeam)
    return false;

  if (!m_bHomeRecorded)
  {
    m_HomeTransform = GetOwner()->GetGlobalTransform();
    m_bHomeRecorded = true;
  }

  m_hCarrier = pRoot->GetHandle();
  m_State = plFpsCarryState::Carried;
  GetOwner()->SetGlobalPosition(pRoot->GetGlobalPosition() + m_vCarrierOffset);
  RaiseStateEvent();
  return true;
}

void plFpsCarryObjectiveComponent::Drop()
{
  if (m_State != plFpsCarryState::Carried)
    return;

  m_hCarrier.Invalidate();
  m_State = plFpsCarryState::Dropped;
  m_DroppedAt = GetWorld()->GetClock().GetAccumulatedTime();
  RaiseStateEvent();
}

void plFpsCarryObjectiveComponent::ReturnHome()
{
  if (m_State == plFpsCarryState::AtHome)
    return;

  m_hCarrier.Invalidate();
  m_State = plFpsCarryState::AtHome;
  if (m_bHomeRecorded)
    GetOwner()->SetGlobalTransform(m_HomeTransform);
  RaiseStateEvent();
}

void plFpsCarryObjectiveComponent::ScoreCapture(plUInt16 uiScoringTeam)
{
  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
  {
    plFpsGameEvent e;
    e.m_Type = plFpsGameEvent::Type::ObjectiveCaptured;
    e.m_hObject = GetOwner()->GetHandle();
    e.m_hInstigator = m_hCarrier;
    e.m_fValue = (float)uiScoringTeam;
    e.m_sText = m_sObjectiveName;
    e.m_vPosition = GetOwner()->GetGlobalPosition();
    pModule->RaiseEvent(e);
  }

  ReturnHome();
}

void plFpsCarryObjectiveComponent::Update()
{
  plWorld* pWorld = GetWorld();
  plFpsWorldModule* pModule = pWorld->GetModule<plFpsWorldModule>();
  if (pModule == nullptr)
    return;

  if (m_State == plFpsCarryState::Carried)
  {
    plGameObject* pCarrier = nullptr;
    if (!pWorld->TryGetObject(m_hCarrier, pCarrier))
    {
      Drop();
      return;
    }

    plFpsHealthComponent* pHealth = nullptr;
    if (pCarrier->TryGetComponentOfBaseType(pHealth) && pHealth->IsDead())
    {
      Drop();
      return;
    }

    GetOwner()->SetGlobalPosition(pCarrier->GetGlobalPosition() + m_vCarrierOffset);
    return;
  }

  if (m_State == plFpsCarryState::Dropped && m_AutoReturnTime.IsPositive())
  {
    if (pWorld->GetClock().GetAccumulatedTime() - m_DroppedAt >= m_AutoReturnTime)
    {
      ReturnHome();
      return;
    }
  }

  // Check nearby living players for pickup or owner return.
  const plVec3 vPos = GetOwner()->GetGlobalPosition();
  const float fPickupSq = m_fPickupRadius * m_fPickupRadius;

  for (const plComponentHandle& h : pModule->GetPlayers())
  {
    plFpsActorComponent* pPlayer = nullptr;
    if (!pWorld->TryGetComponent(h, pPlayer))
      continue;

    if (pPlayer->GetHealth() != nullptr && pPlayer->GetHealth()->IsDead())
      continue;

    plGameObject* pPlayerObj = pPlayer->GetOwner();
    if ((pPlayerObj->GetGlobalPosition() - vPos).GetLengthSquared() > fPickupSq)
      continue;

    const plUInt16 uiTeam = GetRootObject(pPlayerObj)->GetTeamID();
    if (m_uiOwnerTeam != NeutralTeam && uiTeam == m_uiOwnerTeam)
    {
      if (m_State == plFpsCarryState::Dropped && m_bReturnOnOwnerTouch)
      {
        ReturnHome();
        return;
      }
    }
    else
    {
      if (PickUp(pPlayerObj))
        return;
    }
  }
}
