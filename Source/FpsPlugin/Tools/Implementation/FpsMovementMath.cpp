#include <FpsPlugin/FpsPCH.h>

#include <FpsPlugin/Character/FpsMovementProfile.h>
#include <FpsPlugin/Tools/FpsMovementMath.h>

float plFpsMovementMath::GetAirDistance(const plFpsMovementProfile& profile, float fStartSpeed, float fTime)
{
  const float fFriction = plMath::Min(0.999f, profile.m_fAirFriction);
  const float fAirSpeed = plMath::Min(profile.m_fAirSpeed, fStartSpeed);

  if (fFriction <= 0.0f)
    return fStartSpeed * fTime;

  // speed(t) = air + (start - air) * (1 - friction)^t, integrated over time
  const float fLog = plMath::Ln(1.0f - fFriction);
  return fAirSpeed * fTime + (fStartSpeed - fAirSpeed) * (plMath::Pow(1.0f - fFriction, fTime) - 1.0f) / fLog;
}

float plFpsMovementMath::GetJumpHeight(const plFpsMovementProfile& profile, float fTime)
{
  return profile.m_fJumpSpeed * fTime - 0.5f * Gravity * fTime * fTime;
}

plFpsMovementMath::JumpInfo plFpsMovementMath::ComputeJump(const plFpsMovementProfile& profile, float fStartSpeed)
{
  JumpInfo info;
  info.m_fStartSpeed = fStartSpeed;
  info.m_fAirTime = 2.0f * profile.m_fJumpSpeed / Gravity;
  info.m_fApexTime = info.m_fAirTime * 0.5f;
  info.m_fApexHeight = profile.m_fJumpSpeed * profile.m_fJumpSpeed / (2.0f * Gravity);
  info.m_fRange = GetAirDistance(profile, fStartSpeed, info.m_fAirTime);
  info.m_fCoyoteDistance = fStartSpeed * profile.m_fCoyoteTime;
  return info;
}

plFpsMovementMath::SlideInfo plFpsMovementMath::ComputeSlide(const plFpsMovementProfile& profile)
{
  SlideInfo info;

  if (!profile.m_bSlideEnabled)
  {
    info.m_Outcome = SlideOutcome::Disabled;
    return info;
  }

  // plFpsCharacterComponent starts no slide below Slide Min Speed
  if (profile.m_fSprintSpeed < profile.m_fSlideMinSpeed)
  {
    info.m_Outcome = SlideOutcome::TooSlow;
    return info;
  }

  info.m_Outcome = SlideOutcome::Slides;
  info.m_fStartSpeed = profile.m_fSprintSpeed + profile.m_fSlideBoost;

  // it ends at Crouch Speed or after Slide Max Duration, whichever comes first
  const float fToCrouch = profile.m_fSlideFriction > 0.0f ? plMath::Max(0.0f, info.m_fStartSpeed - profile.m_fCrouchSpeed) / profile.m_fSlideFriction : plMath::MaxValue<float>();
  info.m_bSlowedToCrouch = fToCrouch <= profile.m_fSlideMaxDuration;
  info.m_fDuration = plMath::Min(fToCrouch, profile.m_fSlideMaxDuration);
  info.m_fDistance = GetSlideDistance(profile, info, info.m_fDuration);
  info.m_fEndSpeed = info.m_fStartSpeed - profile.m_fSlideFriction * info.m_fDuration;
  return info;
}

float plFpsMovementMath::GetSlideDistance(const plFpsMovementProfile& profile, const SlideInfo& slide, float fTime)
{
  const float t = plMath::Clamp(fTime, 0.0f, slide.m_fDuration);
  return slide.m_fStartSpeed * t - 0.5f * profile.m_fSlideFriction * t * t;
}

