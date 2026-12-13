#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/Interfaces/PhysicsWorldModule.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>

plHashedString plFpsAiTeamName(plUInt16 uiTeam)
{
  plStringBuilder sName;
  sName.SetFormat("Team{}", uiTeam);
  plHashedString sResult;
  sResult.Assign(sName);
  return sResult;
}

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsAiSensesComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ACCESSOR_PROPERTY("EyeObject", DummyGetter, SetEyeObjectReference)->AddAttributes(new plGameObjectReferenceAttribute()),
    PL_MEMBER_PROPERTY("SightRange", m_fSightRange)->AddAttributes(new plDefaultValueAttribute(40.0f), new plClampValueAttribute(1.0f, 1000.0f)),
    PL_MEMBER_PROPERTY("FieldOfView", m_FieldOfView)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(140.0f))),
    PL_MEMBER_PROPERTY("VisibilityLayer", m_uiVisibilityLayer)->AddAttributes(new plDynamicEnumAttribute("PhysicsCollisionLayer")),
    PL_MEMBER_PROPERTY("TargetAllFactions", m_bTargetAllFactions)->AddAttributes(new plDefaultValueAttribute(true)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(Alert, In, "Position"),
    PL_SCRIPT_FUNCTION_PROPERTY(ForgetTarget),
    PL_SCRIPT_FUNCTION_PROPERTY(ClearLastKnownPosition),
    PL_SCRIPT_FUNCTION_PROPERTY(GetTarget),
    PL_SCRIPT_FUNCTION_PROPERTY(CanSeeTarget),
    PL_SCRIPT_FUNCTION_PROPERTY(GetAimPoint),
    PL_SCRIPT_FUNCTION_PROPERTY(HasLastKnownPosition),
    PL_SCRIPT_FUNCTION_PROPERTY(GetLastKnownPosition),
    PL_SCRIPT_FUNCTION_PROPERTY(HasThreat),
    PL_SCRIPT_FUNCTION_PROPERTY(GetThreatPosition),
    PL_SCRIPT_FUNCTION_PROPERTY(GetTimeSinceSeen),
    PL_SCRIPT_FUNCTION_PROPERTY(GetTimeSeen),
    PL_SCRIPT_FUNCTION_PROPERTY(HasGameGoal),
    PL_SCRIPT_FUNCTION_PROPERTY(GetGameGoal),
    PL_SCRIPT_FUNCTION_PROPERTY(IsFriendly, In, "Other"),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS/AI"),
    new plSphereVisualizerAttribute("SightRange", plColorScheme::LightUI(plColorScheme::Red)),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsAiSensesComponent::plFpsAiSensesComponent() = default;
plFpsAiSensesComponent::~plFpsAiSensesComponent() = default;

void plFpsAiSensesComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  inout_stream.WriteGameObjectHandle(m_hEye);
  s << m_fSightRange;
  s << m_FieldOfView;
  s << m_uiVisibilityLayer;
  s << m_bTargetAllFactions;
}

void plFpsAiSensesComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  m_hEye = inout_stream.ReadGameObjectHandle();
  s >> m_fSightRange;
  s >> m_FieldOfView;
  s >> m_uiVisibilityLayer;
  s >> m_bTargetAllFactions;
}

void plFpsAiSensesComponent::SetEyeObjectReference(const char* szReference)
{
  auto resolver = GetWorld()->GetGameObjectReferenceResolver();

  if (!resolver.IsValid())
    return;

  m_hEye = resolver(szReference, GetHandle(), "EyeObject");
}

void plFpsAiSensesComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  if (!m_bSubscribed)
  {
    GetWorld()->GetOrCreateModule<plFpsWorldModule>()->m_Events.AddEventHandler(plMakeDelegate(&plFpsAiSensesComponent::OnGameEvent, this));
    m_bSubscribed = true;
  }
}

void plFpsAiSensesComponent::OnDeactivated()
{
  if (m_bSubscribed)
  {
    if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
      pModule->m_Events.RemoveEventHandler(plMakeDelegate(&plFpsAiSensesComponent::OnGameEvent, this));

    m_bSubscribed = false;
  }

  m_hTarget.Invalidate();
  m_bSeeing = false;

  SUPER::OnDeactivated();
}

void plFpsAiSensesComponent::Alert(const plVec3& vPosition)
{
  m_vLastKnown = vPosition;
  m_bHasLastKnown = true;

  plMsgFpsAiHeardNoise msg;
  msg.m_vPosition = vPosition;
  GetOwner()->SendMessage(msg);
}

void plFpsAiSensesComponent::ForgetTarget()
{
  m_hTarget.Invalidate();
  m_bSeeing = false;
  m_bHasLastKnown = false;
  m_bHasThreat = false;
}

