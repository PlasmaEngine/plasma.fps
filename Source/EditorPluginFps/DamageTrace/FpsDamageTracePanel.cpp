#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorEngineProcessFramework/EngineProcess/EngineProcessMessages.h>
#include <EditorFramework/Document/GameObjectDocument.h>
#include <EditorFramework/EngineShell/DocumentFrame.h>
#include <EditorFramework/EngineShell/EngineShell.h>
#include <EditorFramework/IPC/EngineProcessConnection.h>
#include <EditorFramework/Panels/CVarPanel/CVarPanel.h>
#include <EditorPluginFps/DamageTrace/FpsDamageTracePanel.h>
#include <EnginePluginFps/DamageTrace/FpsDamageTraceMessages.h>
#include <Foundation/IO/MemoryStream.h>
#include <GuiFoundation/EngineUi/ApplicationPanels.h>

namespace FpsDamageTraceDetail
{
  constexpr const char* s_szPanelId = "Panel.FpsDamageTrace";
  constexpr const char* s_szViewCVar = "Fps.Debug.DamageTrace";
  constexpr const char* s_szZonesCVar = "Fps.Debug.DamageTraceZones";
  constexpr const char* s_szSelectedCVar = "Fps.Debug.DamageTraceSelected";

  // the side column of the mockup, in surface units
  constexpr float s_fBarHeight = 30.0f;
  constexpr float s_fHeaderHeight = 25.0f;
  constexpr float s_fHeadRow = 22.0f;
  constexpr float s_fHitRow = 24.0f;
  constexpr float s_fHitsHeight = 196.0f;
  constexpr float s_fStepRow = 26.0f;
  constexpr plUInt32 s_uiStepRows = 6;
  constexpr float s_fVerdictHeight = 40.0f;
  constexpr float s_fWhatIfCell = 40.0f;
  constexpr float s_fWhatIfMinCell = 150.0f;
  constexpr float s_fWhatIfGap = 12.0f;

  constexpr double s_fPollSeconds = 0.25;
  constexpr double s_fAnswerTimeoutSeconds = 2.0;

  /// The panel keeps this many hits.
  constexpr plUInt32 s_uiMaxRecords = 200;

  /// The kind of a trace step: its first word ("Falloff at 31.8 m" is "Falloff", "Zone: Head" is "Zone").
  plStringView StepKind(plStringView sStep)
  {
    const char* szEnd = sStep.FindSubString(" ");
    plStringView sKind = szEnd != nullptr ? plStringView(sStep.GetStartPointer(), szEnd) : sStep;
    if (sKind.EndsWith(":"))
      sKind = plStringView(sKind.GetStartPointer(), sKind.GetEndPointer() - 1);
    return sKind;
  }

  const plFpsDamageTraceStep* FindStep(const plFpsDamageTrace& trace, plStringView sKind)
  {
    for (const plFpsDamageTraceStep& step : trace.m_Steps)
    {
      if (StepKind(step.m_sStep) == sKind)
        return &step;
    }

    return nullptr;
  }

  /// The part of a step name after its kind ("Falloff at 10.0 m" gives "10.0 m", "Zone: Head" gives "Head").
  plStringView StepDetail(plStringView sStep)
  {
    const char* szSpace = sStep.FindSubString(" ");
    plStringView sDetail = szSpace != nullptr ? plStringView(szSpace + 1, sStep.GetEndPointer()) : plStringView();
    if (sDetail.StartsWith("at "))
      sDetail.Shrink(3, 0);
    if (sDetail.StartsWith("to "))
      sDetail.Shrink(3, 0);
    return sDetail;
  }

  /// The columns of a table: x and width, in the table's local units.
  struct Columns
  {
    float m_fX[7];
    float m_fWidth[7];
  };

  /// Time, Shooter, Target, Weapon, Zone, Health, HP after.
  Columns HitColumns(float fWidth)
  {
    const float fractions[] = {0.10f, 0.165f, 0.165f, 0.17f, 0.15f, 0.12f, 0.13f};
    Columns c;
    float x = 8.0f;
    const float W = fWidth - 16.0f;
    for (plUInt32 i = 0; i < 7; ++i)
    {
      c.m_fX[i] = x;
      c.m_fWidth[i] = W * fractions[i] - 8.0f;
      x += W * fractions[i];
    }
    return c;
  }

  /// Step, Source, Value, What if.
  Columns StepColumns(float fWidth)
  {
    const float fractions[] = {0.30f, 0.38f, 0.16f, 0.16f};
    Columns c = {};
    float x = 8.0f;
    const float W = fWidth - 16.0f;
    for (plUInt32 i = 0; i < 4; ++i)
    {
      c.m_fX[i] = x;
      c.m_fWidth[i] = W * fractions[i] - 8.0f;
      x += W * fractions[i];
    }
    return c;
  }

  /// A table's header row: the plate, uppercase titles and the line below.
  void HeaderRow(plUiDrawListWriter& w, float fWidth, const Columns& c, plArrayPtr<const char* const> titles, plUInt32 uiFirstRight)
  {
    using namespace plEditorUi;

    w.Rect(plRectFloat(0, 0, fWidth, s_fHeadRow), Plate());
    w.Line(plVec2(0, s_fHeadRow - 0.5f), plVec2(fWidth, s_fHeadRow - 0.5f), Line());

    for (plUInt32 i = 0; i < titles.GetCount(); ++i)
    {
      plStringBuilder s(titles[i]);
      s.ToUpper();
      w.Text(plRectFloat(c.m_fX[i], 0, c.m_fWidth[i], s_fHeadRow), s, Muted(), MinFontSize, i >= uiFirstRight ? plUiTextHAlign::Right : plUiTextHAlign::Left);
    }
  }

  /// The zone chip of the hits table: tinted by the Physics colour, stronger for the head.
  void ZoneChip(plUiDrawListWriter& w, const plRectFloat& cell, plFpsHitZone::Enum zone)
  {
    const bool bHead = zone == plFpsHitZone::Head;
    const plStringView sZone = plFpsHitZone::GetName(zone);
    const float fWidth = plMath::Min(cell.width, plMath::Max(54.0f, plEditorUi::MeasureText(sZone, plEditorUi::MinFontSize + 1) + 10.0f));
    const plRectFloat chip(cell.x, cell.y + 4, fWidth, cell.height - 8);

    w.Rect(chip, plFpsPanelUi::WithAlpha(plFpsPanelUi::Physics(), bHead ? 97 : 41), 3.0f);
    w.Text(plRectFloat(chip.x + 5, chip.y, chip.width - 6, chip.height), sZone, bHead ? plColorGammaUB(255, 255, 255) : plColorGammaUB(0xf0, 0xc0, 0xb8), plEditorUi::MinFontSize + 1);
  }

