#pragma once

#include <FpsPlugin/Character/FpsMovementProfile.h>
#include <FpsPlugin/Core/FpsTypes.h>

// The Jolt plugin's headers rely on the Jolt types its PCH includes (plasma.networking does the same).
#include <JoltPlugin/JoltPluginPCH.h>

#include <JoltPlugin/Character/JoltDefaultCharacterComponent.h>

class plFpsLadderComponent;

using plFpsCharacterComponentManager = plComponentManager<class plFpsCharacterComponent, plBlockStorageType::FreeList>;

/// \brief The FPS character: the Jolt default character plus sprint, slide, coyote time, jump buffering, ladders and
/// mantling, with a movement state the rest of the framework reads.
///
/// Steer it with SetMoveInput, SetSprint, SetCrouch and RequestJump every frame: a player controller does that from
/// input, AI from its behaviour. Speeds come from the Movement Profile asset when one is set, otherwise from the
/// inherited properties. Slide, mantle, ladders, swimming, lean and stamina only work with their ability components
/// (plFpsSlideAbilityComponent and the others) on the same object.
///
/// Raises plMsgFpsMovementStateChanged, plMsgFpsJumped and plMsgFpsLanded on its object.
class PL_FPS_DLL plFpsCharacterComponent : public plJoltDefaultCharacterComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsCharacterComponent, plJoltDefaultCharacterComponent, plFpsCharacterComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;

  //////////////////////////////////////////////////////////////////////////
  // plJoltDefaultCharacterComponent

protected:
  virtual void DetermineConfig(Config& out_inputs) override;
  virtual void UpdateCharacter() override;
  virtual void ApplyRotationZ() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsCharacterComponent

public:
  plFpsCharacterComponent();
  ~plFpsCharacterComponent();

  void SetMovementProfileFile(plStringView sFile); // [ property ]
  plStringView GetMovementProfileFile() const;     // [ property ]

  /// \brief Forward (+) / back (-) and right (+) / left (-), each -1 to 1. Hold it every frame.
  void SetMoveInput(float fForward, float fRight); // [ scriptable ]

  /// \brief Sprint while moving forward. Hold it every frame.
  void SetSprint(bool bSprint); // [ scriptable ]

  /// \brief Crouch (or slide, when sprinting). Hold it every frame.
  void SetCrouch(bool bCrouch); // [ scriptable ]

  /// \brief Jumps now or, within the jump buffer, on landing. Also climbs a ledge in reach, and lets go of a ladder.
  void RequestJump(); // [ scriptable ]

  /// \brief Turns the character around Z. Positive turns left.
  void AddYaw(plAngle yaw);

  /// \brief Turns the character around Z by \a fDegrees. Positive turns left.
  void AddYawDegrees(float fDegrees) { AddYaw(plAngle::MakeFromDegree(fDegrees)); } // [ scriptable ]

  /// \brief Sets the character's velocity now, for jump pads, double jumps and knock-backs. It leaves the ground.
  void Launch(const plVec3& vVelocity); // [ scriptable ]

  /// \brief Whether the character stands on the ground.
  bool IsGrounded() const { return IsStandingOnGround(); } // [ scriptable ]

  /// \brief Swimming input: where the character looks (forward swims that way, so looking down dives), and whether it
  /// rises (Jump held) or sinks (Crouch held). Hold it every frame. Without a look direction swimming stays level.
  void SetSwimInput(const plVec3& vGlobalLookDir, bool bRise, bool bSink);

  /// \brief Whether the character is in water deep enough to swim (state Swim or Dive).
  bool IsSwimming() const { return plFpsMovementState::IsInWater(m_State); } // [ scriptable ]

  /// \brief Breath left, 1 when full. Only drops while diving.
  float GetBreath() const; // [ scriptable ]

  plFpsMovementState::Enum GetMovementState() const { return m_State; } // [ scriptable ]
  plInt32 GetMovementStateInt() const { return m_State; }                // [ scriptable ]

  /// \brief Horizontal speed in metres per second, measured from the last update.
  float GetHorizontalSpeed() const { return m_vMeasuredVelocity.GetAsVec2().GetLength(); } // [ scriptable ]
  const plVec3& GetMeasuredVelocity() const { return m_vMeasuredVelocity; }

  /// \brief The velocity in metres per second, measured from the last update.
  plVec3 GetVelocity() const { return m_vMeasuredVelocity; } // [ scriptable ]

  /// \brief How fast the character fell in the frame it landed (positive), or zero.
  float GetLandingSpeed() const { return m_fLandingSpeed; }

  /// \brief The profile in use: the asset's, or one built from the inherited properties.
  const plFpsMovementProfile& GetProfile() const { return m_Profile; }

  /// \brief Moves the character to \a vPosition as a fresh start: no mantle, slide, ladder or swim carries over, the
  /// measured speed is zero and the breath is full. Game modes respawn players with it.
  void RespawnAt(const plVec3& vPosition); // [ scriptable ]

  /// Draws the movement state, speed and ledge checks (cvar Fps.Debug.Movement does this for every character).
  bool m_bDebugDraw = false; // [ property ]

  /// Effect prefabs (sounds, dust): one at the feet every Footstep Distance walked on the ground, one when a jump
  /// starts and one on landing.
  plPrefabResourceHandle m_hFootstepPrefab;
  plPrefabResourceHandle m_hJumpPrefab;
  plPrefabResourceHandle m_hLandPrefab;
  float m_fFootstepDistance = 1.7f; // [ property ]

  void SetFootstepPrefabFile(plStringView sFile) { m_hFootstepPrefab = plFpsUtils::LoadEffectPrefab(sFile); } // [ property ]
  plStringView GetFootstepPrefabFile() const { return plFpsUtils::GetResourceId(m_hFootstepPrefab); }           // [ property ]
  void SetJumpPrefabFile(plStringView sFile) { m_hJumpPrefab = plFpsUtils::LoadEffectPrefab(sFile); }         // [ property ]
  plStringView GetJumpPrefabFile() const { return plFpsUtils::GetResourceId(m_hJumpPrefab); }                   // [ property ]
  void SetLandPrefabFile(plStringView sFile) { m_hLandPrefab = plFpsUtils::LoadEffectPrefab(sFile); }         // [ property ]
  plStringView GetLandPrefabFile() const { return plFpsUtils::GetResourceId(m_hLandPrefab); }                   // [ property ]

  /// \brief Stamina accessors (the fraction is 1 when MaxStamina == 0). Stamina only counts with a
  /// plFpsStaminaAbilityComponent.
  float GetStamina() const { return m_fStamina; }
  void AddStamina(float fAmount) { m_fStamina = plMath::Clamp(m_fStamina + fAmount, 0.0f, plMath::Max(0.0f, m_Profile.m_fMaxStamina)); }
  float GetMaxStamina() const { return m_Profile.m_fMaxStamina; }
  float GetStaminaFraction() const { return m_Profile.m_fMaxStamina > 0.0f ? plMath::Saturate(m_fStamina / m_Profile.m_fMaxStamina) : 1.0f; }

  /// \brief Tactical lean input (-1 left, 0 upright, +1 right) and current smoothed wall-cleared lean amount.
  void SetLeanInput(float fLean) { m_fLeanInput = plMath::Clamp(fLean, -1.0f, 1.0f); }
  float GetLeanAmount() const { return m_fLeanAmount; }

  /// \brief Remaining slide cooldown in seconds.
  float GetSlideCooldownRemaining() const { return m_fSlideCooldownRemaining; }

