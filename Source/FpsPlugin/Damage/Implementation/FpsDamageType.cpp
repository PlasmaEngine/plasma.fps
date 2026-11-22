#include <FpsPlugin/FpsPCH.h>

#include <FpsPlugin/Damage/FpsDamageType.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsDamageType, 1, plRTTIDefaultAllocator<plFpsDamageType>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("DisplayName", m_sDisplayName),
    PL_MEMBER_PROPERTY("ArmorAbsorb", m_fArmorAbsorb)->AddAttributes(new plDefaultValueAttribute(0.6f), new plClampValueAttribute(0.0f, 1.0f)),
    PL_MEMBER_PROPERTY("ArmorPenetration", m_fArmorPenetration)->AddAttributes(new plClampValueAttribute(0.0f, 1.0f)),
    PL_MEMBER_PROPERTY("UsesFalloff", m_bUsesFalloff)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("UsesHitZones", m_bUsesHitZones)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("ImpactInteraction", m_sImpactInteraction)->AddAttributes(new plDynamicStringEnumAttribute("SurfaceInteractionTypeEnum")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsDamageType);
