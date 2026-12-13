#pragma once

#include <Core/Utils/CustomData.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>

/// \brief A Game Mode asset (.plFpsGameModeAsset): a mode class with its settings, optionally Based On another
/// Game Mode asset.
///
/// With a base, only the properties named in Overridden Properties come from this asset's mode; every other property
/// of the base's class comes from the base (and its base ...), so a change to a base reaches every mode built on it.
/// The editor keeps Overridden Properties up to date as properties are edited or reverted.
class PL_FPSGAME_DLL plFpsGameModeData : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGameModeData, plCustomData);

public:
  plFpsGameModeData();
  ~plFpsGameModeData();

  plFpsGameModeData(const plFpsGameModeData&) = delete;
  void operator=(const plFpsGameModeData&) = delete;

  /// What menus and the HUD call the mode. Empty: the base's, else made from the class name.
  plString m_sDisplayName; // [ property ]

  /// One or two sentences for the Play menu.
  plString m_sDescription; // [ property ]

  /// The Game Mode asset this one builds on. Empty: none.
  plString m_sBasedOn; // [ property ]

  /// The mode's class and settings.
  plFpsGameMode* m_pMode = nullptr; // [ property ]

  /// With Based On: the mode properties set in this asset. Maintained by the editor.
  plDynamicArray<plString> m_OverriddenProperties; // [ property ]

  bool IsOverridden(plStringView sProperty) const;
};

// The convenience declaration macro has no DLL export parameter; game plugins load this resource too.
class PL_FPSGAME_DLL plFpsGameModeDataResource : public plCustomDataResource<plFpsGameModeData>
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGameModeDataResource, plCustomDataResource<plFpsGameModeData>);
  PL_RESOURCE_DECLARE_COMMON_CODE(plFpsGameModeDataResource);
};

using plFpsGameModeDataResourceHandle = plTypedResourceHandle<plFpsGameModeDataResource>;

namespace plFpsGameModes
{
  /// \brief The effective mode of \a data: its Based On chain applied. \a uiDepth guards against loops.
  PL_FPSGAME_DLL plUniquePtr<plFpsGameMode> CreateMode(const plFpsGameModeData& data, plString* out_pDisplayName, plUInt32 uiDepth = 0);

  /// \brief Copies every member property \a pBaseType declares or inherits from \a pFrom to \a pTo, except those in
  /// \a skip. Both objects must be of \a pBaseType or derived from it.
  PL_FPSGAME_DLL void CopyProperties(const plFpsGameMode* pFrom, plFpsGameMode* pTo, const plRTTI* pBaseType, plArrayPtr<const plString> skip);
} // namespace plFpsGameModes
