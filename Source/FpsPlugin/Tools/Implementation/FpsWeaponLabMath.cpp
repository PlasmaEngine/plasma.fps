#include <FpsPlugin/FpsPCH.h>

#include <Foundation/Math/Random.h>
#include <FpsPlugin/Damage/FpsDamageType.h>
#include <FpsPlugin/Tools/FpsWeaponLabMath.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

namespace
{
  /// Swings the test range makes with a melee weapon.
  constexpr plUInt32 s_uiMeleeSwings = 6;

  /// Pauses of the test range's cadences.
  constexpr float s_fBurstWeaponPause = 0.3f;
  constexpr float s_fBurstsOfThreePause = 0.45f;
  constexpr float s_fTapInterval = 0.5f;

  bool IsInBox(const plVec2& v, float fLeft, float fRight, float fBottom, float fTop)
  {
    return v.x >= fLeft && v.x < fRight && v.y >= fBottom && v.y < fTop;
  }

  /// When shot uiShot leaves the barrel.
  float GetShotTime(const plFpsWeaponData& weapon, plFpsWeaponLab::Cadence cadence, plUInt32 uiShot)
  {
    const float fInterval = weapon.GetShotInterval();
    const float i = static_cast<float>(uiShot);

    switch (cadence)
    {
      case plFpsWeaponLab::Cadence::Bursts:
        return i * fInterval + plMath::Floor(i / 3.0f) * s_fBurstsOfThreePause;

      case plFpsWeaponLab::Cadence::Taps:
        return i * plMath::Max(fInterval, s_fTapInterval);

      default:
        break;
    }

    if (weapon.m_TriggerMode == plFpsTriggerMode::Burst)
    {
      const float fBurst = static_cast<float>(plMath::Max<plUInt8>(weapon.m_uiBurstCount, 1));
      return i * fInterval + plMath::Floor(i / fBurst) * s_fBurstWeaponPause;
    }

    return i * fInterval;
  }

  /// The forward direction aimed fYaw degrees right and fPitch degrees up of the dummy's chest (X forward, Y right, Z up).
  plVec3 MakeAimDirection(const plVec2& vDegrees)
  {
    const plAngle yaw = plAngle::MakeFromDegree(vDegrees.x);
    const plAngle pitch = plAngle::MakeFromDegree(vDegrees.y);
    return plVec3(plMath::Cos(pitch) * plMath::Cos(yaw), plMath::Cos(pitch) * plMath::Sin(yaw), plMath::Sin(pitch));
  }

  plVec2 ToDegrees(const plVec3& vDir)
  {
    const float fHorizontal = plMath::Sqrt(vDir.x * vDir.x + vDir.y * vDir.y);
    return plVec2(plMath::ATan2(vDir.y, vDir.x).GetDegree(), plMath::ATan2(vDir.z, fHorizontal).GetDegree());
  }
} // namespace

float plFpsWeaponLab::GetDefaultZoneMultiplier(plFpsHitZone::Enum zone)
{
  switch (zone)
  {
    case plFpsHitZone::Head:
      return 2.0f;
    case plFpsHitZone::Stomach:
      return 0.9f;
    case plFpsHitZone::Arm:
      return 0.75f;
    case plFpsHitZone::Leg:
      return 0.7f;
    default:
      return 1.0f;
  }
}

bool plFpsWeaponLab::FindDummyZone(const plVec2& vMetres, plFpsHitZone::Enum& out_zone)
{
  const float fSide = plMath::Abs(vMetres.x);
  const plVec2 vSide(fSide, vMetres.y);

  // head: a 0.12 m circle on a short neck
  if ((vMetres - plVec2(0.0f, 1.62f)).GetLength() < 0.12f || IsInBox(vSide, 0.0f, 0.06f, 1.5f, 1.56f))
  {
    out_zone = plFpsHitZone::Head;
    return true;
  }

  if (IsInBox(vSide, 0.0f, 0.21f, 1.0f, 1.5f))
  {
    out_zone = plFpsHitZone::Torso;
    return true;
  }

  if (IsInBox(vSide, 0.0f, 0.19f, 0.85f, 1.0f))
  {
    out_zone = plFpsHitZone::Stomach;
    return true;
  }

  if (IsInBox(vSide, 0.21f, 0.31f, 0.85f, 1.48f))
  {
    out_zone = plFpsHitZone::Arm;
    return true;
  }

  // two legs with a gap between them
  if (IsInBox(vSide, 0.02f, 0.19f, 0.0f, 0.85f))
  {
    out_zone = plFpsHitZone::Leg;
    return true;
  }

  return false;
}

