#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsPlugin/Character/FpsCharacterAnimationComponent.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsAiGunnerComponent, 1, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ACCESSOR_PROPERTY("EyeObject", DummyGetter, SetEyeObjectReference)->AddAttributes(new plGameObjectReferenceAttribute()),
    PL_MEMBER_PROPERTY("AimError", m_fAimError)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 45.0f), new plSuffixAttribute(" deg")),
    PL_MEMBER_PROPERTY("AimLag", m_AimLag)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.3)), new plClampValueAttribute(plTime::MakeZero(), plTime::MakeFromSeconds(5.0))),
    PL_MEMBER_PROPERTY("ReactionTime", m_ReactionTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.5))),
    PL_MEMBER_PROPERTY("BurstMin", m_uiBurstMin)->AddAttributes(new plDefaultValueAttribute(3), new plClampValueAttribute(1, 100)),
    PL_MEMBER_PROPERTY("BurstMax", m_uiBurstMax)->AddAttributes(new plDefaultValueAttribute(6), new plClampValueAttribute(1, 100)),
    PL_MEMBER_PROPERTY("BurstPause", m_BurstPause)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.9))),
    PL_MEMBER_PROPERTY("TacticalReloadThreshold", m_fTacticalReloadThreshold)->AddAttributes(new plDefaultValueAttribute(0.4f), new plClampValueAttribute(0.0f, 1.0f)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(AimAt, In, "Point"),
    PL_SCRIPT_FUNCTION_PROPERTY(AimAtObject, In, "Object"),
    PL_SCRIPT_FUNCTION_PROPERTY(StopAiming),
    PL_SCRIPT_FUNCTION_PROPERTY(SetEngaging, In, "Engaging"),
    PL_SCRIPT_FUNCTION_PROPERTY(FireBurst, In, "Shots"),
    PL_SCRIPT_FUNCTION_PROPERTY(HoldFire),
    PL_SCRIPT_FUNCTION_PROPERTY(IsFiring),
    PL_SCRIPT_FUNCTION_PROPERTY(IsEngaging),
    PL_SCRIPT_FUNCTION_PROPERTY(IsAiming),
    PL_SCRIPT_FUNCTION_PROPERTY(IsResting),
    PL_SCRIPT_FUNCTION_PROPERTY(IsOnTarget),
    PL_SCRIPT_FUNCTION_PROPERTY(GetAimError),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS/AI"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsAiGunnerComponent::plFpsAiGunnerComponent() = default;
plFpsAiGunnerComponent::~plFpsAiGunnerComponent() = default;

void plFpsAiGunnerComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  inout_stream.WriteGameObjectHandle(m_hEye);
  s << m_fAimError;
  s << m_AimLag;
  s << m_ReactionTime;
  s << m_uiBurstMin;
  s << m_uiBurstMax;
  s << m_BurstPause;
  s << m_fTacticalReloadThreshold;
}

void plFpsAiGunnerComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  m_hEye = inout_stream.ReadGameObjectHandle();
  s >> m_fAimError;
  s >> m_AimLag;
  s >> m_ReactionTime;
  s >> m_uiBurstMin;
  s >> m_uiBurstMax;
  s >> m_BurstPause;
  s >> m_fTacticalReloadThreshold;
}

void plFpsAiGunnerComponent::SetEyeObjectReference(const char* szReference)
{
  auto resolver = GetWorld()->GetGameObjectReferenceResolver();

  if (!resolver.IsValid())
    return;

  m_hEye = resolver(szReference, GetHandle(), "EyeObject");
}

void plFpsAiGunnerComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  m_Random.Initialize(0xBADA55ull + GetOwner()->GetHandle().GetInternalID().m_Data);

  if (plFpsWeaponComponent* pWeapon = GetWeapon())
    pWeapon->SetShooter(GetOwner()->GetHandle());

  // the ready-made shooter owns its gunner's tuning and applies the difficulty to itself
  const plFpsAiShooterComponent* pShooter = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pShooter))
    return;

  m_fOwnAimError = m_fAimError;
  m_OwnReactionTime = m_ReactionTime;
  m_OwnAimLag = m_AimLag;
  m_bOwnCaptured = true;

  if (!m_bHasDifficulty)
  {
    if (const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld()))
      ApplyDifficulty(pMode->GetDifficulty());
  }
  else
  {
    ApplyDifficultyNow();
  }
}

void plFpsAiGunnerComponent::OnDeactivated()
{
  ReleaseSlot();

  if (plFpsWeaponComponent* pWeapon = GetWeapon())
    pWeapon->SetTriggerDown(false);

  m_uiBurstLeft = 0;
  m_bEngaging = false;

  SUPER::OnDeactivated();
}