  /// A small cross drawn after the health of a killed target.
  void KillMark(plUiDrawListWriter& w, const plVec2& vCenter, const plColorGammaUB& color)
  {
    w.Line(vCenter + plVec2(-3.5f, -3.5f), vCenter + plVec2(3.5f, 3.5f), color, 1.5f);
    w.Line(vCenter + plVec2(-3.5f, 3.5f), vCenter + plVec2(3.5f, -3.5f), color, 1.5f);
  }

  plGameObjectDocument* GetDocumentOfFrame()
  {
    return plFpsPanelUi::GetActiveSceneDocument();
  }
} // namespace FpsDamageTraceDetail

//////////////////////////////////////////////////////////////////////////
// plFpsDamageTracePanel

void plFpsDamageTracePanel::Register()
{
  plEditorUiApplicationPanelDesc desc;
  desc.m_sId = FpsDamageTraceDetail::s_szPanelId;
  desc.m_Role = plEditorUiDockRole::Right;
  desc.m_sMenuIcon = plEditorUi::IconPath(plEditorUi::Icon::Debug);
  desc.m_CreateContent = []() -> plUniquePtr<plEditorUiContent>
  { return PL_DEFAULT_NEW(plFpsDamageTraceView); };

  plEditorUiApplicationPanels::SetIcon(FpsDamageTraceDetail::s_szPanelId, desc.m_sMenuIcon);
  plEditorUiApplicationPanels::Register(desc);
}

void plFpsDamageTracePanel::Unregister()
{
  plEditorUiApplicationPanels::Unregister(FpsDamageTraceDetail::s_szPanelId);
}

void plFpsDamageTracePanel::Open()
{
  using namespace FpsDamageTraceDetail;

  plEditorUiEngineShell* pShell = plEditorUiEngineShell::GetSingleton();
  if (pShell == nullptr)
    return;

  plEditorUiDockManager& dock = pShell->GetDock();
  dock.OpenPanel(s_szPanelId);

  // beside the active scene, as the mockup: the viewport left, the trace right (a tab of the scene's own area would
  // hide the viewport)
  if (pShell->GetActiveFrame() != nullptr && GetDocumentOfFrame() != nullptr)
  {
    const plString sScene = pShell->GetActiveFrame()->GetPanelId();
    dock.DockPanel(s_szPanelId, sScene, plEditorUiDockSide::Right, 0.46f);
    dock.SetCurrentPanel(sScene);
  }

  dock.SetCurrentPanel(s_szPanelId);

  // the view mode comes on with the panel
  if (plFpsDamageTraceView* pView = static_cast<plFpsDamageTraceView*>(pShell->FindApplicationPanel(s_szPanelId)))
    pView->ShowViewMode(true);
}

void plFpsDamageTraceView::ShowViewMode(bool bOn)
{
  m_bViewTrace = bOn;
  SetCVar(FpsDamageTraceDetail::s_szViewCVar, bOn);
  Invalidate();
}

//////////////////////////////////////////////////////////////////////////
// plFpsDamageTraceView: the document and the engine process

plFpsDamageTraceView::plFpsDamageTraceView()
  : plFpsEngineUiPanel("FpsDamageTrace")
{
  if (!IsReady())
    return;

  plDocumentManager::s_Events.AddEventHandler(plMakeDelegate(&plFpsDamageTraceView::OnDocumentManagerEvent, this));
  plEditorUiServices::s_TickEvent.AddEventHandler(plMakeDelegate(&plFpsDamageTraceView::OnTick, this));

  AttachDocument(plFpsPanelUi::GetActiveSceneDocument());

  m_bViewTrace = GetCVarBool(FpsDamageTraceDetail::s_szViewCVar, false);
  m_bViewZones = GetCVarBool(FpsDamageTraceDetail::s_szZonesCVar, false);
}

plFpsDamageTraceView::~plFpsDamageTraceView()
{
  if (!IsReady())
    return;

  DetachDocument();

  plEditorUiServices::s_TickEvent.RemoveEventHandler(plMakeDelegate(&plFpsDamageTraceView::OnTick, this));
  plDocumentManager::s_Events.RemoveEventHandler(plMakeDelegate(&plFpsDamageTraceView::OnDocumentManagerEvent, this));
}

void plFpsDamageTraceView::AttachDocument(plGameObjectDocument* pDocument)
{
  if (pDocument == nullptr || pDocument == m_pDocument)
    return;

  DetachDocument();

  m_pDocument = pDocument;
  m_pDocument->m_ProcessMessageEvent.AddEventHandler(plMakeDelegate(&plFpsDamageTraceView::OnProcessMessage, this));

  // a new scene starts with an empty list
  m_Records.Clear();
  m_DamageTypes.Clear();
  m_uiNewestId = 0;
  m_uiSelectedId = 0;
  m_bWaiting = false;
  m_bConnected = false;
  m_LastPoll = plTime::MakeZero();
  ResetWhatIf();
  Invalidate();
}

void plFpsDamageTraceView::DetachDocument()
{
  if (m_pDocument == nullptr)
    return;

  m_pDocument->m_ProcessMessageEvent.RemoveEventHandler(plMakeDelegate(&plFpsDamageTraceView::OnProcessMessage, this));
  m_pDocument = nullptr;
  m_bConnected = false;
  Invalidate();
}

void plFpsDamageTraceView::OnDocumentManagerEvent(const plDocumentManager::Event& e)
{
  if (e.m_Type == plDocumentManager::Event::Type::DocumentClosing && e.m_pDocument == m_pDocument)
    DetachDocument();
}

