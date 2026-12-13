#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/GameMode/FpsPlaylist.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsPlaylistData, 1, plRTTIDefaultAllocator<plFpsPlaylistData>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Entries", m_Entries),
    PL_MEMBER_PROPERTY("Loop", m_bLoop)->AddAttributes(new plDefaultValueAttribute(true)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsPlaylistData);

plFpsPlaylistData::plFpsPlaylistData() = default;
plFpsPlaylistData::~plFpsPlaylistData() = default;
