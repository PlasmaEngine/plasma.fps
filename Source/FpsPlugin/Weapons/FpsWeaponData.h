#pragma once

#include <Core/Prefabs/PrefabResource.h>
#include <Core/Utils/CustomData.h>
#include <Foundation/Math/Random.h>
#include <FpsPlugin/Core/FpsTypes.h>

class plFpsWeaponComponent;
class plFpsWeaponData;
struct plMsgFpsDamage;

/// \brief Everything a fire mode needs to fire one shot.
struct PL_FPS_DLL plFpsFireContext
{
  plWorld* m_pWorld = nullptr;
  const plFpsWeaponData* m_pData = nullptr;

  /// The weapon component that fires (its object raises plMsgFpsWeaponFired).
  plFpsWeaponComponent* m_pWeapon = nullptr;

  /// The character holding the weapon. Its object and children are never hit, and it gets the kill credit.
  plGameObject* m_pShooter = nullptr;

  /// Where shots start and where they go before spread.
  plVec3 m_vOrigin = plVec3::MakeZero();
  plVec3 m_vDirection = plVec3::MakeAxisX();

  /// Where effects and projectiles appear (the viewmodel's muzzle). Defaults to the origin.
  plVec3 m_vMuzzle = plVec3::MakeZero();

  /// Cone half angle in degrees for this shot.
  float m_fSpreadDegrees = 0.0f;

  plRandom* m_pRandom = nullptr;
};

/// \brief How a weapon turns a trigger pull into hits. Pick one per weapon in the Weapon asset.
///
/// Projects add their own by deriving from this class: the asset lists every reflected type that derives from it.
class PL_FPS_DLL plFpsFireMode : public plReflectedClass
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsFireMode, plReflectedClass);

public:
  plFpsFireMode();
  virtual ~plFpsFireMode();

  virtual void Fire(const plFpsFireContext& context) const;

  /// \brief How far the weapon reaches, for AI and the HUD's range readout.
  virtual float GetRange() const { return 100.0f; }

  /// \brief Preloads effect/projectile prefabs referenced by this fire mode.
  virtual void PreloadPrefabs() const {}

  /// Physics collision layer used for raycasts, sweeps and projectile queries.
  plUInt8 m_uiCollisionLayer = 0;

  /// \brief A direction within \a fSpreadDegrees of \a vDirection, denser near the centre.
  static plVec3 ApplySpread(const plVec3& vDirection, float fSpreadDegrees, plRandom& ref_rng);

  /// \brief Fills the damage message a hit of this weapon sends.
  static void FillDamage(const plFpsFireContext& context, float fDamage, float fDistance, plMsgFpsDamage& out_msg);

  /// \brief Applies a hit: damage (plMsgFpsDamage, falling back to plMsgDamage for objects without FPS health),
  /// physics impulse and the impact surface interaction.
  static void ApplyHit(const plFpsFireContext& context, const struct plPhysicsCastResult& hit, const plVec3& vDirection, float fDamage, float fImpulse, plStringView sImpactInteraction);

  /// \brief Sends \a msg as an event from \a pHitObject. Objects without FPS health get a plain plMsgDamage instead.
  static void DeliverDamage(plGameObject* pHitObject, plMsgFpsDamage& msg, const plComponent* pSender);

  /// \brief Spawns the surface interaction where a shot landed and pushes the hit body.
  static void SpawnImpact(plWorld* pWorld, const struct plPhysicsCastResult& hit, const plVec3& vDirection, float fImpulse, plStringView sImpactInteraction, const plUInt16* pTeam);
};

/// \brief Instant shots along a ray: rifles, pistols, shotguns (Pellets > 1).
class PL_FPS_DLL plFpsHitscanFireMode : public plFpsFireMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsHitscanFireMode, plFpsFireMode);

