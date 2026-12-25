#pragma once

#include <Core/Messages/EventMessage.h>
#include <Core/World/Declarations.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <Foundation/Strings/String.h>
#include <Foundation/Time/Time.h>

/// \brief Damage with FPS details: a damage type, who caused it and how far away they were.
///
/// Sent like plMsgDamage, with SendEventMessage() to the object that was hit, so it bubbles up to the nearest
/// plFpsHealthComponent. A plain plMsgDamage is accepted too, as damage without a type.
struct PL_FPS_DLL plMsgFpsDamage : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsDamage, plEventMessage);

  /// Damage before falloff, hit zone, resistance and armour.
  float m_fDamage = 0.0f;

  /// A Damage Type asset (plFpsDamageType). Empty: no type, the target's default armour rules apply.
  plString m_sDamageType;

  /// The object that caused the damage (the shooter, not the bullet). Used for kill credit, friendly fire and the
  /// HUD's damage direction.
  plGameObjectHandle m_hInstigator;

  /// The child object that was hit (a hitbox bone). Matched against the target's hit zones.
  plString m_sHitObjectName;

  plVec3 m_vGlobalPosition = plVec3::MakeZero();
  plVec3 m_vImpactDirection = plVec3::MakeZero();

  /// Physics push, in kg*m/s. Applied by the sender, carried here for death effects.
  float m_fImpulse = 0.0f;

  /// How far the shot travelled. Only used when the falloff fields are set.
  float m_fDistance = 0.0f;

  /// Damage falloff of the weapon: full damage up to Start, Min Fraction from End. End <= Start turns it off.
  float m_fFalloffStart = 0.0f;
  float m_fFalloffEnd = 0.0f;
  float m_fFalloffMinFraction = 1.0f;

  /// Shown in the kill feed, e.g. the weapon's display name.
  plString m_sSourceName;

  /// Environmental damage (drowning, fall damage) bypasses armour and hit zones even without a damage type asset.
  bool m_bBypassArmor = false;
};

/// \brief Raised by plFpsHealthComponent on its own object after damage was taken (also when it killed).
struct PL_FPS_DLL plMsgFpsDamaged : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsDamaged, plEventMessage);

  float m_fHealthDamage = 0.0f;
  float m_fArmorDamage = 0.0f;
  float m_fHealth = 0.0f;
  float m_fArmor = 0.0f;
  plEnum<plFpsHitZone> m_Zone;
  plGameObjectHandle m_hInstigator;
  plVec3 m_vGlobalPosition = plVec3::MakeZero();
  plVec3 m_vImpactDirection = plVec3::MakeZero();
  bool m_bKilled = false;
};

/// \brief Raised by plFpsHealthComponent on its own object when health reaches zero.
struct PL_FPS_DLL plMsgFpsDied : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsDied, plEventMessage);

  plGameObjectHandle m_hInstigator;
  plEnum<plFpsHitZone> m_Zone;
  plString m_sSourceName;
};

/// \brief Raised by plFpsHealthComponent on its own object when it is brought back (respawn, revive), dead or alive.
struct PL_FPS_DLL plMsgFpsRevived : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsRevived, plEventMessage);
};

/// \brief Restores health and/or armour. Send to an object with a plFpsHealthComponent (medkits, armour pickups).
struct PL_FPS_DLL plMsgFpsHeal : public plMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsHeal, plMessage);

  float m_fHealth = 0.0f;
  float m_fArmor = 0.0f;

  /// Set by the receiver: how much was actually added. A full-health player does not consume a medkit.
  float m_fHealthAdded = 0.0f;
  float m_fArmorAdded = 0.0f;
};

/// \brief Raised by plFpsWeaponComponent on its own object for every shot.
struct PL_FPS_DLL plMsgFpsWeaponFired : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsWeaponFired, plEventMessage);

  plUInt32 m_uiAmmoInMagazine = 0;
  plVec3 m_vMuzzlePosition = plVec3::MakeZero();
  plVec3 m_vDirection = plVec3::MakeZero();
};

/// \brief Sent to a plFpsInteractableComponent's object when a player uses it.
struct PL_FPS_DLL plMsgFpsUse : public plMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsUse, plMessage);

  plGameObjectHandle m_hUser;
};

