#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Foundation/Utilities/Stats.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <FpsPlugin/Core/FpsScriptedInput.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>

namespace
{
  /// How long an AI fighting from cover keeps an enemy it lost sight of, before it hunts it.
  constexpr float s_fCoverMemorySeconds = 6.0f;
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
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(GetTarget),
  }
  PL_END_FUNCTIONS;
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
  return plFpsAiGunnerComponent::TrackAim(vAim, vTarget, fLag, fDelta);
}

plVec2 plFpsAiShooterComponent::ComputeWhiskerAvoidance(const plVec2& vDesiredLocal, float fCenterClear, float fLeftClear, float fRightClear)
{
  return plFpsAiMoverComponent::ComputeWhiskerAvoidance(vDesiredLocal, fCenterClear, fLeftClear, fRightClear);
}

void plFpsAiShooterComponent::SetEyeObjectReference(const char* szReference)
{
  auto resolver = GetWorld()->GetGameObjectReferenceResolver();

  if (!resolver.IsValid())
    return;

  m_hEye = resolver(szReference, GetHandle(), "EyeObject");
}

plGameObjectHandle plFpsAiShooterComponent::GetTarget() const
{
  const plFpsAiSensesComponent* pSenses = nullptr;
  if (!GetWorld()->TryGetComponent(m_hSenses, pSenses))
    return plGameObjectHandle();

  return pSenses->GetTarget();
}

bool plFpsAiShooterComponent::IsFriendlyTo(const plGameObject* pOther) const
{
  return plFpsAiSensesComponent::AreFriends(GetOwner(), pOther);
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
    if (const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld()))
      ApplyDifficulty(pMode->GetDifficulty());
  }

  if (m_bHasDifficulty)
    ApplyDifficultyNow();

  m_Random.Initialize(0xC0FFEEull + GetOwner()->GetHandle().GetInternalID().m_Data);

  BindBlocks();
}

void plFpsAiShooterComponent::OnDeactivated()
{
  // asleep or removed: the blocks this brain drives stop
  plWorld* pWorld = GetWorld();

  plFpsAiMoverComponent* pMover = nullptr;
  if (pWorld->TryGetComponent(m_hMover, pMover))
  {
    pMover->Stop();
    pMover->Strafe(0.0f);
    pMover->ClearFacing();
    pMover->Step(0.0f);
  }

  plFpsAiGunnerComponent* pGunner = nullptr;
  if (pWorld->TryGetComponent(m_hGunner, pGunner))
  {
    pGunner->HoldFire();
    pGunner->StopAiming();
    if (plFpsWeaponComponent* pWeapon = pGunner->GetWeapon())
      pWeapon->SetTriggerDown(false);
  }

  plFpsAiCoverComponent* pCover = nullptr;
  if (pWorld->TryGetComponent(m_hCover, pCover))
  {
    pCover->ReleaseCover();
    pCover->SetCrouched(false);
    pCover->Step(1.0f);
  }

  SUPER::OnDeactivated();
}

void plFpsAiShooterComponent::BindBlocks()
{
  plGameObject* pOwner = GetOwner();

  plFpsAiSensesComponent* pSenses = nullptr;
  if (!pOwner->TryGetComponentOfBaseType(pSenses))
  {
    plFpsAiSensesComponent::CreateComponent(pOwner, pSenses);
    pSenses->SetEyeObject(m_hEye);
    m_bOwnsSenses = true;
  }

  plFpsAiMoverComponent* pMover = nullptr;
  if (!pOwner->TryGetComponentOfBaseType(pMover))
  {
    plFpsAiMoverComponent::CreateComponent(pOwner, pMover);
    m_bOwnsMover = true;
  }

  plFpsAiGunnerComponent* pGunner = nullptr;
  if (!pOwner->TryGetComponentOfBaseType(pGunner))
  {
    plFpsAiGunnerComponent::CreateComponent(pOwner, pGunner);
    pGunner->SetEyeObject(m_hEye);
    m_bOwnsGunner = true;
  }

  plFpsAiCoverComponent* pCover = nullptr;
  if (!pOwner->TryGetComponentOfBaseType(pCover) && m_bUseCover)
  {
    plFpsAiCoverComponent::CreateComponent(pOwner, pCover);
    pCover->SetEyeObject(m_hEye);
    m_bOwnsCover = true;
  }

  // this brain steps the blocks itself, in the order it needs: sense, decide, act
  pSenses->SetDrivenByBrain(true);
  pMover->SetDrivenByBrain(true);
  pGunner->SetDrivenByBrain(true);

  m_hSenses = pSenses->GetHandle();
  m_hMover = pMover->GetHandle();
  m_hGunner = pGunner->GetHandle();

  if (pCover != nullptr)
  {
    pCover->SetDrivenByBrain(true);
    m_hCover = pCover->GetHandle();
  }

  PushTuning();
}

