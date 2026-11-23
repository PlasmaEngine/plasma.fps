#pragma once

#include <Core/Utils/CustomData.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>

/// \brief Shared settings that several components use, so that a value is changed in one place.
///
/// A component that names one of these assets (Profile, Locomotion Set, Controls) takes its values from it when the
/// simulation starts: every property of the asset replaces the component's property of the same name, and the editor
/// hides those properties on the component while the asset is set.
///
/// AI Profile (.plFpsAiProfileAsset): how good an AI shooter is.
class PL_FPS_DLL plFpsAiProfile : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsAiProfile, plCustomData);

public:
  float m_fSightRange = 40.0f;                                  // [ property ]
  plAngle m_FieldOfView = plAngle::MakeFromDegree(140.0f);       // [ property ]
  float m_fAimError = 3.0f;                                     // [ property ]
  plTime m_AimLag = plTime::MakeFromSeconds(0.3);               // [ property ]
  plTime m_ReactionTime = plTime::MakeFromSeconds(0.5);         // [ property ]
  plUInt32 m_uiBurstMin = 3;                                    // [ property ]
  plUInt32 m_uiBurstMax = 6;                                    // [ property ]
  plTime m_BurstPause = plTime::MakeFromSeconds(0.9);           // [ property ]
  float m_fPreferredDistance = 12.0f;                           // [ property ]
  plAngle m_TurnSpeed = plAngle::MakeFromDegree(220.0f);         // [ property ]
};

/// \brief Health Profile (.plFpsHealthProfileAsset): how tough a character is.
class PL_FPS_DLL plFpsHealthProfile : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsHealthProfile, plCustomData);

public:
  float m_fMaxHealth = 100.0f;                          // [ property ]
  float m_fStartHealth = 100.0f;                        // [ property ]
  float m_fMaxArmor = 100.0f;                           // [ property ]
  float m_fStartArmor = 0.0f;                           // [ property ]
  float m_fDefaultArmorAbsorb = 0.6f;                   // [ property ]
  float m_fRegenRate = 0.0f;                            // [ property ]
  plTime m_RegenDelay = plTime::MakeFromSeconds(4.0);   // [ property ]
  float m_fRegenLimit = 1.0f;                           // [ property ]
  plTime m_SpawnInvulnerability;                        // [ property ]
  plDynamicArray<plFpsDamageResistance> m_Resistances; // [ property ]
};

/// \brief Locomotion Set (.plFpsLocomotionSetAsset): the clips and speeds of plFpsCharacterAnimationComponent.
class PL_FPS_DLL plFpsLocomotionSet : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsLocomotionSet, plCustomData);

public:
  plString m_sIdleClip;    // [ property ]
  plString m_sWalkClip;    // [ property ]
  plString m_sRunClip;     // [ property ]
  plString m_sAirClip;     // [ property ]
  plString m_sAimIdleClip; // [ property ]
  plString m_sAimWalkClip; // [ property ]
  plString m_sAimRunClip;  // [ property ]
  plString m_sHitClip;     // [ property ]
  plString m_sDeathClip;       // [ property ]
  plString m_sCrouchIdleClip;  // [ property ]
  plString m_sCrouchWalkClip;  // [ property ]
  plString m_sSlideClip;       // [ property ]
  plString m_sLadderClip;      // [ property ]
  plString m_sMantleClip;      // [ property ]
  plString m_sSwimClip;        // [ property ]
  plString m_sWalkBackClip;    // [ property ]
  plString m_sStrafeLeftClip;  // [ property ]
  plString m_sStrafeRightClip; // [ property ]
  plString m_sFireClip;        // [ property ]
  plString m_sReloadClip;      // [ property ]
  plString m_sEquipClip;       // [ property ]

  float m_fWalkClipSpeed = 1.5f;                              // [ property ]
  float m_fRunClipSpeed = 4.0f;                               // [ property ]
  float m_fWalkThreshold = 0.3f;                              // [ property ]
  float m_fRunThreshold = 3.0f;                               // [ property ]
  plTime m_CrossfadeTime = plTime::MakeFromSeconds(0.2);      // [ property ]
  plTime m_HitReactionTime = plTime::MakeFromSeconds(0.45);   // [ property ]
};

/// \brief Controls (.plFpsControlsAsset): the input action names an FPS player reads, shared by every player prefab.
class PL_FPS_DLL plFpsControls : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsControls, plCustomData);

public:
  plFpsPlayerActions m_Actions; // [ property ]
};

class PL_FPS_DLL plFpsAiProfileResource : public plCustomDataResource<plFpsAiProfile>
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsAiProfileResource, plCustomDataResource<plFpsAiProfile>);
  PL_RESOURCE_DECLARE_COMMON_CODE(plFpsAiProfileResource);
};

class PL_FPS_DLL plFpsHealthProfileResource : public plCustomDataResource<plFpsHealthProfile>
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsHealthProfileResource, plCustomDataResource<plFpsHealthProfile>);
  PL_RESOURCE_DECLARE_COMMON_CODE(plFpsHealthProfileResource);
};

class PL_FPS_DLL plFpsLocomotionSetResource : public plCustomDataResource<plFpsLocomotionSet>
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsLocomotionSetResource, plCustomDataResource<plFpsLocomotionSet>);
  PL_RESOURCE_DECLARE_COMMON_CODE(plFpsLocomotionSetResource);
};

class PL_FPS_DLL plFpsControlsResource : public plCustomDataResource<plFpsControls>
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsControlsResource, plCustomDataResource<plFpsControls>);
  PL_RESOURCE_DECLARE_COMMON_CODE(plFpsControlsResource);
};

namespace plFpsProfiles
{
  /// \brief Copies every member property of \a pProfile (of \a pProfileType) to the property of the same name of
  /// \a pTarget, where \a pTarget's type has one. Arrays are not copied (the component copies those itself).
  PL_FPS_DLL void Apply(const void* pProfile, const plRTTI* pProfileType, plReflectedClass* pTarget);

  /// \brief Loads the profile asset \a sAsset and applies it to \a pTarget. False when the asset is empty or missing.
  /// \a copyExtra copies what Apply leaves out (arrays).
  template <typename ResourceType, typename DataType>
  bool LoadAndApply(plStringView sAsset, plReflectedClass* pTarget, void (*copyExtra)(const DataType&, plReflectedClass*) = nullptr);
} // namespace plFpsProfiles

#include <FpsPlugin/Core/Implementation/FpsProfiles_inl.h>
