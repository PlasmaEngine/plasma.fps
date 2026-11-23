#include <FpsPlugin/FpsPCH.h>

#include <AiPlugin/Tactical/TacticalWorldModule.h>
#include <Core/Interfaces/PhysicsWorldModule.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/GameMode/FpsGameMode.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <Foundation/Configuration/CVar.h>
#include <Foundation/Utilities/Stats.h>
#include <RendererCore/Debug/DebugRenderer.h>

extern plCVarBool cvar_FpsDebugStats;

plCVarBool cvar_FpsDebugAiPaths("Fps.Debug.AiPaths", false, plCVarFlags::None, "Draws the navmesh path, cover point and peek position of every FPS AI.");

namespace
{
  /// How long an AI fighting from cover keeps an enemy it lost sight of, before it hunts it.
  const plTime s_CoverMemory = plTime::MakeFromSeconds(6.0);

  /// The agent as the plasma.ai crowd sees it.
  constexpr float s_fAgentRadius = 0.3f;
  constexpr float s_fAgentSpeed = 4.0f;

  constexpr plUInt32 s_uiNoQuery = 0xFFFFFFFF;
} // namespace

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsAiShooterComponent, 6, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ACCESSOR_PROPERTY("EyeObject", DummyGetter, SetEyeObjectReference)->AddAttributes(new plGameObjectReferenceAttribute()),
    PL_MEMBER_PROPERTY("Profile", m_sProfile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsAiProfile", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("SightRange", m_fSightRange)->AddAttributes(new plDefaultValueAttribute(40.0f), new plClampValueAttribute(1.0f, 1000.0f)),
    PL_MEMBER_PROPERTY("FieldOfView", m_FieldOfView)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(140.0f))),
    PL_MEMBER_PROPERTY("AimError", m_fAimError)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 45.0f), new plSuffixAttribute(" deg")),
    PL_MEMBER_PROPERTY("AimLag", m_AimLag)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.3)), new plClampValueAttribute(plTime::MakeZero(), plTime::MakeFromSeconds(5.0))),
    PL_MEMBER_PROPERTY("ReactionTime", m_ReactionTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.5))),
    PL_MEMBER_PROPERTY("BurstMin", m_uiBurstMin)->AddAttributes(new plDefaultValueAttribute(3), new plClampValueAttribute(1, 100)),
    PL_MEMBER_PROPERTY("BurstMax", m_uiBurstMax)->AddAttributes(new plDefaultValueAttribute(6), new plClampValueAttribute(1, 100)),
    PL_MEMBER_PROPERTY("BurstPause", m_BurstPause)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.9))),
    PL_MEMBER_PROPERTY("PreferredDistance", m_fPreferredDistance)->AddAttributes(new plDefaultValueAttribute(12.0f), new plClampValueAttribute(0.0f, 500.0f)),
    PL_MEMBER_PROPERTY("TurnSpeed", m_TurnSpeed)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(220.0f))),
    PL_MEMBER_PROPERTY("VisibilityLayer", m_uiVisibilityLayer)->AddAttributes(new plDynamicEnumAttribute("PhysicsCollisionLayer")),
    PL_MEMBER_PROPERTY("TargetAllFactions", m_bTargetAllFactions)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("AvoidObstacles", m_bAvoidObstacles)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("UseCover", m_bUseCover)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("TacticalReloadThreshold", m_fTacticalReloadThreshold)->AddAttributes(new plDefaultValueAttribute(0.4f), new plClampValueAttribute(0.0f, 1.0f)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plSphereVisualizerAttribute("SightRange", plColorScheme::LightUI(plColorScheme::Red)),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsAiShooterComponent::plFpsAiShooterComponent() = default;
plFpsAiShooterComponent::~plFpsAiShooterComponent() = default;

void plFpsAiShooterComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  inout_stream.WriteGameObjectHandle(m_hEye);
  s << m_fSightRange;
  s << m_FieldOfView;
  s << m_fAimError;
  s << m_ReactionTime;
  s << m_uiBurstMin;
  s << m_uiBurstMax;
  s << m_BurstPause;
  s << m_fPreferredDistance;
  s << m_TurnSpeed;
  s << m_AimLag;
  s << m_sProfile;
  s << m_uiVisibilityLayer;
  s << m_bTargetAllFactions;
  s << m_bAvoidObstacles;
  s << m_fTacticalReloadThreshold;
  s << m_bUseCover;
}

void plFpsAiShooterComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  m_hEye = inout_stream.ReadGameObjectHandle();
  s >> m_fSightRange;
  s >> m_FieldOfView;
  s >> m_fAimError;
  s >> m_ReactionTime;
  s >> m_uiBurstMin;
  s >> m_uiBurstMax;
  s >> m_BurstPause;
  s >> m_fPreferredDistance;
  s >> m_TurnSpeed;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    s >> m_AimLag;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 3)
    s >> m_sProfile;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 4)
    s >> m_uiVisibilityLayer;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 5)
  {
    s >> m_bTargetAllFactions;
    s >> m_bAvoidObstacles;
    s >> m_fTacticalReloadThreshold;
  }

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 6)
    s >> m_bUseCover;
}

plVec3 plFpsAiShooterComponent::TrackAim(const plVec3& vAim, const plVec3& vTarget, float fLag, float fDelta)
{
  if (fLag <= 0.0f)
    return vTarget;

  // a first order follower sits fLag seconds behind a target moving at constant speed
  return plMath::Lerp(vAim, vTarget, plMath::Min(1.0f, fDelta / fLag));
}

void plFpsAiShooterComponent::SetEyeObjectReference(const char* szReference)
{
  auto resolver = GetWorld()->GetGameObjectReferenceResolver();

  if (!resolver.IsValid())
    return;

  m_hEye = resolver(szReference, GetHandle(), "EyeObject");
}

void plFpsAiShooterComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  // a profile replaces the tuning set here
  plFpsProfiles::LoadAndApply<plFpsAiProfileResource, plFpsAiProfile>(m_sProfile, this);

  // the difficulty on top: the one given before the start, else the running mode's
  m_OwnTuning = CaptureTuning();
  m_bOwnTuningCaptured = true;

  if (!m_bHasDifficulty)
  {
    if (const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    {
      if (const plFpsGameMode* pMode = pModule->GetActiveMode())
        ApplyDifficulty(pMode->GetDifficulty());
    }
  }

  if (m_bHasDifficulty)
    ApplyDifficultyNow();

  m_Random.Initialize(0xC0FFEEull + GetOwner()->GetHandle().GetInternalID().m_Data);

  if (!m_bSubscribed)
  {
    GetWorld()->GetOrCreateModule<plFpsWorldModule>()->m_Events.AddEventHandler(plMakeDelegate(&plFpsAiShooterComponent::OnGameEvent, this));
    m_bSubscribed = true;
  }

  if (plFpsWeaponComponent* pWeapon = plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(GetOwner()))
    pWeapon->SetShooter(GetOwner()->GetHandle());
}

void plFpsAiShooterComponent::OnDeactivated()
{
  m_Mover.Release(GetWorld());
  DropCover();
  UpdateEyeHeight(false, 1.0f);
  m_bHasThreat = false;

  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
  {
    if (m_bHasFiringSlot)
    {
      pModule->ReleaseFiringSlot(GetHandle());
      m_bHasFiringSlot = false;
    }
    if (m_bSubscribed)
    {
      pModule->m_Events.RemoveEventHandler(plMakeDelegate(&plFpsAiShooterComponent::OnGameEvent, this));
      m_bSubscribed = false;
    }
  }

  SUPER::OnDeactivated();
}

void plFpsAiShooterComponent::OnGameEvent(const plFpsGameEvent& e)
{
  // gunfire from others within earshot: look there
  if (e.m_Type != plFpsGameEvent::Type::WeaponFired || e.m_hObject == GetOwner()->GetHandle() || m_bSeeing)
    return;

  // allies' gunfire is not a threat
  const plGameObject* pShooter = nullptr;
  if (GetWorld()->TryGetObject(e.m_hObject, pShooter) && IsAlly(pShooter))
    return;

  if ((e.m_vPosition - GetOwner()->GetGlobalPosition()).GetLengthSquared() <= e.m_fValue * e.m_fValue)
  {
    m_vLastKnown = e.m_vPosition;
    m_bHasLastKnown = true;
  }
}

plFpsAiShooterComponent::Tuning plFpsAiShooterComponent::CaptureTuning() const
{
  Tuning t;
  t.m_fSightRange = m_fSightRange;
  t.m_FieldOfView = m_FieldOfView;
  t.m_fAimError = m_fAimError;
  t.m_AimLag = m_AimLag;
  t.m_ReactionTime = m_ReactionTime;
  t.m_uiBurstMin = m_uiBurstMin;
  t.m_uiBurstMax = m_uiBurstMax;
  t.m_BurstPause = m_BurstPause;
  t.m_fPreferredDistance = m_fPreferredDistance;
  t.m_TurnSpeed = m_TurnSpeed;
  return t;
}

