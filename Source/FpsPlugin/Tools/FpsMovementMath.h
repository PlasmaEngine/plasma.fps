#pragma once

#include <Foundation/Math/Vec2.h>
#include <Foundation/Math/Vec3.h>
#include <FpsPlugin/FpsDLL.h>

class plFpsMovementProfile;

/// \brief The maths behind the editor's Movement Profile view: how far a jump carries, how far a slide goes and
/// whether a ledge can be mantled, from a plFpsMovementProfile alone.
///
/// The jump uses gravity 9.81 and the air model of the profile: the horizontal speed eases from the run-up speed
/// towards Air Speed, losing Air Friction of the difference per second. The slide starts at Sprint Speed + Slide Boost
/// and loses Slide Friction per second until Crouch Speed or Slide Max Duration, as plFpsCharacterComponent does.
namespace plFpsMovementMath
{
  inline constexpr float Gravity = 9.81f;

  /// Horizontal distance covered in the air \a fTime seconds after leaving the ground at \a fStartSpeed.
  PL_FPS_DLL float GetAirDistance(const plFpsMovementProfile& profile, float fStartSpeed, float fTime);

  /// Height above the take-off point \a fTime seconds into a jump.
  PL_FPS_DLL float GetJumpHeight(const plFpsMovementProfile& profile, float fTime);

  struct PL_FPS_DLL JumpInfo
  {
    float m_fStartSpeed = 0.0f;
    float m_fAirTime = 0.0f;        ///< back on the take-off height
    float m_fApexHeight = 0.0f;
    float m_fApexTime = 0.0f;
    float m_fRange = 0.0f;          ///< the gap it clears, in metres
    float m_fCoyoteDistance = 0.0f; ///< how far past the edge a jump still works
  };

  /// \brief A jump on flat ground from a run-up at \a fStartSpeed (Walk Speed or Sprint Speed).
  PL_FPS_DLL JumpInfo ComputeJump(const plFpsMovementProfile& profile, float fStartSpeed);

  enum class SlideOutcome : plUInt8
  {
    Slides,
    Disabled,      ///< Slide Enabled is off
    TooSlow,       ///< Sprint Speed is below Slide Min Speed
  };

  struct PL_FPS_DLL SlideInfo
  {
    SlideOutcome m_Outcome = SlideOutcome::Disabled;
    float m_fStartSpeed = 0.0f;
    float m_fDuration = 0.0f;
    float m_fDistance = 0.0f;
    float m_fEndSpeed = 0.0f;

    /// True when the slide slowed to Crouch Speed, false when Slide Max Duration ended it.
    bool m_bSlowedToCrouch = false;
  };

  /// \brief A slide started from a sprint on flat ground.
  PL_FPS_DLL SlideInfo ComputeSlide(const plFpsMovementProfile& profile);

  /// Distance slid after \a fTime seconds of \a slide (clamped to its duration).
  PL_FPS_DLL float GetSlideDistance(const plFpsMovementProfile& profile, const SlideInfo& slide, float fTime);

  enum class MantleOutcome : plUInt8
  {
    Mantles,
    Disabled,  ///< Mantle Enabled is off
    TooHigh,   ///< above Mantle Max Height
    TooLow,    ///< below Mantle Min Height: walk or step over it
    TooFar,    ///< further from the capsule than Mantle Reach
  };

  /// \brief Whether a ledge \a fHeight above the feet and \a fDistance in front of the capsule can be mantled.
  /// \a out_fBy is how far it misses (metres) for TooHigh, TooLow and TooFar.
  PL_FPS_DLL MantleOutcome CheckMantle(const plFpsMovementProfile& profile, float fHeight, float fDistance, float& out_fBy);

  /// \brief The highest ledge (above the take-off ground) a character reaches: Mantle Max Height standing, or the
  /// jump's apex plus Mantle Max Height when Mantle In Air grabs ledges mid-jump.
  PL_FPS_DLL float GetHighestReachableLedge(const plFpsMovementProfile& profile);

  struct PL_FPS_DLL SwimInput
  {
    plVec2 m_vMove = plVec2::MakeZero();             ///< forward, right (-1 to 1)
    plVec3 m_vLookDir = plVec3::MakeZero();          ///< global; zero swims level
    plVec3 m_vBodyForward = plVec3(1.0f, 0.0f, 0.0f); ///< the character's facing, flattened
    bool m_bSprint = false;
    bool m_bRise = false;
    bool m_bSink = false;
    float m_fFootDepth = 0.0f; ///< positive below the surface
  };

  /// \brief The velocity a swimmer wants: along the look direction (level at the surface unless looking clearly down),
  /// plus rising and sinking, plus floating back up when there is no input or no look direction (AI).
  PL_FPS_DLL plVec3 ComputeSwimTarget(const plFpsMovementProfile& profile, const SwimInput& input);

  /// \brief Eases \a vVelocity toward \a vTarget and keeps the body from leaving the water: the feet settle at Swim
  /// Depth.
  PL_FPS_DLL plVec3 StepSwimVelocity(const plFpsMovementProfile& profile, const plVec3& vVelocity, const plVec3& vTarget, float fFootDepth, float fDelta);

  /// \brief Advances breath (seconds left) and the drowning timer by \a fDelta. Returns the drowning damage dealt in this
  /// step (Drown Damage Per Second, once per second without air, otherwise 0).
  PL_FPS_DLL float StepBreath(const plFpsMovementProfile& profile, bool bUnderWater, float fDelta, float& inout_fBreathLeft, float& inout_fDrownTimer);

  /// \brief Fall damage dealt for a vertical landing speed (m/s). Zero when speed <= FallDamageMinSpeed or FallDamageMax <= 0.
  PL_FPS_DLL float ComputeFallDamage(const plFpsMovementProfile& profile, float fLandingSpeed);

  /// \brief Drop height (m) corresponding to FallDamageMinSpeed (highest safe drop).
  PL_FPS_DLL float ComputeFallSafeHeight(const plFpsMovementProfile& profile);

  /// \brief Drop height (m) corresponding to FallDamageMaxSpeed (lethal / max-damage drop).
  PL_FPS_DLL float ComputeFallLethalHeight(const plFpsMovementProfile& profile);

  /// \brief Slide performance on a slope of \a fSlopeDegrees (positive = downhill, negative = uphill).
  PL_FPS_DLL SlideInfo ComputeSlideOnSlope(const plFpsMovementProfile& profile, float fSlopeDegrees);
} // namespace plFpsMovementMath