/// \brief The kinds of plFpsGameEvent, for scripts (plMsgFpsGameEvent). Same order as plFpsGameEvent::Type.
struct PL_FPS_DLL plFpsGameEventType
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    Damaged,
    Died,
    Revived,
    WeaponFired,
    ItemPickedUp,
    ScoreChanged,
    WaveStarted,
    WaveCleared,
    MatchEnded,
    ModeChanged,
    PhaseChanged,
    ObjectiveCaptured,
    ObjectiveStateChanged,

    Default = Damaged
  };
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsGameEventType);

/// \brief Every FPS game event of a level, sent to the level's plFpsLevelComponent object, so scripts there can react
/// to kills, score, waves, mode and phase changes and the end of the match.
struct PL_FPS_DLL plMsgFpsGameEvent : public plMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsGameEvent, plMessage);

  plEnum<plFpsGameEventType> m_Type;
  plGameObjectHandle m_hObject;
  plGameObjectHandle m_hInstigator;
  float m_fValue = 0.0f;
  bool m_bKilled = false;
  plString m_sText;
  plVec3 m_vPosition = plVec3::MakeZero();
};

/// \brief Raised by plFpsCharacterComponent on its own object when the movement state changes.
struct PL_FPS_DLL plMsgFpsMovementStateChanged : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsMovementStateChanged, plEventMessage);

  plEnum<plFpsMovementState> m_PreviousState;
  plEnum<plFpsMovementState> m_State;
};

/// \brief Raised by plFpsCharacterComponent on its own object when a jump starts (not for mantles or ladder dismounts).
struct PL_FPS_DLL plMsgFpsJumped : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsJumped, plEventMessage);
};

/// \brief Raised by plFpsCharacterComponent on its own object when it lands.
struct PL_FPS_DLL plMsgFpsLanded : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsLanded, plEventMessage);

  /// How fast the character fell, in metres per second (positive).
  float m_fSpeed = 0.0f;
};

/// \brief Raised by plFpsWeaponComponent on its own object when a reload has finished.
struct PL_FPS_DLL plMsgFpsReloaded : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsReloaded, plEventMessage);

  plUInt32 m_uiAmmoInMagazine = 0;
  plUInt32 m_uiReserveAmmo = 0;
};

/// \brief Raised by plFpsInventoryComponent on its own object when another weapon was equipped (or none, Index -1).
struct PL_FPS_DLL plMsgFpsWeaponEquipped : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsWeaponEquipped, plEventMessage);

  plInt32 m_iIndex = -1;
  plString m_sWeaponData;
};

/// \brief Raised by plFpsInteractorComponent on its own object when the interactable in focus changes.
struct PL_FPS_DLL plMsgFpsFocusChanged : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsFocusChanged, plEventMessage);

  /// The interactable's object, invalid when nothing is in focus.
  plGameObjectHandle m_hInteractable;
  plString m_sPrompt;
};

/// \brief Raised by plFpsEquipmentComponent on its own object when it threw something.
struct PL_FPS_DLL plMsgFpsThrown : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsThrown, plEventMessage);

  plGameObjectHandle m_hProjectile;
};

/// \brief Sent down the hierarchy of an actor when it starts a quick melee strike, so a viewmodel can play the swing.
struct PL_FPS_DLL plMsgFpsMeleeSwing : public plMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsMeleeSwing, plMessage);
};

/// \brief What the view of an actor should do. FPS blocks send it to their actor's object
/// (plFpsActorComponent::SendViewFeedback); a plFpsViewFeedbackComponent there applies it to the camera. Without one
/// nothing happens.
struct PL_FPS_DLL plFpsViewFeedbackType
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    Zoom,     ///< m_bZoomed, m_fFovScale, m_fLookScale, m_BlendTime
    Lean,     ///< m_fValue = lean -1 (left) to 1 (right)
    Shake,    ///< m_fValue = strength
    Landing,  ///< m_fValue = landing speed

    Default = Zoom
  };
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsViewFeedbackType);

struct PL_FPS_DLL plMsgFpsViewFeedback : public plMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsViewFeedback, plMessage);

  plEnum<plFpsViewFeedbackType> m_Type;
  float m_fValue = 0.0f;
  bool m_bZoomed = false;
  float m_fFovScale = 1.0f;
  float m_fLookScale = 1.0f;
  plTime m_BlendTime;
};