void plFpsDamageTraceView::OnTick(const plEditorUiServices::TickEvent& e)
{
  using namespace FpsDamageTraceDetail;

  if (e.m_Type != plEditorUiServices::TickEvent::Type::BeforeFrame)
    return;

  // other documents (assets) leave the panel on the last scene
  AttachDocument(plFpsPanelUi::GetActiveSceneDocument());

  if (m_pDocument == nullptr)
    return;

  const plTime now = plTime::Now();

  // an answer that never comes (the engine process restarted) must not stop the polling
  if (m_bWaiting && (now - m_LastPoll).GetSeconds() > s_fAnswerTimeoutSeconds)
  {
    m_bWaiting = false;

    if (m_bConnected)
    {
      m_bConnected = false;
      PublishBarInfo();
    }
  }

  if (!m_bWaiting && (now - m_LastPoll).GetSeconds() >= s_fPollSeconds)
    SendPoll();
}

void plFpsDamageTraceView::SendPoll()
{
  plSimpleDocumentConfigMsgToEngine msg;
  msg.m_sWhatToDo = plFpsDamageTraceProtocol::s_szPollWhatToDo;
  msg.m_PayloadValue = m_uiNewestId;

  m_LastPoll = plTime::Now();
  m_bWaiting = m_pDocument->SendMessageToEngine(&msg);
}

void plFpsDamageTraceView::OnProcessMessage(const plEditorEngineDocumentMsg* pMsg)
{
  using namespace FpsDamageTraceDetail;

  const plFpsDamageTraceMsgToEditor* pTrace = plDynamicCast<const plFpsDamageTraceMsgToEditor*>(pMsg);
  if (pTrace == nullptr)
    return;

  m_bWaiting = false;
  m_bConnected = true;
  m_LastAnswer = plTime::Now();
  m_bSimulating = pTrace->m_bSimulating;
  m_fWorldTime = pTrace->m_fWorldTime;

  // a world that started over (a new play session) counts its hits from 1 again
  if (pTrace->m_uiNewestId < m_uiNewestId)
  {
    m_Records.Clear();
    m_uiNewestId = 0;
    m_fHitsScroll = 0.0f;
    Select(0);
  }

  plRawMemoryStreamReader reader(pTrace->m_Records.GetData(), pTrace->m_Records.GetCount());

  plUInt32 uiCount = 0;
  if (!pTrace->m_Records.IsEmpty())
    reader >> uiCount;

  bool bAdded = false;
  for (plUInt32 i = 0; i < uiCount; ++i)
  {
    plFpsDamageRecord record;
    if (record.Read(reader).Failed())
      break;

    if (record.m_uiId <= m_uiNewestId)
      continue;

    m_uiNewestId = record.m_uiId;
    m_Records.PushBack(std::move(record));
    bAdded = true;
  }

  if (m_Records.GetCount() > s_uiMaxRecords)
    m_Records.RemoveAtAndCopy(0, m_Records.GetCount() - s_uiMaxRecords);

  if (bAdded)
  {
    plHybridArray<const plFpsDamageRecord*, 64> records;
    for (const plFpsDamageRecord& r : m_Records)
      records.PushBack(&r);
    plFpsDamageWhatIfMath::CollectDamageTypes(records.GetArrayPtr(), m_DamageTypes);

    if (m_bFollowLatest || GetSelected() == nullptr)
    {
      Select(m_uiNewestId);

      // the table scrolls so the newest hit stays in view
      const float fRows = plMath::Floor((s_fHitsHeight - s_fHeadRow) / s_fHitRow);
      m_fHitsScroll = plMath::Max(0.0f, (float)m_Records.GetCount() - fRows);
    }

    // the header counts the hits
    PublishFrame();
    PublishHits();
  }

  PublishBarInfo();
}

//////////////////////////////////////////////////////////////////////////
// plFpsDamageTraceView: state

const plFpsDamageRecord* plFpsDamageTraceView::GetSelected() const
{
  for (const plFpsDamageRecord& r : m_Records)
  {
    if (r.m_uiId == m_uiSelectedId)
      return &r;
  }

  return nullptr;
}

void plFpsDamageTraceView::Select(plUInt32 uiRecordId)
{
  if (uiRecordId == m_uiSelectedId)
    return;

  m_uiSelectedId = uiRecordId;
  ResetWhatIf();

  // the viewport rings the selected hit
  SetCVar(FpsDamageTraceDetail::s_szSelectedCVar, (plInt32)uiRecordId);

  // the strip's sliders take the hit's ranges
  Invalidate();
  PublishAll();
}

void plFpsDamageTraceView::ResetWhatIf()
{
  m_WhatIf = plFpsDamageWhatIf();
}

void plFpsDamageTraceView::SetCVar(plStringView sName, const plVariant& value)
{
  plChangeCVarMsgToEngine msg;
  msg.m_sCVarName = sName;
  msg.m_NewValue = value;
  plEditorEngineProcessConnection::GetSingleton()->SendMessage(&msg);
}

bool plFpsDamageTraceView::GetCVarBool(plStringView sName, bool bDefault) const
{
  if (plCVarPanel* pConsole = plCVarPanel::GetSingleton())
  {
    auto it = pConsole->GetKnownCVars().Find(sName);
    if (it.IsValid())
      return it.Value().m_bValue;
  }

  return bDefault;
}

float plFpsDamageTraceView::GetMaxDistance() const
{
  const plFpsDamageRecord* pRecord = GetSelected();
  if (pRecord == nullptr)
    return 80.0f;

  return plMath::Max(plMath::Max(80.0f, pRecord->m_Input.m_fFalloffEnd * 1.5f), pRecord->m_Input.m_fDistance * 1.2f);
}

float plFpsDamageTraceView::GetMaxArmor() const
{
  const plFpsDamageRecord* pRecord = GetSelected();
  if (pRecord == nullptr)
    return 100.0f;

  return plMath::Max(plMath::Max(1.0f, pRecord->m_fMaxArmor), pRecord->m_Input.m_fArmor);
}

plUInt32 plFpsDamageTraceView::GetKillCount() const
{
  plUInt32 uiKills = 0;
  for (const plFpsDamageRecord& r : m_Records)
    uiKills += r.m_bKilled ? 1 : 0;
  return uiKills;
}

//////////////////////////////////////////////////////////////////////////
// plFpsDamageTraceView: building

