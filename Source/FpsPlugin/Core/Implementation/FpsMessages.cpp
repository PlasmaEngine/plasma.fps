#include <FpsPlugin/FpsPCH.h>

#include <FpsPlugin/Core/FpsMessages.h>

// clang-format off
PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsDamage);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsDamage, 1, plRTTIDefaultAllocator<plMsgFpsDamage>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Damage", m_fDamage),
    PL_MEMBER_PROPERTY("DamageType", m_sDamageType)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_CustomData", "plFpsDamageType")),
    PL_MEMBER_PROPERTY("HitObjectName", m_sHitObjectName),
    PL_MEMBER_PROPERTY("GlobalPosition", m_vGlobalPosition),
    PL_MEMBER_PROPERTY("ImpactDirection", m_vImpactDirection),
    PL_MEMBER_PROPERTY("Impulse", m_fImpulse),
    PL_MEMBER_PROPERTY("Distance", m_fDistance),
    PL_MEMBER_PROPERTY("FalloffStart", m_fFalloffStart),
    PL_MEMBER_PROPERTY("FalloffEnd", m_fFalloffEnd),
    PL_MEMBER_PROPERTY("FalloffMinFraction", m_fFalloffMinFraction)->AddAttributes(new plDefaultValueAttribute(1.0f)),
    PL_MEMBER_PROPERTY("SourceName", m_sSourceName),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsDamaged);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsDamaged, 1, plRTTIDefaultAllocator<plMsgFpsDamaged>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("HealthDamage", m_fHealthDamage),
    PL_MEMBER_PROPERTY("ArmorDamage", m_fArmorDamage),
    PL_MEMBER_PROPERTY("Health", m_fHealth),
    PL_MEMBER_PROPERTY("Armor", m_fArmor),
    PL_ENUM_MEMBER_PROPERTY("Zone", plFpsHitZone, m_Zone),
    PL_MEMBER_PROPERTY("GlobalPosition", m_vGlobalPosition),
    PL_MEMBER_PROPERTY("ImpactDirection", m_vImpactDirection),
    PL_MEMBER_PROPERTY("Killed", m_bKilled),
    PL_MEMBER_PROPERTY("Instigator", m_hInstigator),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsDied);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsDied, 1, plRTTIDefaultAllocator<plMsgFpsDied>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ENUM_MEMBER_PROPERTY("Zone", plFpsHitZone, m_Zone),
    PL_MEMBER_PROPERTY("SourceName", m_sSourceName),
    PL_MEMBER_PROPERTY("Instigator", m_hInstigator),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsRevived);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsRevived, 1, plRTTIDefaultAllocator<plMsgFpsRevived>)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsHeal);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsHeal, 1, plRTTIDefaultAllocator<plMsgFpsHeal>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Health", m_fHealth),
    PL_MEMBER_PROPERTY("Armor", m_fArmor),
    PL_MEMBER_PROPERTY("HealthAdded", m_fHealthAdded),
    PL_MEMBER_PROPERTY("ArmorAdded", m_fArmorAdded),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsWeaponFired);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsWeaponFired, 1, plRTTIDefaultAllocator<plMsgFpsWeaponFired>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("AmmoInMagazine", m_uiAmmoInMagazine),
    PL_MEMBER_PROPERTY("MuzzlePosition", m_vMuzzlePosition),
    PL_MEMBER_PROPERTY("Direction", m_vDirection),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsUse);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsUse, 1, plRTTIDefaultAllocator<plMsgFpsUse>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("User", m_hUser),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsGameEventType, 1)
  PL_ENUM_CONSTANTS(plFpsGameEventType::Damaged, plFpsGameEventType::Died, plFpsGameEventType::Revived, plFpsGameEventType::WeaponFired, plFpsGameEventType::ItemPickedUp, plFpsGameEventType::ScoreChanged)
  PL_ENUM_CONSTANTS(plFpsGameEventType::WaveStarted, plFpsGameEventType::WaveCleared, plFpsGameEventType::MatchEnded, plFpsGameEventType::ModeChanged, plFpsGameEventType::PhaseChanged, plFpsGameEventType::ObjectiveCaptured, plFpsGameEventType::ObjectiveStateChanged)
PL_END_STATIC_REFLECTED_ENUM;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsGameEvent);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsGameEvent, 1, plRTTIDefaultAllocator<plMsgFpsGameEvent>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ENUM_MEMBER_PROPERTY("Type", plFpsGameEventType, m_Type),
    PL_MEMBER_PROPERTY("Object", m_hObject),
    PL_MEMBER_PROPERTY("Instigator", m_hInstigator),
    PL_MEMBER_PROPERTY("Value", m_fValue),
    PL_MEMBER_PROPERTY("Killed", m_bKilled),
    PL_MEMBER_PROPERTY("Text", m_sText),
    PL_MEMBER_PROPERTY("Position", m_vPosition),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsMovementStateChanged);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsMovementStateChanged, 1, plRTTIDefaultAllocator<plMsgFpsMovementStateChanged>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ENUM_MEMBER_PROPERTY("PreviousState", plFpsMovementState, m_PreviousState),
    PL_ENUM_MEMBER_PROPERTY("State", plFpsMovementState, m_State),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsJumped);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsJumped, 1, plRTTIDefaultAllocator<plMsgFpsJumped>)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsLanded);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsLanded, 1, plRTTIDefaultAllocator<plMsgFpsLanded>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Speed", m_fSpeed),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsReloaded);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsReloaded, 1, plRTTIDefaultAllocator<plMsgFpsReloaded>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("AmmoInMagazine", m_uiAmmoInMagazine),
    PL_MEMBER_PROPERTY("ReserveAmmo", m_uiReserveAmmo),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsWeaponEquipped);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsWeaponEquipped, 1, plRTTIDefaultAllocator<plMsgFpsWeaponEquipped>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Index", m_iIndex),
    PL_MEMBER_PROPERTY("WeaponData", m_sWeaponData),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsFocusChanged);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsFocusChanged, 1, plRTTIDefaultAllocator<plMsgFpsFocusChanged>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Interactable", m_hInteractable),
    PL_MEMBER_PROPERTY("Prompt", m_sPrompt),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsThrown);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsThrown, 1, plRTTIDefaultAllocator<plMsgFpsThrown>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Projectile", m_hProjectile),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsMeleeSwing);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsMeleeSwing, 1, plRTTIDefaultAllocator<plMsgFpsMeleeSwing>)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsViewFeedbackType, 1)
  PL_ENUM_CONSTANTS(plFpsViewFeedbackType::Zoom, plFpsViewFeedbackType::Lean, plFpsViewFeedbackType::Shake, plFpsViewFeedbackType::Landing)
PL_END_STATIC_REFLECTED_ENUM;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsViewFeedback);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsViewFeedback, 1, plRTTIDefaultAllocator<plMsgFpsViewFeedback>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ENUM_MEMBER_PROPERTY("Type", plFpsViewFeedbackType, m_Type),
    PL_MEMBER_PROPERTY("Value", m_fValue),
    PL_MEMBER_PROPERTY("Zoomed", m_bZoomed),
    PL_MEMBER_PROPERTY("FovScale", m_fFovScale)->AddAttributes(new plDefaultValueAttribute(1.0f)),
    PL_MEMBER_PROPERTY("LookScale", m_fLookScale)->AddAttributes(new plDefaultValueAttribute(1.0f)),
    PL_MEMBER_PROPERTY("BlendTime", m_BlendTime),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on