plFpsDamageInput plFpsWeaponLab::MakeDamageInput(const plFpsWeaponData& weapon, const plFpsDamageType* pDamageType, float fDistance, plFpsHitZone::Enum zone, float fArmor, float fBaseDamage)
{
  plFpsDamageInput in;
  in.m_fBaseDamage = fBaseDamage < 0.0f ? weapon.m_fDamage : fBaseDamage;
  in.m_fDistance = fDistance;
  in.m_fFalloffStart = weapon.m_fFalloffStart;
  in.m_fFalloffEnd = weapon.m_fFalloffEnd;
  in.m_fFalloffMinFraction = weapon.m_fMinDamagePercent / 100.0f;
  in.m_bUseFalloff = weapon.m_fFalloffEnd > weapon.m_fFalloffStart;
  in.m_fArmor = fArmor;
  in.m_sDamageSource = weapon.m_sDisplayName;

  bool bUsesZones = true;

  if (pDamageType != nullptr)
  {
    in.m_fArmorAbsorb = pDamageType->m_fArmorAbsorb;
    in.m_fArmorPenetration = pDamageType->m_fArmorPenetration;
    in.m_bUseFalloff = in.m_bUseFalloff && pDamageType->m_bUsesFalloff;
    in.m_sDamageTypeName = pDamageType->m_sDisplayName;
    bUsesZones = pDamageType->m_bUsesHitZones;
  }

  in.m_Zone = bUsesZones ? zone : plFpsHitZone::Body;
  in.m_fZoneMultiplier = GetDefaultZoneMultiplier(in.m_Zone);
  return in;
}

float plFpsWeaponLab::GetReach(const plFpsWeaponData& weapon)
{
  return weapon.m_pFireMode != nullptr ? weapon.m_pFireMode->GetRange() : 100.0f;
}

bool plFpsWeaponLab::IsMelee(const plFpsWeaponData& weapon)
{
  return plDynamicCast<const plFpsMeleeFireMode*>(weapon.m_pFireMode) != nullptr;
}

bool plFpsWeaponLab::IsProjectile(const plFpsWeaponData& weapon)
{
  return plDynamicCast<const plFpsProjectileFireMode*>(weapon.m_pFireMode) != nullptr;
}

plUInt32 plFpsWeaponLab::GetPellets(const plFpsWeaponData& weapon)
{
  if (const plFpsHitscanFireMode* pHitscan = plDynamicCast<const plFpsHitscanFireMode*>(weapon.m_pFireMode))
    return plMath::Max<plUInt32>(pHitscan->m_uiPellets, 1);

  return 1;
}

plUInt32 plFpsWeaponLab::GetShotsPerMagazine(const plFpsWeaponData& weapon)
{
  if (weapon.m_sAmmoType.IsEmpty() || weapon.m_uiMagazineSize == 0)
    return 0;

  return plMath::Max<plUInt32>(weapon.m_uiMagazineSize / plMath::Max<plUInt8>(weapon.m_uiAmmoPerShot, 1), 1);
}

float plFpsWeaponLab::GetFullReloadTime(const plFpsWeaponData& weapon)
{
  const float fReload = weapon.m_ReloadTime.AsFloatInSeconds();
  return weapon.m_bReloadPerRound ? fReload * static_cast<float>(plMath::Max<plUInt32>(GetShotsPerMagazine(weapon), 1)) : fReload;
}