void plFpsDamageTraceView::BuildContent(plUiPanel* pRoot, const plVec2& vSize)
{
  using namespace plEditorUi;
  using namespace FpsDamageTraceDetail;

  // the frame (bars, headers, plates) draws behind everything
  AddDrawList(pRoot, plRectFloat(0, 0, vSize.x, vSize.y), "Trace.Frame");

  // the viewport bar: the view mode and the hit zone overlay of the scene's viewport
  {
    const float y = (s_fBarHeight - ControlHeight + 4.0f) * 0.5f;
    float x = 8.0f;

    const float fView = MeasureText("View", FontSize - 1) + 5.0f;
    AddLabel(pRoot, plRectFloat(x, 0, fView, s_fBarHeight), "View", Muted());
    x += fView;

    AddDropdown(pRoot, plRectFloat(x, y, 120.0f, ControlHeight - 4), "Trace.View", m_bViewTrace ? "Damage Trace" : "Lit", "The viewport's Damage Trace view (cvar Fps.Debug.DamageTrace): markers on the recent hits.", [this]()
      {
        plEditorUiMenu menu;
        plEditorUiMenuItem& lit = menu.AddAction("Lit", 0);
        lit.m_bCheckable = true;
        lit.m_bChecked = !m_bViewTrace;
        plEditorUiMenuItem& trace = menu.AddAction("Damage Trace", 1);
        trace.m_bCheckable = true;
        trace.m_bChecked = m_bViewTrace;

        ShowMenu(GetControlRect("Trace.View"), menu, [this](plUInt32 uiId)
          {
            m_bViewTrace = uiId == 1;
            SetCVar(FpsDamageTraceDetail::s_szViewCVar, m_bViewTrace);
            Invalidate(); }); });
    x += 128.0f;

    const float fZones = PushButtonWidth("Hit zones");
    plUiButton* pZones = AddButton(pRoot, plRectFloat(x, y, fZones, ControlHeight - 4), "Trace.Zones", "Hit zones", "Outlines every target's hit zones with their multipliers in the viewport (cvar Fps.Debug.DamageTraceZones).", [this]()
      {
        m_bViewZones = !m_bViewZones;
        SetCVar(FpsDamageTraceDetail::s_szZonesCVar, m_bViewZones);
        Invalidate(); });

    // switched on: the accent plate
    if (pZones != nullptr && m_bViewZones)
    {
      pZones->m_Color = plFpsPanelUi::WithAlpha(plFpsPanelUi::Accent(), 51);
      pZones->m_HoverColor = plFpsPanelUi::WithAlpha(plFpsPanelUi::Accent(), 77);
    }
    x += fZones + 8.0f;

    m_BarInfoRect = plRectFloat(x, 0, plMath::Max(10.0f, vSize.x - x - 10.0f), s_fBarHeight);
    AddDrawList(pRoot, m_BarInfoRect, "Trace.BarInfo");
  }

  // the side column: hits, steps, verdict, what-if
  float y = s_fBarHeight + s_fHeaderHeight;
  m_HitsRect = plRectFloat(0, y, vSize.x, s_fHitsHeight);
  y += s_fHitsHeight;
  m_TraceRect = plRectFloat(0, y, vSize.x, s_fHeadRow + s_uiStepRows * s_fStepRow);
  y += m_TraceRect.height;
  m_VerdictRect = plRectFloat(0, y, vSize.x, s_fVerdictHeight);
  y += s_fVerdictHeight;

  // the what-if strip: cells of at least 150 units, as many as fit
  const float fInner = vSize.x - 20.0f;
  const plUInt32 uiColumns = plMath::Clamp((plUInt32)((fInner + s_fWhatIfGap) / (s_fWhatIfMinCell + s_fWhatIfGap)), 1u, 5u);
  const float fCell = (fInner - (uiColumns - 1) * s_fWhatIfGap) / uiColumns;
  const plUInt32 uiRows = (5 + uiColumns - 1) / uiColumns;
  m_WhatIfRect = plRectFloat(0, y, vSize.x, 16.0f + uiRows * s_fWhatIfCell + (uiRows - 1) * 6.0f);

  AddDrawList(pRoot, m_HitsRect, "Trace.Hits");
  AddDrawList(pRoot, m_TraceRect, "Trace.Steps");
  AddDrawList(pRoot, m_VerdictRect, "Trace.Verdict");
  AddDrawList(pRoot, m_WhatIfRect, "Trace.WhatIf");

  auto cell = [&](plUInt32 uiIndex)
  {
    const plUInt32 c = uiIndex % uiColumns;
    const plUInt32 r = uiIndex / uiColumns;
    return plRectFloat(10.0f + c * (fCell + s_fWhatIfGap), m_WhatIfRect.y + 8.0f + r * (s_fWhatIfCell + 6.0f), fCell, s_fWhatIfCell);
  };

  m_DistanceLabel = cell(0);
  m_ArmorLabel = cell(1);

  if (m_Records.IsEmpty())
  {
    // the empty state below the table's header: what to do to get hits
    plUiPanel* pEmpty = Panel(pRoot);
    SetRect(pEmpty, plRectFloat(0, m_HitsRect.y + s_fHeadRow, vSize.x, m_HitsRect.height - s_fHeadRow));
    pEmpty->m_Color = plColorGammaUB(0, 0, 0, 0);
    if (m_pDocument == nullptr)
      EmptyState(pEmpty, Icon::Debug, "No scene", "Open a scene and play it: every hit shows here with each step of its damage.");
    else
      EmptyState(pEmpty, Icon::Debug, "No hits recorded", "Play the scene: every hit shows here with each step of its damage.");
  }

  const plFpsDamageRecord* pRecord = GetSelected();
  if (pRecord == nullptr)
  {
    PublishAll();
    return;
  }

  {
    const plRectFloat r = cell(0);
    const float fDistance = m_WhatIf.m_bDistance ? m_WhatIf.m_fDistance : pRecord->m_Input.m_fDistance;
    AddSlider(pRoot, plRectFloat(r.x, r.y + 18, r.width, 18), "Trace.Distance", 0.0f, GetMaxDistance(), fDistance, "The distance the shot travelled.", [this](float fValue)
      {
        m_bFollowLatest = false;
        m_WhatIf.m_bDistance = true;
        m_WhatIf.m_fDistance = plMath::RoundToMultiple(fValue, 0.5f);
        PublishTrace();
        PublishVerdict();
        PublishWhatIfLabels(); });
  }

  {
    const plRectFloat r = cell(1);
    const float fArmor = m_WhatIf.m_bArmor ? m_WhatIf.m_fArmor : pRecord->m_Input.m_fArmor;
    AddSlider(pRoot, plRectFloat(r.x, r.y + 18, r.width, 18), "Trace.Armor", 0.0f, GetMaxArmor(), fArmor, "The armour the target had.", [this](float fValue)
      {
        m_bFollowLatest = false;
        m_WhatIf.m_bArmor = true;
        m_WhatIf.m_fArmor = plMath::Round(fValue);
        PublishTrace();
        PublishVerdict();
        PublishWhatIfLabels(); });
  }

  {
    const plRectFloat r = cell(2);
    const plFpsDamageTypeInfo& type = m_WhatIf.m_bDamageType ? m_WhatIf.m_DamageType : pRecord->m_DamageType;
    AddDropdown(pRoot, plRectFloat(r.x, r.y + 17, r.width, ControlHeight - 2), "Trace.Type", plFpsDamageWhatIfMath::GetDamageTypeName(type), "Another damage type of the hits listed.", [this]()
      {
        plEditorUiMenu menu;
        for (plUInt32 i = 0; i < m_DamageTypes.GetCount(); ++i)
          menu.AddAction(plFpsDamageWhatIfMath::GetDamageTypeName(m_DamageTypes[i]), i);

        ShowMenu(GetControlRect("Trace.Type"), menu, [this](plUInt32 uiId)
          {
            const plFpsDamageRecord* pRecord = GetSelected();
            if (pRecord == nullptr || uiId >= m_DamageTypes.GetCount())
              return;

            m_bFollowLatest = false;
            m_WhatIf.m_DamageType = m_DamageTypes[uiId];
            m_WhatIf.m_bDamageType = m_WhatIf.m_DamageType.m_sId != pRecord->m_DamageType.m_sId;
            Invalidate();
            PublishAll(); }); });
  }

  {
    const plRectFloat r = cell(3);
    const plFpsHitZone::Enum zone = m_WhatIf.m_bZone ? m_WhatIf.m_Zone : static_cast<plFpsHitZone::Enum>(pRecord->m_Input.m_Zone.GetValue());
    AddDropdown(pRoot, plRectFloat(r.x, r.y + 17, r.width, ControlHeight - 2), "Trace.Zone", plFpsHitZone::GetName(zone), "Another hit zone of the target.", [this]()
      {
        const plFpsDamageRecord* pRecord = GetSelected();
        if (pRecord == nullptr)
          return;

        plEditorUiMenu menu;
        const plFpsHitZone::Enum zones[] = {plFpsHitZone::Head, plFpsHitZone::Torso, plFpsHitZone::Stomach, plFpsHitZone::Arm, plFpsHitZone::Leg};
        for (plFpsHitZone::Enum z : zones)
        {
          plStringBuilder s;
          if (pRecord->m_bHasHitZones)
            s.SetFormat("{}  x{}", plFpsHitZone::GetName(z), plFpsPanelUi::FormatNumber(pRecord->m_ZoneMultipliers[z]));
          else
            s = plFpsHitZone::GetName(z);
          menu.AddAction(s, z);
        }

        if (!pRecord->m_bHasHitZones)
          menu.AddHeader("The target has no hit zones: x1 everywhere");

        ShowMenu(GetControlRect("Trace.Zone"), menu, [this](plUInt32 uiId)
          {
            m_bFollowLatest = false;
            m_WhatIf.m_bZone = true;
            m_WhatIf.m_Zone = static_cast<plFpsHitZone::Enum>(plMath::Min<plUInt32>(uiId, plFpsHitZone::Leg));
            Invalidate();
            PublishAll(); }); });
  }

  {
    const plRectFloat r = cell(4);
    const float fReset = PushButtonWidth("Reset to actual");
    AddButton(pRoot, plRectFloat(r.x, r.y + r.height - ControlHeight + 2, plMath::Min(fReset, r.width), ControlHeight - 2), "Trace.Reset", "Reset to actual", "Back to what happened.", [this]()
      {
        ResetWhatIf();
        Invalidate();
        PublishAll(); });
  }

  PublishAll();
}

