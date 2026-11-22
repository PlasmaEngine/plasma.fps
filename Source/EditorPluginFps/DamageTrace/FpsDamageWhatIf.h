#pragma once

#include <Foundation/Containers/DynamicArray.h>
#include <FpsPlugin/Core/FpsWorldModule.h>

// The maths of the Damage Trace panel, without UI: a recorded hit recomputed with another distance, armour, damage
// type or zone. Plain functions, so the FpsTest program checks them too.

/// \brief What the "what if" strip changes about a recorded hit. Each part is off until set.
struct plFpsDamageWhatIf
{
  bool m_bDistance = false;
  float m_fDistance = 0.0f;

  bool m_bArmor = false;
  float m_fArmor = 0.0f;

  bool m_bDamageType = false;
  plFpsDamageTypeInfo m_DamageType;

  bool m_bZone = false;
  plFpsHitZone::Enum m_Zone = plFpsHitZone::Body;

  bool IsActive() const { return m_bDistance || m_bArmor || m_bDamageType || m_bZone; }
};

namespace plFpsDamageWhatIfMath
{
  /// \brief The damage input of a recorded hit with the what-if changes applied, following
  /// plFpsHealthComponent::FillDamageInput: a damage type brings its armour absorption and penetration, decides
  /// whether the weapon's falloff and the target's hit zones apply, and picks the target's resistance to it. Damage
  /// without a type uses the target's default absorption. Without changes it is the recorded input.
  plFpsDamageInput MakeInput(const plFpsDamageRecord& record, const plFpsDamageWhatIf& whatIf);

  /// \brief How many hits like this one kill the target from its start health and armour (the what-if armour
  /// replaces the start armour when set).
  plUInt32 HitsToKill(const plFpsDamageRecord& record, const plFpsDamageWhatIf& whatIf);

  /// \brief The damage types the records used, each once, in the order they appeared; damage without a type comes
  /// first. The what-if strip offers these.
  void CollectDamageTypes(plArrayPtr<const plFpsDamageRecord* const> records, plDynamicArray<plFpsDamageTypeInfo>& out_types);

  /// \brief The name the panel shows for a damage type.
  plStringView GetDamageTypeName(const plFpsDamageTypeInfo& type);
} // namespace plFpsDamageWhatIfMath
