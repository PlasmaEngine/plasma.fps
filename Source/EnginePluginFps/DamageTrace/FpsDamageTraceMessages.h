#pragma once

#include <EditorEngineProcessFramework/EngineProcess/EngineProcessMessages.h>
#include <EnginePluginFps/EnginePluginFpsDLL.h>

/// \brief The Damage Trace panel and the engine process exchange hits with these messages.
///
/// The panel polls the scene document it shows a few times per second with a plSimpleDocumentConfigMsgToEngine whose
/// m_sWhatToDo is s_szPollWhatToDo and whose payload value is the newest record id it has (plUInt32). Every poll keeps
/// hit recording on for a few seconds (plFpsWorldModule::RequestDamageRecording) and is answered with a
/// plFpsDamageTraceMsgToEditor holding the newer records.
namespace plFpsDamageTraceProtocol
{
  inline constexpr const char* s_szPollWhatToDo = "FpsDamageTrace.Poll";
} // namespace plFpsDamageTraceProtocol

/// \brief The engine process's answer to a Damage Trace poll: the world's state and the hits recorded since the poll's
/// record id.
class PL_ENGINEPLUGINFPS_DLL plFpsDamageTraceMsgToEditor : public plEditorEngineDocumentMsg
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsDamageTraceMsgToEditor, plEditorEngineDocumentMsg);

public:
  /// The world simulates (Play or Simulate in the editor).
  bool m_bSimulating = false;

  /// The world's clock, in seconds.
  double m_fWorldTime = 0.0;

  /// The newest record id of the world. Lower than the poll's id when the world started over (a new play session).
  plUInt32 m_uiNewestId = 0;

  /// The new records, each written with plFpsDamageRecord::Write, after a plUInt32 count.
  plDataBuffer m_Records;
};
