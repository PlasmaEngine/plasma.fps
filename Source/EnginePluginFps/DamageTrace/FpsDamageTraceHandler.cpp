#include <EnginePluginFps/EnginePluginFpsPCH.h>

#include <EditorEngineProcessFramework/EngineProcess/EngineProcessDocumentContext.h>
#include <EnginePluginFps/DamageTrace/FpsDamageTraceHandler.h>
#include <EnginePluginFps/DamageTrace/FpsDamageTraceMessages.h>
#include <Foundation/IO/MemoryStream.h>
#include <FpsPlugin/Core/FpsWorldModule.h>

namespace FpsDamageTraceHandlerDetail
{
  /// Recording stays on this long after a poll; the panel polls every quarter second while it is open.
  constexpr plTime s_RecordingKeepAlive = plTime::MakeFromSeconds(3.0);
} // namespace FpsDamageTraceHandlerDetail

void plFpsDamageTraceHandler::Startup()
{
  plEngineProcessDocumentContext::s_ToolConfigEvents.AddEventHandler(OnToolConfig);
}

void plFpsDamageTraceHandler::Shutdown()
{
  plEngineProcessDocumentContext::s_ToolConfigEvents.RemoveEventHandler(OnToolConfig);
}

void plFpsDamageTraceHandler::OnToolConfig(const plEngineProcessToolConfigEvent& e)
{
  if (e.m_pContext == nullptr || e.m_pMsg == nullptr || e.m_pMsg->m_sWhatToDo != plFpsDamageTraceProtocol::s_szPollWhatToDo)
    return;

  plFpsWorldModule::RequestDamageRecording(FpsDamageTraceHandlerDetail::s_RecordingKeepAlive);

  const plUInt32 uiSince = e.m_pMsg->m_PayloadValue.CanConvertTo<plUInt32>() ? e.m_pMsg->m_PayloadValue.ConvertTo<plUInt32>() : 0;

  plFpsDamageTraceMsgToEditor msg;
  msg.m_DocumentGuid = e.m_pMsg->m_DocumentGuid;

  if (plWorld* pWorld = e.m_pContext->GetWorld())
  {
    PL_LOCK(pWorld->GetReadMarker());

    msg.m_bSimulating = pWorld->GetWorldSimulationEnabled();
    msg.m_fWorldTime = pWorld->GetClock().GetAccumulatedTime().GetSeconds();

    plMemoryStreamContainerWrapperStorage<plDataBuffer> storage(&msg.m_Records);
    plMemoryStreamWriter writer(&storage);

    plUInt32 uiCount = 0;
    // the const lookup only needs the read lock held here; the non-const one asserts on write access
    if (const plFpsWorldModule* pModule = static_cast<const plWorld*>(pWorld)->GetModule<plFpsWorldModule>())
    {
      const auto& records = pModule->GetDamageRecords();

      if (!records.IsEmpty())
        msg.m_uiNewestId = records.PeekBack().m_uiId;

      // a world that started over has lower ids than the panel knows: it gets everything
      const plUInt32 uiFrom = uiSince > msg.m_uiNewestId ? 0 : uiSince;

      for (const plFpsDamageRecord& r : records)
        uiCount += r.m_uiId > uiFrom ? 1 : 0;

      writer << uiCount;

      for (const plFpsDamageRecord& r : records)
      {
        if (r.m_uiId > uiFrom)
          r.Write(writer);
      }
    }
    else
    {
      writer << uiCount;
    }
  }

  e.m_pContext->SendProcessMessage(&msg);
}