void plFpsAiShooterComponent::RestoreTuning(const Tuning& t)
{
  m_fSightRange = t.m_fSightRange;
  m_FieldOfView = t.m_FieldOfView;
  m_fAimError = t.m_fAimError;
  m_AimLag = t.m_AimLag;
  m_ReactionTime = t.m_ReactionTime;
  m_uiBurstMin = t.m_uiBurstMin;
  m_uiBurstMax = t.m_uiBurstMax;
  m_BurstPause = t.m_BurstPause;
  m_fPreferredDistance = t.m_fPreferredDistance;
  m_TurnSpeed = t.m_TurnSpeed;
}

void plFpsAiShooterComponent::ApplyDifficulty(const plFpsDifficulty& difficulty)
{
  m_sDifficultyProfile = difficulty.m_sEnemyAiProfile;
  m_fDifficultyAimErrorScale = difficulty.m_fEnemyAimErrorScale;
  m_fDifficultyReactionScale = difficulty.m_fEnemyReactionScale;
  m_fDifficultyAimLagScale = difficulty.m_fEnemyAimLagScale;
  m_bHasDifficulty = true;

  // before the start the AI's own tuning is not known yet: it is applied then
  if (m_bOwnTuningCaptured)
    ApplyDifficultyNow();
}

void plFpsAiShooterComponent::ApplyDifficultyNow()
{
  // from the own tuning every time, so difficulties never stack
  RestoreTuning(m_OwnTuning);

  if (!m_sDifficultyProfile.IsEmpty())
    plFpsProfiles::LoadAndApply<plFpsAiProfileResource, plFpsAiProfile>(m_sDifficultyProfile, this);

  m_fAimError *= m_fDifficultyAimErrorScale;
  m_ReactionTime = m_ReactionTime * m_fDifficultyReactionScale;
  m_AimLag = m_AimLag * m_fDifficultyAimLagScale;
}