//////////////////////////////////////////////////////////////////////////
// plFpsDamageTraceView: input

void plFpsDamageTraceView::OnViewUpdate()
{
  // the bar's state of the engine process
  if (m_bConnected && (plTime::Now() - m_LastAnswer).GetSeconds() > FpsDamageTraceDetail::s_fAnswerTimeoutSeconds * 2.0)
  {
    m_bConnected = false;
    PublishBarInfo();
  }
}

void plFpsDamageTraceView::OnViewPointer(const plEditorUiPointerEvent& e)
{
  using namespace FpsDamageTraceDetail;
  using Type = plEditorUiPointerEvent::Type;

  // a click on a what-if slider's track jumps there (dragging the handle is the slider's own)
  if (e.m_Type == Type::Press && e.m_Button == plEditorUiPointerEvent::Button::Left && GetSelected() != nullptr)
  {
    for (const char* szSlider : {"Trace.Distance", "Trace.Armor"})
    {
      const plRectFloat r = GetControlRect(szSlider);
      if (r.width <= 0.0f || !r.Contains(e.m_vPosition))
        continue;

      const bool bDistance = plStringView(szSlider) == "Trace.Distance";
      const float fFraction = plMath::Clamp((e.m_vPosition.x - r.x) / r.width, 0.0f, 1.0f);
      const float fValue = fFraction * (bDistance ? GetMaxDistance() : GetMaxArmor());

      m_bFollowLatest = false;
      if (bDistance)
      {
        m_WhatIf.m_bDistance = true;
        m_WhatIf.m_fDistance = plMath::RoundToMultiple(fValue, 0.5f);
        SetSliderValue(szSlider, m_WhatIf.m_fDistance);
      }
      else
      {
        m_WhatIf.m_bArmor = true;
        m_WhatIf.m_fArmor = plMath::Round(fValue);
        SetSliderValue(szSlider, m_WhatIf.m_fArmor);
      }

      PublishTrace();
      PublishVerdict();
      PublishWhatIfLabels();
      return;
    }
  }

  if (!m_HitsRect.Contains(e.m_vPosition))
    return;

  const float fRows = plMath::Max(1.0f, plMath::Floor((m_HitsRect.height - s_fHeadRow) / s_fHitRow));
  const float fMaxScroll = plMath::Max(0.0f, (float)m_Records.GetCount() - fRows);

  if (e.m_Type == Type::Wheel)
  {
    m_fHitsScroll = plMath::Clamp(m_fHitsScroll - e.m_fWheel * 3.0f, 0.0f, fMaxScroll);
    PublishHits();
    return;
  }

  if (e.m_Type != Type::Press || e.m_Button != plEditorUiPointerEvent::Button::Left)
    return;

  // rows list the hits oldest first, as they happened
  const float fRow = plMath::Floor((e.m_vPosition.y - m_HitsRect.y - s_fHeadRow) / s_fHitRow);
  if (fRow < 0.0f)
    return;

  const plInt32 iRecord = (plInt32)fRow + (plInt32)m_fHitsScroll;
  if (iRecord < 0 || iRecord >= (plInt32)m_Records.GetCount())
    return;

  // picking an older hit stops following the new ones; picking the newest follows again
  m_bFollowLatest = m_Records[iRecord].m_uiId == m_uiNewestId;

  Select(m_Records[iRecord].m_uiId);
  PublishHits();
}

