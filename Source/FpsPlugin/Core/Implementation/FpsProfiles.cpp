#include <FpsPlugin/FpsPCH.h>

#include <Foundation/Reflection/ReflectionUtils.h>
#include <FpsPlugin/Core/FpsProfiles.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsAiProfile, 1, plRTTIDefaultAllocator<plFpsAiProfile>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("SightRange", m_fSightRange)->AddAttributes(new plDefaultValueAttribute(40.0f), new plClampValueAttribute(1.0f, 500.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Perception")),
    PL_MEMBER_PROPERTY("FieldOfView", m_FieldOfView)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(140.0f)), new plClampValueAttribute(plAngle::MakeFromDegree(10.0f), plAngle::MakeFromDegree(360.0f)), new plGroupAttribute("Perception")),
    PL_MEMBER_PROPERTY("ReactionTime", m_ReactionTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.5)), new plGroupAttribute("Perception")),
    PL_MEMBER_PROPERTY("AimError", m_fAimError)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 45.0f), new plSuffixAttribute(" deg"), new plGroupAttribute("Aim")),
    PL_MEMBER_PROPERTY("AimLag", m_AimLag)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.3)), new plGroupAttribute("Aim")),
    PL_MEMBER_PROPERTY("BurstMin", m_uiBurstMin)->AddAttributes(new plDefaultValueAttribute(3), new plClampValueAttribute(1, 100), new plGroupAttribute("Fire")),
    PL_MEMBER_PROPERTY("BurstMax", m_uiBurstMax)->AddAttributes(new plDefaultValueAttribute(6), new plClampValueAttribute(1, 100), new plGroupAttribute("Fire")),
    PL_MEMBER_PROPERTY("BurstPause", m_BurstPause)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.9)), new plGroupAttribute("Fire")),
    PL_MEMBER_PROPERTY("PreferredDistance", m_fPreferredDistance)->AddAttributes(new plDefaultValueAttribute(12.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Movement")),
    PL_MEMBER_PROPERTY("TurnSpeed", m_TurnSpeed)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(220.0f)), new plGroupAttribute("Movement")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsHealthProfile, 1, plRTTIDefaultAllocator<plFpsHealthProfile>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("MaxHealth", m_fMaxHealth)->AddAttributes(new plDefaultValueAttribute(100.0f), new plClampValueAttribute(1.0f, 100000.0f)),
    PL_MEMBER_PROPERTY("StartHealth", m_fStartHealth)->AddAttributes(new plDefaultValueAttribute(100.0f), new plClampValueAttribute(1.0f, 100000.0f)),
    PL_MEMBER_PROPERTY("MaxArmor", m_fMaxArmor)->AddAttributes(new plDefaultValueAttribute(100.0f), new plClampValueAttribute(0.0f, 100000.0f)),
    PL_MEMBER_PROPERTY("StartArmor", m_fStartArmor)->AddAttributes(new plClampValueAttribute(0.0f, 100000.0f)),
    PL_MEMBER_PROPERTY("DefaultArmorAbsorb", m_fDefaultArmorAbsorb)->AddAttributes(new plDefaultValueAttribute(0.6f), new plClampValueAttribute(0.0f, 1.0f)),
    PL_MEMBER_PROPERTY("RegenRate", m_fRegenRate)->AddAttributes(new plClampValueAttribute(0.0f, 10000.0f), new plGroupAttribute("Regeneration")),
    PL_MEMBER_PROPERTY("RegenDelay", m_RegenDelay)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(4.0)), new plGroupAttribute("Regeneration")),
    PL_MEMBER_PROPERTY("RegenLimit", m_fRegenLimit)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 1.0f), new plGroupAttribute("Regeneration")),
    PL_MEMBER_PROPERTY("SpawnInvulnerability", m_SpawnInvulnerability),
    PL_ARRAY_MEMBER_PROPERTY("Resistances", m_Resistances),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsLocomotionSet, 1, plRTTIDefaultAllocator<plFpsLocomotionSet>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("IdleClip", m_sIdleClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("Clips")),
    PL_MEMBER_PROPERTY("WalkClip", m_sWalkClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("Clips")),
    PL_MEMBER_PROPERTY("RunClip", m_sRunClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("Clips")),
    PL_MEMBER_PROPERTY("AirClip", m_sAirClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("Clips")),
    PL_MEMBER_PROPERTY("AimIdleClip", m_sAimIdleClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("Clips")),
    PL_MEMBER_PROPERTY("AimWalkClip", m_sAimWalkClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("Clips")),
    PL_MEMBER_PROPERTY("AimRunClip", m_sAimRunClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("Clips")),
    PL_MEMBER_PROPERTY("HitClip", m_sHitClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("Clips")),
    PL_MEMBER_PROPERTY("DeathClip", m_sDeathClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("Clips")),
    PL_MEMBER_PROPERTY("CrouchIdleClip", m_sCrouchIdleClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("CrouchWalkClip", m_sCrouchWalkClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("SlideClip", m_sSlideClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("LadderClip", m_sLadderClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("MantleClip", m_sMantleClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("SwimClip", m_sSwimClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("WalkBackClip", m_sWalkBackClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("StrafeLeftClip", m_sStrafeLeftClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("StrafeRightClip", m_sStrafeRightClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("FireClip", m_sFireClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("ReloadClip", m_sReloadClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("EquipClip", m_sEquipClip)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Keyframe_Animation", plDependencyFlags::Package), new plGroupAttribute("ExtendedClips")),
    PL_MEMBER_PROPERTY("WalkClipSpeed", m_fWalkClipSpeed)->AddAttributes(new plDefaultValueAttribute(1.5f), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("RunClipSpeed", m_fRunClipSpeed)->AddAttributes(new plDefaultValueAttribute(4.0f), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("WalkThreshold", m_fWalkThreshold)->AddAttributes(new plDefaultValueAttribute(0.3f), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("RunThreshold", m_fRunThreshold)->AddAttributes(new plDefaultValueAttribute(3.0f), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("CrossfadeTime", m_CrossfadeTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.2)), new plGroupAttribute("Playback")),
    PL_MEMBER_PROPERTY("HitReactionTime", m_HitReactionTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.45)), new plGroupAttribute("Playback")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsControls, 1, plRTTIDefaultAllocator<plFpsControls>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Actions", m_Actions),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsAiProfile);
PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsHealthProfile);
PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsLocomotionSet);
PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsControls);

void plFpsProfiles::Apply(const void* pProfile, const plRTTI* pProfileType, plReflectedClass* pTarget)
{
  plHybridArray<const plAbstractProperty*, 32> properties;
  pProfileType->GetAllProperties(properties);

  const plRTTI* pTargetType = pTarget->GetDynamicRTTI();

  for (const plAbstractProperty* pProp : properties)
  {
    if (pProp->GetCategory() != plPropertyCategory::Member)
      continue;

    const auto* pTo = plReflectionUtils::GetMemberProperty(pTargetType, pProp->GetPropertyName());
    if (pTo == nullptr || pTo->GetFlags().IsSet(plPropertyFlags::ReadOnly))
      continue;

    // a struct (the controls' actions) is copied property by property
    if (pProp->GetFlags().IsSet(plPropertyFlags::Class) && !pProp->GetFlags().IsAnySet(plPropertyFlags::IsEnum | plPropertyFlags::Bitflags))
      continue;

    const plVariant value = plReflectionUtils::GetMemberPropertyValue(static_cast<const plAbstractMemberProperty*>(pProp), pProfile);
    plReflectionUtils::SetMemberPropertyValue(pTo, pTarget, value);
  }
}