plFpsMovementMath::MantleOutcome plFpsMovementMath::CheckMantle(const plFpsMovementProfile& profile, float fHeight, float fDistance, float& out_fBy)
{
  out_fBy = 0.0f;

  if (!profile.m_bMantleEnabled)
    return MantleOutcome::Disabled;

  if (fHeight > profile.m_fMantleMaxHeight)
  {
    out_fBy = fHeight - profile.m_fMantleMaxHeight;
    return MantleOutcome::TooHigh;
  }

  if (fHeight < profile.m_fMantleMinHeight)
  {
    out_fBy = profile.m_fMantleMinHeight - fHeight;
    return MantleOutcome::TooLow;
  }

  if (fDistance > profile.m_fMantleReach)
  {
    out_fBy = fDistance - profile.m_fMantleReach;
    return MantleOutcome::TooFar;
  }

  return MantleOutcome::Mantles;
}

float plFpsMovementMath::GetHighestReachableLedge(const plFpsMovementProfile& profile)
{
  if (!profile.m_bMantleEnabled)
    return 0.0f;

  if (!profile.m_bMantleInAir)
    return profile.m_fMantleMaxHeight;

  return ComputeJump(profile, profile.m_fWalkSpeed).m_fApexHeight + profile.m_fMantleMaxHeight;
}

plVec3 plFpsMovementMath::ComputeSwimTarget(const plFpsMovementProfile& profile, const SwimInput& input)
{
  const float fFloatDepth = profile.m_fSwimDepth;

  plVec3 vFlatForward = input.m_vBodyForward;
  vFlatForward.z = 0.0f;
  vFlatForward.NormalizeIfNotZero(plVec3::MakeAxisX()).IgnoreResult();

  // +X forward, +Y right
  const plVec3 vRight(-vFlatForward.y, vFlatForward.x, 0.0f);

  plVec3 vSwimForward = vFlatForward;
  if (!input.m_vLookDir.IsZero(0.01f))
  {
    vSwimForward = input.m_vLookDir;
    vSwimForward.NormalizeIfNotZero(vFlatForward).IgnoreResult();

    // at the surface, swimming forward stays level unless looking clearly down
    if (input.m_fFootDepth <= fFloatDepth + 0.15f && vSwimForward.z > -0.4f && vSwimForward.z < 0.0f)
    {
      vSwimForward.z = 0.0f;
      vSwimForward.NormalizeIfNotZero(vFlatForward).IgnoreResult();
    }
  }

  plVec3 vWish = vSwimForward * input.m_vMove.x + vRight * input.m_vMove.y;
  if (vWish.GetLengthSquared() > 1.0f)
    vWish.Normalize();

  const bool bSprint = input.m_bSprint && input.m_vMove.x > 0.5f;
  plVec3 vTarget = vWish * (bSprint ? profile.m_fSwimSprintSpeed : profile.m_fSwimSpeed);

  if (input.m_bRise)
    vTarget.z += profile.m_fSwimVerticalSpeed;
  if (input.m_bSink)
    vTarget.z -= profile.m_fSwimVerticalSpeed;

  // without input the body floats back up to the surface; so does a swimmer that only steers flat (AI gives no look
  // direction), so it swims at the surface instead of walking along the bottom
  const bool bFlatSwimmer = input.m_vLookDir.IsZero(0.01f);
  if (!input.m_bRise && !input.m_bSink && (vWish.IsZero(0.1f) || bFlatSwimmer))
    vTarget.z += plMath::Clamp((input.m_fFootDepth - fFloatDepth) * 0.6f, 0.0f, 0.8f);

  return vTarget;
}

plVec3 plFpsMovementMath::StepSwimVelocity(const plFpsMovementProfile& profile, const plVec3& vVelocity, const plVec3& vTarget, float fFootDepth, float fDelta)
{
  plVec3 vResult = plMath::Lerp(vVelocity, vTarget, plMath::Min(1.0f, 5.0f * fDelta));

  // swimming does not lift the body out of the water: above the float depth it is pulled back down
  vResult.z = plMath::Min(vResult.z, (fFootDepth - profile.m_fSwimDepth) * 4.0f);
  return vResult;
}

