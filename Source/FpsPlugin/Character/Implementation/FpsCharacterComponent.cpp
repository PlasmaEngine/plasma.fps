#include <FpsPlugin/FpsPCH.h>


#include <Core/Interfaces/PhysicsWorldModule.h>
#include <Core/Physics/SurfaceResource.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Character/FpsLadderComponent.h>
#include <FpsPlugin/Character/FpsMovementAbilities.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Tools/FpsMovementMath.h>
#include <GameEngine/Interfaces/WaterWorldModule.h>
#include <RendererCore/Debug/DebugRenderer.h>

plCVarBool cvar_FpsDebugMovement("Fps.Debug.Movement", false, plCVarFlags::Default, "Shows every FPS character's movement state, speed and ledge checks.");

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsCharacterComponent, 2, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ACCESSOR_PROPERTY("MovementProfile", GetMovementProfileFile, SetMovementProfileFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsMovementProfile"), new plGroupAttribute("FPS")),
    PL_MEMBER_PROPERTY("DebugDraw", m_bDebugDraw)->AddAttributes(new plGroupAttribute("FPS")),
    PL_ACCESSOR_PROPERTY("FootstepPrefab", GetFootstepPrefabFile, SetFootstepPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Effects")),
    PL_MEMBER_PROPERTY("FootstepDistance", m_fFootstepDistance)->AddAttributes(new plDefaultValueAttribute(1.7f), new plClampValueAttribute(0.2f, 20.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Effects")),
    PL_ACCESSOR_PROPERTY("JumpPrefab", GetJumpPrefabFile, SetJumpPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Effects")),
    PL_ACCESSOR_PROPERTY("LandPrefab", GetLandPrefabFile, SetLandPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Effects")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(SetMoveInput, In, "Forward", In, "Right"),
    PL_SCRIPT_FUNCTION_PROPERTY(RespawnAt, In, "Position"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetSprint, In, "Sprint"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetCrouch, In, "Crouch"),
    PL_SCRIPT_FUNCTION_PROPERTY(RequestJump),
    PL_SCRIPT_FUNCTION_PROPERTY(GetMovementStateInt),
    PL_SCRIPT_FUNCTION_PROPERTY(GetHorizontalSpeed),
    PL_SCRIPT_FUNCTION_PROPERTY(GetVelocity),
    PL_SCRIPT_FUNCTION_PROPERTY(IsSwimming),
    PL_SCRIPT_FUNCTION_PROPERTY(GetBreath),
    PL_SCRIPT_FUNCTION_PROPERTY(AddYawDegrees, In, "Degrees"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetSwimInput, In, "LookDirection", In, "Rise", In, "Sink"),
    PL_SCRIPT_FUNCTION_PROPERTY(Launch, In, "Velocity"),
    PL_SCRIPT_FUNCTION_PROPERTY(IsGrounded),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsCharacterComponent::plFpsCharacterComponent() = default;
plFpsCharacterComponent::~plFpsCharacterComponent() = default;

void plFpsCharacterComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_hProfile;
  s << m_bDebugDraw;
  s << m_hFootstepPrefab;
  s << m_fFootstepDistance;
  s << m_hJumpPrefab;
  s << m_hLandPrefab;
}

void plFpsCharacterComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_hProfile;
  s >> m_bDebugDraw;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
  {
    s >> m_hFootstepPrefab;
    s >> m_fFootstepDistance;
    s >> m_hJumpPrefab;
    s >> m_hLandPrefab;
  }
}

void plFpsCharacterComponent::SetMovementProfileFile(plStringView sFile)
{
  m_hProfile = sFile.IsEmpty() ? plFpsMovementProfileResourceHandle() : plResourceManager::LoadResource<plFpsMovementProfileResource>(sFile);
}

plStringView plFpsCharacterComponent::GetMovementProfileFile() const
{
  return plFpsUtils::GetResourceId(m_hProfile);
}

void plFpsCharacterComponent::SetMoveInput(float fForward, float fRight)
{
  m_vMoveInput.Set(plMath::Clamp(fForward, -1.0f, 1.0f), plMath::Clamp(fRight, -1.0f, 1.0f));
}

void plFpsCharacterComponent::SetSprint(bool bSprint)
{
  m_bSprintInput = bSprint;
}

void plFpsCharacterComponent::SetCrouch(bool bCrouch)
{
  m_bCrouchInput = bCrouch;
}

void plFpsCharacterComponent::RequestJump()
{
  m_fJumpRequestAge = 0.0f;
}

void plFpsCharacterComponent::AddYaw(plAngle yaw)
{
  m_InputRotateZ += yaw;
}

void plFpsCharacterComponent::Launch(const plVec3& vVelocity)
{
  m_vVelocityLateral.Set(vVelocity.x, vVelocity.y);
  m_fVelocityUp = vVelocity.z;
  m_fTimeSinceGrounded = 1000.0f;

  if (m_State == plFpsMovementState::Slide || m_State == plFpsMovementState::Ladder || m_State == plFpsMovementState::Mantle)
    SetState(plFpsMovementState::Jump);
}

void plFpsCharacterComponent::GatherAbilities()
{
  // presence of the ability components, read once per update; a component switched off counts as absent
  auto Has = [&](const plRTTI* pType) -> bool
  {
    plComponent* pComp = nullptr;
    return GetOwner()->TryGetComponentOfBaseType(pType, pComp) && pComp->IsActive();
  };

  plUInt8 uiAbilities = 0;
  uiAbilities |= Has(plGetStaticRTTI<plFpsSlideAbilityComponent>()) ? Ability::Slide : 0;
  uiAbilities |= Has(plGetStaticRTTI<plFpsMantleAbilityComponent>()) ? Ability::Mantle : 0;
  uiAbilities |= Has(plGetStaticRTTI<plFpsLadderAbilityComponent>()) ? Ability::Ladder : 0;
  uiAbilities |= Has(plGetStaticRTTI<plFpsSwimAbilityComponent>()) ? Ability::Swim : 0;
  uiAbilities |= Has(plGetStaticRTTI<plFpsLeanAbilityComponent>()) ? Ability::Lean : 0;
  uiAbilities |= Has(plGetStaticRTTI<plFpsStaminaAbilityComponent>()) ? Ability::Stamina : 0;
  m_uiAbilities = uiAbilities;
}

void plFpsCharacterComponent::ApplyRotationZ()
{
  if (m_InputRotateZ.GetRadian() == 0.0f)
    return;

  SUPER::ApplyRotationZ();

  // Turning every frame (mouse look, AI aiming) multiplies a small rotation in each time, and the float error adds
  // up until the quaternion is no longer unit length. Jolt asserts on that as soon as a moving query shape (a hitbox)
  // below this object passes the rotation on, so keep it normalized.
  plQuat qRot = GetOwner()->GetGlobalRotation();
  qRot.Normalize();
  GetOwner()->SetGlobalRotation(qRot);
}

void plFpsCharacterComponent::OnSimulationStarted()
{
  ApplyProfile();

  // creates the Jolt character with the (possibly profile-adjusted) shape
  SUPER::OnSimulationStarted();

  // With a footstep prefab this component plays the footsteps; the Jolt character's own walk interaction would play a
  // second one on another cadence, so every step would sound twice.
  if (m_hFootstepPrefab.IsValid())
  {
    m_sWalkSurfaceInteraction.Clear();
  }

  plFpsUtils::PreloadEffectPrefab(m_hFootstepPrefab);
  plFpsUtils::PreloadEffectPrefab(m_hJumpPrefab);
  plFpsUtils::PreloadEffectPrefab(m_hLandPrefab);

  m_State = plFpsMovementState::Idle;
  m_bHasLastPosition = false;
  m_fTimeSinceGrounded = 0.0f;
  m_fJumpRequestAge = 1000.0f;
  m_hLadder.Invalidate();
  m_vSwimVelocity.SetZero();
  m_fBreathLeft = m_Profile.m_fBreathTime;
  m_fDrownTimer = 0.0f;
  m_fSlideCooldownRemaining = 0.0f;
  m_fStamina = m_Profile.m_fMaxStamina;
  m_fStaminaRegenTimer = 0.0f;
  m_fLeanInput = 0.0f;
  m_fLeanAmount = 0.0f;
}

void plFpsCharacterComponent::RespawnAt(const plVec3& vPosition)
{
  TeleportCharacter(vPosition);

  // nothing of the life before carries over: a mantle would pull back toward its old ledge
  m_State = plFpsMovementState::Idle;
  m_vMoveInput.SetZero();
  m_fJumpRequestAge = 1000.0f;
  m_fTimeSinceGrounded = 0.0f;
  m_vMeasuredVelocity.SetZero();
  m_bHasLastPosition = false;
  m_fLandingSpeed = 0.0f;
  m_fLastVerticalSpeed = 0.0f;
  m_fSlideSpeed = 0.0f;
  m_fSlideTime = 0.0f;
  m_fSlideCooldownRemaining = 0.0f;
  m_fStamina = m_Profile.m_fMaxStamina;
  m_fStaminaRegenTimer = 0.0f;
  m_fLeanInput = 0.0f;
  m_fLeanAmount = 0.0f;
  m_hLadder.Invalidate();
  m_fLadderCooldown = 0.0f;
  m_fMantleTime = 0.0f;
  m_vSwimVelocity.SetZero();
  m_bSwimRise = false;
  m_bSwimSink = false;
  m_fBreathLeft = m_Profile.m_fBreathTime;
  m_fDrownTimer = 0.0f;
  m_bLastWaterValid = false;
  m_fStepDistance = 0.0f;
}

void plFpsCharacterComponent::ApplyProfile()
{
  bool bFromAsset = false;

  if (m_hProfile.IsValid())
  {
    plResourceLock<plFpsMovementProfileResource> pProfile(m_hProfile, plResourceAcquireMode::BlockTillLoaded_NeverFail);

    if (pProfile.GetAcquireResult() == plResourceAcquireResult::Final && pProfile->GetData() != nullptr)
    {
      m_Profile = *pProfile->GetData();
      bFromAsset = true;
    }
  }

  if (bFromAsset)
  {
    m_fWalkSpeedStanding = m_Profile.m_fWalkSpeed;
    m_fWalkSpeedRunning = m_Profile.m_fSprintSpeed;
    m_fWalkSpeedCrouching = m_Profile.m_fCrouchSpeed;
    m_fAirSpeed = m_Profile.m_fAirSpeed;
    m_fAirFriction = m_Profile.m_fAirFriction;
    m_fJumpImpulse = m_Profile.m_fJumpSpeed;
  }
  else
  {
    // no asset: the inherited character properties are the profile, the FPS extras keep their defaults
    m_Profile.m_fWalkSpeed = m_fWalkSpeedStanding;
    m_Profile.m_fSprintSpeed = m_fWalkSpeedRunning;
    m_Profile.m_fCrouchSpeed = m_fWalkSpeedCrouching;
    m_Profile.m_fAirSpeed = m_fAirSpeed;
    m_Profile.m_fAirFriction = m_fAirFriction;
    m_Profile.m_fJumpSpeed = m_fJumpImpulse;
  }
}

void plFpsCharacterComponent::DetermineConfig(Config& out_inputs)
{
  SUPER::DetermineConfig(out_inputs);

  // Coyote time and jump buffering are decided in UpdateCharacter; the base only allows standing jumps on solid ground.
  out_inputs.m_bAllowJump = m_uiInputJumpBit != 0;

  if (m_State == plFpsMovementState::Slide && GetGroundState() != GroundState::InAir)
  {
    out_inputs.m_vVelocity = m_vSlideDirection * m_fSlideSpeed;
    out_inputs.m_fMaxStepUp = 0.0f;
  }
}

bool plFpsCharacterComponent::TryStartSlide()
{
  if (!HasAbility(Ability::Slide) || !m_Profile.m_bSlideEnabled || m_State != plFpsMovementState::Sprint || !IsStandingOnGround() || m_fSlideCooldownRemaining > 0.0f)
    return false;

  if (UsesStamina() && m_fStamina < m_Profile.m_fStaminaSlideCost)
    return false;

  const float fSpeed = GetHorizontalSpeed();
  if (fSpeed < m_Profile.m_fSlideMinSpeed)
    return false;

  if (UsesStamina() && m_Profile.m_fStaminaSlideCost > 0.0f)
  {
    m_fStamina = plMath::Max(0.0f, m_fStamina - m_Profile.m_fStaminaSlideCost);
    m_fStaminaRegenTimer = m_Profile.m_fStaminaRegenDelay;
  }

  m_vSlideDirection = m_vMeasuredVelocity;
  m_vSlideDirection.z = 0.0f;
  m_vSlideDirection.NormalizeIfNotZero(GetOwner()->GetGlobalDirForwards()).IgnoreResult();
  m_fSlideSpeed = fSpeed + m_Profile.m_fSlideBoost;
  m_fSlideTime = 0.0f;

  SetState(plFpsMovementState::Slide);
  return true;
}

void plFpsCharacterComponent::SpawnMovementEffect(plStringView sSurfaceInteraction, const plPrefabResourceHandle& hFallback, const plVec3& vFootPosition)
{
  if (!sSurfaceInteraction.IsEmpty())
  {
    if (const plPhysicsWorldModuleInterface* pPhysics = GetWorld()->GetModuleReadOnly<plPhysicsWorldModuleInterface>())
    {
      plPhysicsCastResult hit;
      plPhysicsQueryParameters query(m_uiCollisionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
      if (pPhysics->Raycast(hit, vFootPosition + plVec3(0.0f, 0.0f, 0.15f), -plVec3::MakeAxisZ(), 0.45f, query) && hit.m_hSurface.IsValid())
      {
        plResourceLock<plSurfaceResource> pSurface(hit.m_hSurface, plResourceAcquireMode::AllowLoadingFallback);
        if (pSurface.GetAcquireResult() == plResourceAcquireResult::Final)
        {
          const plUInt16 uiTeam = GetOwner()->GetTeamID();
          if (pSurface->InteractWithSurface(GetWorld(), hit.m_hActorObject, hit.m_vPosition, hit.m_vNormal, -plVec3::MakeAxisZ(), plTempHashedString(sSurfaceInteraction), &uiTeam))
            return;
        }
      }
    }
  }

  plFpsUtils::SpawnEffect(GetWorld(), hFallback, plTransform(vFootPosition), GetOwner());
}

void plFpsCharacterComponent::UpdateLean(float fDelta)
{
  float fTarget = 0.0f;
  if (HasAbility(Ability::Lean) && m_Profile.m_fLeanMaxAngle > 0.0f && plMath::Abs(m_fLeanInput) > 0.01f && m_State != plFpsMovementState::Sprint && m_State != plFpsMovementState::Slide && m_State != plFpsMovementState::Ladder && m_State != plFpsMovementState::Mantle)
  {
    fTarget = m_fLeanInput;

    // Short lateral sphere-cast from eye height so leaning never clips the camera into a wall.
    if (m_Profile.m_fLeanOffset > 0.01f)
    {
      if (const plPhysicsWorldModuleInterface* pPhysics = GetWorld()->GetModuleReadOnly<plPhysicsWorldModuleInterface>())
      {
        const plVec3 vEye = GetOwner()->GetGlobalPosition() + plVec3(0.0f, 0.0f, IsCrouching() ? 0.9f : 1.55f);
        const plVec3 vRight = GetOwner()->GetGlobalDirRight();
        const plVec3 vDir = vRight * (fTarget > 0.0f ? 1.0f : -1.0f);
        plPhysicsCastResult hit;
        plPhysicsQueryParameters query(m_uiCollisionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
        if (pPhysics->SweepTestSphere(hit, 0.14f, vEye, vDir, m_Profile.m_fLeanOffset, query))
        {
          const float fAllowed = plMath::Saturate(hit.m_fDistance / m_Profile.m_fLeanOffset);
          fTarget *= fAllowed;
        }
      }
    }
  }

  const float fBlend = 1.0f - plMath::Exp(-plMath::Max(0.5f, m_Profile.m_fLeanSpeed) * fDelta);
  m_fLeanAmount = plMath::Lerp(m_fLeanAmount, fTarget, fBlend);
  if (plMath::Abs(m_fLeanAmount) < 0.001f && fTarget == 0.0f)
    m_fLeanAmount = 0.0f;

  if (m_fLeanAmount != m_fLeanSent)
  {
    m_fLeanSent = m_fLeanAmount;

    plMsgFpsViewFeedback msg;
    msg.m_Type = plFpsViewFeedbackType::Lean;
    msg.m_fValue = m_fLeanAmount;
    plFpsActorComponent::SendViewFeedback(GetOwner(), msg);
  }
}

bool plFpsCharacterComponent::TryStartLadder()
{
  if (!HasAbility(Ability::Ladder) || m_fLadderCooldown > 0.0f || m_vMoveInput.x < 0.1f)
    return false;

  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  if (pModule == nullptr)
    return false;

  const plFpsLadderComponent* pLadder = pModule->FindLadder(GetOwner()->GetGlobalPosition(), GetShapeRadius());
  if (pLadder == nullptr)
    return false;

  plVec3 vForward = GetOwner()->GetGlobalDirForwards();
  vForward.z = 0.0f;
  vForward.NormalizeIfNotZero(plVec3::MakeAxisX()).IgnoreResult();

  // only when facing the ladder, so walking past or backing into one does not grab it
  if (vForward.Dot(pLadder->GetClimbDirection()) < 0.5f)
    return false;

  m_hLadder = pLadder->GetHandle();
  m_fVelocityUp = 0.0f;
  m_vVelocityLateral.SetZero();
  SetState(plFpsMovementState::Ladder);
  return true;
}

void plFpsCharacterComponent::UpdateLadder()
{
  const plFpsLadderComponent* pLadder = nullptr;
  const plVec3 vFoot = GetOwner()->GetGlobalPosition();

  const bool bJumpOff = m_fJumpRequestAge <= m_Profile.m_fJumpBuffer;
  const bool bLetGo = !GetWorld()->TryGetComponent(m_hLadder, pLadder) || !pLadder->IsActiveAndSimulating() || bJumpOff ||
                      !pLadder->ContainsPoint(vFoot, GetShapeRadius() + 0.05f) || (m_vMoveInput.x < -0.1f && IsStandingOnGround() && vFoot.z <= pLadder->GetBottomHeight() + 0.2f);

  if (bLetGo)
  {
    if (pLadder != nullptr && bJumpOff)
    {
      // push off backwards
      const plVec3 vAway = -pLadder->GetClimbDirection() * 3.0f;
      m_vVelocityLateral.Set(vAway.x, vAway.y);
      m_fVelocityUp = 2.5f;
      m_fJumpRequestAge = 1000.0f;
    }

    m_hLadder.Invalidate();
    m_fLadderCooldown = 0.35f;
    SetState(plFpsMovementState::Fall);
    ResetInputState();
    return;
  }

  const plVec3 vClimbDir = pLadder->GetClimbDirection();
  const plVec3 vRight(-vClimbDir.y, vClimbDir.x, 0.0f);
  const float fSpeed = m_Profile.m_fLadderSpeed;

  plVec3 vVelocity = plVec3::MakeAxisZ() * (m_vMoveInput.x * fSpeed) + vRight * (m_vMoveInput.y * fSpeed * 0.5f);

  // near the top: step forward onto the ledge as well
  if (m_vMoveInput.x > 0.1f && vFoot.z > pLadder->GetTopHeight() - 0.3f)
  {
    vVelocity += vClimbDir * fSpeed;
  }
  else
  {
    // keep in contact with the ladder
    vVelocity += vClimbDir * 0.3f;
  }

  RawMoveWithVelocity(vVelocity, 0.0f, 0.0f);

  ApplyRotationZ();
  MoveHeadObject();
  ResetInputState();
}

bool plFpsCharacterComponent::TryStartMantle(float fMinHeight, float fMaxHeight)
{
  if (!HasAbility(Ability::Mantle) || !m_Profile.m_bMantleEnabled || m_vMoveInput.x < 0.3f)
    return false;

  const plPhysicsWorldModuleInterface* pPhysics = GetWorld()->GetModule<plPhysicsWorldModuleInterface>();
  if (pPhysics == nullptr)
    return false;

  const plVec3 vFoot = GetOwner()->GetGlobalPosition();
  plVec3 vForward = GetOwner()->GetGlobalDirForwards();
  vForward.z = 0.0f;
  if (vForward.NormalizeIfNotZero().Failed())
    return false;

  const float fRadius = GetShapeRadius();
  const float fReach = fRadius + m_Profile.m_fMantleReach;

  plPhysicsQueryParameters params(m_uiCollisionLayer, plPhysicsShapeType::Static);
  params.m_bIgnoreInitialOverlap = true;

  // something to climb onto in front, between knee and ledge height
  plPhysicsCastResult wall;
  if (!pPhysics->Raycast(wall, vFoot + plVec3(0, 0, fMinHeight * 0.75f), vForward, fReach, params))
    return false;

  // the top of it: probe down from above the highest ledge, just past the wall
  const plVec3 vProbeStart = vFoot + vForward * (wall.m_fDistance + fRadius * 0.6f) + plVec3(0, 0, fMaxHeight + 0.1f);
  plPhysicsCastResult top;
  if (!pPhysics->Raycast(top, vProbeStart, -plVec3::MakeAxisZ(), fMaxHeight + 0.1f - fMinHeight * 0.5f, params))
    return false;

  const float fLedgeHeight = top.m_vPosition.z - vFoot.z;
  if (fLedgeHeight < fMinHeight || fLedgeHeight > fMaxHeight || top.m_vNormal.z < 0.7f)
    return false;

  // room to stand up there: sweep the character's width upward so overhangs cannot clip the capsule
  const float fStandHeight = m_fCylinderHeightStand + 2.0f * fRadius;
  const float fSweepRadius = plMath::Max(0.05f, fRadius * 0.9f);
  const float fSweepDist = plMath::Max(0.05f, fStandHeight - 2.0f * fSweepRadius);
  plPhysicsCastResult ceiling;
  if (pPhysics->SweepTestSphere(ceiling, fSweepRadius, top.m_vPosition + plVec3(0, 0, fSweepRadius + 0.05f), plVec3::MakeAxisZ(), fSweepDist, params))
    return false;

  m_vMantleStart = vFoot;
  m_vMantleTarget = top.m_vPosition + plVec3(0, 0, 0.02f);
  m_fMantleTime = 0.0f;
  m_fVelocityUp = 0.0f;
  m_vVelocityLateral.SetZero();
  m_fJumpRequestAge = 1000.0f;

  SetState(plFpsMovementState::Mantle);
  return true;
}

void plFpsCharacterComponent::UpdateMantle()
{
  const float fDuration = plMath::Max(0.05f, m_Profile.m_fMantleDuration);
  const float fDelta = GetUpdateTimeDelta();
  m_fMantleTime += fDelta;

  const float t = plMath::Min(1.0f, m_fMantleTime / fDuration);

  // rise first, then move over the edge
  const float fRise = plMath::Min(1.0f, t / 0.6f);
  const float fOver = plMath::Clamp((t - 0.4f) / 0.6f, 0.0f, 1.0f);

  plVec3 vWanted = m_vMantleStart;
  vWanted.z = plMath::Lerp(m_vMantleStart.z, m_vMantleTarget.z, fRise * (2.0f - fRise));
  vWanted.x = plMath::Lerp(m_vMantleStart.x, m_vMantleTarget.x, fOver);
  vWanted.y = plMath::Lerp(m_vMantleStart.y, m_vMantleTarget.y, fOver);

  const plVec3 vVelocity = (vWanted - GetOwner()->GetGlobalPosition()) * GetInverseUpdateTimeDelta();
  RawMoveWithVelocity(vVelocity, 0.0f, 0.0f);

  if (t >= 1.0f || m_fMantleTime > fDuration * 2.0f)
  {
    m_fVelocityUp = 0.0f;
    SetState(plFpsMovementState::Idle);
  }

  ApplyRotationZ();
  MoveHeadObject();
  ResetInputState();
}

void plFpsCharacterComponent::SetSwimInput(const plVec3& vGlobalLookDir, bool bRise, bool bSink)
{
  m_vSwimLookDir = vGlobalLookDir;
  m_bSwimRise = bRise;
  m_bSwimSink = bSink;
}

float plFpsCharacterComponent::GetBreath() const
{
  if (m_Profile.m_fBreathTime <= 0.0f || m_fBreathLeft < 0.0f)
    return 1.0f;

  return plMath::Saturate(m_fBreathLeft / m_Profile.m_fBreathTime);
}

bool plFpsCharacterComponent::SampleWater(float& out_fFootDepth, plVec3& out_vFlow)
{
  // plasma.water provides this module; without it (or without water bodies) there is nothing to swim in
  const plWaterWorldModuleInterface* pWater = GetWorld()->GetModule<plWaterWorldModuleInterface>();
  if (pWater == nullptr)
    return false;

  plWaterSurfaceQuery query;
  query.m_vPosition = GetOwner()->GetGlobalPosition();
  query.m_fMaxVerticalDistance = 20.0f;

  plWaterSurfaceResult result;
  if (!pWater->TrySampleSurface(query, result))
    return false;

  out_fFootDepth = result.m_fDepth;

  // the current carries the character; the waves' up and down motion does not
  out_vFlow = result.m_vFlowVelocity;
  out_vFlow.z = 0.0f;
  return true;
}

bool plFpsCharacterComponent::UpdateSwim(float fFootDepth, const plVec3& vFlow)
{
  const float fFloatDepth = m_Profile.m_fSwimDepth;
  const bool bWasInWater = plFpsMovementState::IsInWater(m_State);

  // a little lower to leave than to enter, so the waves do not toggle it
  if (fFootDepth < (bWasInWater ? fFloatDepth - 0.3f : fFloatDepth))
  {
    if (bWasInWater)
    {
      m_vVelocityLateral = m_vSwimVelocity.GetAsVec2();
      m_fVelocityUp = 0.0f;
      SetState(plFpsMovementState::Walk);
    }

    return false;
  }

  if (!bWasInWater)
  {
    // falling in: keep some of the plunge, the water soaks up the rest
    m_vSwimVelocity = m_vMeasuredVelocity * 0.4f;
    m_vSwimVelocity.z = plMath::Clamp(m_vSwimVelocity.z, -3.0f, 1.0f);
  }

  const bool bJumpWanted = m_bSwimRise || m_fJumpRequestAge <= m_Profile.m_fJumpBuffer;

  // climbing out: jump at a ledge near the surface
  if (bJumpWanted && fFootDepth <= fFloatDepth + 0.4f && TryStartMantle(m_Profile.m_fMantleInAirMinHeight, fFloatDepth + m_Profile.m_fMantleMaxHeight * 0.6f))
  {
    m_vSwimVelocity.SetZero();
    UpdateMantle();
    return true;
  }

  plFpsMovementMath::SwimInput input;
  input.m_vMove = m_vMoveInput;
  input.m_vLookDir = m_vSwimLookDir;
  input.m_vBodyForward = GetOwner()->GetGlobalDirForwards();
  input.m_bSprint = m_bSprintInput;
  input.m_bRise = m_bSwimRise;
  input.m_bSink = m_bSwimSink || m_bCrouchInput;
  input.m_fFootDepth = fFootDepth;

  const plVec3 vTarget = plFpsMovementMath::ComputeSwimTarget(m_Profile, input);
  m_vSwimVelocity = plFpsMovementMath::StepSwimVelocity(m_Profile, m_vSwimVelocity, vTarget, fFootDepth, GetUpdateTimeDelta());

  RawMoveWithVelocity(m_vSwimVelocity + vFlow, 0.0f, 0.0f);

  m_fVelocityUp = 0.0f;
  m_vVelocityLateral = m_vSwimVelocity.GetAsVec2();
  m_fJumpRequestAge = 1000.0f;

  // under water once the eyes are: the eyes sit about half a radius below the top of the standing capsule
  const float fEyeHeight = m_fCylinderHeightStand + GetShapeRadius() * 1.5f;
  SetState(fFootDepth > fEyeHeight ? plFpsMovementState::Dive : plFpsMovementState::Swim);

  ApplyRotationZ();
  MoveHeadObject();
  ResetInputState();
  return true;
}

void plFpsCharacterComponent::UpdateBreath(float fDelta)
{
  if (m_fBreathLeft < 0.0f)
    m_fBreathLeft = m_Profile.m_fBreathTime;

  const float fDamage = plFpsMovementMath::StepBreath(m_Profile, m_State == plFpsMovementState::Dive, fDelta, m_fBreathLeft, m_fDrownTimer);
  if (fDamage <= 0.0f)
    return;

  // out of breath: bypasses armour and hit zones
  plMsgFpsDamage msg;
  msg.m_fDamage = fDamage;
  msg.m_vGlobalPosition = GetOwner()->GetGlobalPosition();
  msg.m_sSourceName = "Drowning";
  msg.m_bBypassArmor = true;
  GetOwner()->SendEventMessage(msg, this);
}

void plFpsCharacterComponent::UpdateCharacter()
{
  const float fDelta = GetUpdateTimeDelta();
  const plVec3 vStart = GetOwner()->GetGlobalPosition();
  const bool bWasGrounded = IsStandingOnGround();

  GatherAbilities();

  m_fLadderCooldown = plMath::Max(0.0f, m_fLadderCooldown - fDelta);
  m_fSlideCooldownRemaining = plMath::Max(0.0f, m_fSlideCooldownRemaining - fDelta);
  m_fLandingSpeed = 0.0f;

  float fFootDepth = 0.0f;
  plVec3 vFlow = plVec3::MakeZero();
  const bool bWater = HasAbility(Ability::Swim) && m_Profile.m_bSwimEnabled && m_State != plFpsMovementState::Ladder && m_State != plFpsMovementState::Mantle && SampleWater(fFootDepth, vFlow);
  m_bLastWaterValid = bWater;
  m_fLastFootDepth = fFootDepth;

  if (m_State == plFpsMovementState::Ladder)
  {
    UpdateLadder();
  }
  else if (m_State == plFpsMovementState::Mantle)
  {
    UpdateMantle();
  }
  else if (bWater && UpdateSwim(fFootDepth, vFlow))
  {
  }
  else
  {
    const bool bJumpWanted = m_fJumpRequestAge <= m_Profile.m_fJumpBuffer;

    // in the air any ledge pushed into is grabbed, a bit after leaving the ground so stepping off a kerb does not
    const bool bAirMantle = HasAbility(Ability::Mantle) && m_Profile.m_bMantleInAir && !IsStandingOnGround() && m_fTimeSinceGrounded > 0.1f;

    if (TryStartLadder())
    {
      UpdateLadder();
    }
    else if (bJumpWanted && TryStartMantle(m_Profile.m_fMantleMinHeight, m_Profile.m_fMantleMaxHeight))
    {
      UpdateMantle();
    }
    else if (bAirMantle && TryStartMantle(m_Profile.m_fMantleInAirMinHeight, m_Profile.m_fMantleMaxHeight))
    {
      UpdateMantle();
    }
    else
    {
      const bool bForward = m_vMoveInput.x > 0.5f;
      const bool bHasStamina = !UsesStamina() || m_fStamina > 0.0f;
      const bool bSprint = m_bSprintInput && bForward && bHasStamina;

      // stamina drain and regeneration
      if (UsesStamina())
      {
        if (bSprint && !m_bCrouchInput && m_State != plFpsMovementState::Slide && IsStandingOnGround())
        {
          m_fStamina = plMath::Max(0.0f, m_fStamina - m_Profile.m_fStaminaSprintDrain * fDelta);
          m_fStaminaRegenTimer = m_Profile.m_fStaminaRegenDelay;
        }
        else if (m_fStaminaRegenTimer > 0.0f)
        {
          m_fStaminaRegenTimer = plMath::Max(0.0f, m_fStaminaRegenTimer - fDelta);
        }
        else
        {
          m_fStamina = plMath::Min(m_Profile.m_fMaxStamina, m_fStamina + m_Profile.m_fStaminaRegen * fDelta);
        }
      }

      // Slope-aware slide with cooldown
      if (m_State == plFpsMovementState::Slide)
      {
        float fSlopeDot = 0.0f;
        if (m_Profile.m_fSlideSlopeAccel > 0.0f)
        {
          if (const plPhysicsWorldModuleInterface* pPhysics = GetWorld()->GetModuleReadOnly<plPhysicsWorldModuleInterface>())
          {
            plPhysicsCastResult groundHit;
            plPhysicsQueryParameters query(m_uiCollisionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
            if (pPhysics->Raycast(groundHit, vStart + plVec3(0.0f, 0.0f, 0.2f), -plVec3::MakeAxisZ(), 0.75f, query))
            {
              // Downhill slope normal tilts along m_vSlideDirection (+dot), uphill opposes it (-dot).
              fSlopeDot = plMath::Clamp(m_vSlideDirection.Dot(groundHit.m_vNormal), -0.85f, 0.85f);
            }
          }
        }

        const float fSlopeAccel = fSlopeDot * m_Profile.m_fSlideSlopeAccel;
        const float fTimeScale = (fSlopeDot > 0.1f && fSlopeAccel > m_Profile.m_fSlideFriction * 0.5f) ? 0.5f : 1.0f;
        m_fSlideTime += fDelta * fTimeScale;
        m_fSlideSpeed += (fSlopeAccel - m_Profile.m_fSlideFriction) * fDelta;
        const float fMaxSlideSpeed = (m_Profile.m_fSprintSpeed + m_Profile.m_fSlideBoost) * 1.5f;
        m_fSlideSpeed = plMath::Min(m_fSlideSpeed, fMaxSlideSpeed);

        if (!m_bCrouchInput || m_fSlideSpeed <= m_Profile.m_fCrouchSpeed || m_fSlideTime >= m_Profile.m_fSlideMaxDuration || !IsStandingOnGround())
        {
          m_fSlideCooldownRemaining = m_Profile.m_fSlideCooldown;
          SetState(IsStandingOnGround() ? plFpsMovementState::Crouch : plFpsMovementState::Fall);
        }
      }
      else if (m_bCrouchInput)
      {
        TryStartSlide();
      }

      const bool bCanJumpStamina = !UsesStamina() || m_fStamina >= m_Profile.m_fStaminaJumpCost * 0.25f;
      const bool bCanJump = (IsStandingOnGround() || m_fTimeSinceGrounded <= m_Profile.m_fCoyoteTime) && m_fVelocityUp <= 0.5f && bCanJumpStamina;
      const bool bJump = bJumpWanted && bCanJump;

      Move(m_vMoveInput.x, m_vMoveInput.y);

      if (bSprint && !m_bCrouchInput)
        Run();

      if (bJump)
      {
        if (UsesStamina() && m_Profile.m_fStaminaJumpCost > 0.0f)
        {
          m_fStamina = plMath::Max(0.0f, m_fStamina - m_Profile.m_fStaminaJumpCost);
          m_fStaminaRegenTimer = m_Profile.m_fStaminaRegenDelay;
        }
        Jump();
        m_fJumpRequestAge = 1000.0f;
        m_fTimeSinceGrounded = 1000.0f;
        SpawnMovementEffect("Jump", m_hJumpPrefab, vStart);

        plMsgFpsJumped jumped;
        GetOwner()->SendMessage(jumped);

        if (m_State == plFpsMovementState::Slide)
        {
          // keep the slide's momentum into the jump
          const plVec3 vCarry = m_vSlideDirection * m_fSlideSpeed;
          m_vVelocityLateral.Set(vCarry.x, vCarry.y);
          SetState(plFpsMovementState::Jump);
        }
      }
      else if (m_bCrouchInput || m_State == plFpsMovementState::Slide)
      {
        Crouch();
      }

      SUPER::UpdateCharacter();
    }
  }

  m_fJumpRequestAge += fDelta;

  // measure what actually happened
  const plVec3 vEnd = GetOwner()->GetGlobalPosition();
  if (m_bHasLastPosition && fDelta > 0.0f)
  {
    m_vMeasuredVelocity = (vEnd - vStart) / fDelta;
  }
  m_bHasLastPosition = true;

  if (IsStandingOnGround())
  {
    if (!bWasGrounded && m_fLastVerticalSpeed < -1.0f)
    {
      m_fLandingSpeed = -m_fLastVerticalSpeed;
      m_fStepDistance = 0.0f;
      SpawnMovementEffect("Land", m_hLandPrefab, vEnd);

      // Fall damage (bypasses armor & hit zones)
      const float fFallDamage = plFpsMovementMath::ComputeFallDamage(m_Profile, m_fLandingSpeed);
      if (fFallDamage > 0.0f)
      {
        plMsgFpsDamage fallMsg;
        fallMsg.m_fDamage = fFallDamage;
        fallMsg.m_sDamageType = m_Profile.m_sFallDamageType;
        fallMsg.m_sSourceName = "Fall";
        fallMsg.m_bBypassArmor = true;
        GetOwner()->SendEventMessage(fallMsg, this);
      }

      plMsgFpsViewFeedback landing;
      landing.m_Type = plFpsViewFeedbackType::Landing;
      landing.m_fValue = m_fLandingSpeed;
      plFpsActorComponent::SendViewFeedback(GetOwner(), landing);

      plMsgFpsLanded landed;
      landed.m_fSpeed = m_fLandingSpeed;
      GetOwner()->SendMessage(landed);
    }

    m_fTimeSinceGrounded = 0.0f;

    // a footstep every Footstep Distance walked on the ground (not while sliding)
    if (m_State != plFpsMovementState::Slide)
    {
      m_fStepDistance += (vEnd - vStart).GetAsVec2().GetLength();

      if (m_fStepDistance >= plMath::Max(0.2f, m_fFootstepDistance))
      {
        m_fStepDistance = 0.0f;
        SpawnMovementEffect("Footstep", m_hFootstepPrefab, vEnd);
      }
    }
  }
  else
  {
    m_fTimeSinceGrounded += fDelta;
  }

  m_fLastVerticalSpeed = m_vMeasuredVelocity.z;

  ResolveState(bWasGrounded);
  UpdateBreath(fDelta);
  UpdateLean(fDelta);

  if (m_bDebugDraw || cvar_FpsDebugMovement)
    DrawDebug();
}

void plFpsCharacterComponent::ResolveState(bool bWasGrounded)
{
  if (m_State == plFpsMovementState::Ladder || m_State == plFpsMovementState::Mantle || m_State == plFpsMovementState::Slide || plFpsMovementState::IsInWater(m_State))
    return;

  if (!IsStandingOnGround())
  {
    SetState(m_vMeasuredVelocity.z > 0.2f ? plFpsMovementState::Jump : plFpsMovementState::Fall);
    return;
  }

  if (IsCrouching())
  {
    SetState(plFpsMovementState::Crouch);
    return;
  }

  const float fSpeed = GetHorizontalSpeed();

  if (fSpeed < 0.3f)
  {
    SetState(plFpsMovementState::Idle);
  }
  else if (m_bSprintInput && m_vMoveInput.x > 0.5f && fSpeed > m_Profile.m_fWalkSpeed * 1.05f)
  {
    SetState(plFpsMovementState::Sprint);
  }
  else
  {
    SetState(plFpsMovementState::Walk);
  }
}

void plFpsCharacterComponent::SetState(plFpsMovementState::Enum state)
{
  if (m_State == state)
    return;

  plMsgFpsMovementStateChanged msg;
  msg.m_PreviousState = m_State;
  msg.m_State = state;

  m_State = state;
  GetOwner()->SendMessage(msg);
}

void plFpsCharacterComponent::DrawDebug() const
{
  plStringBuilder s;
  s.SetFormat("{}: {}  {} m/s  ground {}  z {}", GetOwner()->GetName(), plFpsMovementState::GetName(m_State), plArgF(GetHorizontalSpeed(), 1), IsStandingOnGround() ? "yes" : "no", plArgF(GetOwner()->GetGlobalPosition().z, 2));

  if (m_bLastWaterValid)
    s.AppendFormat("  water {} m  air {}", plArgF(m_fLastFootDepth, 2), plArgF(GetBreath(), 2));
  plDebugRenderer::DrawInfoText(GetWorld(), plDebugTextPlacement::TopRight, "FpsMovement", s, plColor::White);

  if (m_State == plFpsMovementState::Mantle)
  {
    plDebugRenderer::DrawLineSphere(GetWorld(), plBoundingSphere::MakeFromCenterAndRadius(plVec3::MakeZero(), 0.08f), plColor::Yellow, plTransform(m_vMantleTarget));
  }
}
