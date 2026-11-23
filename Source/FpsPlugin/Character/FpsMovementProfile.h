#pragma once

#include <Core/Utils/CustomData.h>
#include <FpsPlugin/FpsDLL.h>

/// \brief How an FPS character moves: speeds, jumping, sliding, ladders and mantling.
///
/// Created in the editor as an FPS Movement Profile asset (.plFpsMovementProfileAsset) and set on plFpsCharacterComponent,
/// so movement can be tuned without touching the prefab. Speeds are in metres per second.
class PL_FPS_DLL plFpsMovementProfile : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsMovementProfile, plCustomData);

public:
  float m_fWalkSpeed = 4.2f;
  float m_fSprintSpeed = 7.0f;
  float m_fCrouchSpeed = 2.1f;

  /// Steering speed in the air. Higher gives more air control.
  float m_fAirSpeed = 3.0f;

  /// How much lateral speed is lost per second in the air (0-1).
  float m_fAirFriction = 0.5f;

  /// Upward speed of a jump.
  float m_fJumpSpeed = 5.2f;

  /// A jump still works this long after walking off a ledge.
  float m_fCoyoteTime = 0.15f;

  /// A jump pressed this long before landing happens on landing.
  float m_fJumpBuffer = 0.15f;

  /// Sliding: crouch while sprinting faster than Slide Min Speed.
  bool m_bSlideEnabled = true;
  float m_fSlideMinSpeed = 5.5f;

  /// Added to the speed when a slide starts.
  float m_fSlideBoost = 1.5f;

  /// Speed lost per second while sliding.
  float m_fSlideFriction = 6.0f;
  float m_fSlideMaxDuration = 1.1f;

  float m_fLadderSpeed = 2.6f;

  /// Mantling: climbing over a ledge in front of the character.
  bool m_bMantleEnabled = true;

  /// Lowest and highest ledge, measured from the feet.
  float m_fMantleMinHeight = 0.5f;
  float m_fMantleMaxHeight = 1.3f;

  /// How far in front of the capsule a ledge may be.
  float m_fMantleReach = 0.6f;
  float m_fMantleDuration = 0.4f;

  /// Grab a ledge while jumping or falling, by pushing forward into it (no jump press needed).
  bool m_bMantleInAir = true;

  /// In the air the ledge only has to be this high above the feet (lower ledges are simply landed on).
  float m_fMantleInAirMinHeight = 0.3f;

  /// Swimming in water bodies (plasma.water). Without a water module there is no water to swim in.
  bool m_bSwimEnabled = true;
  float m_fSwimSpeed = 3.0f;
  float m_fSwimSprintSpeed = 4.5f;

  /// Rising (Jump held) and sinking (Crouch held) speed.
  float m_fSwimVerticalSpeed = 2.5f;

  /// Swimming starts when the feet are this deep, and the character floats with its feet this deep.
  float m_fSwimDepth = 1.25f;

  /// How long the character can stay under water before drowning, and the damage per second after that.
  float m_fBreathTime = 15.0f;
  float m_fDrownDamagePerSecond = 15.0f;

  /// Slide cooldown (seconds before another slide can start) and slope acceleration (m/s^2 on a 90 deg slope).
  float m_fSlideCooldown = 0.5f;
  float m_fSlideSlopeAccel = 14.0f;

  /// Fall damage: landing speed (m/s) below MinSpeed deals 0; above MaxSpeed deals Max damage (bypasses armor).
  float m_fFallDamageMinSpeed = 9.0f;
  float m_fFallDamageMaxSpeed = 22.0f;
  float m_fFallDamageMax = 100.0f;
  plString m_sFallDamageType = "Fall";

  /// Optional stamina pool. Zero disables stamina completely.
  float m_fMaxStamina = 0.0f;
  float m_fStaminaSprintDrain = 20.0f;
  float m_fStaminaJumpCost = 15.0f;
  float m_fStaminaSlideCost = 20.0f;
  float m_fStaminaRegen = 25.0f;
  float m_fStaminaRegenDelay = 1.0f;

  /// Tactical camera lean (Q/E): wall clearance sphere cast uses LeanOffset.
  float m_fLeanMaxAngle = 12.0f;
  float m_fLeanOffset = 0.35f;
  float m_fLeanSpeed = 10.0f;
};

PL_DECLARE_CUSTOM_DATA_RESOURCE(plFpsMovementProfile);
