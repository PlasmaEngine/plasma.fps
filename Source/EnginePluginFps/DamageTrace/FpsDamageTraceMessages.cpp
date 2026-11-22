#include <EnginePluginFps/EnginePluginFpsPCH.h>

#include <EnginePluginFps/DamageTrace/FpsDamageTraceMessages.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsDamageTraceMsgToEditor, 1, plRTTIDefaultAllocator<plFpsDamageTraceMsgToEditor>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Simulating", m_bSimulating),
    PL_MEMBER_PROPERTY("WorldTime", m_fWorldTime),
    PL_MEMBER_PROPERTY("NewestId", m_uiNewestId),
    PL_MEMBER_PROPERTY("Records", m_Records),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on
