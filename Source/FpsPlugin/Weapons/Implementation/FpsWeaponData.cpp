#include <FpsPlugin/FpsPCH.h>

#include <Core/Interfaces/PhysicsWorldModule.h>
#include <Core/Physics/SurfaceResource.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Damage/FpsDamage.h>
#include <FpsPlugin/Weapons/FpsProjectileComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>
#include <GameEngine/Messages/DamageMessage.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsFireMode, 1, plRTTINoAllocator)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("CollisionLayer", m_uiCollisionLayer)->AddAttributes(new plDynamicEnumAttribute("PhysicsCollisionLayer")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsHitscanFireMode, 1, plRTTIDefaultAllocator<plFpsHitscanFireMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Range", m_fRange)->AddAttributes(new plDefaultValueAttribute(200.0f), new plClampValueAttribute(0.1f, 10000.0f)),
    PL_MEMBER_PROPERTY("Pellets", m_uiPellets)->AddAttributes(new plDefaultValueAttribute(1), new plClampValueAttribute(1, 64)),
    PL_MEMBER_PROPERTY("PelletSpread", m_fPelletSpread)->AddAttributes(new plClampValueAttribute(0.0f, 45.0f), new plSuffixAttribute(" deg")),
    PL_MEMBER_PROPERTY("Impulse", m_fImpulse)->AddAttributes(new plDefaultValueAttribute(30.0f), new plClampValueAttribute(0.0f, plVariant())),
    PL_MEMBER_PROPERTY("ImpactInteraction", m_sImpactInteraction)->AddAttributes(new plDynamicStringEnumAttribute("SurfaceInteractionTypeEnum"), new plDefaultValueAttribute(plStringView("Bullet"))),
    PL_ACCESSOR_PROPERTY("TracerPrefab", GetTracerPrefabFile, SetTracerPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("StretchTracer", m_bStretchTracer),
    PL_ACCESSOR_PROPERTY("ImpactPrefab", GetImpactPrefabFile, SetImpactPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("PenetrationPower", m_fPenetrationPower)->AddAttributes(new plDefaultValueAttribute(0.0f), new plClampValueAttribute(0.0f, 10.0f), new plGroupAttribute("Penetration")),
    PL_MEMBER_PROPERTY("MaxPenetrations", m_uiMaxPenetrations)->AddAttributes(new plDefaultValueAttribute((plUInt8)0), new plClampValueAttribute((plUInt8)0, (plUInt8)8), new plGroupAttribute("Penetration")),
    PL_MEMBER_PROPERTY("PenetrationDamageRetention", m_fPenetrationDamageRetention)->AddAttributes(new plDefaultValueAttribute(0.65f), new plClampValueAttribute(0.05f, 1.0f), new plGroupAttribute("Penetration")),
    PL_MEMBER_PROPERTY("PenetrationMaxThickness", m_fPenetrationMaxThickness)->AddAttributes(new plDefaultValueAttribute(0.4f), new plClampValueAttribute(0.05f, 5.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Penetration")),
    PL_MEMBER_PROPERTY("MaxImpactEffectsPerShot", m_uiMaxImpactEffectsPerShot)->AddAttributes(new plDefaultValueAttribute((plUInt8)4), new plClampValueAttribute((plUInt8)1, (plUInt8)32)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsProjectileFireMode, 1, plRTTIDefaultAllocator<plFpsProjectileFireMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ACCESSOR_PROPERTY("ProjectilePrefab", GetProjectilePrefabFile, SetProjectilePrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("Speed", m_fSpeed)->AddAttributes(new plDefaultValueAttribute(40.0f), new plClampValueAttribute(0.1f, 2000.0f), new plSuffixAttribute(" m/s")),
    PL_MEMBER_PROPERTY("GravityScale", m_fGravityScale)->AddAttributes(new plClampValueAttribute(0.0f, 10.0f)),
    PL_MEMBER_PROPERTY("LifeTime", m_LifeTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(5.0))),
    PL_MEMBER_PROPERTY("ExplosionRadius", m_fExplosionRadius)->AddAttributes(new plClampValueAttribute(0.0f, 100.0f), new plSuffixAttribute(" m")),
    PL_MEMBER_PROPERTY("Impulse", m_fImpulse)->AddAttributes(new plDefaultValueAttribute(200.0f), new plClampValueAttribute(0.0f, plVariant())),
    PL_MEMBER_PROPERTY("ImpactInteraction", m_sImpactInteraction)->AddAttributes(new plDynamicStringEnumAttribute("SurfaceInteractionTypeEnum"), new plDefaultValueAttribute(plStringView("Bullet"))),
    PL_ACCESSOR_PROPERTY("ImpactPrefab", GetImpactPrefabFile, SetImpactPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("Bounce", m_bBounce)->AddAttributes(new plDefaultValueAttribute(false), new plGroupAttribute("Throwable")),
    PL_MEMBER_PROPERTY("Restitution", m_fRestitution)->AddAttributes(new plDefaultValueAttribute(0.45f), new plClampValueAttribute(0.0f, 1.0f), new plGroupAttribute("Throwable")),
    PL_MEMBER_PROPERTY("BounceDamping", m_fBounceDamping)->AddAttributes(new plDefaultValueAttribute(0.85f), new plClampValueAttribute(0.0f, 1.0f), new plGroupAttribute("Throwable")),
    PL_MEMBER_PROPERTY("MaxBounces", m_uiMaxBounces)->AddAttributes(new plDefaultValueAttribute((plUInt8)6), new plClampValueAttribute((plUInt8)0, (plUInt8)32), new plGroupAttribute("Throwable")),
    PL_MEMBER_PROPERTY("FuseTime", m_FuseTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeZero()), new plGroupAttribute("Throwable")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsMeleeFireMode, 1, plRTTIDefaultAllocator<plFpsMeleeFireMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Range", m_fRange)->AddAttributes(new plDefaultValueAttribute(1.8f), new plClampValueAttribute(0.1f, 20.0f), new plSuffixAttribute(" m")),
    PL_MEMBER_PROPERTY("Radius", m_fRadius)->AddAttributes(new plDefaultValueAttribute(0.3f), new plClampValueAttribute(0.01f, 5.0f), new plSuffixAttribute(" m")),
    PL_MEMBER_PROPERTY("Impulse", m_fImpulse)->AddAttributes(new plDefaultValueAttribute(80.0f), new plClampValueAttribute(0.0f, plVariant())),
    PL_MEMBER_PROPERTY("ImpactInteraction", m_sImpactInteraction)->AddAttributes(new plDynamicStringEnumAttribute("SurfaceInteractionTypeEnum"), new plDefaultValueAttribute(plStringView("Bullet"))),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_STATIC_REFLECTED_BITFLAGS(plFpsTriggerModeFlags, 1)
  PL_BITFLAGS_CONSTANTS(plFpsTriggerModeFlags::Automatic, plFpsTriggerModeFlags::SemiAuto, plFpsTriggerModeFlags::Burst)
PL_END_STATIC_REFLECTED_BITFLAGS;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsWeaponData, 1, plRTTIDefaultAllocator<plFpsWeaponData>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("DisplayName", m_sDisplayName)->AddAttributes(new plGroupAttribute("General")),
    PL_MEMBER_PROPERTY("Slot", m_uiSlot)->AddAttributes(new plDefaultValueAttribute(1), new plClampValueAttribute(1, 9), new plGroupAttribute("General")),

    PL_MEMBER_PROPERTY("FireMode", m_pFireMode)->AddFlags(plPropertyFlags::PointerOwner)->AddAttributes(new plGroupAttribute("Firing")),
    PL_MEMBER_PROPERTY("AltFireMode", m_pAltFireMode)->AddFlags(plPropertyFlags::PointerOwner)->AddAttributes(new plGroupAttribute("Firing")),
    PL_ENUM_MEMBER_PROPERTY("TriggerMode", plFpsTriggerMode, m_TriggerMode)->AddAttributes(new plGroupAttribute("Firing")),
    PL_BITFLAGS_MEMBER_PROPERTY("AllowedTriggerModes", plFpsTriggerModeFlags, m_AllowedTriggerModes)->AddAttributes(new plGroupAttribute("Firing")),
    PL_MEMBER_PROPERTY("BurstCount", m_uiBurstCount)->AddAttributes(new plDefaultValueAttribute(3), new plClampValueAttribute(1, 20), new plGroupAttribute("Firing")),
    PL_MEMBER_PROPERTY("RoundsPerMinute", m_fRoundsPerMinute)->AddAttributes(new plDefaultValueAttribute(600.0f), new plClampValueAttribute(1.0f, 6000.0f), new plGroupAttribute("Firing")),

    PL_MEMBER_PROPERTY("AmmoType", m_sAmmoType)->AddAttributes(new plGroupAttribute("Ammunition")),
    PL_MEMBER_PROPERTY("MagazineSize", m_uiMagazineSize)->AddAttributes(new plDefaultValueAttribute(30), new plClampValueAttribute(0, 1000), new plGroupAttribute("Ammunition")),
    PL_MEMBER_PROPERTY("MaxReserve", m_uiMaxReserve)->AddAttributes(new plDefaultValueAttribute(180), new plClampValueAttribute(0, 100000), new plGroupAttribute("Ammunition")),
    PL_MEMBER_PROPERTY("AmmoPerShot", m_uiAmmoPerShot)->AddAttributes(new plDefaultValueAttribute(1), new plClampValueAttribute(1, 100), new plGroupAttribute("Ammunition")),
    PL_MEMBER_PROPERTY("ReloadTime", m_ReloadTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(2.0)), new plGroupAttribute("Ammunition")),
    PL_MEMBER_PROPERTY("EmptyReloadTime", m_EmptyReloadTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeZero()), new plGroupAttribute("Ammunition")),
    PL_MEMBER_PROPERTY("ReloadPerRound", m_bReloadPerRound)->AddAttributes(new plGroupAttribute("Ammunition")),
    PL_MEMBER_PROPERTY("EquipTime", m_EquipTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.5)), new plGroupAttribute("Ammunition")),

    PL_MEMBER_PROPERTY("Damage", m_fDamage)->AddAttributes(new plDefaultValueAttribute(25.0f), new plClampValueAttribute(0.0f, plVariant()), new plGroupAttribute("Damage")),
    PL_ACCESSOR_PROPERTY("DamageType", GetDamageTypeFile, SetDamageTypeFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_CustomData", "plFpsDamageType"), new plGroupAttribute("Damage")),
    PL_MEMBER_PROPERTY("FalloffStart", m_fFalloffStart)->AddAttributes(new plDefaultValueAttribute(20.0f), new plClampValueAttribute(0.0f, plVariant()), new plSuffixAttribute(" m"), new plGroupAttribute("Damage")),
    PL_MEMBER_PROPERTY("FalloffEnd", m_fFalloffEnd)->AddAttributes(new plDefaultValueAttribute(60.0f), new plClampValueAttribute(0.0f, plVariant()), new plSuffixAttribute(" m"), new plGroupAttribute("Damage")),
    PL_MEMBER_PROPERTY("MinDamagePercent", m_fMinDamagePercent)->AddAttributes(new plDefaultValueAttribute(60.0f), new plClampValueAttribute(0.0f, 100.0f), new plSuffixAttribute(" %"), new plGroupAttribute("Damage")),

    PL_MEMBER_PROPERTY("HipSpread", m_fHipSpread)->AddAttributes(new plDefaultValueAttribute(2.0f), new plClampValueAttribute(0.0f, 45.0f), new plSuffixAttribute(" deg"), new plGroupAttribute("Accuracy")),
    PL_MEMBER_PROPERTY("AimSpreadScale", m_fAimSpreadScale)->AddAttributes(new plDefaultValueAttribute(0.3f), new plClampValueAttribute(0.0f, 2.0f), new plGroupAttribute("Accuracy")),
    PL_MEMBER_PROPERTY("MovingSpreadScale", m_fMovingSpreadScale)->AddAttributes(new plDefaultValueAttribute(1.4f), new plClampValueAttribute(0.0f, 10.0f), new plGroupAttribute("Accuracy")),
    PL_MEMBER_PROPERTY("CrouchSpreadScale", m_fCrouchSpreadScale)->AddAttributes(new plDefaultValueAttribute(0.7f), new plClampValueAttribute(0.0f, 10.0f), new plGroupAttribute("Accuracy")),
    PL_MEMBER_PROPERTY("AirSpreadScale", m_fAirSpreadScale)->AddAttributes(new plDefaultValueAttribute(2.5f), new plClampValueAttribute(0.0f, 10.0f), new plGroupAttribute("Accuracy")),
    PL_MEMBER_PROPERTY("BloomPerShot", m_fBloomPerShot)->AddAttributes(new plDefaultValueAttribute(0.15f), new plClampValueAttribute(0.0f, 10.0f), new plSuffixAttribute(" deg"), new plGroupAttribute("Accuracy")),
    PL_MEMBER_PROPERTY("MaxBloom", m_fMaxBloom)->AddAttributes(new plDefaultValueAttribute(2.5f), new plClampValueAttribute(0.0f, 45.0f), new plSuffixAttribute(" deg"), new plGroupAttribute("Accuracy")),
    PL_MEMBER_PROPERTY("BloomRecovery", m_fBloomRecovery)->AddAttributes(new plDefaultValueAttribute(4.0f), new plClampValueAttribute(0.0f, 100.0f), new plSuffixAttribute(" deg/s"), new plGroupAttribute("Accuracy")),

    PL_ARRAY_MEMBER_PROPERTY("RecoilPattern", m_RecoilPattern)->AddAttributes(new plGroupAttribute("Recoil")),
    PL_MEMBER_PROPERTY("RecoilScale", m_fRecoilScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 10.0f), new plGroupAttribute("Recoil")),
    PL_MEMBER_PROPERTY("AimRecoilScale", m_fAimRecoilScale)->AddAttributes(new plDefaultValueAttribute(0.7f), new plClampValueAttribute(0.0f, 10.0f), new plGroupAttribute("Recoil")),
    PL_MEMBER_PROPERTY("RecoilReset", m_RecoilReset)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.35)), new plGroupAttribute("Recoil")),

    PL_MEMBER_PROPERTY("AimFovScale", m_fAimFovScale)->AddAttributes(new plDefaultValueAttribute(0.7f), new plClampValueAttribute(0.05f, 1.0f), new plGroupAttribute("Aiming")),
    PL_MEMBER_PROPERTY("AimTime", m_AimTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.18)), new plGroupAttribute("Aiming")),
    PL_MEMBER_PROPERTY("AimLookScale", m_fAimLookScale)->AddAttributes(new plDefaultValueAttribute(0.55f), new plClampValueAttribute(0.05f, 1.0f), new plGroupAttribute("Aiming")),
    PL_MEMBER_PROPERTY("AimMoveScale", m_fAimMoveScale)->AddAttributes(new plDefaultValueAttribute(0.75f), new plClampValueAttribute(0.0f, 1.0f), new plGroupAttribute("Aiming")),
    PL_MEMBER_PROPERTY("AimOffset", m_vAimOffset)->AddAttributes(new plDefaultValueAttribute(plVec3(0.0f, -0.12f, 0.04f)), new plGroupAttribute("Aiming")),

    PL_ACCESSOR_PROPERTY("ViewmodelPrefab", GetViewmodelPrefabFile, SetViewmodelPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Presentation")),
    PL_ACCESSOR_PROPERTY("WorldPrefab", GetWorldPrefabFile, SetWorldPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Presentation")),
    PL_ACCESSOR_PROPERTY("MuzzlePrefab", GetMuzzlePrefabFile, SetMuzzlePrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Presentation")),
    PL_ACCESSOR_PROPERTY("ReloadPrefab", GetReloadPrefabFile, SetReloadPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Presentation")),
    PL_ACCESSOR_PROPERTY("EquipPrefab", GetEquipPrefabFile, SetEquipPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Presentation")),
    PL_ACCESSOR_PROPERTY("EmptyPrefab", GetEmptyPrefabFile, SetEmptyPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Presentation")),
    PL_MEMBER_PROPERTY("Loudness", m_fLoudness)->AddAttributes(new plDefaultValueAttribute(60.0f), new plClampValueAttribute(0.0f, 1000.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Presentation")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsWeaponData);

namespace
{
  plPrefabResourceHandle LoadPrefab(plStringView sFile)
  {
    return plFpsUtils::LoadEffectPrefab(sFile);
  }

  /// The closest hit along the ray that is not the shooter or one of its children.
  bool RaycastIgnoringShooter(const plFpsFireContext& context, const plPhysicsWorldModuleInterface* pPhysics, plUInt8 uiCollisionLayer, const plVec3& vStart, const plVec3& vDir, float fRange, plPhysicsCastResult& out_hit)
  {
    plPhysicsQueryParameters params(uiCollisionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic | plPhysicsShapeType::Query | plPhysicsShapeType::Ragdoll | plPhysicsShapeType::Character | plPhysicsShapeType::Rope | plPhysicsShapeType::Cloth);
    params.m_bIgnoreInitialOverlap = true;

    plPhysicsCastResultArray hits;
    if (!pPhysics->RaycastAll(hits, vStart, vDir, fRange, params))
      return false;

    float fBest = plMath::MaxValue<float>();
    bool bFound = false;

    for (const plPhysicsCastResult& hit : hits.m_Results)
    {
      if (hit.m_fDistance >= fBest)
        continue;

      const plGameObject* pObject = nullptr;
      if (context.m_pShooter != nullptr && context.m_pWorld->TryGetObject(hit.m_hActorObject, pObject))
      {
        bool bOwn = false;
        for (const plGameObject* p = pObject; p != nullptr; p = p->GetParent())
        {
          if (p == context.m_pShooter)
          {
            bOwn = true;
            break;
          }
        }

        if (bOwn)
          continue;
      }

      fBest = hit.m_fDistance;
      out_hit = hit;
      bFound = true;
    }

    return bFound;
  }
} // namespace

//////////////////////////////////////////////////////////////////////////
// plFpsFireMode

plFpsFireMode::plFpsFireMode() = default;
plFpsFireMode::~plFpsFireMode() = default;

void plFpsFireMode::Fire(const plFpsFireContext& context) const
{
  PL_IGNORE_UNUSED(context);
}

plVec3 plFpsFireMode::ApplySpread(const plVec3& vDirection, float fSpreadDegrees, plRandom& ref_rng)
{
  if (fSpreadDegrees <= 0.0f)
    return vDirection;

  // uniform in radius (not area), so hits cluster toward the centre of the cone
  const plAngle angle = plAngle::MakeFromDegree(fSpreadDegrees * ref_rng.FloatZeroToOneInclusive());
  const plAngle around = plAngle::MakeFromDegree(360.0f * ref_rng.FloatZeroToOneExclusive());

  const plVec3 vUp = vDirection.GetOrthogonalVector().GetNormalized();
  const plVec3 vRight = vDirection.CrossRH(vUp).GetNormalized();

  const plVec3 vOffset = (vUp * plMath::Cos(around) + vRight * plMath::Sin(around)) * plMath::Tan(angle);
  return (vDirection + vOffset).GetNormalized();
}

void plFpsFireMode::FillDamage(const plFpsFireContext& context, float fDamage, float fDistance, plMsgFpsDamage& out_msg)
{
  const plFpsWeaponData* pData = context.m_pData;

  out_msg.m_fDamage = fDamage;
  out_msg.m_sDamageType = pData->m_sDamageType;
  out_msg.m_fDistance = fDistance;
  out_msg.m_fFalloffStart = pData->m_fFalloffStart;
  out_msg.m_fFalloffEnd = pData->m_fFalloffEnd;
  out_msg.m_fFalloffMinFraction = pData->m_fMinDamagePercent / 100.0f;
  out_msg.m_sSourceName = pData->m_sDisplayName;

  if (context.m_pShooter != nullptr)
    out_msg.m_hInstigator = context.m_pShooter->GetHandle();
}

void plFpsFireMode::SpawnImpact(plWorld* pWorld, const plPhysicsCastResult& hit, const plVec3& vDirection, float fImpulse, plStringView sImpactInteraction, const plUInt16* pTeam)
{
  if (!sImpactInteraction.IsEmpty() && hit.m_hSurface.IsValid())
  {
    plResourceLock<plSurfaceResource> pSurface(hit.m_hSurface, plResourceAcquireMode::BlockTillLoaded_NeverFail);
    if (pSurface.GetAcquireResult() == plResourceAcquireResult::Final)
    {
      pSurface->InteractWithSurface(pWorld, hit.m_hActorObject, hit.m_vPosition, hit.m_vNormal, vDirection, plTempHashedString(sImpactInteraction), pTeam);
    }
  }

  plGameObject* pActor = nullptr;
  if (fImpulse > 0.0f && pWorld->TryGetObject(hit.m_hActorObject, pActor))
  {
    plMsgPhysicsAddImpulse msg;
    msg.m_vGlobalPosition = hit.m_vPosition;
    msg.m_vImpulse = vDirection * fImpulse;
    msg.m_uiObjectFilterID = hit.m_uiObjectFilterID;
    msg.m_pInternalPhysicsShape = hit.m_pInternalPhysicsShape;
    msg.m_pInternalPhysicsActor = hit.m_pInternalPhysicsActor;
    pActor->SendMessage(msg);
  }
}

void plFpsFireMode::DeliverDamage(plGameObject* pHitObject, plMsgFpsDamage& msg, const plComponent* pSender)
{
  if (pHitObject == nullptr || msg.m_fDamage <= 0.0f)
    return;

  if (!pHitObject->SendEventMessage(msg, pSender))
  {
    // no FPS health above the hit object: breakables, destructibles and scripts take a plain plMsgDamage
    plMsgDamage plain;
    plain.m_fDamage = msg.m_fDamage * plFpsDamage::ComputeFalloff(msg.m_fDistance, msg.m_fFalloffStart, msg.m_fFalloffEnd, msg.m_fFalloffMinFraction);
    plain.m_fImpulse = msg.m_fImpulse;
    plain.m_sHitObjectName = msg.m_sHitObjectName;
    plain.m_vGlobalPosition = msg.m_vGlobalPosition;
    plain.m_vImpactDirection = msg.m_vImpactDirection;
    pHitObject->SendEventMessage(plain, pSender);
  }
}

void plFpsFireMode::ApplyHit(const plFpsFireContext& context, const plPhysicsCastResult& hit, const plVec3& vDirection, float fDamage, float fImpulse, plStringView sImpactInteraction)
{
  plWorld* pWorld = context.m_pWorld;

  const plUInt16* pTeam = context.m_pShooter ? &context.m_pShooter->GetTeamID() : nullptr;
  SpawnImpact(pWorld, hit, vDirection, fImpulse, sImpactInteraction, pTeam);

  plGameObject* pShape = nullptr;
  if (!pWorld->TryGetObject(hit.m_hShapeObject, pShape) && !pWorld->TryGetObject(hit.m_hActorObject, pShape))
    return;

  plMsgFpsDamage msg;
  FillDamage(context, fDamage, hit.m_fDistance, msg);
  msg.m_sHitObjectName = pShape->GetName();
  msg.m_vGlobalPosition = hit.m_vPosition;
  msg.m_vImpactDirection = vDirection;
  msg.m_fImpulse = fImpulse;

  DeliverDamage(pShape, msg, context.m_pWeapon);
}

//////////////////////////////////////////////////////////////////////////
// plFpsHitscanFireMode

plFpsHitscanFireMode::plFpsHitscanFireMode() = default;

void plFpsHitscanFireMode::SetTracerPrefabFile(plStringView sFile)
{
  m_hTracerPrefab = LoadPrefab(sFile);
}

plStringView plFpsHitscanFireMode::GetTracerPrefabFile() const
{
  return plFpsUtils::GetResourceId(m_hTracerPrefab);
}

void plFpsHitscanFireMode::SetImpactPrefabFile(plStringView sFile)
{
  m_hImpactPrefab = LoadPrefab(sFile);
}

plStringView plFpsHitscanFireMode::GetImpactPrefabFile() const
{
  return plFpsUtils::GetResourceId(m_hImpactPrefab);
}

void plFpsHitscanFireMode::PreloadPrefabs() const
{
  if (m_hTracerPrefab.IsValid())
    plResourceManager::PreloadResource(m_hTracerPrefab);
  if (m_hImpactPrefab.IsValid())
    plResourceManager::PreloadResource(m_hImpactPrefab);
}

float plFpsHitscanFireMode::ComputePenetratedDamage(float fBaseDamage, float fRetention, plUInt32 uiPenetrations)
{
  if (fBaseDamage <= 0.0f)
    return 0.0f;
  if (uiPenetrations == 0)
    return fBaseDamage;
  const float fClamped = plMath::Clamp(fRetention, 0.05f, 1.0f);
  return fBaseDamage * plMath::Pow(fClamped, static_cast<float>(uiPenetrations));
}

void plFpsHitscanFireMode::Fire(const plFpsFireContext& context) const
{
  const plPhysicsWorldModuleInterface* pPhysics = context.m_pWorld->GetModule<plPhysicsWorldModuleInterface>();
  if (pPhysics == nullptr)
    return;

  const plUInt32 uiPellets = plMath::Max(1u, m_uiPellets);
  const float fDamagePerPellet = context.m_pData->m_fDamage / uiPellets;
  const plUInt32 uiMaxImpacts = uiPellets > 1 ? plMath::Max<plUInt32>(1u, m_uiMaxImpactEffectsPerShot) : 0xFFFFFFFFu;
  plUInt32 uiSpawnedImpacts = 0;

  for (plUInt32 i = 0; i < uiPellets; ++i)
  {
    plVec3 vDir = ApplySpread(context.m_vDirection, context.m_fSpreadDegrees, *context.m_pRandom);

    if (uiPellets > 1)
      vDir = ApplySpread(vDir, m_fPelletSpread, *context.m_pRandom);

    plVec3 vRayOrigin = context.m_vOrigin;
    float fRemainingRange = m_fRange;
    float fTravelled = 0.0f;
    float fRemainingPower = m_fPenetrationPower;
    plUInt32 uiPenetrations = 0;
    plVec3 vFinalEnd = context.m_vOrigin + vDir * m_fRange;
    const plGameObject* pFirstHitObj = nullptr;

    while (fRemainingRange > 0.05f)
    {
      plPhysicsCastResult hit;
      const bool bHit = RaycastIgnoringShooter(context, pPhysics, m_uiCollisionLayer, vRayOrigin, vDir, fRemainingRange, hit);
      if (!bHit)
        break;

      const float fTotalDistance = fTravelled + hit.m_fDistance;
      vFinalEnd = hit.m_vPosition;

      plGameObject* pHitObject = nullptr;
      if (!context.m_pWorld->TryGetObject(hit.m_hShapeObject, pHitObject))
        context.m_pWorld->TryGetObject(hit.m_hActorObject, pHitObject);

      if (pFirstHitObj == nullptr)
        pFirstHitObj = pHitObject;

      const float fHitDamage = ComputePenetratedDamage(fDamagePerPellet, m_fPenetrationDamageRetention, uiPenetrations);
      const bool bSpawnFx = (uiSpawnedImpacts < uiMaxImpacts);
      if (bSpawnFx)
      {
        ++uiSpawnedImpacts;
        plPhysicsCastResult adjustedHit = hit;
        adjustedHit.m_fDistance = fTotalDistance;
        ApplyHit(context, adjustedHit, vDir, fHitDamage, m_fImpulse, m_sImpactInteraction);

        if (m_hImpactPrefab.IsValid())
        {
          plTransform t;
          t.m_vPosition = hit.m_vPosition + hit.m_vNormal * 0.01f;
          t.m_qRotation = plQuat::MakeShortestRotation(plVec3::MakeAxisX(), hit.m_vNormal);
          plFpsUtils::SpawnEffect(context.m_pWorld, m_hImpactPrefab, t, context.m_pShooter);
        }
      }
      else if (pHitObject != nullptr)
      {
        // Still deliver full damage for throttled shotgun pellets, just skip redundant impact prefabs/interactions.
        plMsgFpsDamage msg;
        FillDamage(context, fHitDamage, fTotalDistance, msg);
        msg.m_sHitObjectName = pHitObject->GetName();
        msg.m_vGlobalPosition = hit.m_vPosition;
        msg.m_vImpactDirection = vDir;
        msg.m_fImpulse = m_fImpulse;
        DeliverDamage(pHitObject, msg, context.m_pWeapon);
      }

      // Penetration continuation
      if (uiPenetrations >= m_uiMaxPenetrations || fRemainingPower <= 0.01f)
        break;

      const float fStepMax = plMath::Min(m_fPenetrationMaxThickness, fRemainingPower);
      const float fProbeDist = plMath::Min(fStepMax, fRemainingRange - hit.m_fDistance);
      if (fProbeDist <= 0.04f)
        break;

      // Probe backwards from entry + fProbeDist to find exit point of thin cover (or step cleanly past thin actor hitboxes).
      const plVec3 vProbeStart = hit.m_vPosition + vDir * fProbeDist;
      plPhysicsCastResult exitHit;
      plPhysicsQueryParameters exitQuery(m_uiCollisionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic | plPhysicsShapeType::Character | plPhysicsShapeType::Query);
      float fThickness = 0.0f;
      if (pPhysics->Raycast(exitHit, vProbeStart, -vDir, fProbeDist, exitQuery))
      {
        fThickness = plMath::Max(0.02f, fProbeDist - exitHit.m_fDistance);
      }
      else
      {
        // Either completely clear past thin actor/shape, or solid wall thicker than fProbeDist.
        // Check whether vProbeStart itself is inside solid static geometry via tiny reverse cast or allow pass if hit was dynamic/character.
        const bool bHitHasHealth = pHitObject != nullptr && plFpsUtils::FindComponentInParents<plFpsHealthComponent>(pHitObject) != nullptr;
        if (!bHitHasHealth)
          break;
        fThickness = 0.15f;
      }

      if (fThickness > fRemainingPower)
        break;

      fRemainingPower -= fThickness;
      ++uiPenetrations;
      const float fAdvance = hit.m_fDistance + fThickness + 0.03f;
      vRayOrigin = vRayOrigin + vDir * fAdvance;
      fTravelled += fAdvance;
      fRemainingRange -= fAdvance;
    }

    if (plFpsWorldModule::IsShotViewEnabled())
      context.m_pWorld->GetOrCreateModule<plFpsWorldModule>()->RecordShot(context.m_pShooter, context.m_vOrigin, vFinalEnd, pFirstHitObj);

    if (m_hTracerPrefab.IsValid())
    {
      const plVec3 vToEnd = vFinalEnd - context.m_vMuzzle;
      const float fDistance = vToEnd.GetLength();

      if (fDistance > 0.01f)
      {
        plTransform t;
        t.m_vPosition = context.m_vMuzzle;
        t.m_qRotation = plQuat::MakeShortestRotation(plVec3::MakeAxisX(), vToEnd / fDistance);
        if (m_bStretchTracer)
          t.m_vScale = plVec3(fDistance, 1.0f, 1.0f);

        plFpsUtils::SpawnEffect(context.m_pWorld, m_hTracerPrefab, t, context.m_pShooter);
      }
    }
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsProjectileFireMode

plFpsProjectileFireMode::plFpsProjectileFireMode() = default;

void plFpsProjectileFireMode::SetProjectilePrefabFile(plStringView sFile)
{
  m_hProjectilePrefab = LoadPrefab(sFile);
}

plStringView plFpsProjectileFireMode::GetProjectilePrefabFile() const
{
  return plFpsUtils::GetResourceId(m_hProjectilePrefab);
}

void plFpsProjectileFireMode::SetImpactPrefabFile(plStringView sFile)
{
  m_hImpactPrefab = LoadPrefab(sFile);
}

plStringView plFpsProjectileFireMode::GetImpactPrefabFile() const
{
  return plFpsUtils::GetResourceId(m_hImpactPrefab);
}

void plFpsProjectileFireMode::PreloadPrefabs() const
{
  if (m_hProjectilePrefab.IsValid())
    plResourceManager::PreloadResource(m_hProjectilePrefab);
  if (m_hImpactPrefab.IsValid())
    plResourceManager::PreloadResource(m_hImpactPrefab);
}

void plFpsProjectileFireMode::Fire(const plFpsFireContext& context) const
{
  plWorld* pWorld = context.m_pWorld;
  const plVec3 vAimDir = ApplySpread(context.m_vDirection, context.m_fSpreadDegrees, *context.m_pRandom);

  // the projectile leaves the muzzle but flies at what the aim ray hits, so it lands under the crosshair. A muzzle
  // behind a wall (weapon pushed into it) launches from the aim origin instead, so it can not start on the far side.
  plVec3 vStart = context.m_vMuzzle;
  plVec3 vDir = vAimDir;

  if (const plPhysicsWorldModuleInterface* pPhysics = pWorld->GetModule<plPhysicsWorldModuleInterface>())
  {
    const plVec3 vToMuzzle = context.m_vMuzzle - context.m_vOrigin;
    const float fToMuzzle = vToMuzzle.GetLength();

    plPhysicsCastResult blocker;
    if (fToMuzzle > 0.001f && RaycastIgnoringShooter(context, pPhysics, m_uiCollisionLayer, context.m_vOrigin, vToMuzzle / fToMuzzle, fToMuzzle, blocker))
      vStart = context.m_vOrigin;

    const float fRange = m_fSpeed * plMath::Max(m_LifeTime.AsFloatInSeconds(), 0.1f);

    plPhysicsCastResult aimHit;
    const plVec3 vAimPoint = RaycastIgnoringShooter(context, pPhysics, m_uiCollisionLayer, context.m_vOrigin, vAimDir, fRange, aimHit) ? aimHit.m_vPosition : context.m_vOrigin + vAimDir * fRange;

    plVec3 vToAim = vAimPoint - vStart;
    const float fToAim = vToAim.GetLengthAndNormalize();

    // a target closer than the muzzle offset, or behind it, keeps the aim direction
    if (fToAim > 0.5f && vToAim.Dot(vAimDir) > 0.5f)
      vDir = vToAim;
  }

  plGameObjectDesc desc;
  desc.m_bDynamic = true;
  desc.m_sName.Assign("FpsProjectile");
  desc.m_LocalPosition = vStart;
  desc.m_LocalRotation = plQuat::MakeShortestRotation(plVec3::MakeAxisX(), vDir);
  if (context.m_pShooter)
    desc.m_uiTeamID = context.m_pShooter->GetTeamID();

  plGameObject* pProjectileObject = nullptr;
  pWorld->CreateObject(desc, pProjectileObject);

  plFpsProjectileComponent* pProjectile = nullptr;
  plFpsProjectileComponent::CreateComponent(pProjectileObject, pProjectile);

  pProjectile->m_vVelocity = vDir * m_fSpeed;
  pProjectile->m_fGravityScale = m_fGravityScale;
  pProjectile->m_LifeTime = m_LifeTime;
  pProjectile->m_fExplosionRadius = m_fExplosionRadius;
  pProjectile->m_uiCollisionLayer = m_uiCollisionLayer;
  pProjectile->m_bBounce = m_bBounce;
  pProjectile->m_fRestitution = m_fRestitution;
  pProjectile->m_fBounceDamping = m_fBounceDamping;
  pProjectile->m_uiMaxBounces = m_uiMaxBounces;
  pProjectile->m_FuseTime = m_FuseTime;
  pProjectile->m_fImpulse = m_fImpulse;
  pProjectile->m_sImpactInteraction = m_sImpactInteraction;
  pProjectile->m_hImpactPrefab = m_hImpactPrefab;
  pProjectile->m_fDamage = context.m_pData->m_fDamage;
  pProjectile->m_sDamageType = context.m_pData->m_sDamageType;
  pProjectile->m_sSourceName = context.m_pData->m_sDisplayName;
  pProjectile->m_vStartPosition = vStart;
  pProjectile->m_fFalloffStart = context.m_pData->m_fFalloffStart;
  pProjectile->m_fFalloffEnd = context.m_pData->m_fFalloffEnd;
  pProjectile->m_fFalloffMinFraction = context.m_pData->m_fMinDamagePercent / 100.0f;
  pProjectile->m_hWeapon = context.m_pWeapon ? context.m_pWeapon->GetHandle() : plComponentHandle();

  if (context.m_pShooter)
    pProjectile->m_hShooter = context.m_pShooter->GetHandle();

  if (m_hProjectilePrefab.IsValid())
  {
    plPrefabInstantiationOptions options;
    options.m_hParent = pProjectileObject->GetHandle();
    if (context.m_pShooter)
      options.m_pOverrideTeamID = &context.m_pShooter->GetTeamID();
    plPrefabResource::InstantiatePrefab(m_hProjectilePrefab, true, *pWorld, plTransform::MakeIdentity(), options);
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsMeleeFireMode

plFpsMeleeFireMode::plFpsMeleeFireMode() = default;

void plFpsMeleeFireMode::Fire(const plFpsFireContext& context) const
{
  const plPhysicsWorldModuleInterface* pPhysics = context.m_pWorld->GetModule<plPhysicsWorldModuleInterface>();
  if (pPhysics == nullptr)
    return;

  // a ray first, so the shooter's own shapes can be skipped, then a sphere sweep for near misses
  plPhysicsCastResult hit;
  bool bHit = RaycastIgnoringShooter(context, pPhysics, m_uiCollisionLayer, context.m_vOrigin, context.m_vDirection, m_fRange, hit);

  if (!bHit)
  {
    plPhysicsQueryParameters params(m_uiCollisionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic | plPhysicsShapeType::Query | plPhysicsShapeType::Ragdoll);
    params.m_bIgnoreInitialOverlap = true;

    const plVec3 vStart = context.m_vOrigin + context.m_vDirection * (m_fRadius + 0.3f);
    bHit = pPhysics->SweepTestSphere(hit, m_fRadius, vStart, context.m_vDirection, plMath::Max(0.0f, m_fRange - m_fRadius - 0.3f), params);
  }

  if (bHit)
  {
    ApplyHit(context, hit, context.m_vDirection, context.m_pData->m_fDamage, m_fImpulse, m_sImpactInteraction);
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsWeaponData

plFpsWeaponData::plFpsWeaponData() = default;

plFpsWeaponData::~plFpsWeaponData()
{
  if (m_pFireMode != nullptr)
  {
    m_pFireMode->GetDynamicRTTI()->GetAllocator()->Deallocate(m_pFireMode);
    m_pFireMode = nullptr;
  }
  if (m_pAltFireMode != nullptr)
  {
    m_pAltFireMode->GetDynamicRTTI()->GetAllocator()->Deallocate(m_pAltFireMode);
    m_pAltFireMode = nullptr;
  }
}

plVec2 plFpsWeaponData::GetRecoil(plUInt32 uiShotIndex) const
{
  if (m_RecoilPattern.IsEmpty())
    return plVec2(0.0f, 0.6f);

  return m_RecoilPattern[plMath::Min(uiShotIndex, m_RecoilPattern.GetCount() - 1)];
}

float plFpsWeaponData::ComputeSpread(plFpsMovementState::Enum movement, bool bAiming, float fBloom) const
{
  float fScale = 1.0f;

  switch (movement)
  {
    case plFpsMovementState::Walk:
    case plFpsMovementState::Sprint:
      fScale = m_fMovingSpreadScale;
      break;
    case plFpsMovementState::Crouch:
      fScale = m_fCrouchSpreadScale;
      break;
    case plFpsMovementState::Slide:
    case plFpsMovementState::Jump:
    case plFpsMovementState::Fall:
    case plFpsMovementState::Ladder:
    case plFpsMovementState::Mantle:
      fScale = m_fAirSpreadScale;
      break;
    default:
      break;
  }

  const float fAim = bAiming ? m_fAimSpreadScale : 1.0f;
  return (m_fHipSpread * fScale + plMath::Clamp(fBloom, 0.0f, m_fMaxBloom)) * fAim;
}

float plFpsWeaponData::ComputeFalloff(float fDistance) const
{
  return plFpsDamage::ComputeFalloff(fDistance, m_fFalloffStart, m_fFalloffEnd, m_fMinDamagePercent / 100.0f);
}

void plFpsWeaponData::PreloadPrefabs() const
{
  if (m_hViewmodelPrefab.IsValid())
    plResourceManager::PreloadResource(m_hViewmodelPrefab);
  if (m_hWorldPrefab.IsValid())
    plResourceManager::PreloadResource(m_hWorldPrefab);
  if (m_hMuzzlePrefab.IsValid())
    plResourceManager::PreloadResource(m_hMuzzlePrefab);
  if (m_hReloadPrefab.IsValid())
    plResourceManager::PreloadResource(m_hReloadPrefab);
  if (m_hEquipPrefab.IsValid())
    plResourceManager::PreloadResource(m_hEquipPrefab);
  if (m_hEmptyPrefab.IsValid())
    plResourceManager::PreloadResource(m_hEmptyPrefab);
  if (m_pFireMode != nullptr)
    m_pFireMode->PreloadPrefabs();
  if (m_pAltFireMode != nullptr)
    m_pAltFireMode->PreloadPrefabs();
}

void plFpsWeaponData::SetViewmodelPrefabFile(plStringView sFile)
{
  m_hViewmodelPrefab = LoadPrefab(sFile);
}

plStringView plFpsWeaponData::GetViewmodelPrefabFile() const
{
  return plFpsUtils::GetResourceId(m_hViewmodelPrefab);
}

void plFpsWeaponData::SetWorldPrefabFile(plStringView sFile)
{
  m_hWorldPrefab = LoadPrefab(sFile);
}

plStringView plFpsWeaponData::GetWorldPrefabFile() const
{
  return plFpsUtils::GetResourceId(m_hWorldPrefab);
}

void plFpsWeaponData::SetMuzzlePrefabFile(plStringView sFile)
{
  m_hMuzzlePrefab = LoadPrefab(sFile);
}

plStringView plFpsWeaponData::GetMuzzlePrefabFile() const
{
  return plFpsUtils::GetResourceId(m_hMuzzlePrefab);
}