//////////////////////////////////////////////////////////////////////////
// plFpsDamageTraceView: the drawings

void plFpsDamageTraceView::PublishAll()
{
  if (!IsReady())
    return;

  PublishFrame();
  PublishBarInfo();
  PublishHits();
  PublishTrace();
  PublishVerdict();
  PublishWhatIfLabels();
}

void plFpsDamageTraceView::PublishFrame()
{
  using namespace plEditorUi;
  using namespace FpsDamageTraceDetail;

  plUiDrawListWriter w;
  const plVec2 vSize = GetSurface()->GetLogicalSize();

  w.Rect(plRectFloat(0, 0, vSize.x, vSize.y), Surface());

  // the viewport bar
  w.Rect(plRectFloat(0, 0, vSize.x, s_fBarHeight), Surface());
  w.Line(plVec2(0, s_fBarHeight - 0.5f), plVec2(vSize.x, s_fBarHeight - 0.5f), Line());

  // the section header: "DAMAGE TRACE · LAST 9 HITS"
  w.Rect(plRectFloat(0, s_fBarHeight, vSize.x, s_fHeaderHeight), Plate());
  w.Line(plVec2(0, s_fBarHeight + s_fHeaderHeight - 0.5f), plVec2(vSize.x, s_fBarHeight + s_fHeaderHeight - 0.5f), Line());

  plStringBuilder s;
  if (m_Records.IsEmpty())
    s = "DAMAGE TRACE";
  else
    s.SetFormat("DAMAGE TRACE \xC2\xB7 LAST {} {}", m_Records.GetCount(), m_Records.GetCount() == 1 ? "HIT" : "HITS");
  w.Text(plRectFloat(10, s_fBarHeight, vSize.x - 20, s_fHeaderHeight), s, Muted(), MinFontSize + 1);

  // the verdict's line and the what-if strip's plate
  if (m_VerdictRect.width > 0.0f)
  {
    w.Line(plVec2(0, m_VerdictRect.y + 0.5f), plVec2(vSize.x, m_VerdictRect.y + 0.5f), Line());
    w.Rect(m_WhatIfRect, Plate());
    w.Line(plVec2(0, m_WhatIfRect.y + 0.5f), plVec2(vSize.x, m_WhatIfRect.y + 0.5f), Line());
  }

  Publish(w, "Trace.Frame");
}

void plFpsDamageTraceView::PublishBarInfo()
{
  using namespace plEditorUi;

  plUiDrawListWriter w;
  const plRectFloat local(0, 0, m_BarInfoRect.width, m_BarInfoRect.height);
  plStringBuilder s;

  // the hits and kills, or what the panel waits for
  if (m_pDocument == nullptr)
    s = "No scene";
  else if (!m_bConnected)
    s = "Waiting for the engine process";
  else if (!m_Records.IsEmpty())
    s.SetFormat("{} {} \xC2\xB7 {} {}", m_Records.GetCount(), m_Records.GetCount() == 1 ? "hit" : "hits", GetKillCount(), GetKillCount() == 1 ? "kill" : "kills");
  else if (m_bSimulating)
    s.SetFormat("Playing \xC2\xB7 {} s \xC2\xB7 no hits yet", plArgF(m_fWorldTime, 1));
  else
    s = "Not playing";

  w.Text(local, s, Muted(), FontSize - 1, plUiTextHAlign::Right);
  Publish(w, "Trace.BarInfo");
}

