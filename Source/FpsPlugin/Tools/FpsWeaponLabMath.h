#pragma once

#include <Foundation/Containers/DynamicArray.h>
#include <Foundation/Math/Vec2.h>
#include <Foundation/Strings/String.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/Damage/FpsDamage.h>

class plFpsDamageType;
class plFpsWeaponData;

/// \brief The maths behind the editor's Weapon Lab: a magazine fired at a dummy, damage and time to kill by distance.
///
/// Everything here runs on a plain plFpsWeaponData (and optionally its plFpsDamageType) without a world, so the
/// editor panel and the headless tests share it. The dummy is a 1.8 m figure whose zones use the default
/// multipliers of plFpsHitZoneComponent; the shooter's eye is at 1.3 m and aims at the dummy's chest.
namespace plFpsWeaponLab
{
  /// The height the shooter aims at, in metres above the dummy's feet.
  inline constexpr float AimHeight = 1.3f;

  /// Where the centre of an explosion that misses the dummy is measured from (its belly).
  inline constexpr float BodyCentreHeight = 1.1f;

  /// Gravity for projectiles (GravityScale 1).
  inline constexpr float Gravity = 9.81f;

  /// How the trigger is pulled in the test range.
  enum class Cadence : plUInt8
  {
    Hold,   ///< held down: the weapon's own rate (Burst weapons pause 0.3 s between bursts)
    Bursts, ///< bursts of three with 0.45 s between them
    Taps,   ///< one shot at most every 0.5 s
  };

  /// One run of the test range.
  struct PL_FPS_DLL RangeSettings
  {
    float m_fDistance = 20.0f;
    bool m_bAiming = false;

    /// How much of the upward kick the player pulls down (0-1).
    float m_fPullDown = 0.0f;

    Cadence m_Cadence = Cadence::Hold;
    plFpsMovementState::Enum m_Movement = plFpsMovementState::Idle;

    float m_fHealth = 100.0f;
    float m_fArmor = 0.0f;

    plUInt32 m_uiSeed = 11;
  };

  /// Where the aim pointed when a shot left the barrel.
  struct PL_FPS_DLL RangeAim
  {
    float m_fTime = 0.0f;

    /// Aim offset from the dummy's chest in degrees (x right, y up).
    plVec2 m_vDegrees = plVec2::MakeZero();

    /// The cone half angle of this shot.
    float m_fSpread = 0.0f;
  };

  /// One bullet, pellet, projectile or swing.
  struct PL_FPS_DLL RangeShot
  {
    float m_fTime = 0.0f; ///< when it lands (projectiles fly)
    plUInt32 m_uiShot = 0;

    /// Direction in degrees from the dummy's chest (x right, y up).
    plVec2 m_vDegrees = plVec2::MakeZero();

    /// Where it crosses the dummy's plane, in metres (x right of the centre line, y above the feet).
    plVec2 m_vMetres = plVec2::MakeZero();

    bool m_bOnTarget = false;
    plFpsHitZone::Enum m_Zone = plFpsHitZone::Body;
    bool m_bDealtDamage = false;
  };

  struct PL_FPS_DLL RangeResult
  {
    plDynamicArray<RangeAim> m_Aims;
    plDynamicArray<RangeShot> m_Shots;

    /// The trigger pulls (or swings) fired.
    plUInt32 m_uiTriggerPulls = 0;

    plUInt32 m_uiHits = 0;
    plUInt32 m_uiHeadHits = 0;
    plUInt32 m_uiTotal = 0;

    /// The shot (0-based) that killed, or -1.
    plInt32 m_iKillShot = -1;
    float m_fKillTime = 0.0f;

    float m_fHealthLeft = 0.0f;
    float m_fArmorLeft = 0.0f;

    /// When the last shot landed.
    float m_fEndTime = 0.0f;

    /// Why nothing was hit, e.g. the dummy is out of reach.
    plString m_sNote;
  };

  /// Shots to kill and how long they take.
  struct PL_FPS_DLL TimeToKill
  {
    bool m_bValid = false; ///< false: out of reach, or the weapon cannot kill
    plUInt32 m_uiHits = 0;
    float m_fSeconds = 0.0f;
  };

  /// \brief The multiplier plFpsHitZoneComponent uses for a zone by default (head 2, stomach 0.9, arm 0.75, leg 0.7).
  PL_FPS_DLL float GetDefaultZoneMultiplier(plFpsHitZone::Enum zone);

