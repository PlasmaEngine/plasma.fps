#include <FpsPlugin/FpsPCH.h>

#include <CamerasPlugin/Core/CameraMessages.h>
#include <CamerasPlugin/Core/CameraWorldModule.h>
#include <FpsPlugin/Core/FpsWorldModule.h>

#include <Core/Interfaces/PhysicsWorldModule.h>
#include <Foundation/Containers/HashSet.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Weapons/FpsProjectileComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsProjectileComponent, 1, plComponentMode::Dynamic)
{
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plHiddenAttribute(),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsProjectileComponent::plFpsProjectileComponent() = default;
plFpsProjectileComponent::~plFpsProjectileComponent() = default;

void plFpsProjectileComponent::Update()
{
  if (m_bDone)
    return;

  plWorld* pWorld = GetWorld();
  const float fDelta = (float)pWorld->GetClock().GetTimeDiff().GetSeconds();
  m_Age += pWorld->GetClock().GetTimeDiff();

  plGameObject* pOwner = GetOwner();
  const plVec3 vPos = pOwner->GetGlobalPosition();

  if (m_FuseTime.IsPositive() && m_Age >= m_FuseTime)
  {
    Explode(vPos, plVec3::MakeAxisZ());
    return;
  }

  if (m_Age >= m_LifeTime)
  {
    // an explosive goes off where its time runs out (a timed grenade); anything else just vanishes, without an impact
    // effect in mid-air
    if (m_fExplosionRadius > 0.0f)
    {
      const plVec3 vNorm = m_vVelocity.IsZero(0.001f) ? plVec3::MakeAxisZ() : -m_vVelocity.GetNormalized();
      Explode(vPos, vNorm);
    }
    else
    {
      m_bDone = true;
      pWorld->DeleteObjectDelayed(pOwner->GetHandle());
    }
    return;
  }

  if (m_bAtRest)
    return;

  const plPhysicsWorldModuleInterface* pPhysics = pWorld->GetModule<plPhysicsWorldModuleInterface>();
  if (pPhysics == nullptr)
    return;

  if (m_fGravityScale != 0.0f)
    m_vVelocity += pPhysics->GetGravity() * m_fGravityScale * fDelta;

  plVec3 vStep = m_vVelocity * fDelta;
  const float fDistance = vStep.GetLengthAndNormalize();

  if (fDistance <= 0.0f)
    return;

  plPhysicsQueryParameters params(m_uiCollisionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic | plPhysicsShapeType::Query | plPhysicsShapeType::Ragdoll | plPhysicsShapeType::Character);
  params.m_bIgnoreInitialOverlap = true;

  plPhysicsCastResultArray hits;
  pPhysics->RaycastAll(hits, vPos, vStep, fDistance, params);

  const plGameObject* pShooter = nullptr;
  pWorld->TryGetObject(m_hShooter, pShooter);

  const plPhysicsCastResult* pClosest = nullptr;
  for (const plPhysicsCastResult& hit : hits.m_Results)
  {
    if (pClosest != nullptr && hit.m_fDistance >= pClosest->m_fDistance)
      continue;

    const plGameObject* pObject = nullptr;
    if (pShooter != nullptr && pWorld->TryGetObject(hit.m_hActorObject, pObject))
    {
      bool bOwn = false;
      for (const plGameObject* p = pObject; p != nullptr; p = p->GetParent())
        bOwn |= (p == pShooter);

      if (bOwn)
        continue;
    }

    pClosest = &hit;
  }

  if (pClosest == nullptr)
  {
    pOwner->SetGlobalPosition(vPos + vStep * fDistance);
    pOwner->SetGlobalRotation(plQuat::MakeShortestRotation(plVec3::MakeAxisX(), vStep));
    return;
  }

  const plPhysicsCastResult hit = *pClosest;
  const plUInt16 uiTeam = pOwner->GetTeamID();

  // Bouncing throwable: reflect off surface and wait for fuse (or max bounces) instead of detonating on first contact.
  if (m_bBounce && (m_FuseTime.IsPositive() || m_uiBounceCount < m_uiMaxBounces))
  {
    plFpsFireMode::SpawnImpact(pWorld, hit, vStep, m_fImpulse * 0.1f, m_sImpactInteraction, &uiTeam);

    const plVec3 vN = hit.m_vNormal.IsZero(0.001f) ? plVec3::MakeAxisZ() : hit.m_vNormal.GetNormalized();
    const float fVn = m_vVelocity.Dot(vN);
    const plVec3 vNormalVel = vN * fVn;
    const plVec3 vTangentVel = m_vVelocity - vNormalVel;

    m_vVelocity = vTangentVel * plMath::Clamp(m_fBounceDamping, 0.0f, 1.0f) - vNormalVel * plMath::Clamp(m_fRestitution, 0.0f, 1.0f);
    pOwner->SetGlobalPosition(hit.m_vPosition + vN * 0.04f);
    ++m_uiBounceCount;

    if (m_vVelocity.GetLength() < 0.45f || m_uiBounceCount >= m_uiMaxBounces)
    {
      if (m_FuseTime.IsPositive())
      {
        m_vVelocity.SetZero();
        m_bAtRest = true;
        return;
      }
      // No fuse: detonate once max bounces reached.
    }
    else
    {
      return;
    }
  }

  plFpsFireMode::SpawnImpact(pWorld, hit, vStep, m_fExplosionRadius > 0.0f ? 0.0f : m_fImpulse, m_sImpactInteraction, &uiTeam);

  // direct hit
  plGameObject* pHitObject = nullptr;
  if (pWorld->TryGetObject(hit.m_hShapeObject, pHitObject) || pWorld->TryGetObject(hit.m_hActorObject, pHitObject))
  {
    plMsgFpsDamage msg;
    msg.m_fDamage = m_fDamage;
    msg.m_sDamageType = m_sDamageType;
    msg.m_hInstigator = m_hShooter;
    msg.m_sHitObjectName = pHitObject->GetName();
    msg.m_vGlobalPosition = hit.m_vPosition;
    msg.m_vImpactDirection = vStep;
    msg.m_fImpulse = m_fImpulse;
    msg.m_fDistance = (hit.m_vPosition - m_vStartPosition).GetLength();
    msg.m_fFalloffStart = m_fFalloffStart;
    msg.m_fFalloffEnd = m_fFalloffEnd;
    msg.m_fFalloffMinFraction = m_fFalloffMinFraction;
    msg.m_sSourceName = m_sSourceName;

    // an explosion deals its damage to the direct target through the blast, not twice
    if (m_fExplosionRadius <= 0.0f)
      plFpsFireMode::DeliverDamage(pHitObject, msg, this);
  }

  Explode(hit.m_vPosition, hit.m_vNormal);
}

void plFpsProjectileComponent::Explode(const plVec3& vPosition, const plVec3& vNormal)
{
  plWorld* pWorld = GetWorld();
  m_bDone = true;

  if (m_hImpactPrefab.IsValid())
  {
    plPrefabInstantiationOptions options;
    const plUInt16 uiTeam = GetOwner()->GetTeamID();
    options.m_pOverrideTeamID = &uiTeam;

    plTransform t(vPosition, plQuat::MakeShortestRotation(plVec3::MakeAxisZ(), vNormal.IsZero() ? plVec3::MakeAxisZ() : vNormal));
    plPrefabResource::InstantiatePrefab(m_hImpactPrefab, true, *pWorld, t, options);
  }

  const plPhysicsWorldModuleInterface* pPhysics = pWorld->GetModule<plPhysicsWorldModuleInterface>();

  if (m_fExplosionRadius > 0.0f)
  {
    const float fShakeScale = plFpsWorldModule::GetAccessibilityScreenShakeScale();
    if (fShakeScale > 0.0f)
    {
      if (plCameraWorldModule* pCamMod = pWorld->GetModule<plCameraWorldModule>())
      {
        plMsgCameraImpulse shake;
        shake.m_Type = plCameraImpulseType::Shake;
        shake.m_fStrength = plMath::Clamp(0.45f + m_fExplosionRadius * 0.04f, 0.35f, 1.0f) * fShakeScale;
        shake.m_vPosition = vPosition;
        shake.m_fRadius = m_fExplosionRadius * 3.0f;
        pCamMod->PlayImpulse(shake);
      }
    }
  }

  if (m_fExplosionRadius > 0.0f && pPhysics != nullptr)
  {
    plPhysicsQueryParameters params(m_uiCollisionLayer, plPhysicsShapeType::Dynamic | plPhysicsShapeType::Query | plPhysicsShapeType::Ragdoll | plPhysicsShapeType::Character);

    plPhysicsOverlapResultArray overlaps;
    pPhysics->QueryShapesInSphere(overlaps, m_fExplosionRadius, vPosition, params);

    // each health component (or object without one) takes the blast once, from its closest visible shape
    struct Target
    {
      plUInt32 m_uiOverlap = 0;
      float m_fDistance = 0.0f;
      plVec3 m_vDirection;
      plGameObject* m_pShape = nullptr;
    };

    plHashTable<plGameObjectHandle, Target> targets;

    // the blast starts just off the surface it hit, so the wall itself does not block it
    const plVec3 vOrigin = vPosition + (vNormal.IsZero() ? plVec3::MakeZero() : vNormal * 0.05f);

    for (plUInt32 i = 0; i < overlaps.m_Results.GetCount(); ++i)
    {
      const plPhysicsOverlapResult& overlap = overlaps.m_Results[i];

      plGameObject* pShape = nullptr;
      if (!pWorld->TryGetObject(overlap.m_hShapeObject, pShape) && !pWorld->TryGetObject(overlap.m_hActorObject, pShape))
        continue;

      plFpsHealthComponent* pHealth = plFpsUtils::FindComponentInParents<plFpsHealthComponent>(pShape);
      const plGameObjectHandle hKey = pHealth ? pHealth->GetOwner()->GetHandle() : overlap.m_hActorObject;

      plVec3 vToCenter = overlap.m_vCenterPosition - vOrigin;
      float fDistance = vToCenter.GetLengthAndNormalize();

      if (vToCenter.IsZero(0.0001f))
        vToCenter = plVec3::MakeAxisZ();

      // the distance to the shape's surface, where the ray from the blast enters it
      {
        plPhysicsQueryParameters surfaceParams(m_uiCollisionLayer, plPhysicsShapeType::Dynamic | plPhysicsShapeType::Query | plPhysicsShapeType::Ragdoll | plPhysicsShapeType::Character);

        plPhysicsCastResultArray surfaceHits;
        pPhysics->RaycastAll(surfaceHits, vOrigin, vToCenter, fDistance, surfaceParams);

        for (const plPhysicsCastResult& hit : surfaceHits.m_Results)
        {
          if (hit.m_hShapeObject == overlap.m_hShapeObject && hit.m_fDistance < fDistance)
            fDistance = hit.m_fDistance;
        }
      }

      // walls stop the blast
      {
        plPhysicsQueryParameters wallParams(m_uiCollisionLayer, plPhysicsShapeType::Static);
        wallParams.m_bIgnoreInitialOverlap = true;

        plPhysicsCastResult wall;
        if (fDistance > 0.05f && pPhysics->Raycast(wall, vOrigin, vToCenter, fDistance - 0.02f, wallParams))
        {
          const plGameObject* pWall = nullptr;
          bool bOwnShape = false;
          if (pWorld->TryGetObject(wall.m_hShapeObject, pWall))
          {
            for (const plGameObject* p = pWall; p != nullptr; p = p->GetParent())
              bOwnShape |= (p->GetHandle() == hKey);
          }

          if (!bOwnShape)
            continue;
        }
      }

      Target* pExisting = nullptr;
      if (targets.TryGetValue(hKey, pExisting) && pExisting->m_fDistance <= fDistance)
        continue;

      Target& target = targets[hKey];
      target.m_uiOverlap = i;
      target.m_fDistance = fDistance;
      target.m_vDirection = vToCenter;
      target.m_pShape = pShape;
    }

    for (auto it : targets)
    {
      const Target& target = it.Value();
      const plPhysicsOverlapResult& overlap = overlaps.m_Results[target.m_uiOverlap];
      plGameObject* pShape = target.m_pShape;
      const plVec3 vToTarget = target.m_vDirection;
      const float fScale = plMath::Clamp(1.0f - target.m_fDistance / m_fExplosionRadius, 0.0f, 1.0f);

      if (fScale <= 0.0f)
        continue;

      plGameObject* pActor = nullptr;
      if (m_fImpulse > 0.0f && pWorld->TryGetObject(overlap.m_hActorObject, pActor))
      {
        plMsgPhysicsAddImpulse impulse;
        impulse.m_vGlobalPosition = overlap.m_vCenterPosition;
        impulse.m_vImpulse = vToTarget * (m_fImpulse * fScale);
        impulse.m_uiObjectFilterID = overlap.m_uiObjectFilterID;
        impulse.m_pInternalPhysicsShape = overlap.m_pInternalPhysicsShape;
        impulse.m_pInternalPhysicsActor = overlap.m_pInternalPhysicsActor;
        pActor->SendMessage(impulse);
      }

      plMsgFpsDamage msg;
      msg.m_fDamage = m_fDamage * fScale;
      msg.m_sDamageType = m_sDamageType;
      msg.m_hInstigator = m_hShooter;
      // a blast has no hit zone: no head multiplier for a head that happens to be the closest shape
      msg.m_sHitObjectName.Clear();
      msg.m_vGlobalPosition = overlap.m_vCenterPosition;
      msg.m_vImpactDirection = vToTarget;
      msg.m_fImpulse = m_fImpulse * fScale;
      msg.m_sSourceName = m_sSourceName;

      plFpsFireMode::DeliverDamage(pShape, msg, this);
    }
  }
  else if (m_fExplosionRadius > 0.0f)
  {
    if (const plFpsWorldModule* pFps = pWorld->GetModule<plFpsWorldModule>())
    {
      for (const plComponentHandle& hHealth : pFps->GetHealthComponents())
      {
        plFpsHealthComponent* pHealth = nullptr;
        if (!pWorld->TryGetComponent(hHealth, pHealth) || pHealth->IsDead())
          continue;

        plVec3 vTo = pHealth->GetOwner()->GetGlobalPosition() - vPosition;
        const float fDist = vTo.GetLengthAndNormalize();
        if (fDist > m_fExplosionRadius)
          continue;

        const float fScale = plMath::Clamp(1.0f - fDist / m_fExplosionRadius, 0.0f, 1.0f);
        if (fScale <= 0.0f)
          continue;

        plMsgFpsDamage msg;
        msg.m_fDamage = m_fDamage * fScale;
        msg.m_sDamageType = m_sDamageType;
        msg.m_hInstigator = m_hShooter;
        msg.m_vGlobalPosition = pHealth->GetOwner()->GetGlobalPosition();
        msg.m_vImpactDirection = vTo.IsZero(0.0001f) ? plVec3::MakeAxisZ() : vTo;
        msg.m_fImpulse = m_fImpulse * fScale;
        msg.m_sSourceName = m_sSourceName;
        plFpsFireMode::DeliverDamage(pHealth->GetOwner(), msg, this);
      }
    }
  }

  pWorld->DeleteObjectDelayed(GetOwner()->GetHandle());
}