public:
  plFpsHitscanFireMode();

  virtual void Fire(const plFpsFireContext& context) const override;
  virtual float GetRange() const override { return m_fRange; }
  virtual void PreloadPrefabs() const override;

  float m_fRange = 200.0f;

  /// Rays per shot. Each pellet deals the weapon's damage divided by the pellet count.
  plUInt32 m_uiPellets = 1;

  /// Extra spread of each pellet, in degrees, on top of the weapon's spread.
  float m_fPelletSpread = 0.0f;

  /// Push on dynamic objects, in kg*m/s per pellet.
  float m_fImpulse = 30.0f;

  /// Surface interaction spawned where a shot lands, e.g. "Bullet".
  plString m_sImpactInteraction = "Bullet";

  /// Optional tracer prefab, spawned at the muzzle facing the hit. Its X axis is stretched to the hit distance when
  /// Stretch Tracer is on.
  plPrefabResourceHandle m_hTracerPrefab;
  bool m_bStretchTracer = false;

  void SetTracerPrefabFile(plStringView sFile);
  plStringView GetTracerPrefabFile() const;

  /// Optional prefab spawned where a shot lands, its X axis along the surface normal. Works on every surface, also
  /// ones without a surface asset.
  plPrefabResourceHandle m_hImpactPrefab;

  void SetImpactPrefabFile(plStringView sFile);
  plStringView GetImpactPrefabFile() const;

  /// Bullet penetration: power > 0 and MaxPenetrations > 0 lets hitscan rounds pierce actors and thin cover.
  float m_fPenetrationPower = 0.0f;
  plUInt8 m_uiMaxPenetrations = 0;
  float m_fPenetrationDamageRetention = 0.65f;
  float m_fPenetrationMaxThickness = 0.4f;

  /// Maximum simultaneous impact effects spawned per shot when Pellets > 1 (throttles shotgun decals/audio).
  plUInt8 m_uiMaxImpactEffectsPerShot = 4;

  /// \brief Pure math helper: attenuated damage after \a uiPenetrations wall/actor pierces.
  static float ComputePenetratedDamage(float fBaseDamage, float fRetention, plUInt32 uiPenetrations);
};

/// \brief Spawns a projectile prefab: rockets, grenades, arrows, slow bullets.
///
/// The prefab gets a plFpsProjectileComponent (added if it has none) that carries the weapon's damage.
class PL_FPS_DLL plFpsProjectileFireMode : public plFpsFireMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsProjectileFireMode, plFpsFireMode);

public:
  plFpsProjectileFireMode();

  virtual void Fire(const plFpsFireContext& context) const override;
  virtual float GetRange() const override { return m_fSpeed * m_LifeTime.AsFloatInSeconds(); }
  virtual void PreloadPrefabs() const override;

  plPrefabResourceHandle m_hProjectilePrefab;

  float m_fSpeed = 40.0f;

  /// 0 flies straight, 1 falls like a thrown object.
  float m_fGravityScale = 0.0f;

  plTime m_LifeTime = plTime::MakeFromSeconds(5.0);

  /// Damage to everything within this radius on impact (falls off to zero at the edge). Zero: direct hits only.
  float m_fExplosionRadius = 0.0f;

  /// Push in kg*m/s on a direct hit, or at the centre of the explosion.
  float m_fImpulse = 200.0f;

  plString m_sImpactInteraction = "Bullet";

  /// Throwable / bouncing projectile settings. FuseTime > 0 detonates on timer instead of first impact.
  bool m_bBounce = false;
  float m_fRestitution = 0.45f;
  float m_fBounceDamping = 0.85f;
  plUInt8 m_uiMaxBounces = 6;
  plTime m_FuseTime = plTime::MakeZero();

  /// Spawned where the projectile hits or runs out of lifetime (explosion effect).
  plPrefabResourceHandle m_hImpactPrefab;

  void SetProjectilePrefabFile(plStringView sFile);
  plStringView GetProjectilePrefabFile() const;
  void SetImpactPrefabFile(plStringView sFile);
  plStringView GetImpactPrefabFile() const;
};

/// \brief A short-range swing that hits the first thing in front: knives, fists, the rifle butt.
class PL_FPS_DLL plFpsMeleeFireMode : public plFpsFireMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsMeleeFireMode, plFpsFireMode);

