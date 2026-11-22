#include <FpsPlugin/FpsPCH.h>

#include <Core/Interfaces/PhysicsWorldModule.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Character/FpsLadderComponent.h>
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
    PL_SCRIPT_FUNCTION_PROPERTY(IsSwimming),
    PL_SCRIPT_FUNCTION_PROPERTY(GetBreath),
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
  if (!m_Profile.m_bSlideEnabled || m_State != plFpsMovementState::Sprint || !IsStandingOnGround())
    return false;

  const float fSpeed = GetHorizontalSpeed();
  if (fSpeed < m_Profile.m_fSlideMinSpeed)
    return false;

  m_vSlideDirection = m_vMeasuredVelocity;
  m_vSlideDirection.z = 0.0f;
  m_vSlideDirection.NormalizeIfNotZero(GetOwner()->GetGlobalDirForwards()).IgnoreResult();
  m_fSlideSpeed = fSpeed + m_Profile.m_fSlideBoost;
  m_fSlideTime = 0.0f;

  SetState(plFpsMovementState::Slide);
  return true;
}

bool plFpsCharacterComponent::TryStartLadder()
{
  if (m_fLadderCooldown > 0.0f || m_vMoveInput.x < 0.1f)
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
  if (!m_Profile.m_bMantleEnabled || m_vMoveInput.x < 0.3f)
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

  // room to stand up there
  const float fStandHeight = m_fCylinderHeightStand + 2.0f * fRadius;
  plPhysicsCastResult ceiling;
  if (pPhysics->Raycast(ceiling, top.m_vPosition + plVec3(0, 0, 0.05f), plVec3::MakeAxisZ(), fStandHeight, params))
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

  // out of breath: through the health component like any other damage
  plMsgFpsDamage msg;
  msg.m_fDamage = fDamage;
  msg.m_vGlobalPosition = GetOwner()->GetGlobalPosition();
  msg.m_sSourceName = "Drowning";
  GetOwner()->SendEventMessage(msg, this);
}

void plFpsCharacterComponent::UpdateCharacter()
{
  const float fDelta = GetUpdateTimeDelta();
  const plVec3 vStart = GetOwner()->GetGlobalPosition();
  const bool bWasGrounded = IsStandingOnGround();

  m_fLadderCooldown = plMath::Max(0.0f, m_fLadderCooldown - fDelta);
  m_fLandingSpeed = 0.0f;

  float fFootDepth = 0.0f;
  plVec3 vFlow = plVec3::MakeZero();
  const bool bWater = m_Profile.m_bSwimEnabled && m_State != plFpsMovementState::Ladder && m_State != plFpsMovementState::Mantle && SampleWater(fFootDepth, vFlow);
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
    const bool bAirMantle = m_Profile.m_bMantleInAir && !IsStandingOnGround() && m_fTimeSinceGrounded > 0.1f;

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
      const bool bSprint = m_bSprintInput && bForward;

      // slide
      if (m_State == plFpsMovementState::Slide)
      {
        m_fSlideTime += fDelta;
        m_fSlideSpeed -= m_Profile.m_fSlideFriction * fDelta;

        if (!m_bCrouchInput || m_fSlideSpeed <= m_Profile.m_fCrouchSpeed || m_fSlideTime >= m_Profile.m_fSlideMaxDuration || !IsStandingOnGround())
        {
          SetState(IsStandingOnGround() ? plFpsMovementState::Crouch : plFpsMovementState::Fall);
        }
      }
      else if (m_bCrouchInput)
      {
        TryStartSlide();
      }

      const bool bCanJump = (IsStandingOnGround() || m_fTimeSinceGrounded <= m_Profile.m_fCoyoteTime) && m_fVelocityUp <= 0.5f;
      const bool bJump = bJumpWanted && bCanJump;

      Move(m_vMoveInput.x, m_vMoveInput.y);

      if (bSprint && !m_bCrouchInput)
        Run();

      if (bJump)
      {
        Jump();
        m_fJumpRequestAge = 1000.0f;
        m_fTimeSinceGrounded = 1000.0f;
        plFpsUtils::SpawnEffect(GetWorld(), m_hJumpPrefab, plTransform(vStart), GetOwner());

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
      plFpsUtils::SpawnEffect(GetWorld(), m_hLandPrefab, plTransform(vEnd), GetOwner());
    }

    m_fTimeSinceGrounded = 0.0f;

    // a footstep every Footstep Distance walked on the ground (not while sliding)
    if (m_hFootstepPrefab.IsValid() && m_State != plFpsMovementState::Slide)
    {
      m_fStepDistance += (vEnd - vStart).GetAsVec2().GetLength();

      if (m_fStepDistance >= plMath::Max(0.2f, m_fFootstepDistance))
      {
        m_fStepDistance = 0.0f;
        plFpsUtils::SpawnEffect(GetWorld(), m_hFootstepPrefab, plTransform(vEnd), GetOwner());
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
