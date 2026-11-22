#include <FpsPlugin/FpsPCH.h>

#include <Foundation/Strings/StringBuilder.h>
#include <FpsPlugin/Damage/FpsDamage.h>

void plFpsDamageTrace::Add(plStringView sStep, plStringView sSource, plStringView sValue)
{
  auto& step = m_Steps.ExpandAndGetRef();
  step.m_sStep = sStep;
  step.m_sSource = sSource;
  step.m_sValue = sValue;
}

float plFpsDamage::ComputeFalloff(float fDistance, float fStart, float fEnd, float fMinFraction)
{
  if (fEnd <= fStart || fDistance <= fStart)
    return 1.0f;

  if (fDistance >= fEnd)
    return fMinFraction;

  const float t = (fDistance - fStart) / (fEnd - fStart);
  const float s = t * t * (3.0f - 2.0f * t);
  return plMath::Lerp(1.0f, fMinFraction, s);
}

plFpsDamageResult plFpsDamage::Compute(const plFpsDamageInput& input, plFpsDamageTrace* pTrace)
{
  plFpsDamageResult res;
  plStringBuilder sStep, sValue;

  float fValue = plMath::Max(0.0f, input.m_fBaseDamage);

  if (pTrace)
  {
    sValue.SetFormat("{}", plArgF(fValue, 1));
    pTrace->Add("Base damage", input.m_sDamageSource, sValue);
  }

  if (input.m_bUseFalloff && input.m_fFalloffEnd > input.m_fFalloffStart)
  {
    const float f = ComputeFalloff(input.m_fDistance, input.m_fFalloffStart, input.m_fFalloffEnd, input.m_fFalloffMinFraction);
    fValue *= f;

    if (pTrace)
    {
      sStep.SetFormat("Falloff at {} m", plArgF(input.m_fDistance, 1));
      plStringBuilder sSource;
      sSource.SetFormat("{}-{} m, min {}%", plArgF(input.m_fFalloffStart, 0), plArgF(input.m_fFalloffEnd, 0), plArgF(input.m_fFalloffMinFraction * 100.0f, 0));
      sValue.SetFormat("x{} -> {}", plArgF(f, 2), plArgF(fValue, 1));
      pTrace->Add(sStep, sSource, sValue);
    }
  }

  fValue *= input.m_fZoneMultiplier;

  if (pTrace)
  {
    sStep.SetFormat("Zone: {}", plFpsHitZone::GetName(input.m_Zone));
    sValue.SetFormat("x{} -> {}", plArgF(input.m_fZoneMultiplier, 2), plArgF(fValue, 1));
    pTrace->Add(sStep, input.m_sZoneSource, sValue);
  }

  if (input.m_fResistance != 1.0f)
  {
    fValue *= plMath::Max(0.0f, input.m_fResistance);

    if (pTrace)
    {
      sStep.SetFormat("Resistance to {}", input.m_sDamageTypeName.IsEmpty() ? plStringView("untyped damage") : input.m_sDamageTypeName.GetView());
      sValue.SetFormat("x{} -> {}", plArgF(input.m_fResistance, 2), plArgF(fValue, 1));
      pTrace->Add(sStep, input.m_sResistanceSource, sValue);
    }
  }

  res.m_fTotal = fValue;

  const float fAbsorb = plMath::Clamp(input.m_fArmorAbsorb, 0.0f, 1.0f);
  const float fPen = plMath::Clamp(input.m_fArmorPenetration, 0.0f, 1.0f);
  res.m_fArmorDamage = plMath::Min(plMath::Max(0.0f, input.m_fArmor), fValue * fAbsorb * (1.0f - fPen));
  res.m_fHealthDamage = fValue - res.m_fArmorDamage;

  if (pTrace)
  {
    plStringBuilder sSource;
    sSource.SetFormat("absorb {}%, penetration {}%, armour {}", plArgF(fAbsorb * 100.0f, 0), plArgF(fPen * 100.0f, 0), plArgF(input.m_fArmor, 0));
    sValue.SetFormat("-{}", plArgF(res.m_fArmorDamage, 1));
    pTrace->Add("Armour absorbs", sSource, sValue);

    sValue.SetFormat("{}", plArgF(res.m_fHealthDamage, 1));
    pTrace->Add("Health damage", "plFpsHealthComponent", sValue);
  }

  return res;
}

plUInt32 plFpsDamage::ComputeHitsToKill(plFpsDamageInput input, float fHealth)
{
  plUInt32 uiHits = 0;

  while (fHealth > 0.0f && uiHits < 999)
  {
    const plFpsDamageResult res = Compute(input);

    if (res.m_fTotal <= 0.0f)
      return 999;

    input.m_fArmor -= res.m_fArmorDamage;
    fHealth -= res.m_fHealthDamage;
    ++uiHits;
  }

  return uiHits;
}