void plFpsAiGunnerComponent::ApplyDifficulty(const plFpsDifficulty& difficulty)
{
  m_fDifficultyAimErrorScale = difficulty.m_fEnemyAimErrorScale;
  m_fDifficultyReactionScale = difficulty.m_fEnemyReactionScale;
  m_fDifficultyAimLagScale = difficulty.m_fEnemyAimLagScale;
  m_bHasDifficulty = true;

  // before the start the own tuning is not known yet: it is applied then
  if (m_bOwnCaptured)
    ApplyDifficultyNow();
}

void plFpsAiGunnerComponent::ApplyDifficultyNow()
{
  // from the own tuning every time, so difficulties never stack
  m_fAimError = m_fOwnAimError * m_fDifficultyAimErrorScale;
  m_ReactionTime = m_OwnReactionTime * m_fDifficultyReactionScale;
  m_AimLag = m_OwnAimLag * m_fDifficultyAimLagScale;
}

plFpsWeaponComponent* plFpsAiGunnerComponent::GetWeapon()
{
  // the weapon found last time, while it exists; a hierarchy search only when it does not
  plFpsWeaponComponent* pWeapon = nullptr;
  if (m_hCachedWeapon.IsInvalidated() || !GetWorld()->TryGetComponent(m_hCachedWeapon, pWeapon))
  {
    pWeapon = plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(GetOwner());
    m_hCachedWeapon = pWeapon ? pWeapon->GetHandle() : plComponentHandle();
  }

  return pWeapon;
}

plVec3 plFpsAiGunnerComponent::TrackAim(const plVec3& vAim, const plVec3& vTarget, float fLag, float fDelta)
{
  if (fLag <= 0.0f)
    return vTarget;

  // a first order follower sits fLag seconds behind a target moving at constant speed
  return plMath::Lerp(vAim, vTarget, plMath::Min(1.0f, fDelta / fLag));
}

void plFpsAiGunnerComponent::AimAt(const plVec3& vPoint)
{
  if (!m_bAiming)
    m_bHasTrackedAim = false;

  m_vAimPoint = vPoint;
  m_hAimObject.Invalidate();
  m_bAiming = true;
}

void plFpsAiGunnerComponent::AimAtObject(plGameObjectHandle hObject)
{
  const plGameObject* pObject = nullptr;
  if (!GetWorld()->TryGetObject(hObject, pObject))
  {
    StopAiming();
    return;
  }

  // a new target is aimed at directly
  if (!m_bAiming || hObject != m_hAimObject)
    m_bHasTrackedAim = false;

  m_vAimPoint = pObject->GetGlobalPosition() + plVec3(0.0f, 0.0f, 1.2f);
  m_hAimObject = hObject;
  m_bAiming = true;
}

void plFpsAiGunnerComponent::StopAiming()
{
  m_bAiming = false;
  m_bHasTrackedAim = false;
  m_hAimObject.Invalidate();
}

void plFpsAiGunnerComponent::SetEngaging(bool bEngaging)
{
  if (bEngaging && !m_bEngaging)
    m_EngagedSince = GetWorld()->GetClock().GetAccumulatedTime();

  m_bEngaging = bEngaging;

  if (!bEngaging)
  {
    m_uiBurstLeft = 0;
    ReleaseSlot();
  }
}

void plFpsAiGunnerComponent::FireBurst(plUInt32 uiShots)
{
  if (m_uiBurstLeft > 0)
    return;

  StartBurst(uiShots);
}

void plFpsAiGunnerComponent::HoldFire()
{
  m_bEngaging = false;
  m_uiBurstLeft = 0;
  ReleaseSlot();
}

bool plFpsAiGunnerComponent::IsResting() const
{
  if (m_uiBurstLeft > 0)
    return false;

  const plFpsWeaponComponent* pWeapon = const_cast<plFpsAiGunnerComponent*>(this)->GetWeapon();
  const bool bReloading = pWeapon != nullptr && pWeapon->GetState() == plFpsWeaponState::Reloading;
  return GetWorld()->GetClock().GetAccumulatedTime() < m_NextBurst || bReloading;
}

bool plFpsAiGunnerComponent::IsOnTarget() const
{
  if (!m_bAiming)
    return false;

  const plGameObject* pEye = nullptr;
  if (!GetWorld()->TryGetObject(m_hEye, pEye))
    pEye = GetOwner();

  plVec3 vTo = m_vAimPoint - pEye->GetGlobalPosition();
  if (!vTo.NormalizeIfNotZero(plVec3::MakeZero()).Succeeded())
    return true;

  const plAngle angle = pEye->GetGlobalDirForwards().GetAngleBetween(vTo);
  return angle.GetDegree() <= plMath::Max(2.0f, m_fAimError * 2.0f);
}

