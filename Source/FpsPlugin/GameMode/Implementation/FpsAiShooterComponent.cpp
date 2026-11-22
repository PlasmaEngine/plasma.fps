#include <FpsPlugin/FpsPCH.h>

#include <Core/Interfaces/PhysicsWorldModule.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <Foundation/Configuration/CVar.h>
#include <Foundation/Utilities/Stats.h>

extern plCVarBool cvar_FpsDebugStats;

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsAiShooterComponent, 3, plComponentMode::Dynamic)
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
  if (m_bSubscribed)
  {
    if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
      pModule->m_Events.RemoveEventHandler(plMakeDelegate(&plFpsAiShooterComponent::OnGameEvent, this));

    m_bSubscribed = false;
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
  // team 0 means "no team": an AI placed by hand without a team fights everyone, like the players it shares team 0 with
  const plUInt16 uiTeam = GetOwner()->GetTeamID();
  return uiTeam != 0 && pOther->GetTeamID() == uiTeam;
}

bool plFpsAiShooterComponent::CanSee(const plGameObject* pTarget, plVec3& out_vAimPoint) const
{
  const plGameObject* pEye = nullptr;
  if (!GetWorld()->TryGetObject(m_hEye, pEye))
    pEye = GetOwner();

  const plVec3 vEye = pEye->GetGlobalPosition();
  out_vAimPoint = pTarget->GetGlobalPosition() + plVec3(0, 0, 1.2f);

  plVec3 vTo = out_vAimPoint - vEye;
  const float fDist = vTo.GetLengthAndNormalize();
  if (fDist > m_fSightRange)
    return false;

  plVec3 vFwd = GetOwner()->GetGlobalDirForwards();
  if (vFwd.Dot(vTo) < plMath::Cos(m_FieldOfView * 0.5f) && fDist > 3.0f)
    return false;

  const plPhysicsWorldModuleInterface* pPhysics = GetWorld()->GetModule<plPhysicsWorldModuleInterface>();
  if (pPhysics == nullptr)
    return true;

  // walls and moving things (doors) block the view; the AI's own shapes and the target's do not
  plPhysicsQueryParameters params(0, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
  params.m_bIgnoreInitialOverlap = true;

  plPhysicsCastResultArray hits;
  if (!pPhysics->RaycastAll(hits, vEye, vTo, fDist - 0.3f, params))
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

  if (pHealth != nullptr && pHealth->IsDead())
  {
    if (pWeapon)
      pWeapon->SetTriggerDown(false);
    if (pCharacter)
      pCharacter->SetMoveInput(0, 0);
    return;
  }

  // closest visible living player
  const plGameObject* pTarget = nullptr;
  plVec3 vAimPoint = plVec3::MakeZero();
  float fBest = plMath::MaxValue<float>();

  for (const plComponentHandle& h : pWorld->GetOrCreateModule<plFpsWorldModule>()->GetPlayers())
  {
    plFpsPlayerComponent* pPlayer = nullptr;
    if (!pWorld->TryGetComponent(h, pPlayer) || (pPlayer->GetHealth() && pPlayer->GetHealth()->IsDead()) || IsAlly(pPlayer->GetOwner()))
      continue;

    plVec3 vPoint;
    if (!CanSee(pPlayer->GetOwner(), vPoint))
      continue;

    const float fDist = (vPoint - GetOwner()->GetGlobalPosition()).GetLengthSquared();
    if (fDist < fBest)
    {
      fBest = fDist;
      pTarget = pPlayer->GetOwner();
      vAimPoint = vPoint;
    }
  }

  if (pTarget != nullptr && !m_bSeeing)
    m_SeenSince = now;

  m_bSeeing = pTarget != nullptr;
  m_hTarget = pTarget ? pTarget->GetHandle() : plGameObjectHandle();

  if (pTarget != nullptr)
  {
    m_vLastKnown = vAimPoint;
    m_bHasLastKnown = true;

    // the aim trails the target; a target seen anew is aimed at directly
    m_vTrackedAim = m_bHasTrackedAim ? TrackAim(m_vTrackedAim, vAimPoint, m_AimLag.AsFloatInSeconds(), fDelta) : vAimPoint;
    m_bHasTrackedAim = true;
  }
  else
  {
    m_bHasTrackedAim = false;
  }

  // turn toward the target or the last thing heard
  if (m_bHasLastKnown && pCharacter != nullptr)
  {
    plVec3 vTo = m_vLastKnown - GetOwner()->GetGlobalPosition();
    vTo.z = 0.0f;

    if (!vTo.IsZero(0.01f))
    {
      vTo.Normalize();
      plVec3 vFwd = GetOwner()->GetGlobalDirForwards();
      vFwd.z = 0.0f;
      vFwd.NormalizeIfNotZero(plVec3::MakeAxisX()).IgnoreResult();

      const float fAngle = plMath::ATan2(vFwd.x * vTo.y - vFwd.y * vTo.x, vFwd.Dot(vTo)).GetRadian();
      const float fMax = m_TurnSpeed.GetRadian() * fDelta;
      pCharacter->AddYaw(plAngle::MakeFromRadian(plMath::Clamp(fAngle, -fMax, fMax)));
    }
  }

  // keep the preferred distance, strafe a little while fighting
  if (pCharacter != nullptr)
  {
    float fForward = 0.0f;
    float fRight = 0.0f;

    if (m_bHasLastKnown)
    {
      const float fDist = (m_vLastKnown - GetOwner()->GetGlobalPosition()).GetAsVec2().GetLength();

      if (!m_bSeeing || fDist > m_fPreferredDistance + 3.0f)
        fForward = 1.0f;
      else if (fDist < m_fPreferredDistance - 3.0f)
        fForward = -0.6f;

      if (m_bSeeing)
      {
        if (now >= m_NextStrafeChange)
        {
          m_fStrafe = m_Random.Bool() ? 0.5f : -0.5f;
          m_NextStrafeChange = now + plTime::MakeFromSeconds(m_Random.DoubleMinMax(1.0, 2.5));
        }
        fRight = m_fStrafe;
      }

      if (!m_bSeeing && fDist < 1.5f)
        m_bHasLastKnown = false;
    }

    pCharacter->SetMoveInput(fForward, fRight);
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

  // fire in bursts once the reaction time has passed
  bool bTrigger = false;
  if (m_bSeeing && now - m_SeenSince >= m_ReactionTime)
  {
    if (m_uiBurstLeft == 0 && now >= m_NextBurst)
    {
      // a Burst Max below Burst Min fires Burst Min
      const plUInt32 uiMax = plMath::Max(m_uiBurstMin, m_uiBurstMax);
      m_uiBurstLeft = m_Random.UIntInRange(uiMax - m_uiBurstMin + 1) + m_uiBurstMin;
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
      }
    }
  }
  else
  {
    m_uiBurstLeft = 0;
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