void plFpsWeaponLab::SimulateMagazine(const plFpsWeaponData& weapon, const plFpsDamageType* pDamageType, const RangeSettings& settings, RangeResult& out_result)
{
  out_result = RangeResult();

  const float fDistance = plMath::Max(settings.m_fDistance, 0.1f);
  const float fInterval = weapon.GetShotInterval();
  const float fReach = GetReach(weapon);
  const bool bMelee = IsMelee(weapon);
  const plFpsProjectileFireMode* pProjectile = plDynamicCast<const plFpsProjectileFireMode*>(weapon.m_pFireMode);
  const plFpsHitscanFireMode* pHitscan = plDynamicCast<const plFpsHitscanFireMode*>(weapon.m_pFireMode);
  const plUInt32 uiPellets = GetPellets(weapon);
  const float fPelletSpread = pHitscan != nullptr ? pHitscan->m_fPelletSpread : 0.0f;
  const plUInt32 uiMagazine = GetShotsPerMagazine(weapon);
  const plUInt32 uiPulls = bMelee || uiMagazine == 0 ? s_uiMeleeSwings : uiMagazine;

  plRandom rng;
  rng.Initialize(settings.m_uiSeed);

  float fHealth = settings.m_fHealth;
  float fArmor = settings.m_fArmor;
  float fBloom = 0.0f;
  plUInt32 uiRecoilIndex = 0;
  plVec2 vAim = plVec2::MakeZero();
  float fLastTime = 0.0f;

  if (fDistance > fReach)
  {
    plStringBuilder sNote;
    sNote.SetFormat("Out of reach: the weapon reaches {} m, the target is at {} m", plArgF(fReach, 1), plArgF(fDistance, 1));
    out_result.m_sNote = sNote;
  }

  for (plUInt32 uiShot = 0; uiShot < uiPulls; ++uiShot)
  {
    const float fTime = GetShotTime(weapon, settings.m_Cadence, uiShot);

    // recovery while the trigger rests, as plFpsWeaponComponent does it
    if (uiShot > 0)
    {
      const float fGap = fTime - fLastTime;
      fBloom = plMath::Max(0.0f, fBloom - weapon.m_fBloomRecovery * plMath::Max(0.0f, fGap - fInterval * 1.5f));

      if (fGap >= weapon.m_RecoilReset.AsFloatInSeconds())
      {
        uiRecoilIndex = 0;
        vAim.SetZero();
      }
    }

    const float fSpread = weapon.ComputeSpread(settings.m_Movement, settings.m_bAiming, fBloom);

    RangeAim& aim = out_result.m_Aims.ExpandAndGetRef();
    aim.m_fTime = fTime;
    aim.m_vDegrees = vAim;
    aim.m_fSpread = fSpread;

    if (bMelee)
    {
      if (fDistance <= fReach)
      {
        const plFpsDamageResult res = plFpsDamage::Compute(MakeDamageInput(weapon, pDamageType, fDistance, plFpsHitZone::Torso, fArmor));
        fArmor -= res.m_fArmorDamage;
        fHealth -= res.m_fHealthDamage;

        RangeShot& shot = out_result.m_Shots.ExpandAndGetRef();
        shot.m_fTime = fTime;
        shot.m_uiShot = uiShot;
        shot.m_vDegrees = vAim;
        shot.m_vMetres = plVec2(0.0f, AimHeight);
        shot.m_bOnTarget = true;
        shot.m_Zone = plFpsHitZone::Torso;
        shot.m_bDealtDamage = true;

        ++out_result.m_uiHits;
        ++out_result.m_uiTotal;

        if (fHealth <= 0.0f && out_result.m_iKillShot < 0)
        {
          out_result.m_iKillShot = static_cast<plInt32>(uiShot);
          out_result.m_fKillTime = fTime;
        }
      }
    }
    else
    {
      const plVec3 vAimDir = MakeAimDirection(vAim);

      for (plUInt32 uiPellet = 0; uiPellet < uiPellets; ++uiPellet)
      {
        plVec3 vDir = plFpsFireMode::ApplySpread(vAimDir, fSpread, rng);

        if (uiPellets > 1)
          vDir = plFpsFireMode::ApplySpread(vDir, fPelletSpread, rng);

        plVec2 vDegrees = ToDegrees(vDir);
        float fLandTime = fTime;

        // projectiles take their flight time and drop under gravity
        if (pProjectile != nullptr)
        {
          const float fFlight = fDistance / plMath::Max(pProjectile->m_fSpeed, 0.1f);
          fLandTime += fFlight;

          const float fDrop = 0.5f * Gravity * pProjectile->m_fGravityScale * fFlight * fFlight;
          vDegrees.y -= plMath::ATan(fDrop / fDistance).GetDegree();
        }

        RangeShot& shot = out_result.m_Shots.ExpandAndGetRef();
        shot.m_fTime = fLandTime;
        shot.m_uiShot = uiShot;
        shot.m_vDegrees = vDegrees;
        shot.m_vMetres = plVec2(plMath::Tan(plAngle::MakeFromDegree(vDegrees.x)) * fDistance, AimHeight + plMath::Tan(plAngle::MakeFromDegree(vDegrees.y)) * fDistance);

        // beyond Range (hitscan) or Speed x LifeTime (projectiles) nothing arrives
        const bool bInReach = fDistance <= fReach;
        shot.m_bOnTarget = bInReach && FindDummyZone(shot.m_vMetres, shot.m_Zone);

        ++out_result.m_uiTotal;

        if (shot.m_bOnTarget)
        {
          ++out_result.m_uiHits;

          if (shot.m_Zone == plFpsHitZone::Head)
            ++out_result.m_uiHeadHits;
        }

        float fBase = -1.0f;
        plFpsHitZone::Enum zone = shot.m_Zone;

        if (!bInReach)
        {
          fBase = 0.0f;
        }
        else if (pProjectile != nullptr && pProjectile->m_fExplosionRadius > 0.0f)
        {
          // the explosion hurts the whole body, less towards the edge of its radius
          const float fCentreDistance = shot.m_bOnTarget ? 0.0f : (shot.m_vMetres - plVec2(0.0f, BodyCentreHeight)).GetLength();
          const float fFraction = plMath::Max(0.0f, 1.0f - fCentreDistance / pProjectile->m_fExplosionRadius);
          fBase = fFraction > 0.0f ? weapon.m_fDamage * fFraction : 0.0f;
          zone = plFpsHitZone::Body;
        }
        else if (shot.m_bOnTarget)
        {
          fBase = weapon.m_fDamage / static_cast<float>(uiPellets);
        }
        else
        {
          fBase = 0.0f;
        }

        if (fBase > 0.0f)
        {
          const plFpsDamageResult res = plFpsDamage::Compute(MakeDamageInput(weapon, pDamageType, fDistance, zone, fArmor, fBase));
          fArmor -= res.m_fArmorDamage;
          fHealth -= res.m_fHealthDamage;
          shot.m_bDealtDamage = true;

          if (fHealth <= 0.0f && out_result.m_iKillShot < 0)
          {
            out_result.m_iKillShot = static_cast<plInt32>(uiShot);
            out_result.m_fKillTime = fLandTime;
          }
        }
      }
    }

    // the camera kick of this shot moves the aim of the next one
    const plVec2 vKick = weapon.GetRecoil(uiRecoilIndex) * weapon.m_fRecoilScale * (settings.m_bAiming ? weapon.m_fAimRecoilScale : 1.0f);
    vAim.x += vKick.x;
    vAim.y += vKick.y * (1.0f - plMath::Clamp(settings.m_fPullDown, 0.0f, 1.0f));
    ++uiRecoilIndex;

    fBloom = plMath::Min(weapon.m_fMaxBloom, fBloom + weapon.m_fBloomPerShot);
    fLastTime = fTime;
  }

  out_result.m_uiTriggerPulls = uiPulls;
  out_result.m_fHealthLeft = plMath::Max(fHealth, 0.0f);
  out_result.m_fArmorLeft = plMath::Max(fArmor, 0.0f);

  out_result.m_fEndTime = out_result.m_Aims.IsEmpty() ? 0.0f : out_result.m_Aims.PeekBack().m_fTime;
  for (const RangeShot& shot : out_result.m_Shots)
    out_result.m_fEndTime = plMath::Max(out_result.m_fEndTime, shot.m_fTime);
}

