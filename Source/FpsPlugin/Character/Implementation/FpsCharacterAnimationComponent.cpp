#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsCharacterAnimationComponent.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <RendererCore/AnimationSystem/Declarations.h>
#include <RendererCore/AnimationSystem/Skeleton.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsCharacterAnimationComponent, 3, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("LocomotionSet", m_sLocomotionSet)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsLocomotionSet", plDependencyFlags::Package)),
    PL_ACCESSOR_PROPERTY("IdleClip", GetIdleClip, SetIdleClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("Clips")),
    PL_ACCESSOR_PROPERTY("WalkClip", GetWalkClip, SetWalkClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("Clips")),
    PL_ACCESSOR_PROPERTY("RunClip", GetRunClip, SetRunClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("Clips")),
    PL_ACCESSOR_PROPERTY("AirClip", GetAirClip, SetAirClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("Clips")),
    PL_ACCESSOR_PROPERTY("AimIdleClip", GetAimIdleClip, SetAimIdleClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("Clips")),
    PL_ACCESSOR_PROPERTY("AimWalkClip", GetAimWalkClip, SetAimWalkClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("Clips")),
    PL_ACCESSOR_PROPERTY("AimRunClip", GetAimRunClip, SetAimRunClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("Clips")),
    PL_ACCESSOR_PROPERTY("HitClip", GetHitClip, SetHitClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("Clips")),
    PL_ACCESSOR_PROPERTY("DeathClip", GetDeathClip, SetDeathClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("Clips")),
    PL_ACCESSOR_PROPERTY("CrouchIdleClip", GetCrouchIdleClip, SetCrouchIdleClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("CrouchWalkClip", GetCrouchWalkClip, SetCrouchWalkClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("SlideClip", GetSlideClip, SetSlideClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("LadderClip", GetLadderClip, SetLadderClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("MantleClip", GetMantleClip, SetMantleClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("SwimClip", GetSwimClip, SetSwimClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("WalkBackClip", GetWalkBackClip, SetWalkBackClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("StrafeLeftClip", GetStrafeLeftClip, SetStrafeLeftClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("StrafeRightClip", GetStrafeRightClip, SetStrafeRightClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("FireClip", GetFireClip, SetFireClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("ReloadClip", GetReloadClip, SetReloadClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_ACCESSOR_PROPERTY("EquipClip", GetEquipClip, SetEquipClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation"), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("WalkClipSpeed", m_fWalkClipSpeed)->AddAttributes(new plDefaultValueAttribute(1.5f), new plClampValueAttribute(0.1f, 20.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("RunClipSpeed", m_fRunClipSpeed)->AddAttributes(new plDefaultValueAttribute(4.0f), new plClampValueAttribute(0.1f, 20.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("WalkThreshold", m_fWalkThreshold)->AddAttributes(new plDefaultValueAttribute(0.3f), new plClampValueAttribute(0.0f, 20.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("RunThreshold", m_fRunThreshold)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 20.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("CrossfadeTime", m_CrossfadeTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.2)), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("HitReactionTime", m_HitReactionTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.45)), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("UseUpperBodyLayer", m_bUseUpperBodyLayer)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Layering")),
    PL_MEMBER_PROPERTY("UpperBodyRootBone", m_sUpperBodyRootBone)->AddAttributes(new plDefaultValueAttribute(plStringView("spine_01")), new plGroupAttribute("Layering")),
    PL_MEMBER_PROPERTY("AimPitchBone", m_sAimPitchBone)->AddAttributes(new plDefaultValueAttribute(plStringView("spine_02")), new plGroupAttribute("Layering")),
    PL_MEMBER_PROPERTY("AimPitchWeight", m_fAimPitchWeight)->AddAttributes(new plDefaultValueAttribute(0.55f), new plClampValueAttribute(0.0f, 1.0f), new plGroupAttribute("Layering")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsCharacterAnim::Enum plFpsCharacterAnim::ChooseDirectionalWalk(const plVec2& vLocalVel, bool bAiming)
{
  if (!vLocalVel.IsZero(0.15f))
  {
    const float fAbsFwd = plMath::Abs(vLocalVel.x);
    const float fAbsRight = plMath::Abs(vLocalVel.y);
    if (vLocalVel.x < -0.2f && fAbsFwd >= fAbsRight * 0.75f)
      return WalkBack;
    if (fAbsRight > fAbsFwd * 0.85f)
      return (vLocalVel.y < 0.0f) ? StrafeLeft : StrafeRight;
  }

  return bAiming ? AimWalk : Walk;
}

plFpsCharacterAnim::Enum plFpsCharacterAnim::Choose(const Inputs& in, float fWalkSpeed, float fRunSpeed, float fHitTime)
{
  if (in.m_bDead)
    return Death;

  if (!in.m_bUpperBodyLayered && in.m_fTimeSinceHit < fHitTime)
    return Hit;

  if (in.m_MovementState == plFpsMovementState::Ladder)
    return Ladder;

  if (in.m_MovementState == plFpsMovementState::Mantle)
    return Mantle;

  if (plFpsMovementState::IsInWater(in.m_MovementState))
    return Swim;

  if (in.m_MovementState == plFpsMovementState::Slide)
    return Slide;

  if (!in.m_bOnGround)
    return Air;

  if (in.m_MovementState == plFpsMovementState::Crouch)
    return (in.m_fSpeed >= fWalkSpeed) ? CrouchWalk : CrouchIdle;

  if (in.m_fSpeed < fWalkSpeed)
    return in.m_bAiming ? AimIdle : Idle;

  if (in.m_fSpeed < fRunSpeed)
    return ChooseDirectionalWalk(in.m_vLocalVelocity, in.m_bAiming);

  return in.m_bAiming ? AimRun : Run;
}

plFpsCharacterAnim::Enum plFpsCharacterAnim::ChooseUpperBody(const Inputs& in, float fHitTime)
{
  if (in.m_bDead)
    return Count;

  if (in.m_fTimeSinceHit < fHitTime)
    return Hit;

  if (in.m_bReloading)
    return Reload;

  if (in.m_bEquipping)
    return Equip;

  if (in.m_bJustFired)
    return Fire;

  return Count;
}

plFpsCharacterAnimationComponent::plFpsCharacterAnimationComponent() = default;
plFpsCharacterAnimationComponent::~plFpsCharacterAnimationComponent() = default;

void plFpsCharacterAnimationComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  // Keep the 9 legacy clip slots first to preserve v1/v2 stream layout.
  for (plUInt32 i = 0; i < plFpsCharacterAnim::LegacyClipCount; ++i)
    s << m_hClips[i];

  s << m_fWalkClipSpeed;
  s << m_fRunClipSpeed;
  s << m_fWalkThreshold;
  s << m_fRunThreshold;
  s << m_CrossfadeTime;
  s << m_HitReactionTime;
  s << m_sLocomotionSet;

  // Version 3: extended clips + bone-mask / aim-pitch layering.
  for (plUInt32 i = plFpsCharacterAnim::LegacyClipCount; i < plFpsCharacterAnim::Count; ++i)
    s << m_hClips[i];

  s << m_bUseUpperBodyLayer;
  s << m_sUpperBodyRootBone;
  s << m_sAimPitchBone;
  s << m_fAimPitchWeight;
}

void plFpsCharacterAnimationComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  for (plUInt32 i = 0; i < plFpsCharacterAnim::LegacyClipCount; ++i)
    s >> m_hClips[i];

  s >> m_fWalkClipSpeed;
  s >> m_fRunClipSpeed;
  s >> m_fWalkThreshold;
  s >> m_fRunThreshold;
  s >> m_CrossfadeTime;
  s >> m_HitReactionTime;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    s >> m_sLocomotionSet;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 3)
  {
    for (plUInt32 i = plFpsCharacterAnim::LegacyClipCount; i < plFpsCharacterAnim::Count; ++i)
      s >> m_hClips[i];

    s >> m_bUseUpperBodyLayer;
    s >> m_sUpperBodyRootBone;
    s >> m_sAimPitchBone;
    s >> m_fAimPitchWeight;
  }
}

void plFpsCharacterAnimationComponent::SetClipFile(plFpsCharacterAnim::Enum anim, plStringView sFile)
{
  m_hClips[anim] = sFile.IsEmpty() ? plAnimationClipResourceHandle() : plResourceManager::LoadResource<plAnimationClipResource>(sFile);
}

const char* plFpsCharacterAnimationComponent::GetClipFile(plFpsCharacterAnim::Enum anim) const
{
  return m_hClips[anim].IsValid() ? m_hClips[anim].GetResourceID().GetData() : "";
}

void plFpsCharacterAnimationComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  plFpsProfiles::LoadAndApply<plFpsLocomotionSetResource, plFpsLocomotionSet>(m_sLocomotionSet, this);

  plMsgQueryAnimationSkeleton msg;
  GetOwner()->SendMessage(msg);
  m_hSkeleton = msg.m_hSkeleton;

  FindSources();

  m_Current = Layer();
  m_Current.m_Anim = Resolve(plFpsCharacterAnim::Idle);
  m_Current.m_hClip = m_hClips[m_Current.m_Anim];
  m_UpperBody = Layer();
  m_bUpperBodyActive = false;
  m_fUpperBodyWeight = 0.0f;
  m_fBlend = 1.0f;
  m_fTimeSinceHit = 1000.0f;
  m_fTimeSinceFire = 1000.0f;
  m_bBoneMasksBuilt = false;
}

void plFpsCharacterAnimationComponent::FindSources()
{
  plGameObject* pOwner = GetOwner();

  if (plFpsCharacterComponent* pCharacter = plFpsUtils::FindComponentInParents<plFpsCharacterComponent>(pOwner))
  {
    m_hCharacter = pCharacter->GetHandle();

    if (plFpsWeaponComponent* pWeapon = plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(pCharacter->GetOwner()))
    {
      m_hWeapon = pWeapon->GetHandle();
      m_uiSeenShots = pWeapon->GetShotCounter();
    }
  }

  if (plFpsHealthComponent* pHealth = plFpsUtils::FindComponentInParents<plFpsHealthComponent>(pOwner))
  {
    m_hHealth = pHealth->GetHandle();
    m_uiSeenHits = pHealth->GetHitCounter();
  }

  if (plFpsAiShooterComponent* pAi = plFpsUtils::FindComponentInParents<plFpsAiShooterComponent>(pOwner))
    m_hAi = pAi->GetHandle();
}

void plFpsCharacterAnimationComponent::RebuildBoneMasks(const plSkeleton& skeleton)
{
  m_bBoneMasksBuilt = true;
  m_UpperBodyWeights.Clear();
  m_LowerBodyWeights.Clear();
  m_uiAimPitchJointIdx = plInvalidJointIndex;

  const plUInt16 uiJointCount = skeleton.GetJointCount();
  if (uiJointCount == 0)
    return;

  // Locate aim-pitch joint (exact match, then case-insensitive "spine" fallback).
  if (!m_sAimPitchBone.IsEmpty())
    m_uiAimPitchJointIdx = skeleton.FindJointByName(plTempHashedString(m_sAimPitchBone));

  // Locate upper-body root joint.
  plUInt16 uiRootIdx = plInvalidJointIndex;
  if (!m_sUpperBodyRootBone.IsEmpty())
    uiRootIdx = skeleton.FindJointByName(plTempHashedString(m_sUpperBodyRootBone));

  if (uiRootIdx == plInvalidJointIndex)
  {
    for (plUInt16 i = 0; i < uiJointCount; ++i)
    {
      if (skeleton.GetJointByIndex(i).GetName().GetView().FindSubString_NoCase("spine") != nullptr)
      {
        uiRootIdx = i;
        break;
      }
    }
  }

  if (m_uiAimPitchJointIdx == plInvalidJointIndex)
    m_uiAimPitchJointIdx = uiRootIdx;

  if (uiRootIdx == plInvalidJointIndex)
    return;

  const plUInt32 uiSoaCount = (uiJointCount + 3) / 4;
  m_UpperBodyWeights.SetCount(uiSoaCount);
  m_LowerBodyWeights.SetCount(uiSoaCount);

  plHybridArray<bool, 128> isUpper;
  isUpper.SetCount(uiJointCount, false);
  for (plUInt16 i = 0; i < uiJointCount; ++i)
  {
    plUInt16 cur = i;
    while (cur != plInvalidJointIndex)
    {
      if (cur == uiRootIdx)
      {
        isUpper[i] = true;
        break;
      }
      cur = skeleton.GetJointByIndex(cur).GetParentIndex();
    }
  }

  for (plUInt32 soa = 0; soa < uiSoaCount; ++soa)
  {
    float u[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float l[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    for (plUInt32 lane = 0; lane < 4; ++lane)
    {
      const plUInt32 idx = soa * 4 + lane;
      if (idx < uiJointCount && isUpper[idx])
      {
        u[lane] = 1.0f;
        l[lane] = 0.0f;
      }
    }
    m_UpperBodyWeights[soa] = ozz::math::simd_float4::Load(u[0], u[1], u[2], u[3]);
    m_LowerBodyWeights[soa] = ozz::math::simd_float4::Load(l[0], l[1], l[2], l[3]);
  }
}

plFpsCharacterAnim::Enum plFpsCharacterAnimationComponent::Resolve(plFpsCharacterAnim::Enum anim) const
{
  using A = plFpsCharacterAnim;

  for (int i = 0; i < 6 && !m_hClips[anim].IsValid(); ++i)
  {
    switch (anim)
    {
      case A::AimIdle: anim = A::Idle; break;
      case A::AimWalk: anim = A::Walk; break;
      case A::AimRun: anim = A::Run; break;
      case A::CrouchWalk: anim = A::CrouchIdle; break;
      case A::CrouchIdle: anim = A::Idle; break;
      case A::Slide: anim = A::CrouchWalk; break;
      case A::Ladder: anim = A::Walk; break;
      case A::Mantle: anim = A::Air; break;
      case A::Swim: anim = A::Walk; break;
      case A::WalkBack: anim = A::Walk; break;
      case A::StrafeLeft: anim = A::Walk; break;
      case A::StrafeRight: anim = A::Walk; break;
      case A::Fire: anim = A::AimIdle; break;
      case A::Reload: anim = A::AimIdle; break;
      case A::Equip: anim = A::AimIdle; break;
      case A::Run: anim = A::Walk; break;
      case A::Walk: anim = A::Idle; break;
      case A::Air: anim = A::Idle; break;
      case A::Hit: anim = A::Idle; break;
      case A::Death: anim = A::Idle; break;
      default: return anim;
    }
  }

  return anim;
}

void plFpsCharacterAnimationComponent::Advance(Layer& layer, float fDelta)
{
  layer.m_fPreviousPosition = layer.m_fPosition;
  layer.m_bWrapped = false;

  plResourceLock<plAnimationClipResource> pClip(layer.m_hClip, plResourceAcquireMode::BlockTillLoaded_NeverFail);
  if (pClip.GetAcquireResult() != plResourceAcquireResult::Final)
    return;

  const float fDuration = (float)pClip->GetDescriptor().GetDuration().GetSeconds();
  if (fDuration <= 0.0f)
    return;

  layer.m_fPosition += fDelta * layer.m_fSpeed / fDuration;

  if (plFpsCharacterAnim::Loops(layer.m_Anim))
  {
    if (layer.m_fPosition >= 1.0f)
    {
      layer.m_fPosition -= plMath::Floor(layer.m_fPosition);
      layer.m_bWrapped = true;
    }
  }
  else
  {
    layer.m_fPosition = plMath::Min(layer.m_fPosition, 1.0f);
  }
}

void plFpsCharacterAnimationComponent::Update()
{
  using A = plFpsCharacterAnim;

  const float fDelta = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds();

  A::Inputs in;
  {
    const plFpsCharacterComponent* pCharacter = nullptr;
    if (GetWorld()->TryGetComponent(m_hCharacter, pCharacter))
    {
      in.m_fSpeed = pCharacter->GetHorizontalSpeed();
      in.m_bOnGround = pCharacter->IsStandingOnGround() || pCharacter->IsSwimming();
      in.m_MovementState = pCharacter->GetMovementState();

      const plVec3 vVel = pCharacter->GetMeasuredVelocity();
      const plVec3 vFwd = pCharacter->GetOwner()->GetGlobalDirForwards();
      const plVec3 vRight = pCharacter->GetOwner()->GetGlobalDirRight();
      in.m_vLocalVelocity.Set(vVel.Dot(vFwd), vVel.Dot(vRight));
    }

    m_fTimeSinceHit += fDelta;
    m_fTimeSinceFire += fDelta;

    const plFpsHealthComponent* pHealth = nullptr;
    if (GetWorld()->TryGetComponent(m_hHealth, pHealth))
    {
      in.m_bDead = pHealth->IsDead();

      if (pHealth->GetHitCounter() != m_uiSeenHits)
      {
        m_uiSeenHits = pHealth->GetHitCounter();
        m_fTimeSinceHit = 0.0f;

        if (m_Current.m_Anim == A::Hit)
          m_Current.m_fPosition = 0.0f;
        if (m_bUpperBodyActive && m_UpperBody.m_Anim == A::Hit)
          m_UpperBody.m_fPosition = 0.0f;
      }
    }

    in.m_fTimeSinceHit = m_fTimeSinceHit;

    const plFpsAiShooterComponent* pAi = nullptr;
    if (GetWorld()->TryGetComponent(m_hAi, pAi) && !pAi->GetTarget().IsInvalidated())
    {
      in.m_bAiming = true;
      const plGameObject* pTarget = nullptr;
      if (GetWorld()->TryGetObject(pAi->GetTarget(), pTarget))
      {
        const plVec3 vTo = (pTarget->GetGlobalPosition() - GetOwner()->GetGlobalPosition()).GetNormalized();
        in.m_fAimPitchDegrees = plMath::ASin(plMath::Clamp(vTo.z, -1.0f, 1.0f)).GetDegree();
      }
    }

    const plFpsWeaponComponent* pWeapon = nullptr;
    if (GetWorld()->TryGetComponent(m_hWeapon, pWeapon))
    {
      if (pWeapon->GetTimeSinceShot() < 1.0f || pWeapon->IsAiming())
        in.m_bAiming = true;

      if (pWeapon->GetShotCounter() != m_uiSeenShots)
      {
        m_uiSeenShots = pWeapon->GetShotCounter();
        m_fTimeSinceFire = 0.0f;
      }

      in.m_bReloading = (pWeapon->GetState() == plFpsWeaponState::Reloading);
      in.m_bEquipping = (pWeapon->GetState() == plFpsWeaponState::Equipping);
      in.m_bJustFired = (m_fTimeSinceFire < 0.18f);
    }
  }

  plResourceLock<plSkeletonResource> pSkeleton(m_hSkeleton, plResourceAcquireMode::BlockTillLoaded_NeverFail);
  const bool bHasSkeleton = (pSkeleton.GetAcquireResult() == plResourceAcquireResult::Final);
  if (bHasSkeleton && !m_bBoneMasksBuilt)
    RebuildBoneMasks(pSkeleton->GetDescriptor().m_Skeleton);

  const bool bCanLayerUpper = m_bUseUpperBodyLayer && !m_UpperBodyWeights.IsEmpty();
  in.m_bUpperBodyLayered = bCanLayerUpper;

  const A::Enum want = Resolve(A::Choose(in, m_fWalkThreshold, m_fRunThreshold, (float)m_HitReactionTime.GetSeconds()));

  if (want != m_Current.m_Anim)
  {
    const bool bBothLocomotion = A::Loops(want) && A::Loops(m_Current.m_Anim);

    m_Previous = m_Current;
    m_Current = Layer();
    m_Current.m_Anim = want;
    m_Current.m_hClip = m_hClips[want];

    if (bBothLocomotion)
    {
      m_Current.m_fPosition = m_Previous.m_fPosition;
      m_Current.m_fPreviousPosition = m_Previous.m_fPosition;
    }

    m_fBlend = m_CrossfadeTime.IsPositive() ? 0.0f : 1.0f;
  }

  auto speedFor = [&](A::Enum anim) -> float {
    if (anim == A::Walk || anim == A::AimWalk || anim == A::WalkBack || anim == A::StrafeLeft || anim == A::StrafeRight || anim == A::CrouchWalk)
      return plMath::Clamp(in.m_fSpeed / plMath::Max(0.1f, m_fWalkClipSpeed), 0.5f, 2.0f);
    if (anim == A::Run || anim == A::AimRun)
      return plMath::Clamp(in.m_fSpeed / plMath::Max(0.1f, m_fRunClipSpeed), 0.5f, 2.0f);
    return 1.0f;
  };

  m_Current.m_fSpeed = speedFor(m_Current.m_Anim);
  Advance(m_Current, fDelta);

  if (m_fBlend < 1.0f)
  {
    Advance(m_Previous, fDelta);
    m_fBlend = plMath::Min(1.0f, m_fBlend + fDelta / plMath::Max(0.001f, (float)m_CrossfadeTime.GetSeconds()));
  }

  // Upper-body masked layer (Hit / Reload / Equip / Fire) so characters don't freeze lower legs.
  if (bCanLayerUpper)
  {
    const A::Enum wantUpper = A::ChooseUpperBody(in, (float)m_HitReactionTime.GetSeconds());
    const bool bWantUpperClip = (wantUpper != A::Count) && m_hClips[wantUpper].IsValid();

    if (bWantUpperClip)
    {
      if (!m_bUpperBodyActive || m_UpperBody.m_Anim != wantUpper)
      {
        m_UpperBody = Layer();
        m_UpperBody.m_Anim = wantUpper;
        m_UpperBody.m_hClip = m_hClips[wantUpper];
        m_bUpperBodyActive = true;
      }
      Advance(m_UpperBody, fDelta);
      m_fUpperBodyWeight = plMath::Min(1.0f, m_fUpperBodyWeight + fDelta * 10.0f);
    }
    else
    {
      m_fUpperBodyWeight = plMath::Max(0.0f, m_fUpperBodyWeight - fDelta * 8.0f);
      if (m_fUpperBodyWeight <= 0.001f)
        m_bUpperBodyActive = false;
      else if (m_UpperBody.m_hClip.IsValid())
        Advance(m_UpperBody, fDelta);
    }
  }
  else
  {
    m_bUpperBodyActive = false;
    m_fUpperBodyWeight = 0.0f;
  }

  m_fSmoothedAimPitch = plMath::Lerp(m_fSmoothedAimPitch, plMath::Clamp(in.m_fAimPitchDegrees, -60.0f, 60.0f), plMath::Min(1.0f, fDelta * 10.0f));

  if (!m_Current.m_hClip.IsValid() || !bHasSkeleton)
    return;

  plAnimPoseGenerator& poseGen = m_PoseGenerator;
  poseGen.Reset(pSkeleton.GetPointer(), GetOwner());

  auto& cmdCurrent = poseGen.AllocCommandSampleTrack(0);
  cmdCurrent.m_hAnimationClip = m_Current.m_hClip;
  cmdCurrent.m_fNormalizedSamplePos = m_Current.m_fPosition;
  cmdCurrent.m_fPreviousNormalizedSamplePos = m_Current.m_fPreviousPosition;
  cmdCurrent.m_EventSampling = m_Current.m_bWrapped ? plAnimPoseEventTrackSampleMode::LoopAtEnd : plAnimPoseEventTrackSampleMode::OnlyBetween;

  plAnimPoseGeneratorCommandID baseLocalCmd = cmdCurrent.GetCommandID();

  if (m_fBlend < 1.0f && m_Previous.m_hClip.IsValid())
  {
    auto& cmdPrevious = poseGen.AllocCommandSampleTrack(1);
    cmdPrevious.m_hAnimationClip = m_Previous.m_hClip;
    cmdPrevious.m_fNormalizedSamplePos = m_Previous.m_fPosition;
    cmdPrevious.m_fPreviousNormalizedSamplePos = m_Previous.m_fPreviousPosition;
    cmdPrevious.m_EventSampling = plAnimPoseEventTrackSampleMode::None;

    auto& cmdBlend = poseGen.AllocCommandCombinePoses();
    cmdBlend.m_Inputs.PushBack(cmdPrevious.GetCommandID());
    cmdBlend.m_InputWeights.PushBack(1.0f - m_fBlend);
    cmdBlend.m_Inputs.PushBack(cmdCurrent.GetCommandID());
    cmdBlend.m_InputWeights.PushBack(m_fBlend);
    baseLocalCmd = cmdBlend.GetCommandID();
  }

  // Apply upper-body bone-masked layer over lower-body locomotion when active.
  if (m_bUpperBodyActive && m_fUpperBodyWeight > 0.001f && m_UpperBody.m_hClip.IsValid() && !m_UpperBodyWeights.IsEmpty())
  {
    auto& cmdUpper = poseGen.AllocCommandSampleTrack(2);
    cmdUpper.m_hAnimationClip = m_UpperBody.m_hClip;
    cmdUpper.m_fNormalizedSamplePos = m_UpperBody.m_fPosition;
    cmdUpper.m_fPreviousNormalizedSamplePos = m_UpperBody.m_fPreviousPosition;
    cmdUpper.m_EventSampling = plAnimPoseEventTrackSampleMode::OnlyBetween;

    auto& cmdLayer = poseGen.AllocCommandCombinePoses();
    cmdLayer.m_bModelSpaceLayer = true;
    cmdLayer.m_Inputs.PushBack(baseLocalCmd);
    cmdLayer.m_InputWeights.PushBack(1.0f);
    cmdLayer.m_InputBoneWeights.PushBack(m_LowerBodyWeights);
    cmdLayer.m_Inputs.PushBack(cmdUpper.GetCommandID());
    cmdLayer.m_InputWeights.PushBack(m_fUpperBodyWeight);
    cmdLayer.m_InputBoneWeights.PushBack(m_UpperBodyWeights);
    baseLocalCmd = cmdLayer.GetCommandID();
  }

  auto& cmdL2M = poseGen.AllocCommandLocalToModelPose();
  cmdL2M.m_pSendLocalPoseMsgTo = GetOwner();
  cmdL2M.m_Inputs.PushBack(baseLocalCmd);

  plAnimPoseGeneratorCommandID finalCmd = cmdL2M.GetCommandID();

  // Optional vertical aim-pitch IK on spine/chest joint while alive and aiming.
  if (!in.m_bDead && in.m_bAiming && m_fAimPitchWeight > 0.01f && plMath::Abs(m_fSmoothedAimPitch) > 1.0f && m_uiAimPitchJointIdx != plInvalidJointIndex)
  {
    const plAngle pitch = plAngle::MakeFromDegree(m_fSmoothedAimPitch);
    const plVec3 vAimTarget(plMath::Cos(pitch) * 10.0f, 0.0f, plMath::Sin(pitch) * 10.0f);

    auto& cmdAim = poseGen.AllocCommandAimIK();
    cmdAim.m_Inputs.PushBack(finalCmd);
    cmdAim.m_uiJointIdx = m_uiAimPitchJointIdx;
    cmdAim.m_vTargetPosition = vAimTarget;
    cmdAim.m_fWeight = plMath::Clamp(m_fAimPitchWeight, 0.0f, 1.0f);
    finalCmd = cmdAim.GetCommandID();
  }

  poseGen.SetFinalCommand(finalCmd);
  poseGen.UpdatePose(false);

  if (poseGen.GetCurrentPose().IsEmpty() || !poseGen.ShouldSendPoseResultMsg())
    return;

  plMsgAnimationPoseUpdated msg;
  msg.m_pRootTransform = &pSkeleton->GetDescriptor().m_RootTransform;
  msg.m_pSkeleton = &pSkeleton->GetDescriptor().m_Skeleton;
  msg.m_ModelTransforms = poseGen.GetCurrentPose();
  GetOwner()->SendMessageRecursive(msg);
}
