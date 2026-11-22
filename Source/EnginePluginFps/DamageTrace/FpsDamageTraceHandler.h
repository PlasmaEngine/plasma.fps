#pragma once

#include <EnginePluginFps/EnginePluginFpsDLL.h>

struct plEngineProcessToolConfigEvent;

/// \brief Engine-process side of the editor's Damage Trace panel: answers "FpsDamageTrace.Poll" with a
/// plFpsDamageTraceMsgToEditor (see plFpsDamageTraceProtocol).
///
/// Each poll keeps hit recording on for a few seconds, so hits are recorded while the panel is open, without the
/// viewport display that cvar Fps.Debug.DamageTrace turns on.
class PL_ENGINEPLUGINFPS_DLL plFpsDamageTraceHandler
{
public:
  static void Startup();
  static void Shutdown();

private:
  static void OnToolConfig(const plEngineProcessToolConfigEvent& e);
};