plFpsWeaponLab::TimeToKill plFpsWeaponLab::ComputeTimeToKill(const plFpsWeaponData& weapon, const plFpsDamageType* pDamageType, float fDistance, plFpsHitZone::Enum zone, float fHealth, float fArmor)
{
  TimeToKill ttk;

  // hitscan and melee stop at their range; projectiles fly until their lifetime ends
  if (fDistance > GetReach(weapon))
    return ttk;

  const plUInt32 uiHits = plFpsDamage::ComputeHitsToKill(MakeDamageInput(weapon, pDamageType, fDistance, zone, fArmor), fHealth);
  if (uiHits >= 999)
    return ttk;

  const float fInterval = weapon.GetShotInterval();
  const plUInt32 uiMagazine = GetShotsPerMagazine(weapon);
  const plUInt32 uiReloads = uiMagazine > 0 ? (uiHits - 1) / uiMagazine : 0;

  ttk.m_bValid = true;
  ttk.m_uiHits = uiHits;
  ttk.m_fSeconds = static_cast<float>(uiHits - 1 - uiReloads) * fInterval + static_cast<float>(uiReloads) * plMath::Max(fInterval, GetFullReloadTime(weapon));
  return ttk;
}

void plFpsWeaponLab::ComputeRecoilPath(const plFpsWeaponData& weapon, plUInt32 uiShots, plDynamicArray<plVec2>& out_path)
{
  out_path.Clear();

  const plUInt32 uiCount = plMath::Max(uiShots, weapon.m_RecoilPattern.GetCount());
  plVec2 vSum = plVec2::MakeZero();

  for (plUInt32 i = 0; i < uiCount; ++i)
  {
    vSum += weapon.GetRecoil(i) * weapon.m_fRecoilScale;
    out_path.PushBack(vSum);
  }
}