void plFpsAiSensesComponent::ClearLastKnownPosition()
{
  m_bHasLastKnown = false;
}

float plFpsAiSensesComponent::GetTimeSinceSeen() const
{
  if (!m_bEverSeen)
    return 1.0e6f;

  return (GetWorld()->GetClock().GetAccumulatedTime() - m_LastSeen).AsFloatInSeconds();
}

float plFpsAiSensesComponent::GetTimeSeen() const
{
  if (!m_bSeeing)
    return 0.0f;

  return (GetWorld()->GetClock().GetAccumulatedTime() - m_SeenSince).AsFloatInSeconds();
}

bool plFpsAiSensesComponent::HasGameGoal() const
{
  plVec3 vGoal;
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  return pMode != nullptr && pMode->QueryAiGoal(GetOwner(), vGoal);
}

plVec3 plFpsAiSensesComponent::GetGameGoal() const
{
  plVec3 vGoal = GetOwner()->GetGlobalPosition();
  if (const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld()))
    pMode->QueryAiGoal(GetOwner(), vGoal);

  return vGoal;
}

bool plFpsAiSensesComponent::IsFriendly(plGameObjectHandle hOther) const
{
  const plGameObject* pOther = nullptr;
  return !GetWorld()->TryGetObject(hOther, pOther) || IsFriendlyTo(pOther);
}

bool plFpsAiSensesComponent::AreFriends(const plGameObject* pSelf, const plGameObject* pOther)
{
  if (pOther == nullptr || pOther == pSelf)
    return true;

  const plUInt16 uiTeam = pSelf->GetTeamID();
  if (uiTeam != 0 && pOther->GetTeamID() == uiTeam)
    return true;

  if (const plFpsWorldModule* pModule = pSelf->GetWorld()->GetModule<plFpsWorldModule>())
  {
    if (const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(pSelf->GetWorld()))
    {
      // in team modes (TDM, Domination ...) team 0 is a real team
      if (pMode->UsesTeams() && pOther->GetTeamID() == uiTeam)
        return true;
    }

    if (!pModule->CanDamage(pOther, pSelf))
      return true;
  }

  return false;
}

void plFpsAiSensesComponent::OnGameEvent(const plFpsGameEvent& e)
{
  // gunfire from others within earshot: a place to look; not while an enemy is in sight
  if (e.m_Type != plFpsGameEvent::Type::WeaponFired || e.m_hObject == GetOwner()->GetHandle() || m_bSeeing || !IsActiveAndSimulating())
    return;

  // allies' gunfire is not a threat
  const plGameObject* pShooter = nullptr;
  if (GetWorld()->TryGetObject(e.m_hObject, pShooter) && IsFriendlyTo(pShooter))
    return;

  if ((e.m_vPosition - GetOwner()->GetGlobalPosition()).GetLengthSquared() > e.m_fValue * e.m_fValue)
    return;

  m_vLastKnown = e.m_vPosition;
  m_bHasLastKnown = true;

  plMsgFpsAiHeardNoise msg;
  msg.m_vPosition = e.m_vPosition;
  msg.m_hSource = e.m_hObject;
  GetOwner()->SendMessage(msg);
}