void plFpsAiGunnerComponent::ReleaseSlot()
{
  if (!m_bHasFiringSlot)
    return;

  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    pModule->ReleaseFiringSlot(GetHandle());

  m_bHasFiringSlot = false;
}

void plFpsAiGunnerComponent::StartBurst(plUInt32 uiShots)
{
  // bursts share the level's firing slots, so a crowd of AIs does not fire all at once
  if (!GetWorld()->GetOrCreateModule<plFpsWorldModule>()->TryAcquireFiringSlot(GetHandle()))
    return;

  m_bHasFiringSlot = true;

  if (uiShots == 0)
  {
    const plUInt32 uiMax = plMath::Max(m_uiBurstMin, m_uiBurstMax);
    uiShots = m_Random.UIntInRange(uiMax - m_uiBurstMin + 1) + m_uiBurstMin;
  }

  m_uiBurstLeft = uiShots;
  m_uiBurstShots = uiShots;
}

void plFpsAiGunnerComponent::Step(float fDeltaSeconds)
{
  plWorld* pWorld = GetWorld();
  const plTime now = pWorld->GetClock().GetAccumulatedTime();

  plFpsWeaponComponent* pWeapon = GetWeapon();

  const plFpsHealthComponent* pHealth = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pHealth) && pHealth->IsDead())
  {
    HoldFire();
    StopAiming();
    if (pWeapon)
      pWeapon->SetTriggerDown(false);
    return;
  }

  // a target object is followed while it moves: at the point the senses see of it (chest or head), else its chest
  if (m_bAiming && !m_hAimObject.IsInvalidated())
  {
    const plGameObject* pObject = nullptr;
    const plFpsAiSensesComponent* pSenses = nullptr;
    if (!pWorld->TryGetObject(m_hAimObject, pObject))
      StopAiming();
    else if (GetOwner()->TryGetComponentOfBaseType(pSenses) && pSenses->CanSeeTarget() && pSenses->GetTarget() == m_hAimObject)
      m_vAimPoint = pSenses->GetAimPoint();
    else
      m_vAimPoint = pObject->GetGlobalPosition() + plVec3(0.0f, 0.0f, 1.2f);
  }

  // the body animation aims where the AI aims
  if (plFpsCharacterAnimationComponent* pAnimation = plFpsUtils::FindComponentInChildren<plFpsCharacterAnimationComponent>(GetOwner()))
    pAnimation->SetAimTarget(m_bAiming ? m_hAimObject : plGameObjectHandle());

  if (pWeapon == nullptr)
    return;

  // aim: the eye looks at the trailed aim point with a slowly wandering error
  plGameObject* pEye = nullptr;
  if (m_bAiming && pWorld->TryGetObject(m_hEye, pEye))
  {
    m_vTrackedAim = m_bHasTrackedAim ? TrackAim(m_vTrackedAim, m_vAimPoint, m_AimLag.AsFloatInSeconds(), fDeltaSeconds) : m_vAimPoint;
    m_bHasTrackedAim = true;

    // a new error goal four times a second, approached at the same speed at any frame rate
    if (now >= m_NextAimGoal)
    {
      m_vAimGoal.Set((float)m_Random.DoubleMinMax(-1, 1), (float)m_Random.DoubleMinMax(-1, 1));
      m_NextAimGoal = now + plTime::MakeFromSeconds(0.25);
    }

    const float fWander = 1.0f - plMath::Pow(0.05f, fDeltaSeconds);
    m_vAimOffset = plMath::Lerp(m_vAimOffset, m_vAimGoal * m_fAimError, fWander);

    const plVec3 vDir = (m_vTrackedAim - pEye->GetGlobalPosition()).GetNormalized();
    const plQuat qLook = plQuat::MakeShortestRotation(plVec3::MakeAxisX(), vDir);
    const plQuat qError = plQuat::MakeFromEulerAngles(plAngle(), plAngle::MakeFromDegree(m_vAimOffset.y), plAngle::MakeFromDegree(m_vAimOffset.x));
    pEye->SetGlobalRotation(qLook * qError);
  }

  // engaging: bursts once the reaction time has passed
  if (m_bEngaging && m_uiBurstLeft == 0 && now >= m_NextBurst && now - m_EngagedSince >= m_ReactionTime)
    StartBurst(0);

  bool bTrigger = false;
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
      ReleaseSlot();

      plMsgFpsAiBurstFinished msg;
      msg.m_uiShots = m_uiBurstShots;
      GetOwner()->SendMessage(msg);
    }
  }

  // a tactical reload in a pause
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
}

void plFpsAiGunnerComponent::Update()
{
  if (!m_bDrivenByBrain)
    Step((float)GetWorld()->GetClock().GetTimeDiff().GetSeconds());
}
