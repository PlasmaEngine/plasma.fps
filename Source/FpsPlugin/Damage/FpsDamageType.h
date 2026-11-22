#pragma once

#include <Core/Utils/CustomData.h>
#include <FpsPlugin/FpsDLL.h>

/// \brief A kind of damage: Ballistic, Explosive, Fire, Fall, Melee, or your own.
///
/// Created in the editor as a Custom Data asset of type plFpsDamageType. Weapons name the type they deal; health
/// components can resist each type differently.
class PL_FPS_DLL plFpsDamageType : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsDamageType, plCustomData);

public:
  /// Shown in the Damage Trace and the kill feed.
  plString m_sDisplayName;

  /// Share of the damage armour takes instead of health (0-1).
  float m_fArmorAbsorb = 0.6f;

  /// Share of the damage that ignores armour completely (0-1).
  float m_fArmorPenetration = 0.0f;

  /// Whether the weapon's distance falloff applies. Off for explosions, fire and falls.
  bool m_bUsesFalloff = true;

  /// Whether hit zones apply. Off for damage that hits the whole body (explosions, fire, falls).
  bool m_bUsesHitZones = true;

  /// Surface interaction to spawn where this damage lands on a character, e.g. "Bullet". Empty: none.
  plString m_sImpactInteraction;
};

PL_DECLARE_CUSTOM_DATA_RESOURCE(plFpsDamageType);