private:
  struct Ability
  {
    enum Enum : plUInt8
    {
      Slide = PL_BIT(0),
      Mantle = PL_BIT(1),
      Ladder = PL_BIT(2),
      Swim = PL_BIT(3),
      Lean = PL_BIT(4),
      Stamina = PL_BIT(5),
    };
  };

  /// Reads which ability components are on the object (once per update).
  void GatherAbilities();
  bool HasAbility(Ability::Enum ability) const { return (m_uiAbilities & ability) != 0; }
  bool UsesStamina() const { return HasAbility(Ability::Stamina) && m_Profile.m_fMaxStamina > 0.0f; }

  plUInt8 m_uiAbilities = 0;
  float m_fLeanSent = 0.0f;

  void ApplyProfile();
  void SetState(plFpsMovementState::Enum state);
  void ResolveState(bool bWasGrounded);
  bool TryStartLadder();
  void UpdateLadder();
  bool TryStartMantle(float fMinHeight, float fMaxHeight);
  void UpdateMantle();
  bool SampleWater(float& out_fFootDepth, plVec3& out_vFlow);
  bool UpdateSwim(float fFootDepth, const plVec3& vFlow);
  void UpdateBreath(float fDelta);
  bool TryStartSlide();
  void SpawnMovementEffect(plStringView sSurfaceInteraction, const plPrefabResourceHandle& hFallback, const plVec3& vFootPosition);
  void UpdateLean(float fDelta);
  void DrawDebug() const;

  plFpsMovementProfileResourceHandle m_hProfile;
  plFpsMovementProfile m_Profile;

  // input, held for one update
  plVec2 m_vMoveInput = plVec2::MakeZero();
  bool m_bSprintInput = false;
  bool m_bCrouchInput = false;
  float m_fJumpRequestAge = 1000.0f;

  plFpsMovementState::Enum m_State = plFpsMovementState::Idle;
  float m_fTimeSinceGrounded = 0.0f;
  plVec3 m_vMeasuredVelocity = plVec3::MakeZero();
  plVec3 m_vLastPosition = plVec3::MakeZero();
  bool m_bHasLastPosition = false;
  float m_fLandingSpeed = 0.0f;
  float m_fLastVerticalSpeed = 0.0f;

  // slide
  plVec3 m_vSlideDirection = plVec3::MakeZero();
  float m_fSlideSpeed = 0.0f;
  float m_fSlideTime = 0.0f;
  float m_fSlideCooldownRemaining = 0.0f;

  // stamina & lean
  float m_fStamina = 0.0f;
  float m_fStaminaRegenTimer = 0.0f;
  float m_fLeanInput = 0.0f;
  float m_fLeanAmount = 0.0f;

  // ladder
  plComponentHandle m_hLadder;
  float m_fLadderCooldown = 0.0f;

  // mantle
  plVec3 m_vMantleStart = plVec3::MakeZero();
  plVec3 m_vMantleTarget = plVec3::MakeZero();
  float m_fMantleTime = 0.0f;

  // swim
  plVec3 m_vSwimLookDir = plVec3::MakeZero();
  bool m_bSwimRise = false;
  bool m_bSwimSink = false;
  plVec3 m_vSwimVelocity = plVec3::MakeZero();
  float m_fBreathLeft = -1.0f; // seconds; negative until the profile is known
  float m_fDrownTimer = 0.0f;
  bool m_bLastWaterValid = false;
  float m_fLastFootDepth = 0.0f;
  float m_fStepDistance = 0.0f;
};