bool plFpsAiSensesComponent::HasClearRay(const plVec3& vEye, const plVec3& vPoint, const plGameObject* pTarget) const
{
  plVec3 vTo = vPoint - vEye;
  const float fDist = vTo.GetLengthAndNormalize();
  if (fDist > m_fSightRange)
    return false;

  const plVec3 vFwd = GetOwner()->GetGlobalDirForwards();
  if (vFwd.Dot(vTo) < plMath::Cos(m_FieldOfView * 0.5f) && fDist > 3.0f)
    return false;

  const plPhysicsWorldModuleInterface* pPhysics = GetWorld()->GetModule<plPhysicsWorldModuleInterface>();
  if (pPhysics == nullptr)
    return true;

  plPhysicsQueryParameters params(m_uiVisibilityLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
  params.m_bIgnoreInitialOverlap = true;

  plPhysicsCastResultArray hits;
  if (!pPhysics->RaycastAll(hits, vEye, vTo, plMath::Max(0.05f, fDist - 0.3f), params))
    return true;

  for (const plPhysicsCastResult& hit : hits.m_Results)
  {
    const plGameObject* pObject = nullptr;
    if (!GetWorld()->TryGetObject(hit.m_hShapeObject, pObject) && !GetWorld()->TryGetObject(hit.m_hActorObject, pObject))
      return false;

    bool bOwnOrTarget = false;
    for (const plGameObject* p = pObject; p != nullptr; p = p->GetParent())
      bOwnOrTarget |= (p == GetOwner() || p == pTarget);

    if (!bOwnOrTarget)
      return false;
  }

  return true;
}

bool plFpsAiSensesComponent::CanSee(const plGameObject* pTarget, plVec3& out_vAimPoint) const
{
  const plGameObject* pEye = nullptr;
  if (!GetWorld()->TryGetObject(m_hEye, pEye))
    pEye = GetOwner();

  const plVec3 vEye = pEye->GetGlobalPosition();

  // a crouched or sliding target is lower
  bool bLowStance = false;
  const plFpsCharacterComponent* pTargetChar = nullptr;
  if (pTarget->TryGetComponentOfBaseType(pTargetChar))
  {
    const auto st = pTargetChar->GetMovementState();
    bLowStance = (st == plFpsMovementState::Crouch || st == plFpsMovementState::Slide);
  }

  const plVec3 vBase = pTarget->GetGlobalPosition();
  const plVec3 vChest = vBase + plVec3(0.0f, 0.0f, bLowStance ? 0.65f : 1.2f);
  if (HasClearRay(vEye, vChest, pTarget))
  {
    out_vAimPoint = vChest;
    return true;
  }

  const plVec3 vHead = vBase + plVec3(0.0f, 0.0f, bLowStance ? 1.05f : 1.65f);
  if (HasClearRay(vEye, vHead, pTarget))
  {
    out_vAimPoint = vHead;
    return true;
  }

  return false;
}

void plFpsAiSensesComponent::Sense()
{
  plWorld* pWorld = GetWorld();
  const plTime now = pWorld->GetClock().GetAccumulatedTime();
  plFpsWorldModule* pFpsModule = pWorld->GetOrCreateModule<plFpsWorldModule>();

  const plGameObjectHandle hPrevious = m_hTarget;
  const bool bWasSeeing = m_bSeeing;

  // a dead AI sees nothing
  const plFpsHealthComponent* pOwnHealth = nullptr;
  const bool bDead = GetOwner()->TryGetComponentOfBaseType(pOwnHealth) && pOwnHealth->IsDead();

  // the closest visible hostile actor
  const plGameObject* pTarget = nullptr;
  plVec3 vAimPoint = plVec3::MakeZero();
  float fBest = plMath::MaxValue<float>();

  auto ConsiderCandidate = [&](const plGameObject* pCandidate, const plFpsHealthComponent* pCandHealth)
  {
    if (pCandidate == nullptr || pCandidate == GetOwner() || (pCandHealth != nullptr && pCandHealth->IsDead()) || IsFriendlyTo(pCandidate))
      return;

    plVec3 vPoint;
    if (!CanSee(pCandidate, vPoint))
      return;

    const float fDist = (vPoint - GetOwner()->GetGlobalPosition()).GetLengthSquared();
    if (fDist < fBest)
    {
      fBest = fDist;
      pTarget = pCandidate;
      vAimPoint = vPoint;
    }
  };

  if (!bDead)
  {
    if (m_bTargetAllFactions)
    {
      for (const plComponentHandle& h : pFpsModule->GetHealthComponents())
      {
        const plFpsHealthComponent* pOtherHealth = nullptr;
        if (pWorld->TryGetComponent(h, pOtherHealth))
          ConsiderCandidate(pOtherHealth->GetOwner(), pOtherHealth);
      }
    }

    for (const plComponentHandle& h : pFpsModule->GetPlayers())
    {
      plFpsActorComponent* pPlayer = nullptr;
      if (pWorld->TryGetComponent(h, pPlayer))
        ConsiderCandidate(pPlayer->GetOwner(), pPlayer->GetHealth());
    }
  }

  m_bSeeing = pTarget != nullptr;
  m_hTarget = pTarget ? pTarget->GetHandle() : plGameObjectHandle();

  if (m_bSeeing)
  {
    if (!bWasSeeing || hPrevious != m_hTarget)
      m_SeenSince = now;

    m_vAimPoint = vAimPoint;
    m_vLastKnown = vAimPoint;
    m_bHasLastKnown = true;
    m_vThreat = pTarget->GetGlobalPosition();
    m_bHasThreat = true;
    m_LastSeen = now;
    m_bEverSeen = true;
  }

  if (bWasSeeing && (!m_bSeeing || hPrevious != m_hTarget))
  {
    plMsgFpsAiTargetLost msg;
    msg.m_hTarget = hPrevious;
    msg.m_vLastKnownPosition = m_vLastKnown;
    GetOwner()->SendMessage(msg);
  }

  if (m_bSeeing && (!bWasSeeing || hPrevious != m_hTarget))
  {
    plMsgFpsAiTargetSpotted msg;
    msg.m_hTarget = m_hTarget;
    GetOwner()->SendMessage(msg);
  }
}

void plFpsAiSensesComponent::Update()
{
  if (!m_bDrivenByBrain)
    Sense();
}
