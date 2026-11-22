#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/Core/FpsTypes.h>

/// \brief Maps hit object names (hitbox bones) to a hit zone.
struct PL_FPS_DLL plFpsHitZoneRule
{
  /// Matches any hit object whose name contains this text, ignoring case ("head" matches "mixamorig:Head").
  plString m_sNameContains;
  plEnum<plFpsHitZone> m_Zone;

  bool operator==(const plFpsHitZoneRule& rhs) const { return m_sNameContains == rhs.m_sNameContains && m_Zone == rhs.m_Zone; }
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsHitZoneRule);

using plFpsHitZoneComponentManager = plComponentManager<class plFpsHitZoneComponent, plBlockStorageType::Compact>;

/// \brief Gives a character head, torso, stomach, arm and leg zones with their own damage multipliers.
///
/// Put it next to a plFpsHealthComponent on a character whose body has hitboxes (plJoltHitboxComponent creates one
/// child object per bone, named after the bone). A hit's object name is matched against the rules from the top; the
/// first match wins. No match, or no hit zone component at all, is Body with multiplier 1.
class PL_FPS_DLL plFpsHitZoneComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsHitZoneComponent, plComponent, plFpsHitZoneComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsHitZoneComponent

public:
  plFpsHitZoneComponent();
  ~plFpsHitZoneComponent();

  plDynamicArray<plFpsHitZoneRule> m_Rules; // [ property ]

  float m_fHeadMultiplier = 2.0f;     // [ property ]
  float m_fTorsoMultiplier = 1.0f;    // [ property ]
  float m_fStomachMultiplier = 0.9f;  // [ property ]
  float m_fArmMultiplier = 0.75f;     // [ property ]
  float m_fLegMultiplier = 0.7f;      // [ property ]

  /// \brief The zone a hit on the object called \a sHitObjectName lands in.
  plFpsHitZone::Enum FindZone(plStringView sHitObjectName) const;

  /// \brief The damage multiplier of a zone.
  float GetMultiplier(plFpsHitZone::Enum zone) const;

  /// \brief Rules that match common skeleton bone names (head, neck, spine, pelvis, arm, hand, leg, foot, ...).
  static void MakeDefaultRules(plDynamicArray<plFpsHitZoneRule>& out_rules);
};
