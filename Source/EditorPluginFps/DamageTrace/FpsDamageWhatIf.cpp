#include <EditorPluginFps/DamageTrace/FpsDamageWhatIf.h>

// No PCH include: the FpsTest program compiles this file too (the editor plugin force-includes its PCH anyway).

plFpsDamageInput plFpsDamageWhatIfMath::MakeInput(const plFpsDamageRecord& record, const plFpsDamageWhatIf& whatIf)
{
  plFpsDamageInput input = record.m_Input;

  if (whatIf.m_bDistance)
    input.m_fDistance = plMath::Max(0.0f, whatIf.m_fDistance);

  if (whatIf.m_bArmor)
    input.m_fArmor = plMath::Max(0.0f, whatIf.m_fArmor);

  const bool bTypeChanged = whatIf.m_bDamageType && whatIf.m_DamageType.m_sId != record.m_DamageType.m_sId;
  const plFpsDamageTypeInfo& type = bTypeChanged ? whatIf.m_DamageType : record.m_DamageType;

  if (bTypeChanged)
  {
    const bool bTyped = !type.m_sId.IsEmpty();

    input.m_fArmorAbsorb = bTyped ? type.m_fArmorAbsorb : record.m_fDefaultArmorAbsorb;
    input.m_fArmorPenetration = bTyped ? type.m_fArmorPenetration : 0.0f;
    input.m_bUseFalloff = input.m_fFalloffEnd > input.m_fFalloffStart && (!bTyped || type.m_bUsesFalloff);
    input.m_sDamageTypeName = bTyped ? type.m_sDisplayName.GetView() : plStringView();
    input.m_fResistance = record.GetResistance(type.m_sId);
  }

  if (bTypeChanged || whatIf.m_bZone)
  {
    const bool bUsesZones = type.m_sId.IsEmpty() || type.m_bUsesHitZones;
    const plFpsHitZone::Enum zone = whatIf.m_bZone ? whatIf.m_Zone : static_cast<plFpsHitZone::Enum>(record.m_Input.m_Zone.GetValue());

    if (!bUsesZones)
    {
      input.m_Zone = plFpsHitZone::Body;
      input.m_fZoneMultiplier = 1.0f;
      input.m_sZoneSource = "damage type ignores hit zones";
    }
    else if (!record.m_bHasHitZones)
    {
      input.m_Zone = plFpsHitZone::Body;
      input.m_fZoneMultiplier = 1.0f;
      input.m_sZoneSource = "no hit zones";
    }
    else
    {
      input.m_Zone = zone;
      input.m_fZoneMultiplier = record.m_ZoneMultipliers[plMath::Min<plUInt32>(zone, PL_ARRAY_SIZE(record.m_ZoneMultipliers) - 1)];

      // the recorded source (the bone that was hit) still applies when the zone is the one that was hit
      const bool bRecordedZone = zone == record.m_Input.m_Zone && (record.m_DamageType.m_sId.IsEmpty() || record.m_DamageType.m_bUsesHitZones);
      input.m_sZoneSource = bRecordedZone ? record.m_Input.m_sZoneSource.GetView() : plStringView("what if");
    }
  }

  return input;
}

plUInt32 plFpsDamageWhatIfMath::HitsToKill(const plFpsDamageRecord& record, const plFpsDamageWhatIf& whatIf)
{
  plFpsDamageInput input = MakeInput(record, whatIf);
  input.m_fArmor = whatIf.m_bArmor ? plMath::Max(0.0f, whatIf.m_fArmor) : record.m_fStartArmor;
  return plFpsDamage::ComputeHitsToKill(input, record.m_fStartHealth);
}

void plFpsDamageWhatIfMath::CollectDamageTypes(plArrayPtr<const plFpsDamageRecord* const> records, plDynamicArray<plFpsDamageTypeInfo>& out_types)
{
  out_types.Clear();

  // damage without a type is always on offer
  out_types.ExpandAndGetRef();

  for (const plFpsDamageRecord* pRecord : records)
  {
    if (pRecord->m_DamageType.m_sId.IsEmpty())
      continue;

    bool bKnown = false;
    for (const plFpsDamageTypeInfo& type : out_types)
      bKnown |= type.m_sId == pRecord->m_DamageType.m_sId;

    if (!bKnown)
      out_types.PushBack(pRecord->m_DamageType);
  }
}

plStringView plFpsDamageWhatIfMath::GetDamageTypeName(const plFpsDamageTypeInfo& type)
{
  if (type.m_sId.IsEmpty())
    return "Untyped";

  if (!type.m_sDisplayName.IsEmpty())
    return type.m_sDisplayName;

  return type.m_sId;
}
