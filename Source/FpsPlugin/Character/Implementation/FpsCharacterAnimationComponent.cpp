#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsCharacterAnimationComponent.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <RendererCore/AnimationSystem/Declarations.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsCharacterAnimationComponent, 2, plComponentMode::Static)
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
    PL_MEMBER_PROPERTY("WalkClipSpeed", m_fWalkClipSpeed)->AddAttributes(new plDefaultValueAttribute(1.5f), new plClampValueAttribute(0.1f, 20.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("RunClipSpeed", m_fRunClipSpeed)->AddAttributes(new plDefaultValueAttribute(4.0f), new plClampValueAttribute(0.1f, 20.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("WalkThreshold", m_fWalkThreshold)->AddAttributes(new plDefaultValueAttribute(0.3f), new plClampValueAttribute(0.0f, 20.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("RunThreshold", m_fRunThreshold)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 20.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("CrossfadeTime", m_CrossfadeTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.2)), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("HitReactionTime", m_HitReactionTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.45)), new plGroupAttribute("Playback")),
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

plFpsCharacterAnim::Enum plFpsCharacterAnim::Choose(const Inputs& in, float fWalkSpeed, float fRunSpeed, float fHitTime)
{
  if (in.m_bDead)
    return Death;

  if (in.m_fTimeSinceHit < fHitTime)
    return Hit;

  if (!in.m_bOnGround)
    return Air;

  if (in.m_fSpeed < fWalkSpeed)
    return in.m_bAiming ? AimIdle : Idle;

  if (in.m_fSpeed < fRunSpeed)
    return in.m_bAiming ? AimWalk : Walk;

  return in.m_bAiming ? AimRun : Run;
}

plFpsCharacterAnimationComponent::plFpsCharacterAnimationComponent() = default;
plFpsCharacterAnimationComponent::~plFpsCharacterAnimationComponent() = default;

void plFpsCharacterAnimationComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  for (const auto& hClip : m_hClips)
    s << hClip;

  s << m_fWalkClipSpeed;
  s << m_fRunClipSpeed;
  s << m_fWalkThreshold;
  s << m_fRunThreshold;
  s << m_CrossfadeTime;
  s << m_HitReactionTime;
  s << m_sLocomotionSet;
}

void plFpsCharacterAnimationComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  for (auto& hClip : m_hClips)
    s >> hClip;

  s >> m_fWalkClipSpeed;
  s >> m_fRunClipSpeed;
  s >> m_fWalkThreshold;
  s >> m_fRunThreshold;
  s >> m_CrossfadeTime;
  s >> m_HitReactionTime;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    s >> m_sLocomotionSet;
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

  // a Locomotion Set replaces the clips and speeds set here
  plFpsProfiles::LoadAndApply<plFpsLocomotionSetResource, plFpsLocomotionSet>(m_sLocomotionSet, this);

  // the animated mesh next to this component knows its skeleton
  plMsgQueryAnimationSkeleton msg;
  GetOwner()->SendMessage(msg);
  m_hSkeleton = msg.m_hSkeleton;

  FindSources();

  m_Current = Layer();
  m_Current.m_Anim = Resolve(plFpsCharacterAnim::Idle);
  m_Current.m_hClip = m_hClips[m_Current.m_Anim];
  m_fBlend = 1.0f;
  m_fTimeSinceHit = 1000.0f;
}

void plFpsCharacterAnimationComponent::FindSources()
{
  plGameObject* pOwner = GetOwner();

  if (plFpsCharacterComponent* pCharacter = plFpsUtils::FindComponentInParents<plFpsCharacterComponent>(pOwner))
  {
    m_hCharacter = pCharacter->GetHandle();

    if (plFpsWeaponComponent* pWeapon = plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(pCharacter->GetOwner()))
      m_hWeapon = pWeapon->GetHandle();
  }

  if (plFpsHealthComponent* pHealth = plFpsUtils::FindComponentInParents<plFpsHealthComponent>(pOwner))
  {
    m_hHealth = pHealth->GetHandle();
    m_uiSeenHits = pHealth->GetHitCounter();
  }

  if (plFpsAiShooterComponent* pAi = plFpsUtils::FindComponentInParents<plFpsAiShooterComponent>(pOwner))
    m_hAi = pAi->GetHandle();
}

plFpsCharacterAnim::Enum plFpsCharacterAnimationComponent::Resolve(plFpsCharacterAnim::Enum anim) const
{
  using A = plFpsCharacterAnim;

  // an empty slot falls back to the closest clip that is set
  for (int i = 0; i < 4 && !m_hClips[anim].IsValid(); ++i)
  {
    switch (anim)
    {
      case A::AimIdle: anim = A::Idle; break;
      case A::AimWalk: anim = A::Walk; break;
      case A::AimRun: anim = A::Run; break;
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
  plResourceLock<plAnimationClipResource> pClip(layer.m_hClip, plResourceAcquireMode::BlockTillLoaded_NeverFail);
  if (pClip.GetAcquireResult() != plResourceAcquireResult::Final)
    return;

  const float fDuration = (float)pClip->GetDescriptor().GetDuration().GetSeconds();
  if (fDuration <= 0.0f)
    return;

  layer.m_fPosition += fDelta * layer.m_fSpeed / fDuration;

  if (plFpsCharacterAnim::Loops(layer.m_Anim))
    layer.m_fPosition -= plMath::Floor(layer.m_fPosition);
  else
    layer.m_fPosition = plMath::Min(layer.m_fPosition, 1.0f);
}

void plFpsCharacterAnimationComponent::Update()
{
  using A = plFpsCharacterAnim;

  const float fDelta = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds();

  // read the character's state
  A::Inputs in;
  {
    const plFpsCharacterComponent* pCharacter = nullptr;
    if (GetWorld()->TryGetComponent(m_hCharacter, pCharacter))
    {
      in.m_fSpeed = pCharacter->GetHorizontalSpeed();
      in.m_bOnGround = pCharacter->IsStandingOnGround() || pCharacter->IsSwimming();
    }

    m_fTimeSinceHit += fDelta;

    const plFpsHealthComponent* pHealth = nullptr;
    if (GetWorld()->TryGetComponent(m_hHealth, pHealth))
    {
      in.m_bDead = pHealth->IsDead();

      if (pHealth->GetHitCounter() != m_uiSeenHits)
      {
        m_uiSeenHits = pHealth->GetHitCounter();
        m_fTimeSinceHit = 0.0f;

        // a new hit restarts the reaction
        if (m_Current.m_Anim == A::Hit)
          m_Current.m_fPosition = 0.0f;
      }
    }

    in.m_fTimeSinceHit = m_fTimeSinceHit;

    const plFpsAiShooterComponent* pAi = nullptr;
    if (GetWorld()->TryGetComponent(m_hAi, pAi) && !pAi->GetTarget().IsInvalidated())
      in.m_bAiming = true;

    const plFpsWeaponComponent* pWeapon = nullptr;
    if (GetWorld()->TryGetComponent(m_hWeapon, pWeapon) && pWeapon->GetTimeSinceShot() < 1.0f)
      in.m_bAiming = true;
  }

  const A::Enum want = Resolve(A::Choose(in, m_fWalkThreshold, m_fRunThreshold, (float)m_HitReactionTime.GetSeconds()));

  if (want != m_Current.m_Anim)
  {
    const bool bBothLocomotion = A::Loops(want) && A::Loops(m_Current.m_Anim);

    m_Previous = m_Current;
    m_Current = Layer();
    m_Current.m_Anim = want;
    m_Current.m_hClip = m_hClips[want];

    // walk, run and their aiming variants share a stride, so keep the phase and the feet stay in step
    if (bBothLocomotion)
      m_Current.m_fPosition = m_Previous.m_fPosition;

    m_fBlend = m_CrossfadeTime.IsPositive() ? 0.0f : 1.0f;
  }

  // walk and run play at the speed the character actually moves
  auto speedFor = [&](A::Enum anim) -> float {
    if (anim == A::Walk || anim == A::AimWalk)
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

  if (!m_Current.m_hClip.IsValid())
    return;

  plResourceLock<plSkeletonResource> pSkeleton(m_hSkeleton, plResourceAcquireMode::BlockTillLoaded_NeverFail);
  if (pSkeleton.GetAcquireResult() != plResourceAcquireResult::Final)
    return;

  plAnimPoseGenerator& poseGen = m_PoseGenerator;
  poseGen.Reset(pSkeleton.GetPointer(), GetOwner());

  auto& cmdCurrent = poseGen.AllocCommandSampleTrack(0);
  cmdCurrent.m_hAnimationClip = m_Current.m_hClip;
  cmdCurrent.m_fNormalizedSamplePos = m_Current.m_fPosition;
  cmdCurrent.m_fPreviousNormalizedSamplePos = m_Current.m_fPosition;

  auto& cmdL2M = poseGen.AllocCommandLocalToModelPose();
  cmdL2M.m_pSendLocalPoseMsgTo = GetOwner();

  if (m_fBlend < 1.0f && m_Previous.m_hClip.IsValid())
  {
    auto& cmdPrevious = poseGen.AllocCommandSampleTrack(1);
    cmdPrevious.m_hAnimationClip = m_Previous.m_hClip;
    cmdPrevious.m_fNormalizedSamplePos = m_Previous.m_fPosition;
    cmdPrevious.m_fPreviousNormalizedSamplePos = m_Previous.m_fPosition;

    auto& cmdBlend = poseGen.AllocCommandCombinePoses();
    cmdBlend.m_Inputs.PushBack(cmdPrevious.GetCommandID());
    cmdBlend.m_InputWeights.PushBack(1.0f - m_fBlend);
    cmdBlend.m_Inputs.PushBack(cmdCurrent.GetCommandID());
    cmdBlend.m_InputWeights.PushBack(m_fBlend);

    cmdL2M.m_Inputs.PushBack(cmdBlend.GetCommandID());
  }
  else
  {
    cmdL2M.m_Inputs.PushBack(cmdCurrent.GetCommandID());
  }

  poseGen.SetFinalCommand(cmdL2M.GetCommandID());
  poseGen.UpdatePose(false);

  if (poseGen.GetCurrentPose().IsEmpty() || !poseGen.ShouldSendPoseResultMsg())
    return;

  // the animated mesh (and anything attached to its joints) picks up the pose
  plMsgAnimationPoseUpdated msg;
  msg.m_pRootTransform = &pSkeleton->GetDescriptor().m_RootTransform;
  msg.m_pSkeleton = &pSkeleton->GetDescriptor().m_Skeleton;
  msg.m_ModelTransforms = poseGen.GetCurrentPose();
  GetOwner()->SendMessageRecursive(msg);
}
