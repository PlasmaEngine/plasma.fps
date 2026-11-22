#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Damage/FpsHitZoneComponent.h>

// clang-format off
PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsHitZoneRule, plNoBase, 1, plRTTIDefaultAllocator<plFpsHitZoneRule>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("NameContains", m_sNameContains),
    PL_ENUM_MEMBER_PROPERTY("Zone", plFpsHitZone, m_Zone),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsHitZoneComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Rules", m_Rules),
    PL_MEMBER_PROPERTY("HeadMultiplier", m_fHeadMultiplier)->AddAttributes(new plDefaultValueAttribute(2.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Multipliers")),
    PL_MEMBER_PROPERTY("TorsoMultiplier", m_fTorsoMultiplier)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Multipliers")),
    PL_MEMBER_PROPERTY("StomachMultiplier", m_fStomachMultiplier)->AddAttributes(new plDefaultValueAttribute(0.9f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Multipliers")),
    PL_MEMBER_PROPERTY("ArmMultiplier", m_fArmMultiplier)->AddAttributes(new plDefaultValueAttribute(0.75f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Multipliers")),
    PL_MEMBER_PROPERTY("LegMultiplier", m_fLegMultiplier)->AddAttributes(new plDefaultValueAttribute(0.7f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Multipliers")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsHitZoneComponent::plFpsHitZoneComponent()
{
  MakeDefaultRules(m_Rules);
}

plFpsHitZoneComponent::~plFpsHitZoneComponent() = default;

void plFpsHitZoneComponent::MakeDefaultRules(plDynamicArray<plFpsHitZoneRule>& out_rules)
{
  struct Pair
  {
    const char* m_szName;
    plFpsHitZone::Enum m_Zone;
  };

  // Order matters: "upperarm" must be an Arm before "arm" could match anything else, "neck" counts as the head.
  static const Pair s_Defaults[] = {
    {"head", plFpsHitZone::Head},
    {"neck", plFpsHitZone::Head},
    {"pelvis", plFpsHitZone::Stomach},
    {"hip", plFpsHitZone::Stomach},
    {"spine", plFpsHitZone::Torso},
    {"chest", plFpsHitZone::Torso},
    {"clavicle", plFpsHitZone::Arm},
    {"shoulder", plFpsHitZone::Arm},
    {"arm", plFpsHitZone::Arm},
    {"hand", plFpsHitZone::Arm},
    {"thigh", plFpsHitZone::Leg},
    {"calf", plFpsHitZone::Leg},
    {"leg", plFpsHitZone::Leg},
    {"knee", plFpsHitZone::Leg},
    {"foot", plFpsHitZone::Leg},
  };

  out_rules.Clear();
  for (const Pair& p : s_Defaults)
  {
    auto& rule = out_rules.ExpandAndGetRef();
    rule.m_sNameContains = p.m_szName;
    rule.m_Zone = p.m_Zone;
  }
}

plFpsHitZone::Enum plFpsHitZoneComponent::FindZone(plStringView sHitObjectName) const
{
  for (const plFpsHitZoneRule& rule : m_Rules)
  {
    if (plFpsUtils::ContainsNoCase(sHitObjectName, rule.m_sNameContains))
      return rule.m_Zone;
  }

  return plFpsHitZone::Body;
}

float plFpsHitZoneComponent::GetMultiplier(plFpsHitZone::Enum zone) const
{
  switch (zone)
  {
    case plFpsHitZone::Head:
      return m_fHeadMultiplier;
    case plFpsHitZone::Torso:
      return m_fTorsoMultiplier;
    case plFpsHitZone::Stomach:
      return m_fStomachMultiplier;
    case plFpsHitZone::Arm:
      return m_fArmMultiplier;
    case plFpsHitZone::Leg:
      return m_fLegMultiplier;
    default:
      return 1.0f;
  }
}

void plFpsHitZoneComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_Rules.GetCount();
  for (const plFpsHitZoneRule& rule : m_Rules)
  {
    s << rule.m_sNameContains;
    s << rule.m_Zone;
  }

  s << m_fHeadMultiplier;
  s << m_fTorsoMultiplier;
  s << m_fStomachMultiplier;
  s << m_fArmMultiplier;
  s << m_fLegMultiplier;
}

void plFpsHitZoneComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  plUInt32 uiCount = 0;
  s >> uiCount;
  m_Rules.SetCount(uiCount);
  for (plFpsHitZoneRule& rule : m_Rules)
  {
    s >> rule.m_sNameContains;
    s >> rule.m_Zone;
  }

  s >> m_fHeadMultiplier;
  s >> m_fTorsoMultiplier;
  s >> m_fStomachMultiplier;
  s >> m_fArmMultiplier;
  s >> m_fLegMultiplier;
}