void plFpsDamageTraceView::PublishHits()
{
  using namespace plEditorUi;
  using namespace FpsDamageTraceDetail;

  plUiDrawListWriter w;
  const plRectFloat local(0, 0, m_HitsRect.width, m_HitsRect.height);
  const Columns c = HitColumns(local.width);

  w.PushClip(local);

  const char* szHeaders[] = {"Time", "Shooter", "Target", "Weapon", "Zone", "Health", "HP after"};
  HeaderRow(w, local.width, c, plMakeArrayPtr(szHeaders), 5);

  plStringBuilder s;
  float y = s_fHeadRow;

  for (plUInt32 i = (plUInt32)m_fHitsScroll; i < m_Records.GetCount() && y < local.height; ++i, y += s_fHitRow)
  {
    const plFpsDamageRecord& r = m_Records[i];
    const bool bSelected = r.m_uiId == m_uiSelectedId;

    if (bSelected)
    {
      w.Rect(plRectFloat(0, y, local.width, s_fHitRow), plFpsPanelUi::WithAlpha(plFpsPanelUi::Accent(), 36));
      w.Rect(plRectFloat(0, y, 2, s_fHitRow), plFpsPanelUi::Accent());
    }

    w.Line(plVec2(0, y + s_fHitRow - 0.5f), plVec2(local.width, y + s_fHitRow - 0.5f), Line());

    const plUInt32 uiText = FontSize - 1;

    s.SetFormat("{}", plArgF(r.m_Time.GetSeconds(), 2));
    w.Text(plRectFloat(c.m_fX[0], y, c.m_fWidth[0], s_fHitRow), s, Foreground(), uiText, plUiTextHAlign::Left, plUiTextVAlign::Center, true);
    w.Text(plRectFloat(c.m_fX[1], y, c.m_fWidth[1], s_fHitRow), r.m_sInstigator.IsEmpty() ? plStringView("?") : r.m_sInstigator.GetView(), Foreground(), uiText);
    w.Text(plRectFloat(c.m_fX[2], y, c.m_fWidth[2], s_fHitRow), r.m_sTarget, Foreground(), uiText);
    w.Text(plRectFloat(c.m_fX[3], y, c.m_fWidth[3], s_fHitRow), r.m_Input.m_sDamageSource, Foreground(), uiText);

    ZoneChip(w, plRectFloat(c.m_fX[4], y, c.m_fWidth[4], s_fHitRow), static_cast<plFpsHitZone::Enum>(r.m_Input.m_Zone.GetValue()));

    s.SetFormat("{}", plArgF(r.m_Result.m_fHealthDamage, 1));
    w.Text(plRectFloat(c.m_fX[5], y, c.m_fWidth[5], s_fHitRow), s, Foreground(), uiText, plUiTextHAlign::Right, plUiTextVAlign::Center, true);

    s.SetFormat("{}", (plInt32)plMath::Round(r.m_fHealthAfter));
    const float fKill = r.m_bKilled ? 14.0f : 0.0f;
    w.Text(plRectFloat(c.m_fX[6], y, c.m_fWidth[6] - fKill, s_fHitRow), s, Foreground(), uiText, plUiTextHAlign::Right, plUiTextVAlign::Center, true);
    if (r.m_bKilled)
      KillMark(w, plVec2(c.m_fX[6] + c.m_fWidth[6] - 5.0f, y + s_fHitRow * 0.5f), Foreground());
  }

  w.PopClip();
  Publish(w, "Trace.Hits");
}

void plFpsDamageTraceView::PublishTrace()
{
  using namespace plEditorUi;
  using namespace FpsDamageTraceDetail;

  plUiDrawListWriter w;
  const plRectFloat local(0, 0, m_TraceRect.width, m_TraceRect.height);
  const Columns c = StepColumns(local.width);

  w.PushClip(local);

  const char* szHeaders[] = {"Step", "Source", "Value", "What if"};
  HeaderRow(w, local.width, c, plMakeArrayPtr(szHeaders), 2);

  const plFpsDamageRecord* pRecord = GetSelected();

  if (pRecord == nullptr)
  {
    w.Text(plRectFloat(0, s_fHeadRow, local.width, local.height - s_fHeadRow), m_Records.IsEmpty() ? "The steps of a hit's damage calculation show here." : "Pick a hit in the list.", Dim(), FontSize - 2, plUiTextHAlign::Center);
    w.PopClip();
    Publish(w, "Trace.Steps");
    return;
  }

  // the recorded trace; recomputed from the recorded input if the record has none
  plFpsDamageTrace actual = pRecord->m_Trace;
  if (actual.m_Steps.IsEmpty())
    plFpsDamage::Compute(pRecord->m_Input, &actual);

  const bool bWhatIf = m_WhatIf.IsActive();
  plFpsDamageTrace whatIf;
  if (bWhatIf)
    plFpsDamage::Compute(plFpsDamageWhatIfMath::MakeInput(*pRecord, m_WhatIf), &whatIf);

  const char* szKinds[] = {"Base", "Falloff", "Zone", "Resistance", "Armour", "Health"};
  float y = s_fHeadRow;
  const plUInt32 uiText = FontSize - 1;

  for (const char* szKind : szKinds)
  {
    const plFpsDamageTraceStep* pActual = FindStep(actual, szKind);
    const plFpsDamageTraceStep* pWhatIf = bWhatIf ? FindStep(whatIf, szKind) : nullptr;

    if (pActual == nullptr && pWhatIf == nullptr)
      continue;

    const plFpsDamageTraceStep* pShown = pActual != nullptr ? pActual : pWhatIf;

    // a step the what-if renames shows both: "Falloff at 31.8 m → 10.0 m"
    const plRectFloat stepCell(c.m_fX[0], y, c.m_fWidth[0], s_fStepRow);
    if (pActual != nullptr && pWhatIf != nullptr && pActual->m_sStep != pWhatIf->m_sStep)
    {
      const float fFirst = plMath::Min(stepCell.width, MeasureText(pActual->m_sStep, uiText) + 4.0f);
      w.Text(plRectFloat(stepCell.x, y, fFirst, s_fStepRow), pActual->m_sStep, Foreground(), uiText);

      plStringBuilder sTo("\xE2\x86\x92 ", StepDetail(pWhatIf->m_sStep));
      w.Text(plRectFloat(stepCell.x + fFirst + 2, y, plMath::Max(0.0f, stepCell.width - fFirst - 2), s_fStepRow), sTo, plFpsPanelUi::Gameplay(), uiText);
    }
    else
    {
      w.Text(stepCell, pShown->m_sStep, Foreground(), uiText);
    }

    w.Text(plRectFloat(c.m_fX[1], y, c.m_fWidth[1], s_fStepRow), pShown->m_sSource, Dim(), FontSize - 2);
    w.Text(plRectFloat(c.m_fX[2], y, c.m_fWidth[2], s_fStepRow), pActual != nullptr ? pActual->m_sValue.GetView() : plStringView("-"), Foreground(), uiText, plUiTextHAlign::Right, plUiTextVAlign::Center, true);

    if (bWhatIf)
    {
      const bool bChanged = pActual == nullptr || pWhatIf == nullptr || pActual->m_sValue != pWhatIf->m_sValue || pActual->m_sStep != pWhatIf->m_sStep;
      if (bChanged)
        w.Rect(plRectFloat(c.m_fX[3] - 4, y, local.width - c.m_fX[3] + 4, s_fStepRow), plFpsPanelUi::WithAlpha(plFpsPanelUi::Gameplay(), 31));

      w.Text(plRectFloat(c.m_fX[3], y, c.m_fWidth[3], s_fStepRow), pWhatIf != nullptr ? pWhatIf->m_sValue.GetView() : plStringView("skipped"), bChanged ? plColorGammaUB(255, 255, 255) : Foreground(), uiText, plUiTextHAlign::Right, plUiTextVAlign::Center, true);
    }

    w.Line(plVec2(0, y + s_fStepRow - 0.5f), plVec2(local.width, y + s_fStepRow - 0.5f), Line());
    y += s_fStepRow;
  }

  w.PopClip();
  Publish(w, "Trace.Steps");
}

