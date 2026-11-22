#include <EnginePluginFps/EnginePluginFpsPCH.h>

#include <EnginePluginFps/DamageTrace/FpsDamageTraceHandler.h>
#include <Foundation/Configuration/Plugin.h>

// The engine-process side of the FPS editor tools.

PL_PLUGIN_DEPENDENCY(plFpsPlugin);

PL_PLUGIN_ON_LOADED()
{
  plFpsDamageTraceHandler::Startup();
}

PL_PLUGIN_ON_UNLOADED()
{
  plFpsDamageTraceHandler::Shutdown();
}