bool plFpsAiShooterComponent::IsAlly(const plGameObject* pOther) const
{
  if (pOther == nullptr || pOther == GetOwner())
    return true;

  const plUInt16 uiTeam = GetOwner()->GetTeamID();
  if (uiTeam != 0 && pOther->GetTeamID() == uiTeam)
    return true;

  if (const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
  {
    if (const plFpsGameMode* pMode = pModule->GetActiveMode())
    {
      // In team modes (TDM, Domination, etc.), team 0 is a real team.
      if (pMode->UsesTeams() && pOther->GetTeamID() == uiTeam)
        return true;
    }

    if (!pModule->CanDamage(pOther, GetOwner()))
      return true;
  }

  return false;
}

bool plFpsAiShooterComponent::HasClearRay(const plVec3& vEye, const plVec3& vPoint, const plGameObject* pTarget) const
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

bool plFpsAiShooterComponent::CanSee(const plGameObject* pTarget, plVec3& out_vAimPoint) const
{
  const plGameObject* pEye = nullptr;
  if (!GetWorld()->TryGetObject(m_hEye, pEye))
    pEye = GetOwner();

  const plVec3 vEye = pEye->GetGlobalPosition();

  // Adapt multi-point probe heights to crouched / sliding targets.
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

plVec2 plFpsAiShooterComponent::ComputeWhiskerAvoidance(const plVec2& vDesiredLocal, float fCenterClear, float fLeftClear, float fRightClear)
{
  plVec2 vOut = vDesiredLocal;
  const float fBlock = plMath::Clamp(1.0f - fCenterClear, 0.0f, 1.0f);
  if (fBlock > 0.05f && vOut.x > 0.0f)
  {
    // Slow down forward push as obstacle gets closer and steer toward the more open whisker.
    vOut.x *= plMath::Lerp(1.0f, -0.15f, fBlock);
    const float fSideBias = (fRightClear >= fLeftClear) ? 1.0f : -1.0f;
    vOut.y = plMath::Clamp(vOut.y + fSideBias * (0.65f + 0.35f * fBlock), -1.0f, 1.0f);
  }
  else
  {
    // Gentle lateral push away from close side walls.
    if (fLeftClear < 0.65f)
      vOut.y = plMath::Clamp(vOut.y + (0.65f - fLeftClear), -1.0f, 1.0f);
    if (fRightClear < 0.65f)
      vOut.y = plMath::Clamp(vOut.y - (0.65f - fRightClear), -1.0f, 1.0f);
  }
  return vOut;
}

void plFpsAiShooterComponent::ApplyWhiskerAvoidance(float& inout_fForward, float& inout_fRight) const
{
  if (!m_bAvoidObstacles || (plMath::Abs(inout_fForward) < 0.05f && plMath::Abs(inout_fRight) < 0.05f))
    return;

  const plPhysicsWorldModuleInterface* pPhysics = GetWorld()->GetModule<plPhysicsWorldModuleInterface>();
  if (pPhysics == nullptr)
    return;

  const plVec3 vOrigin = GetOwner()->GetGlobalPosition() + plVec3(0.0f, 0.0f, 0.85f);
  plVec3 vFwd = GetOwner()->GetGlobalDirForwards();
  vFwd.z = 0.0f;
  if (!vFwd.NormalizeIfNotZero(plVec3::MakeAxisX()).Succeeded())
    return;

  constexpr float fWhiskerRange = 1.8f;
  auto CastWhisker = [&](plAngle yawOffset) -> float
  {
    const plVec3 vDir = plQuat::MakeFromAxisAndAngle(plVec3::MakeAxisZ(), yawOffset) * vFwd;
    plPhysicsQueryParameters params(m_uiVisibilityLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
    params.m_bIgnoreInitialOverlap = true;
    plPhysicsCastResult hit;
    if (!pPhysics->Raycast(hit, vOrigin, vDir, fWhiskerRange, params))
      return 1.0f;
    const plGameObject* pObj = nullptr;
    if (GetWorld()->TryGetObject(hit.m_hShapeObject, pObj))
    {
      for (const plGameObject* p = pObj; p != nullptr; p = p->GetParent())
        if (p == GetOwner())
          return 1.0f;
    }
    return plMath::Clamp(hit.m_fDistance / fWhiskerRange, 0.0f, 1.0f);
  };

  const float fCenter = CastWhisker(plAngle());
  const float fLeft = CastWhisker(plAngle::MakeFromDegree(35.0f));
  const float fRight = CastWhisker(plAngle::MakeFromDegree(-35.0f));
  const plVec2 vSteered = ComputeWhiskerAvoidance(plVec2(inout_fForward, inout_fRight), fCenter, fLeft, fRight);
  inout_fForward = vSteered.x;
  inout_fRight = vSteered.y;
}

void plFpsAiShooterComponent::DropCover()
{
  if (plAiTacticalWorldModule* pTactical = GetWorld()->GetModule<plAiTacticalWorldModule>())
  {
    if (m_uiCoverQuery != s_uiNoQuery)
      pTactical->ReleaseQuery(m_uiCoverQuery);

    if (m_bHasCover)
      pTactical->ReleaseClaim(GetOwner()->GetHandle());
  }

  m_uiCoverQuery = s_uiNoQuery;
  m_bHasCover = false;
  m_bPeeking = false;
}

void plFpsAiShooterComponent::UpdateCover(plTime now, const plVec3& vPosition)
{
  plAiTacticalWorldModule* pTactical = m_bUseCover ? GetWorld()->GetOrCreateModule<plAiTacticalWorldModule>() : nullptr;
  if (pTactical == nullptr)
  {
    DropCover();
    return;
  }

  const plGameObjectHandle hSelf = GetOwner()->GetHandle();

  // a claim ends when it times out far from the point, or when the point's sector re-bakes
  plAiCoverPointHandle hClaimed;
  if (m_bHasCover && !pTactical->GetClaimedCover(hSelf, hClaimed))
  {
    m_bHasCover = false;
    m_bPeeking = false;
    m_NextCoverSearch = now;
  }

  if (m_uiCoverQuery != s_uiNoQuery)
  {
    plAiTacticalQueryResult result;
    if (!pTactical->TryGetResult(m_uiCoverQuery, result) || result.m_Status == plAiTacticalQueryResult::Status::Pending)
    {
      if (result.m_Status != plAiTacticalQueryResult::Status::Pending)
        m_uiCoverQuery = s_uiNoQuery;

      return;
    }

    if (result.m_Status == plAiTacticalQueryResult::Status::Ready && !result.m_TopN.IsEmpty())
    {
      // the held cover stays while it is still among the good ones, so the AI does not hop between equal points
      bool bKeep = false;
      for (const auto& candidate : result.m_TopN)
        bKeep |= m_bHasCover && candidate.m_CoverHandle == hClaimed;

      plAiCoverPoint point;
      const plAiCoverPointHandle hBest = result.m_TopN[0].m_CoverHandle;

      if (!bKeep && hBest.IsValid() && pTactical->ResolveCover(hBest, point) && pTactical->ClaimCover(hBest, hSelf, plTime::MakeFromSeconds(10.0)))
      {
        m_vCover = point.m_vPosition;
        m_bHighCover = point.m_Quality == plAiCoverQuality::High;
        m_bHasCover = true;
        m_bPeeking = false;
        m_NextPeek = now;
      }
    }
    else if (result.m_Status == plAiTacticalQueryResult::Status::AreaNotReady)
    {
      // the navmesh around is still building
      m_NextCoverSearch = now + plTime::MakeFromSeconds(0.5);
    }

    pTactical->ReleaseQuery(m_uiCoverQuery);
    m_uiCoverQuery = s_uiNoQuery;
    return;
  }

  if (now < m_NextCoverSearch || m_bPeeking)
    return;

  // searched again every few seconds: the enemy moves, and a better point may open up
  m_NextCoverSearch = now + plTime::MakeFromSeconds(m_Random.DoubleMinMax(4.0, 6.0));

  const float fRange = plMath::Clamp(m_fPreferredDistance, 6.0f, 16.0f);
  plAiTacticalQueryDesc desc = plAiTacticalQueryDesc::MakeFromPreset(plAiTacticalQueryPreset::TakeCoverFromTarget, vPosition, m_vThreat, true, 0.0f, fRange);
  desc.m_hClaimant = hSelf;

  // cover right next to the enemy is no cover, and too far away to hit it is no fight
  plAiTacticalScorerDesc& band = desc.m_Scorers.ExpandAndGetRef();
  band.m_Type = plAiTacticalScorerDesc::Type::DistanceBandToThreat;
  band.m_fParam0 = plMath::Max(4.0f, m_fPreferredDistance * 0.5f);
  band.m_fParam1 = m_fPreferredDistance * 1.5f + 4.0f;
  band.m_fWeight = 0.5f;

  m_uiCoverQuery = pTactical->SubmitQuery(desc);
}

void plFpsAiShooterComponent::UpdateEyeHeight(bool bCrouched, float fDelta)
{
  if (!bCrouched && m_fEyeDrop <= 0.001f)
    return;

  plGameObject* pEye = nullptr;
  if (!GetWorld()->TryGetObject(m_hEye, pEye) || pEye == GetOwner())
    return;

  if (!m_bEyeHeightCaptured)
  {
    m_fEyeHeight = pEye->GetLocalPosition().z;
    m_bEyeHeightCaptured = true;
  }

  // about as far as the capsule sinks when crouching
  m_fEyeDrop = plMath::Lerp(m_fEyeDrop, bCrouched ? 0.6f : 0.0f, plMath::Min(1.0f, fDelta * 8.0f));

  if (!bCrouched && m_fEyeDrop < 0.01f)
    m_fEyeDrop = 0.0f;

  plVec3 vLocal = pEye->GetLocalPosition();
  vLocal.z = m_fEyeHeight - m_fEyeDrop;
  pEye->SetLocalPosition(vLocal);
}

void plFpsAiShooterComponent::Update()
{
  plWorld* pWorld = GetWorld();
  const plTime now = pWorld->GetClock().GetAccumulatedTime();
  const float fDelta = (float)pWorld->GetClock().GetTimeDiff().GetSeconds();

  plFpsCharacterComponent* pCharacter = nullptr;
  GetOwner()->TryGetComponentOfBaseType(pCharacter);

  // the weapon found last frame, while it exists; a hierarchy search only when it does not
  plFpsWeaponComponent* pWeapon = nullptr;
  if (m_hCachedWeapon.IsInvalidated() || !pWorld->TryGetComponent(m_hCachedWeapon, pWeapon))
  {
    pWeapon = plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(GetOwner());
    m_hCachedWeapon = pWeapon ? pWeapon->GetHandle() : plComponentHandle();
  }

  const plFpsHealthComponent* pHealth = nullptr;
  GetOwner()->TryGetComponentOfBaseType(pHealth);

  plFpsWorldModule* pFpsModule = pWorld->GetOrCreateModule<plFpsWorldModule>();

  if (pHealth != nullptr && pHealth->IsDead())
  {
    if (m_bHasFiringSlot)
    {
      pFpsModule->ReleaseFiringSlot(GetHandle());
      m_bHasFiringSlot = false;
    }
    if (pWeapon)
      pWeapon->SetTriggerDown(false);
    if (pCharacter)
      pCharacter->SetMoveInput(0, 0);
    m_Mover.Release(pWorld);
    DropCover();
    return;
  }

  // Closest visible hostile actor: query all health components when faction targeting is enabled, plus players.
  const plGameObject* pTarget = nullptr;
  plVec3 vAimPoint = plVec3::MakeZero();
  float fBest = plMath::MaxValue<float>();

  auto ConsiderCandidate = [&](const plGameObject* pCandidate, const plFpsHealthComponent* pCandHealth)
  {
    if (pCandidate == nullptr || pCandidate == GetOwner() || (pCandHealth != nullptr && pCandHealth->IsDead()) || IsAlly(pCandidate))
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
    plFpsPlayerComponent* pPlayer = nullptr;
    if (pWorld->TryGetComponent(h, pPlayer))
      ConsiderCandidate(pPlayer->GetOwner(), pPlayer->GetHealth());
  }

  if (pTarget != nullptr && !m_bSeeing)
    m_SeenSince = now;

  m_bSeeing = pTarget != nullptr;
  m_hTarget = pTarget ? pTarget->GetHandle() : plGameObjectHandle();

  if (pTarget != nullptr)
  {
    m_vLastKnown = vAimPoint;
    m_bHasLastKnown = true;
    m_bFollowsModeGoal = false;

    m_vThreat = pTarget->GetGlobalPosition();
    m_LastSeen = now;
    m_bHasThreat = true;

    // the aim trails the target; a target seen anew is aimed at directly
    m_vTrackedAim = m_bHasTrackedAim ? TrackAim(m_vTrackedAim, vAimPoint, m_AimLag.AsFloatInSeconds(), fDelta) : vAimPoint;
    m_bHasTrackedAim = true;
  }
  else
  {
    m_bHasTrackedAim = false;

    // nothing seen or heard: a bot of the game mode takes its goal (a zone, the nearest enemy), every update so a
    // hunted enemy is followed while it moves
    if (!m_bHasLastKnown || m_bFollowsModeGoal)
    {
      const plFpsGameMode* pMode = pFpsModule->GetActiveMode();
      plVec3 vGoal;
      if (pMode != nullptr && pMode->GetAiGoal(GetOwner(), vGoal))
      {
        m_vLastKnown = vGoal;
        m_bHasLastKnown = true;
        m_bFollowsModeGoal = true;
      }
      else
      {
        m_bFollowsModeGoal = false;
      }
    }
  }

  // an enemy fought from cover stays the enemy for a while after it went out of sight
  const bool bFightsFromCover = m_bHasThreat && (m_bSeeing || (m_bHasCover && now - m_LastSeen < s_CoverMemory));

  if (!bFightsFromCover && (m_bHasCover || m_uiCoverQuery != s_uiNoQuery))
    DropCover();

  if (pCharacter != nullptr)
  {
    const plVec3 vPos = GetOwner()->GetGlobalPosition();

    plVec3 vFwd = GetOwner()->GetGlobalDirForwards();
    vFwd.z = 0.0f;
    vFwd.NormalizeIfNotZero(plVec3::MakeAxisX()).IgnoreResult();

    plVec3 vRight = GetOwner()->GetGlobalDirRight();
    vRight.z = 0.0f;
    vRight.NormalizeIfNotZero(plVec3::MakeAxisY()).IgnoreResult();

    plVec3 vMove = plVec3::MakeZero(); // where to walk, world space, length up to 1
    plVec3 vLookAt = plVec3::MakeZero();
    bool bLook = false;
    bool bCrouch = false;
    bool bWhiskers = false;

    // walks a navmesh path: a navigation provider bound by the game first, else plasma.ai; the rays only off the mesh
    auto MoveTo = [&](const plVec3& vGoal, float fArrive) -> plFpsAiMover::Result
    {
      plVec3 vDir;
      if ((vGoal - vPos).GetAsVec2().GetLength() > fArrive && pFpsModule->QueryAiNavigation(GetOwner(), vGoal, vDir) && !vDir.IsZero(0.01f))
      {
        vDir.z = 0.0f;
        vMove = vDir.GetNormalized();
        return plFpsAiMover::Result::Moving;
      }

      const plFpsAiMover::Result res = m_Mover.Update(pWorld, vPos, vFwd.GetAsVec2(), vGoal, fArrive, s_fAgentSpeed, s_fAgentRadius, vDir);
      vMove = vDir;
      bWhiskers = (res == plFpsAiMover::Result::NoPath);
      return res;
    };

    if (bFightsFromCover)
    {
      vLookAt = m_bSeeing ? m_vLastKnown : m_vThreat + plVec3(0.0f, 0.0f, 1.2f);
      bLook = true;
      UpdateCover(now, vPos);
    }

    if (bFightsFromCover && m_bHasCover)
    {
      const bool bAtCover = (m_vCover - vPos).GetAsVec2().GetLengthSquared() < plMath::Square(0.8f);
      const bool bReloading = pWeapon != nullptr && pWeapon->GetState() == plFpsWeaponState::Reloading;
      const bool bResting = m_uiBurstLeft == 0 && (now < m_NextBurst || bReloading);

      plVec3 vSpot = m_vCover;

      if (m_bHighCover)
      {
        // a wall: step out to fire a burst, back behind it to rest and reload
        if (m_bPeeking)
        {
          m_bPeekSawTarget |= m_bSeeing;

          if ((m_bPeekSawTarget && bResting) || now > m_PeekUntil)
          {
            m_bPeeking = false;
            m_NextPeek = now + m_BurstPause + plTime::MakeFromSeconds(m_Random.DoubleMinMax(0.3, 1.2));
          }
          else
          {
            vSpot = m_vPeek;
          }
        }
        else if (bAtCover && !m_bSeeing && !bReloading && now >= m_NextPeek)
        {
          plAiTacticalWorldModule* pTactical = pWorld->GetModule<plAiTacticalWorldModule>();
          if (pTactical != nullptr && pTactical->FindPeekPosition(GetOwner()->GetHandle(), m_vThreat, 2.5f, m_vPeek))
          {
            m_bPeeking = true;
            m_bPeekSawTarget = false;
            m_PeekUntil = now + plTime::MakeFromSeconds(3.0);
            vSpot = m_vPeek;
          }
          else
          {
            // no firing position from this cover: find another one
            DropCover();
            m_NextCoverSearch = now;
          }
        }
      }
      else
      {
        // a crate or low wall: duck while resting, stand up to fire over it
        bCrouch = bAtCover && bResting;
      }

      if (m_bHasCover && MoveTo(vSpot, 0.35f) == plFpsAiMover::Result::Arrived)
        vMove.SetZero();
    }
    else if (m_bSeeing)
    {
      // no cover: hold the preferred distance in the open and strafe
      const float fDist = (m_vLastKnown - vPos).GetAsVec2().GetLength();

      if (fDist > m_fPreferredDistance + 3.0f)
      {
        MoveTo(m_vThreat, m_fPreferredDistance);
      }
      else
      {
        if (fDist < m_fPreferredDistance - 3.0f)
        {
          plVec3 vAway = vPos - m_vThreat;
          vAway.z = 0.0f;
          vAway.NormalizeIfNotZero(-vFwd).IgnoreResult();
          MoveTo(vPos + vAway * 4.0f, 0.5f);
          vMove *= 0.6f;
        }
        else
        {
          m_Mover.Stand(pWorld, vPos, s_fAgentRadius);
        }

        if (now >= m_NextStrafeChange)
        {
          m_fStrafe = m_Random.Bool() ? 0.5f : -0.5f;
          m_NextStrafeChange = now + plTime::MakeFromSeconds(m_Random.DoubleMinMax(1.0, 2.5));
        }

        vMove += vRight * m_fStrafe;
        bWhiskers = true;
      }
    }
    else if (m_bHasLastKnown)
    {
      // a place heard or last seen, or the game mode's goal: walk the path there, looking where it leads
      const float fArrive = m_bFollowsModeGoal ? 1.5f : 1.2f;

      if (MoveTo(m_vLastKnown, fArrive) == plFpsAiMover::Result::Arrived)
      {
        // a mode goal is held (standing in a zone captures it); a place where a target was is given up on arrival
        if (!m_bFollowsModeGoal)
          m_bHasLastKnown = false;
      }

      vLookAt = vMove.IsZero(0.01f) ? m_vLastKnown : vPos + vMove;
      bLook = true;
    }
    else
    {
      m_Mover.Stand(pWorld, vPos, s_fAgentRadius);
    }

    // turn toward the target, or along the path
    if (bLook)
    {
      plVec3 vTo = vLookAt - vPos;
      vTo.z = 0.0f;

      if (!vTo.IsZero(0.01f))
      {
        vTo.Normalize();
        const float fAngle = plMath::ATan2(vFwd.x * vTo.y - vFwd.y * vTo.x, vFwd.Dot(vTo)).GetRadian();
        const float fMax = m_TurnSpeed.GetRadian() * fDelta;
        pCharacter->AddYaw(plAngle::MakeFromRadian(plMath::Clamp(fAngle, -fMax, fMax)));
      }
    }

    pCharacter->SetCrouch(bCrouch);
    UpdateEyeHeight(bCrouch, fDelta);

    float fForward = plMath::Clamp(vMove.Dot(vFwd), -1.0f, 1.0f);
    float fRight = plMath::Clamp(vMove.Dot(vRight), -1.0f, 1.0f);

    if (bWhiskers)
      ApplyWhiskerAvoidance(fForward, fRight);

    pCharacter->SetMoveInput(fForward, fRight);

    if (cvar_FpsDebugAiPaths)
    {
      m_Mover.DebugDraw(pWorld, m_bSeeing ? plColor::OrangeRed : plColor::LightSkyBlue);

      if (m_bHasCover)
        plDebugRenderer::DrawLineSphere(pWorld, plBoundingSphere::MakeFromCenterAndRadius(m_vCover + plVec3(0, 0, 0.3f), 0.3f), m_bHighCover ? plColor::LimeGreen : plColor::Yellow);

      if (m_bPeeking)
        plDebugRenderer::DrawLineSphere(pWorld, plBoundingSphere::MakeFromCenterAndRadius(m_vPeek + plVec3(0, 0, 0.3f), 0.2f), plColor::Magenta);
    }
  }

  if (pWeapon == nullptr)
    return;

  // aim: the eye looks at the target with a slowly wandering error
  plGameObject* pEye = nullptr;
  if (pTarget != nullptr && pWorld->TryGetObject(m_hEye, pEye))
  {
    // a new error goal four times a second, approached at the same speed at any frame rate
    if (now >= m_NextAimGoal)
    {
      m_vAimGoal.Set((float)m_Random.DoubleMinMax(-1, 1), (float)m_Random.DoubleMinMax(-1, 1));
      m_NextAimGoal = now + plTime::MakeFromSeconds(0.25);
    }

    const float fWander = 1.0f - plMath::Pow(0.05f, fDelta);
    m_vAimOffset = plMath::Lerp(m_vAimOffset, m_vAimGoal * m_fAimError, fWander);

    plVec3 vDir = (m_vTrackedAim - pEye->GetGlobalPosition()).GetNormalized();
    const plQuat qLook = plQuat::MakeShortestRotation(plVec3::MakeAxisX(), vDir);
    const plQuat qError = plQuat::MakeFromEulerAngles(plAngle(), plAngle::MakeFromDegree(m_vAimOffset.y), plAngle::MakeFromDegree(m_vAimOffset.x));
    pEye->SetGlobalRotation(qLook * qError);
  }

  // fire in bursts once the reaction time has passed (throttled by squad firing-slot budget)
  bool bTrigger = false;
  if (m_bSeeing && now - m_SeenSince >= m_ReactionTime)
  {
    if (m_uiBurstLeft == 0 && now >= m_NextBurst)
    {
      if (pFpsModule->TryAcquireFiringSlot(GetHandle()))
      {
        m_bHasFiringSlot = true;
        const plUInt32 uiMax = plMath::Max(m_uiBurstMin, m_uiBurstMax);
        m_uiBurstLeft = m_Random.UIntInRange(uiMax - m_uiBurstMin + 1) + m_uiBurstMin;
      }
    }

    if (m_uiBurstLeft > 0)
    {
      bTrigger = true;

      // count the burst down by the shots the weapon actually fired
      const plUInt32 uiFired = pWeapon->GetShotCounter() - m_uiLastShotCounter;
      m_uiBurstLeft -= plMath::Min(m_uiBurstLeft, uiFired);

      if (m_uiBurstLeft == 0)
      {
        bTrigger = false;
        m_NextBurst = now + m_BurstPause;
        if (m_bHasFiringSlot)
        {
          pFpsModule->ReleaseFiringSlot(GetHandle());
          m_bHasFiringSlot = false;
        }
      }
    }
  }
  else
  {
    m_uiBurstLeft = 0;
    if (m_bHasFiringSlot)
    {
      pFpsModule->ReleaseFiringSlot(GetHandle());
      m_bHasFiringSlot = false;
    }
  }

  // Tactical reload opportunistically during burst pauses or when line-of-sight breaks.
  if (!bTrigger && m_fTacticalReloadThreshold > 0.0f && pWeapon->GetState() == plFpsWeaponState::Ready)
  {
    if (const plFpsWeaponData* pWData = pWeapon->AcquireData())
    {
      if (pWData->m_uiMagazineSize > 0 && !pWData->m_sAmmoType.IsEmpty())
      {
        const float fFrac = (float)pWeapon->GetAmmoInMagazine() / (float)pWData->m_uiMagazineSize;
        if (fFrac <= m_fTacticalReloadThreshold && pWeapon->GetAmmoInMagazine() < pWData->m_uiMagazineSize)
          pWeapon->Reload();
      }
    }
  }

  m_uiLastShotCounter = pWeapon->GetShotCounter();
  pWeapon->SetTriggerDown(bTrigger);

  if (cvar_FpsDebugStats)
  {
    plStringBuilder sValue;
    sValue.SetFormat("sees {}, trigger {}, burst left {}, weapon state {}, magazine {}, shots {}, data '{}', simulating {}, on '{}'", m_bSeeing, bTrigger, m_uiBurstLeft, (int)pWeapon->GetState(), pWeapon->GetAmmoInMagazine(), pWeapon->GetShotCounter(), pWeapon->GetWeaponDataFile(), pWeapon->IsActiveAndSimulating(), pWeapon->GetOwner()->GetName());
    plStats::SetStat("Fps/AI/Latest", sValue.GetData());
  }
}