  /// \brief The zone of the dummy at a point of its plane (metres, x right of the centre line, y above the feet).
  /// False when the point misses the dummy.
  PL_FPS_DLL bool FindDummyZone(const plVec2& vMetres, plFpsHitZone::Enum& out_zone);

  /// \brief The damage input of one hit as plFpsHealthComponent fills it, with the dummy's default zones.
  ///
  /// \a pDamageType may be null (untyped damage: armour absorbs 60%, falloff and zones apply). \a fBaseDamage below
  /// zero uses the weapon's Damage.
  PL_FPS_DLL plFpsDamageInput MakeDamageInput(const plFpsWeaponData& weapon, const plFpsDamageType* pDamageType, float fDistance, plFpsHitZone::Enum zone, float fArmor, float fBaseDamage = -1.0f);

  /// \brief How far the weapon reaches: Range for hitscan and melee, Speed x LifeTime for projectiles.
  PL_FPS_DLL float GetReach(const plFpsWeaponData& weapon);

  /// \brief Whether the weapon is a melee weapon (plFpsMeleeFireMode).
  PL_FPS_DLL bool IsMelee(const plFpsWeaponData& weapon);

  /// \brief Whether the weapon spawns projectiles (plFpsProjectileFireMode).
  PL_FPS_DLL bool IsProjectile(const plFpsWeaponData& weapon);

  /// \brief Pellets per shot (1 unless a hitscan weapon fires more).
  PL_FPS_DLL plUInt32 GetPellets(const plFpsWeaponData& weapon);

  /// \brief Shots in one magazine (MagazineSize / AmmoPerShot); 0 for weapons without ammo (melee).
  PL_FPS_DLL plUInt32 GetShotsPerMagazine(const plFpsWeaponData& weapon);

  /// \brief How long a full reload takes (Reload Time, times the shots when rounds load one at a time).
  PL_FPS_DLL float GetFullReloadTime(const plFpsWeaponData& weapon);

  /// \brief Fires one magazine (six swings for melee) at the dummy with the weapon's recoil pattern, spread, bloom
  /// and recovery, as plFpsWeaponComponent does. The same seed gives the same spray.
  ///
  /// After Recoil Reset without firing the pattern starts again and the player is assumed to re-centre the aim.
  PL_FPS_DLL void SimulateMagazine(const plFpsWeaponData& weapon, const plFpsDamageType* pDamageType, const RangeSettings& settings, RangeResult& out_result);

  /// \brief Shots to kill a target with \a fHealth and \a fArmor at \a fDistance, every pellet hitting \a zone, and the
  /// time from the first shot to the killing one, reloads included.
  PL_FPS_DLL TimeToKill ComputeTimeToKill(const plFpsWeaponData& weapon, const plFpsDamageType* pDamageType, float fDistance, plFpsHitZone::Enum zone, float fHealth, float fArmor);

  /// \brief The aim point after each entry of the recoil pattern, summed and scaled by Recoil Scale (degrees). Covers
  /// at least \a uiShots shots: the last entry repeats.
  PL_FPS_DLL void ComputeRecoilPath(const plFpsWeaponData& weapon, plUInt32 uiShots, plDynamicArray<plVec2>& out_path);

  /// \brief The recoil pattern entry that puts the aim of shot \a uiIndex at \a vTarget (unscaled degrees), and the
  /// entry after it changed so that the later points stay where they are. Used when a point of the path is dragged.
  PL_FPS_DLL void MovePatternPoint(plDynamicArray<plVec2>& inout_pattern, plUInt32 uiIndex, const plVec2& vTarget);

  /// The height of the dummy's head top, in metres above its feet.
  inline constexpr float DummyTop = 1.74f;

  /// Half the width of the dummy across its arms, in metres.
  inline constexpr float DummyHalfWidth = 0.31f;

  /// How the test range is drawn: pixels per degree and where the aim point (the dummy's chest) sits.
  struct PL_FPS_DLL RangeView
  {
    float m_fPixelsPerDegree = 36.0f;
    plVec2 m_vAimPoint = plVec2::MakeZero();
  };

  /// \brief Scales and places the test range so the whole dummy and every shot and aim of \a pResult (may be null)
  /// fit into \a vSize. \a fTop and \a fBottom are kept free for text; the aim point stays centred horizontally.
  /// The scale never exceeds \a fMaxPixelsPerDegree.
  PL_FPS_DLL RangeView FitRangeView(const RangeResult* pResult, float fDistance, const plVec2& vSize, float fTop, float fBottom, float fMaxPixelsPerDegree);
} // namespace plFpsWeaponLab
