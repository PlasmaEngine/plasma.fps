#pragma once

#include <Core/Utils/CustomData.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

/// \brief One entry of a playlist and of the menu's Play screen: a map with the mode it is played with, or an entry
/// shown locked.
struct PL_FPSGAME_DLL plFpsMenuMode
{
  plString m_sName;
  plString m_sDescription;
  /// The level the entry starts.
  plString m_sScene;
  /// The Game Mode asset the session runs there. Empty: the level's own mode.
  plString m_sGameMode;
  /// The level's name, shown while it loads ("The Range"). Empty: the scene file's name.
  plString m_sLevelName;
  /// Off shows the entry locked, with Locked Text as the explanation.
  bool m_bAvailable = true;
  plString m_sLockedText;
  /// Up to three "Label: value" lines shown for the selected entry ("Map: The Range").
  plHybridArray<plString, 3> m_Facts;

  bool operator==(const plFpsMenuMode& rhs) const
  {
    return m_sName == rhs.m_sName && m_sDescription == rhs.m_sDescription && m_sScene == rhs.m_sScene && m_sGameMode == rhs.m_sGameMode && m_sLevelName == rhs.m_sLevelName && m_bAvailable == rhs.m_bAvailable && m_sLockedText == rhs.m_sLockedText && m_Facts == rhs.m_Facts;
  }
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGAME_DLL, plFpsMenuMode);

/// \brief A Playlist asset (.plFpsPlaylistAsset): maps with their modes, in order. The menu's Play screen lists its
/// entries, and the session's "next" (plFpsGameSession::TravelToNext) plays them one after the other.
class PL_FPSGAME_DLL plFpsPlaylistData : public plCustomData
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsPlaylistData, plCustomData);

public:
  plFpsPlaylistData();
  ~plFpsPlaylistData();

  plDynamicArray<plFpsMenuMode> m_Entries; // [ property ]

  /// After the last entry, start again with the first.
  bool m_bLoop = true; // [ property ]
};

class PL_FPSGAME_DLL plFpsPlaylistDataResource : public plCustomDataResource<plFpsPlaylistData>
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsPlaylistDataResource, plCustomDataResource<plFpsPlaylistData>);
  PL_RESOURCE_DECLARE_COMMON_CODE(plFpsPlaylistDataResource);
};

using plFpsPlaylistDataResourceHandle = plTypedResourceHandle<plFpsPlaylistDataResource>;