void plFpsDamageTraceView::PublishVerdict()
{
  using namespace plEditorUi;

  plUiDrawListWriter w;
  const plRectFloat local(0, 0, m_VerdictRect.width, m_VerdictRect.height);

  const plFpsDamageRecord* pRecord = GetSelected();
  if (pRecord == nullptr)
  {
    Publish(w, "Trace.Verdict");
    return;
  }

  // the big number, then what it means; the what-if in the gameplay colour after it
  constexpr plUInt32 uiBig = FontSize + 5;
  constexpr plUInt32 uiSmall = FontSize - 1;
  plStringBuilder s;
  float x = 10.0f;

  auto big = [&](plStringView sText, const plColorGammaUB& color)
  {
    const float fWidth = MeasureCodeText(sText, uiBig) + 2.0f;
    w.Text(plRectFloat(x, 0, fWidth, local.height), sText, color, uiBig, plUiTextHAlign::Left, plUiTextVAlign::Center, true);
    x += fWidth + 10.0f;
  };

  auto small = [&](plStringView sText)
  {
    const float fWidth = plMath::Min(plMath::Max(0.0f, local.width - x - 10.0f), MeasureText(sText, uiSmall) + 4.0f);
    w.Text(plRectFloat(x, 2, fWidth, local.height), sText, Dim(), uiSmall);
    x += fWidth + 14.0f;
  };

  s.SetFormat("{}", plArgF(pRecord->m_Result.m_fHealthDamage, 1));
  big(s, Foreground());

  s.SetFormat("health \xC2\xB7 {} armour \xC2\xB7 {} {} \xE2\x86\x92 {} hp", plArgF(pRecord->m_Result.m_fArmorDamage, 1), pRecord->m_sTarget, (plInt32)plMath::Round(pRecord->m_fHealthBefore), (plInt32)plMath::Round(pRecord->m_fHealthAfter));
  small(s);

  const plFpsDamageWhatIf none;
  const plUInt32 uiHits = plFpsDamageWhatIfMath::HitsToKill(*pRecord, none);

  if (m_WhatIf.IsActive())
  {
    const plFpsDamageResult whatIf = plFpsDamage::Compute(plFpsDamageWhatIfMath::MakeInput(*pRecord, m_WhatIf));
    const float fDelta = whatIf.m_fHealthDamage - pRecord->m_Result.m_fHealthDamage;

    s.SetFormat("{}", plArgF(whatIf.m_fHealthDamage, 1));
    big(s, plFpsPanelUi::Gameplay());

    s.SetFormat("what if ({}{}) \xC2\xB7 from full: {} \xE2\x86\x92 {} hits to kill", fDelta >= 0.0f ? "+" : "", plArgF(fDelta, 1), uiHits, plFpsDamageWhatIfMath::HitsToKill(*pRecord, m_WhatIf));
    small(s);
  }
  else
  {
    s.SetFormat("from full health and armour: {} identical hits to kill", uiHits);
    small(s);
  }

  Publish(w, "Trace.Verdict");
}

void plFpsDamageTraceView::PublishWhatIfLabels()
{
  using namespace plEditorUi;

  plUiDrawListWriter w;
  const plRectFloat local(0, 0, m_WhatIfRect.width, m_WhatIfRect.height);
  const plVec2 vOrigin(m_WhatIfRect.x, m_WhatIfRect.y);

  const plFpsDamageRecord* pRecord = GetSelected();
  if (pRecord == nullptr)
  {
    w.Text(local, "What if: pick a hit to change its distance, armour, damage type or zone.", Dim(), FontSize - 2, plUiTextHAlign::Center);
    Publish(w, "Trace.WhatIf");
    return;
  }

  // "Distance ........ 31.8 m": the label left, the value right in the code face
  auto labelRow = [&](const plRectFloat& cell, plStringView sLabel, plStringView sValue)
  {
    const plRectFloat r(cell.x - vOrigin.x, cell.y - vOrigin.y, cell.width, 16);
    w.Text(r, sLabel, Muted(), FontSize - 2);
    if (!sValue.IsEmpty())
      w.Text(r, sValue, Foreground(), FontSize - 2, plUiTextHAlign::Right, plUiTextVAlign::Center, true);
  };

  plStringBuilder s;
  s.SetFormat("{} m", plArgF(m_WhatIf.m_bDistance ? m_WhatIf.m_fDistance : pRecord->m_Input.m_fDistance, 1));
  labelRow(m_DistanceLabel, "Distance", s);

  s.SetFormat("{}", (plInt32)plMath::Round(m_WhatIf.m_bArmor ? m_WhatIf.m_fArmor : pRecord->m_Input.m_fArmor));
  labelRow(m_ArmorLabel, "Armour", s);

  // the dropdowns' labels sit in the next cells of the grid
  const float fCellStep = m_ArmorLabel.x - m_DistanceLabel.x;
  const bool bOneRow = m_ArmorLabel.y == m_DistanceLabel.y;
  const plUInt32 uiColumns = bOneRow && fCellStep > 0.0f ? plMath::Max(1u, (plUInt32)plMath::Round((m_WhatIfRect.width - 20.0f + 12.0f) / fCellStep)) : 1u;

  auto cellAt = [&](plUInt32 uiIndex)
  {
    const plUInt32 col = uiIndex % uiColumns;
    const plUInt32 row = uiIndex / uiColumns;
    return plRectFloat(m_DistanceLabel.x + col * fCellStep, m_DistanceLabel.y + row * (m_DistanceLabel.height + 6.0f), m_DistanceLabel.width, 16);
  };

  labelRow(cellAt(2), "DamageType", {});
  labelRow(cellAt(3), "Zone", {});

  Publish(w, "Trace.WhatIf");
}
