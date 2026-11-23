#pragma once

#include <Core/Prefabs/PrefabResource.h>
#include <Core/World/World.h>
#include <FpsPlugin/FpsDLL.h>

using plFpsProjectileComponentManager = plComponentManagerSimple<class plFpsProjectileComponent, plComponentUpdateType::WhenSimulating>;

/// \brief A projectile fired by an FPS weapon's Projectile fire mode.
///
/// Flies along its velocity (with optional gravity), and on the first hit deals the weapon's damage to what it hit
/// and, with an Explosion Radius, to everything around. Created at runtime by the fire mode; it is not meant to be
/// placed by hand, so it has no saved properties.
class PL_FPS_DLL plFpsProjectileComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsProjectileComponent, plComponent, plFpsProjectileComponentManager);

public:
  plFpsProjectileComponent();
  ~plFpsProjectileComponent();

  plVec3 m_vVelocity = plVec3::MakeZero();
  float m_fGravityScale = 0.0f;
  plTime m_LifeTime = plTime::MakeFromSeconds(5.0);
  float m_fExplosionRadius = 0.0f;
  float m_fImpulse = 0.0f;
  plUInt8 m_uiCollisionLayer = 0;

  /// Throwable / bouncing grenade settings. When FuseTime > 0, detonates on timer instead of first impact.
  bool m_bBounce = false;
  float m_fRestitution = 0.45f;
  float m_fBounceDamping = 0.85f;
  plUInt8 m_uiMaxBounces = 6;
  plTime m_FuseTime = plTime::MakeZero();
  plString m_sImpactInteraction;
  plPrefabResourceHandle m_hImpactPrefab;

  float m_fDamage = 0.0f;
  plString m_sDamageType;
  plString m_sSourceName;
  float m_fFalloffStart = 0.0f;
  float m_fFalloffEnd = 0.0f;
  float m_fFalloffMinFraction = 1.0f;
  plVec3 m_vStartPosition = plVec3::MakeZero();

  plGameObjectHandle m_hShooter;
  plComponentHandle m_hWeapon;

protected:
  void Update();
  void Explode(const plVec3& vPosition, const plVec3& vNormal);

  plTime m_Age;
  plUInt8 m_uiBounceCount = 0;
  bool m_bAtRest = false;
  bool m_bDone = false;
};