public:
  plFpsMeleeFireMode();

  virtual void Fire(const plFpsFireContext& context) const override;
  virtual float GetRange() const override { return m_fRange; }

  float m_fRange = 1.8f;

  /// Thickness of the swing.
  float m_fRadius = 0.3f;

  float m_fImpulse = 80.0f;
  plString m_sImpactInteraction = "Bullet";
};

/// \brief A weapon: how it fires, how accurate it is, how it kicks, how much it hurts and what it looks like.
///
/// Created in the editor as an FPS Weapon asset (.plFpsWeaponAsset) and used by plFpsWeaponComponent and
/// plFpsInventoryComponent. The same asset works for players and AI.
struct PL_FPS_DLL plFpsTriggerModeFlags
{
  using StorageType = plUInt8;

  enum Enum
  {
    Automatic     = PL_BIT(0),
    SemiAuto = PL_BIT(1),
    Burst         = PL_BIT(2),
    Default       = 0
  };

  struct Bits
  {
    StorageType Automatic : 1;
    StorageType SemiAuto : 1;
    StorageType Burst : 1;
  };
};

PL_DECLARE_FLAGS_OPERATORS(plFpsTriggerModeFlags);
PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsTriggerModeFlags);

class PL_FPS_DLL plFpsWeaponData : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsWeaponData, plCustomData);