float plFpsMovementMath::StepBreath(const plFpsMovementProfile& profile, bool bUnderWater, float fDelta, float& inout_fBreathLeft, float& inout_fDrownTimer)
{
  const float fBreathTime = profile.m_fBreathTime;

  if (!bUnderWater || fBreathTime <= 0.0f)
  {
    // a few seconds at the surface fill the lungs again
    inout_fBreathLeft = plMath::Min(fBreathTime, inout_fBreathLeft + fDelta * fBreathTime / 3.0f);
    inout_fDrownTimer = 0.0f;
    return 0.0f;
  }

  inout_fBreathLeft = plMath::Max(0.0f, inout_fBreathLeft - fDelta);
  if (inout_fBreathLeft > 0.0f || profile.m_fDrownDamagePerSecond <= 0.0f)
    return 0.0f;

  inout_fDrownTimer += fDelta;
  if (inout_fDrownTimer < 1.0f)
    return 0.0f;

  inout_fDrownTimer -= 1.0f;
  return profile.m_fDrownDamagePerSecond;
}

float plFpsMovementMath::ComputeFallDamage(const plFpsMovementProfile& profile, float fLandingSpeed)
{
  if (profile.m_fFallDamageMax <= 0.0f || fLandingSpeed <= profile.m_fFallDamageMinSpeed)
    return 0.0f;

  const float fSpan = profile.m_fFallDamageMaxSpeed - profile.m_fFallDamageMinSpeed;
  if (fSpan <= 0.001f)
    return profile.m_fFallDamageMax;

  const float fFraction = plMath::Saturate((fLandingSpeed - profile.m_fFallDamageMinSpeed) / fSpan);
  return fFraction * profile.m_fFallDamageMax;
}

float plFpsMovementMath::ComputeFallSafeHeight(const plFpsMovementProfile& profile)
{
  const float v = plMath::Max(0.0f, profile.m_fFallDamageMinSpeed);
  return (v * v) / (2.0f * Gravity);
}

float plFpsMovementMath::ComputeFallLethalHeight(const plFpsMovementProfile& profile)
{
  const float v = plMath::Max(profile.m_fFallDamageMinSpeed, profile.m_fFallDamageMaxSpeed);
  return (v * v) / (2.0f * Gravity);
}

plFpsMovementMath::SlideInfo plFpsMovementMath::ComputeSlideOnSlope(const plFpsMovementProfile& profile, float fSlopeDegrees)
{
  SlideInfo info;
  if (!profile.m_bSlideEnabled)
  {
    info.m_Outcome = SlideOutcome::Disabled;
    return info;
  }
  if (profile.m_fSprintSpeed < profile.m_fSlideMinSpeed)
  {
    info.m_Outcome = SlideOutcome::TooSlow;
    return info;
  }

  info.m_Outcome = SlideOutcome::Slides;
  info.m_fStartSpeed = profile.m_fSprintSpeed + profile.m_fSlideBoost;

  const float fSlopeSin = plMath::Sin(plAngle::MakeFromDegree(plMath::Clamp(fSlopeDegrees, -60.0f, 60.0f)));
  const float fNetDecel = profile.m_fSlideFriction - fSlopeSin * profile.m_fSlideSlopeAccel;
  const float fMaxDuration = fSlopeSin > 0.1f ? profile.m_fSlideMaxDuration * 2.0f : profile.m_fSlideMaxDuration;

  if (fNetDecel <= 0.01f)
  {
    // Downhill steep enough to sustain or accelerate the slide up to max extended duration.
    info.m_bSlowedToCrouch = false;
    info.m_fDuration = fMaxDuration;
    const float fAccel = -fNetDecel;
    info.m_fEndSpeed = plMath::Min(info.m_fStartSpeed + fAccel * info.m_fDuration, info.m_fStartSpeed * 1.5f);
    info.m_fDistance = 0.5f * (info.m_fStartSpeed + info.m_fEndSpeed) * info.m_fDuration;
    return info;
  }

  const float fToCrouch = plMath::Max(0.0f, info.m_fStartSpeed - profile.m_fCrouchSpeed) / fNetDecel;
  info.m_bSlowedToCrouch = fToCrouch <= fMaxDuration;
  info.m_fDuration = plMath::Min(fToCrouch, fMaxDuration);
  info.m_fEndSpeed = info.m_fStartSpeed - fNetDecel * info.m_fDuration;
  info.m_fDistance = info.m_fStartSpeed * info.m_fDuration - 0.5f * fNetDecel * info.m_fDuration * info.m_fDuration;
  return info;
}