void plFpsWeaponLab::MovePatternPoint(plDynamicArray<plVec2>& inout_pattern, plUInt32 uiIndex, const plVec2& vTarget)
{
  if (uiIndex >= inout_pattern.GetCount())
    return;

  // the summed path before and after the change
  plVec2 vBefore = plVec2::MakeZero();
  for (plUInt32 i = 0; i < uiIndex; ++i)
    vBefore += inout_pattern[i];

  const plVec2 vOldPoint = vBefore + inout_pattern[uiIndex];
  inout_pattern[uiIndex] = vTarget - vBefore;

  // the next point keeps its place
  if (uiIndex + 1 < inout_pattern.GetCount())
    inout_pattern[uiIndex + 1] += vOldPoint - vTarget;
}

plFpsWeaponLab::RangeView plFpsWeaponLab::FitRangeView(const RangeResult* pResult, float fDistance, const plVec2& vSize, float fTop, float fBottom, float fMaxPixelsPerDegree)
{
  const float fSafeDistance = plMath::Max(fDistance, 0.01f);
  auto degrees = [&](float fMetres)
  { return plMath::ATan(fMetres / fSafeDistance).GetDegree(); };

  // the dummy, in degrees from its chest; a little room around it
  float fHalfWidth = degrees(DummyHalfWidth) * 1.15f;
  float fUp = degrees(DummyTop - AimHeight) + 0.15f * degrees(1.0f);
  float fDown = -degrees(-AimHeight);

  if (pResult != nullptr)
  {
    for (const RangeShot& shot : pResult->m_Shots)
    {
      fHalfWidth = plMath::Max(fHalfWidth, plMath::Abs(shot.m_vDegrees.x));
      fUp = plMath::Max(fUp, shot.m_vDegrees.y);
      fDown = plMath::Max(fDown, -shot.m_vDegrees.y);
    }

    // the crosshair draws the spread cone around the aim
    for (const RangeAim& aim : pResult->m_Aims)
    {
      fHalfWidth = plMath::Max(fHalfWidth, plMath::Abs(aim.m_vDegrees.x) + aim.m_fSpread);
      fUp = plMath::Max(fUp, aim.m_vDegrees.y + aim.m_fSpread);
      fDown = plMath::Max(fDown, -aim.m_vDegrees.y + aim.m_fSpread);
    }
  }

  // a margin for the impact dots and the crosshair's ticks
  constexpr float fMargin = 12.0f;
  const float fWidth = plMath::Max(vSize.x - 2.0f * fMargin, 1.0f);
  const float fHeight = plMath::Max(vSize.y - fTop - fBottom - 2.0f * fMargin, 1.0f);

  RangeView view;
  view.m_fPixelsPerDegree = plMath::Min(fMaxPixelsPerDegree, fWidth / (2.0f * plMath::Max(fHalfWidth, 0.01f)), fHeight / plMath::Max(fUp + fDown, 0.01f));

  // centred horizontally; vertically in the middle of the free band
  const float fUsed = (fUp + fDown) * view.m_fPixelsPerDegree;
  view.m_vAimPoint.x = vSize.x * 0.5f;
  view.m_vAimPoint.y = fTop + fMargin + (fHeight - fUsed) * 0.5f + fUp * view.m_fPixelsPerDegree;
  return view;
}