void plFpsAiShooterComponent::PushTuning()
{
  plWorld* pWorld = GetWorld();

  plFpsAiSensesComponent* pSenses = nullptr;
  if (m_bOwnsSenses && pWorld->TryGetComponent(m_hSenses, pSenses))
  {
    pSenses->m_fSightRange = m_fSightRange;
    pSenses->m_FieldOfView = m_FieldOfView;
    pSenses->m_uiVisibilityLayer = m_uiVisibilityLayer;
    pSenses->m_bTargetAllFactions = m_bTargetAllFactions;
  }

  plFpsAiMoverComponent* pMover = nullptr;
  if (m_bOwnsMover && pWorld->TryGetComponent(m_hMover, pMover))
  {
    pMover->m_TurnSpeed = m_TurnSpeed;
    pMover->m_bAvoidObstacles = m_bAvoidObstacles;
    pMover->m_uiVisibilityLayer = m_uiVisibilityLayer;
  }

  plFpsAiGunnerComponent* pGunner = nullptr;
  if (m_bOwnsGunner && pWorld->TryGetComponent(m_hGunner, pGunner))
  {
    pGunner->m_fAimError = m_fAimError;
    pGunner->m_AimLag = m_AimLag;
    pGunner->m_ReactionTime = m_ReactionTime;
    pGunner->m_uiBurstMin = m_uiBurstMin;
    pGunner->m_uiBurstMax = m_uiBurstMax;
    pGunner->m_BurstPause = m_BurstPause;
    pGunner->m_fTacticalReloadThreshold = m_fTacticalReloadThreshold;
  }

  plFpsAiCoverComponent* pCover = nullptr;
  if (m_bOwnsCover && pWorld->TryGetComponent(m_hCover, pCover))
    pCover->m_fPreferredDistance = m_fPreferredDistance;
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

void plFpsAiShooterComponent::Update()
{
  plWorld* pWorld = GetWorld();
  const plTime now = pWorld->GetClock().GetAccumulatedTime();
  const float fDelta = (float)pWorld->GetClock().GetTimeDiff().GetSeconds();

  plFpsAiSensesComponent* pSenses = nullptr;
  plFpsAiMoverComponent* pMover = nullptr;
  plFpsAiGunnerComponent* pGunner = nullptr;
  if (!pWorld->TryGetComponent(m_hSenses, pSenses) || !pWorld->TryGetComponent(m_hMover, pMover) || !pWorld->TryGetComponent(m_hGunner, pGunner))
    return;

  plFpsAiCoverComponent* pCover = nullptr;
  pWorld->TryGetComponent(m_hCover, pCover);

  // blocks added this frame start next frame: step them once they have
  if (!pSenses->IsSimulationStarted() || !pMover->IsSimulationStarted() || !pGunner->IsSimulationStarted() || (pCover != nullptr && !pCover->IsSimulationStarted()))
    return;

  PushTuning();

  // sense
  pSenses->Sense();

  const bool bSeeing = pSenses->CanSeeTarget();
  const plVec3 vPos = GetOwner()->GetGlobalPosition();

  // nothing seen or heard: a bot of the game mode takes its goal (a zone, the nearest enemy), every update so a hunted
  // enemy is followed while it moves
  if (bSeeing)
  {
    m_bFollowsModeGoal = false;
  }
  else if (!pSenses->HasLastKnownPosition() || m_bFollowsModeGoal)
  {
    const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(pWorld);
    m_bFollowsModeGoal = pMode != nullptr && pMode->QueryAiGoal(GetOwner(), m_vModeGoal);
  }

  const bool bHasGoal = m_bFollowsModeGoal || pSenses->HasLastKnownPosition();
  const plVec3 vGoal = m_bFollowsModeGoal ? m_vModeGoal : pSenses->GetLastKnownPosition();

  // decide: an enemy fought from cover stays the enemy for a while after it went out of sight
  const bool bFightsFromCover = pSenses->HasThreat() && (bSeeing || (pCover != nullptr && pCover->HasCover() && pSenses->GetTimeSinceSeen() < s_fCoverMemorySeconds));

  if (!bFightsFromCover && pCover != nullptr)
    pCover->ReleaseCover();

  bool bCrouch = false;
  float fStrafe = 0.0f;

  if (bFightsFromCover)
  {
    pMover->FaceTowards(bSeeing ? pSenses->GetLastKnownPosition() : pSenses->GetThreatPosition() + plVec3(0.0f, 0.0f, 1.2f));

    if (pCover != nullptr)
      pCover->FindCover(pSenses->GetThreatPosition());
  }
  else
  {
    pMover->ClearFacing();
  }

  if (bFightsFromCover && pCover != nullptr && pCover->HasCover())
  {
    // a newly claimed point: ready to peek at once
    if (!m_bHadCover)
      m_NextPeek = now;

    const bool bAtCover = pCover->IsAtCover();
    const plFpsWeaponComponent* pWeapon = pGunner->GetWeapon();
    const bool bReloading = pWeapon != nullptr && pWeapon->GetState() == plFpsWeaponState::Reloading;
    const bool bResting = pGunner->IsResting();

    if (pCover->IsHighCover())
    {
      // a wall: step out to fire a burst, back behind it to rest and reload
      if (pCover->IsSteppedOut())
      {
        m_bPeekSawTarget |= bSeeing;

        if ((m_bPeekSawTarget && bResting) || now > m_PeekUntil)
        {
          pCover->StepBack();
          m_NextPeek = now + m_BurstPause + plTime::MakeFromSeconds(m_Random.DoubleMinMax(0.3, 1.2));
        }
      }
      else if (bAtCover && !bSeeing && !bReloading && now >= m_NextPeek)
      {
        if (pCover->StepOut())
        {
          m_bPeekSawTarget = false;
          m_PeekUntil = now + plTime::MakeFromSeconds(3.0);
        }
        else
        {
          // no firing position from this cover: find another one
          pCover->ReleaseCover();
          pCover->FindCover(pSenses->GetThreatPosition());
          pCover->SearchNow();
        }
      }
    }
    else
    {
      // a crate or low wall: duck while resting, stand up to fire over it
      bCrouch = bAtCover && bResting;
    }

    if (pCover->HasCover())
      pMover->MoveTo(pCover->GetStandPosition(), 0.35f, 1.0f);
  }
  else if (bSeeing)
  {
    // no cover: hold the preferred distance in the open and strafe
    const float fDist = (pSenses->GetLastKnownPosition() - vPos).GetAsVec2().GetLength();

    if (fDist > m_fPreferredDistance + 3.0f)
    {
      pMover->MoveTo(pSenses->GetThreatPosition(), m_fPreferredDistance, 1.0f);
    }
    else
    {
      if (fDist < m_fPreferredDistance - 3.0f)
      {
        plVec3 vAway = vPos - pSenses->GetThreatPosition();
        vAway.z = 0.0f;
        vAway.NormalizeIfNotZero(-GetOwner()->GetGlobalDirForwards()).IgnoreResult();
        pMover->MoveTo(vPos + vAway * 4.0f, 0.5f, 0.6f);
      }
      else
      {
        pMover->Stop();
      }

      if (now >= m_NextStrafeChange)
      {
        m_fStrafe = m_Random.Bool() ? 0.5f : -0.5f;
        m_NextStrafeChange = now + plTime::MakeFromSeconds(m_Random.DoubleMinMax(1.0, 2.5));
      }

      fStrafe = m_fStrafe;
    }
  }
  else if (bHasGoal)
  {
    // a place heard or last seen, or the game mode's goal: walk the path there, looking where it leads
    pMover->MoveTo(vGoal, m_bFollowsModeGoal ? 1.5f : 1.2f, 1.0f);
  }
  else
  {
    pMover->Stop();
  }

  m_bHadCover = pCover != nullptr && pCover->HasCover();

  pMover->Strafe(fStrafe);

  if (pCover != nullptr)
    pCover->SetCrouched(bCrouch);

  if (bSeeing)
    pGunner->AimAtObject(pSenses->GetTarget());
  else
    pGunner->StopAiming();

  pGunner->SetEngaging(bSeeing);

  // act
  if (pCover != nullptr)
    pCover->Step(fDelta);

  pMover->Step(fDelta);
  pGunner->Step(fDelta);

  // a mode goal is held (standing in a zone captures it); a place where a target was is given up on arrival
  if (!bSeeing && !m_bFollowsModeGoal && bHasGoal && pMover->HasArrived())
    pSenses->ClearLastKnownPosition();

  if (plFpsScriptedInput::PublishesStats())
  {
    if (plFpsWeaponComponent* pWeapon = pGunner->GetWeapon())
    {
      plStringBuilder sValue;
      sValue.SetFormat("sees {}, firing {}, weapon state {}, magazine {}, shots {}, data '{}', simulating {}, on '{}'", bSeeing, pGunner->IsFiring(), (int)pWeapon->GetState(), pWeapon->GetAmmoInMagazine(), pWeapon->GetShotCounter(), pWeapon->GetWeaponDataFile(), pWeapon->IsActiveAndSimulating(), pWeapon->GetOwner()->GetName());
      plStats::SetStat("Fps/AI/Latest", sValue.GetData());
    }
  }
}