public:
  plFpsWeaponData();
  ~plFpsWeaponData();

  plFpsWeaponData(const plFpsWeaponData&) = delete;
  void operator=(const plFpsWeaponData&) = delete;

  // general
  plString m_sDisplayName;

  /// Inventory slot, 1-9. Weapons in the same slot cycle.
  plUInt8 m_uiSlot = 1;

  // firing
  plFpsFireMode* m_pFireMode = nullptr;
  plFpsFireMode* m_pAltFireMode = nullptr;
  plEnum<plFpsTriggerMode> m_TriggerMode;
  plBitflags<plFpsTriggerModeFlags> m_AllowedTriggerModes;
  plUInt8 m_uiBurstCount = 3;
  float m_fRoundsPerMinute = 600.0f;

  // ammunition
  /// Weapons with the same ammo type share the reserve. Empty: the weapon never needs ammo (melee).
  plString m_sAmmoType;
  plUInt32 m_uiMagazineSize = 30;
  plUInt32 m_uiMaxReserve = 180;

  /// Ammo used per shot.
  plUInt8 m_uiAmmoPerShot = 1;

  plTime m_ReloadTime = plTime::MakeFromSeconds(2.0);

  /// Duration of a magazine reload started empty. Zero uses ReloadTime. Per-round reloads use ReloadTime.
  plTime m_EmptyReloadTime;

  /// Load one round at a time (shotguns). Reload Time is then per round, and firing interrupts the reload.
  bool m_bReloadPerRound = false;

  plTime m_EquipTime = plTime::MakeFromSeconds(0.5);

  // damage
  float m_fDamage = 25.0f;
  plString m_sDamageType;

  /// Full damage up to Falloff Start, Min Damage from Falloff End.
  float m_fFalloffStart = 20.0f;
  float m_fFalloffEnd = 60.0f;
  float m_fMinDamagePercent = 60.0f;

  // accuracy, in degrees (cone half angle)
  float m_fHipSpread = 2.0f;
  float m_fAimSpreadScale = 0.3f;
  float m_fMovingSpreadScale = 1.4f;
  float m_fCrouchSpreadScale = 0.7f;
  float m_fAirSpreadScale = 2.5f;
  float m_fBloomPerShot = 0.15f;
  float m_fMaxBloom = 2.5f;

  /// Bloom lost per second while not firing.
  float m_fBloomRecovery = 4.0f;

  // recoil
  /// Camera kick per shot in degrees (x right, y up). The last entry repeats.
  plDynamicArray<plVec2> m_RecoilPattern;
  float m_fRecoilScale = 1.0f;
  float m_fAimRecoilScale = 0.7f;

  /// After this long without firing, the pattern starts again from the first entry.
  plTime m_RecoilReset = plTime::MakeFromSeconds(0.35);

  // aiming
  /// Field of view multiplier while aiming (sent to the camera's Zoom modifier).
  float m_fAimFovScale = 0.7f;
  plTime m_AimTime = plTime::MakeFromSeconds(0.18);

  /// Look sensitivity multiplier while aiming (sent to the camera's Zoom modifier and player yaw).
  float m_fAimLookScale = 0.55f;

  /// Movement speed multiplier while aiming.
  float m_fAimMoveScale = 0.75f;

  // presentation
  /// Arms + weapon shown in first person, under the camera.
  plPrefabResourceHandle m_hViewmodelPrefab;

  /// Weapon as others see it, and as a pickup.
  plPrefabResourceHandle m_hWorldPrefab;

  /// Spawned at the muzzle for every shot (flash, smoke, sound).
  plPrefabResourceHandle m_hMuzzlePrefab;

  /// Spawned at the weapon when a reload starts, when it is equipped, and when the trigger is pulled with nothing
  /// left to fire (sounds, mostly).
  plPrefabResourceHandle m_hReloadPrefab;
  plPrefabResourceHandle m_hEquipPrefab;
  plPrefabResourceHandle m_hEmptyPrefab;

  /// Where the viewmodel sits while aiming, relative to the hip position (metres, X forward).
  plVec3 m_vAimOffset = plVec3(0.0f, -0.12f, 0.04f);

  /// How far AI hears a shot, in metres.
  float m_fLoudness = 60.0f;

  // derived
  /// \brief Seconds between shots.
  float GetShotInterval() const { return m_fRoundsPerMinute > 0.0f ? 60.0f / m_fRoundsPerMinute : 1.0f; }

  /// \brief The camera kick of shot \a uiShotIndex (0-based) in degrees, before Recoil Scale.
  plVec2 GetRecoil(plUInt32 uiShotIndex) const;

  /// \brief The cone half angle in degrees.
  float ComputeSpread(plFpsMovementState::Enum movement, bool bAiming, float fBloom) const;

  /// \brief The damage fraction at \a fDistance.
  float ComputeFalloff(float fDistance) const;

  /// \brief Preloads all effect and fire-mode prefabs so the first shot/reload does not hitch.
  void PreloadPrefabs() const;

  // accessors for the asset browser
  void SetDamageTypeFile(plStringView sFile) { m_sDamageType = sFile; }
  plStringView GetDamageTypeFile() const { return m_sDamageType; }
  void SetViewmodelPrefabFile(plStringView sFile);
  plStringView GetViewmodelPrefabFile() const;
  void SetWorldPrefabFile(plStringView sFile);
  plStringView GetWorldPrefabFile() const;
  void SetMuzzlePrefabFile(plStringView sFile);
  plStringView GetMuzzlePrefabFile() const;

  void SetReloadPrefabFile(plStringView sFile) { m_hReloadPrefab = plFpsUtils::LoadEffectPrefab(sFile); }
  plStringView GetReloadPrefabFile() const { return plFpsUtils::GetResourceId(m_hReloadPrefab); }
  void SetEquipPrefabFile(plStringView sFile) { m_hEquipPrefab = plFpsUtils::LoadEffectPrefab(sFile); }
  plStringView GetEquipPrefabFile() const { return plFpsUtils::GetResourceId(m_hEquipPrefab); }
  void SetEmptyPrefabFile(plStringView sFile) { m_hEmptyPrefab = plFpsUtils::LoadEffectPrefab(sFile); }
  plStringView GetEmptyPrefabFile() const { return plFpsUtils::GetResourceId(m_hEmptyPrefab); }
};

// The convenience declaration macro has no DLL export parameter. This resource
// is also loaded/created by game plugins, so its RTTI and fallback API must export.
class PL_FPS_DLL plFpsWeaponDataResource : public plCustomDataResource<plFpsWeaponData>
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsWeaponDataResource, plCustomDataResource<plFpsWeaponData>);
  PL_RESOURCE_DECLARE_COMMON_CODE(plFpsWeaponDataResource);
};

using plFpsWeaponDataResourceHandle = plTypedResourceHandle<plFpsWeaponDataResource>;
