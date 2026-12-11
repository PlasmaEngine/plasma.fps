#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <Core/Utils/Blackboard.h>
#include <EditorFramework/Document/GameObjectDocument.h>
#include <EditorFramework/EngineShell/DocumentFrame.h>
#include <EditorFramework/EngineShell/EngineShell.h>
#include <EditorPluginFps/WavesEditor/FpsEngineUiPanel.h>
#include <EditorUi/Runtime.h>
#include <Foundation/Utilities/ConversionUtils.h>
#include <GameUiPlugin/Components/UiCanvasComponent.h>
#include <GameUiPlugin/Components/UiMessages.h>

namespace FpsEngineUiPanelDetail
{
  plString Entry(plStringView sName, plStringView sSuffix)
  {
    plStringBuilder entry(sName, sSuffix);
    return entry;
  }
} // namespace FpsEngineUiPanelDetail

//////////////////////////////////////////////////////////////////////////
// plFpsPanelUi

namespace plFpsPanelUi
{
  plColorGammaUB Accent()
  {
    return plColorGammaUB(0x6e, 0xa8, 0xfe);
  }

  plColorGammaUB Gameplay()
  {
    return plColorGammaUB(0xE1, 0xAF, 0x82);
  }

  plColorGammaUB Physics()
  {
    return plColorGammaUB(0xD7, 0x82, 0x78);
  }

  plColorGammaUB Ai()
  {
    return plColorGammaUB(0xCD, 0x8C, 0x96);
  }

  plColorGammaUB Hold()
  {
    return plColorGammaUB(0xe6, 0xc2, 0x7a);
  }

  plColorGammaUB Good()
  {
    return plColorGammaUB(0x9a, 0xd0, 0x8a);
  }

  plColorGammaUB Bad()
  {
    return plColorGammaUB(0xef, 0x8a, 0x78);
  }

  plColorGammaUB WithAlpha(const plColorGammaUB& color, plUInt8 uiAlpha)
  {
    return plColorGammaUB(color.r, color.g, color.b, uiAlpha);
  }

  plColorGammaUB Mix(const plColorGammaUB& a, const plColorGammaUB& b, float t)
  {
    auto lerp = [t](plUInt8 x, plUInt8 y)
    { return static_cast<plUInt8>(plMath::Clamp(x + (y - x) * t, 0.0f, 255.0f)); };

    return plColorGammaUB(lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), lerp(a.a, b.a));
  }

  plString FormatNumber(double fValue, plUInt32 uiDecimals)
  {
    plStringBuilder sText;
    sText.SetFormat("{}", plArgF(fValue, uiDecimals));

    if (sText.FindSubString(".") != nullptr)
    {
      while (sText.EndsWith("0"))
        sText.Shrink(0, 1);

      if (sText.EndsWith("."))
        sText.Shrink(0, 1);
    }

    return sText;
  }

  bool ParseNumber(plStringView sText, double& out_fValue)
  {
    plStringBuilder sTrimmed(sText);
    sTrimmed.Trim(" \t");
    return !sTrimmed.IsEmpty() && plConversionUtils::StringToFloat(sTrimmed, out_fValue).Succeeded();
  }

  void Section(plUiElement* pParent, const plRectFloat& rect, plStringView sTitle, const plColorGammaUB& color)
  {
    using namespace plEditorUi;

    plUiPanel* pHeader = Panel(pParent);
    SetRect(pHeader, rect);
    pHeader->m_Color = Plate();

    plUiPanel* pEdge = Panel(pHeader);
    pEdge->m_vAnchorMax.x = 0;
    pEdge->m_vOffsets = plVec4(0, 0, 3, 0);
    pEdge->m_Color = color;

    plStringBuilder sUpper(sTitle);
    sUpper.ToUpper();
    TextAt(pHeader, sUpper, plRectFloat(10, 0, rect.width - 14, rect.height), Muted(), MinFontSize + 1);
  }

  plGameObjectDocument* GetActiveSceneDocument()
  {
    plEditorUiEngineShell* pShell = plEditorUiEngineShell::GetSingleton();
    if (pShell == nullptr || pShell->GetActiveFrame() == nullptr)
      return nullptr;

    return plDynamicCast<plGameObjectDocument*>(pShell->GetActiveFrame()->GetDocument());
  }
} // namespace plFpsPanelUi

//////////////////////////////////////////////////////////////////////////
// plFpsEngineUiPanel

plFpsEngineUiPanel::plFpsEngineUiPanel(const char* szName)
  : plEditorUiContent(szName)
  , m_pAlive(std::make_shared<bool>(true))
{
  if (IsReady())
    m_PointerSubscription = GetSurface()->m_PointerEvents.AddEventHandler(plMakeDelegate(&plFpsEngineUiPanel::OnPointer, this));
}

plFpsEngineUiPanel::~plFpsEngineUiPanel()
{
  if (IsReady())
    GetSurface()->m_PointerEvents.RemoveEventHandler(m_PointerSubscription);
}

void plFpsEngineUiPanel::Invalidate()
{
  m_bRebuild = true;
  RequestRedraw();
}

void plFpsEngineUiPanel::OnUiUpdate()
{
  if (!IsReady())
    return;

  if ((m_bRebuild || GetSurface()->GetLogicalSize() != m_vBuiltSize) && !IsPointerHeld())
    Rebuild();

  PollFocus();
  PollSliders();
  OnViewUpdate();
}

void plFpsEngineUiPanel::Rebuild()
{
  using namespace plEditorUi;

  m_bRebuild = false;
  m_vBuiltSize = GetSurface()->GetLogicalSize();

  // a field being edited keeps its text and focus
  m_sKeepFocus = GetSurface()->GetCanvas().GetFocusedElementName();
  m_Controls.Clear();

  plUiPanel* pRoot = Panel();
  pRoot->m_Color = Surface();

  BuildContent(pRoot, plVec2(plMath::Max(m_vBuiltSize.x, 160.0f), plMath::Max(m_vBuiltSize.y, 100.0f)));

  SetDocument(Finish(pRoot));

  if (!m_sKeepFocus.IsEmpty() && m_Controls.Contains(m_sKeepFocus))
    GetSurface()->GetCanvas().FocusElement(m_sKeepFocus, GetSurface()->GetLogicalSize());

  m_sKeepFocus.Clear();
}

plFpsEngineUiPanel::Control& plFpsEngineUiPanel::Register(plStringView sName, Kind kind, const plRectFloat& rect, plStringView sTooltip, bool bEnabled)
{
  Control& control = m_Controls[sName];
  control = Control();
  control.m_Kind = kind;
  control.m_Rect = rect;
  control.m_bEnabled = bEnabled;

  plEditorUi::SetToolTip(GetBoard(), sName, sTooltip);
  return control;
}

plUiText* plFpsEngineUiPanel::AddLabel(plUiElement* pParent, const plRectFloat& rect, plStringView sText, const plColorGammaUB& color, plUInt32 uiFontSize, bool bCode)
{
  return plEditorUi::TextAt(pParent, sText, rect, color, uiFontSize, bCode);
}

plUiButton* plFpsEngineUiPanel::AddButton(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, plStringView sTooltip, Action onClick, bool bEnabled, bool bPrimary)
{
  Control& control = Register(sName, Kind::Button, rect, sTooltip, bEnabled);
  control.m_OnClick = std::move(onClick);

  return plEditorUi::PushButton(pParent, GetBoard(), rect, sLabel, sName, bEnabled, bPrimary ? plEditorUi::ButtonStyle::Primary : plEditorUi::ButtonStyle::Normal);
}

plUiButton* plFpsEngineUiPanel::AddIconButton(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plEditorUi::Icon icon, plStringView sTooltip, Action onClick, bool bEnabled)
{
  Control& control = Register(sName, Kind::Button, rect, sTooltip, bEnabled);
  control.m_OnClick = std::move(onClick);

  return plEditorUi::IconPushButton(pParent, GetBoard(), rect, plEditorUi::IconPath(icon), sName, bEnabled);
}

plUiButton* plFpsEngineUiPanel::AddCheck(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, bool bChecked, plStringView sTooltip, Action onToggle)
{
  Control& control = Register(sName, Kind::Button, rect, sTooltip, true);
  control.m_OnClick = std::move(onToggle);

  return plEditorUi::CheckButton(pParent, GetBoard(), rect, sLabel, sName, bChecked);
}

plUiButton* plFpsEngineUiPanel::AddDropdown(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sText, plStringView sTooltip, Action onClick, plStringView sLead)
{
  Control& control = Register(sName, Kind::Button, rect, sTooltip, true);
  control.m_OnClick = std::move(onClick);

  return plEditorUi::Dropdown(pParent, GetBoard(), rect, sText, sName, true, sLead);
}

plUiTextInput* plFpsEngineUiPanel::AddNumberField(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sText, plStringView sUnit, plStringView sTooltip, TextAction onCommit)
{
  using namespace FpsEngineUiPanelDetail;

  Control& control = Register(sName, Kind::Field, rect, sTooltip, true);
  control.m_sBinding = Entry(sName, ".Text");
  control.m_sCommitted = sText;
  control.m_OnCommit = std::move(onCommit);

  // the field being typed in keeps what was typed
  if (sName != m_sKeepFocus)
    GetBoard().SetEntryValue(control.m_sBinding, plString(sText));

  return plEditorUi::NumberField(pParent, rect, sName, control.m_sBinding, Entry(sName, ".Submit"), {}, sUnit);
}

plUiSlider* plFpsEngineUiPanel::AddSlider(plUiElement* pParent, const plRectFloat& rect, plStringView sName, float fMin, float fMax, float fValue, plStringView sTooltip, ValueAction onValue)
{
  using namespace plEditorUi;

  Control& control = Register(sName, Kind::Slider, rect, sTooltip, true);
  control.m_sBinding = FpsEngineUiPanelDetail::Entry(sName, ".Value");
  control.m_fValue = fValue;
  control.m_OnValue = std::move(onValue);
  GetBoard().SetEntryValue(control.m_sBinding, fValue);

  plUiSlider* pSlider = PL_DEFAULT_NEW(plUiSlider);
  pParent->m_Children.PushBack(pSlider);
  pSlider->m_sName = sName;
  SetRect(pSlider, plRectFloat(rect.x, rect.y + rect.height * 0.5f - 4.0f, rect.width, 8.0f));
  pSlider->m_fMin = fMin;
  pSlider->m_fMax = plMath::Max(fMax, fMin + 0.001f);
  pSlider->m_sValueBinding = control.m_sBinding;
  pSlider->m_Color = Raised();
  pSlider->m_FillColor = plFpsPanelUi::Mix(Raised(), plFpsPanelUi::Accent(), 0.5f);
  pSlider->m_HandleColor = Foreground();
  pSlider->m_vCornerRadius = plVec4(4);
  return pSlider;
}

void plFpsEngineUiPanel::SetSliderValue(plStringView sName, float fValue)
{
  auto it = m_Controls.Find(sName);
  if (!it.IsValid() || it.Value().m_Kind != Kind::Slider)
    return;

  it.Value().m_fValue = fValue;
  GetBoard().SetEntryValue(it.Value().m_sBinding, fValue);
}

plUiDrawList* plFpsEngineUiPanel::AddDrawList(plUiElement* pParent, const plRectFloat& rect, plStringView sName)
{
  plUiDrawList* pList = plEditorUi::DrawList(pParent, sName, sName);
  plEditorUi::SetRect(pList, rect);
  return pList;
}

void plFpsEngineUiPanel::Publish(const plUiDrawListWriter& writer, plStringView sName)
{
  plHashedString sEntry;
  sEntry.Assign(sName);
  plUiPublishDrawList(GetBoard(), sEntry, writer);
  RequestRedraw();
}

plRectFloat plFpsEngineUiPanel::GetControlRect(plStringView sName) const
{
  auto it = m_Controls.Find(sName);
  return it.IsValid() ? it.Value().m_Rect : plRectFloat(0, 0, 0, 0);
}

void plFpsEngineUiPanel::OnUiEvent(const plMsgUiEvent& event)
{
  const plStringView sId = event.m_sIdentifier.GetView();

  // number fields commit on Enter
  if (sId.EndsWith(".Submit"))
  {
    const plString sName(plStringView(sId.GetStartPointer(), sId.GetEndPointer() - 7));
    if (m_Controls.Contains(sName))
      CommitField(sName);
    return;
  }

  auto it = m_Controls.Find(sId);
  if (!it.IsValid() || !it.Value().m_bEnabled || !it.Value().m_OnClick)
    return;

  // the action may rebuild the document and with it the control
  Action action = it.Value().m_OnClick;
  action();
}

void plFpsEngineUiPanel::OnFocusLost()
{
  m_bPointerHeld = false;

  // another panel or window took the keys: the field being typed in commits
  const plString sLeft = m_sFocusedField;
  m_sFocusedField.Clear();

  if (!sLeft.IsEmpty())
    CommitField(sLeft);
}

void plFpsEngineUiPanel::CommitField(const plString& sName)
{
  auto it = m_Controls.Find(sName);
  if (!it.IsValid() || it.Value().m_Kind != Kind::Field)
    return;

  Control& control = it.Value();
  const plString sText = GetBoard().GetEntryValue(plTempHashedString(control.m_sBinding), plString()).ConvertTo<plString>();
  if (sText == control.m_sCommitted)
    return;

  control.m_sCommitted = sText;

  if (control.m_OnCommit)
  {
    TextAction action = control.m_OnCommit;
    action(sText);
  }
}

void plFpsEngineUiPanel::PollFocus()
{
  // a field commits when focus leaves it, as on Enter
  const plString sFocused(GetSurface()->GetCanvas().GetFocusedElementName());
  if (sFocused == m_sFocusedField)
    return;

  const plString sLeft = m_sFocusedField;
  m_sFocusedField = sFocused;

  if (!sLeft.IsEmpty())
    CommitField(sLeft);
}

void plFpsEngineUiPanel::PollSliders()
{
  // sliders write their entry while they are dragged
  for (auto it = m_Controls.GetIterator(); it.IsValid(); ++it)
  {
    Control& control = it.Value();
    if (control.m_Kind != Kind::Slider)
      continue;

    const float fValue = GetBoard().GetEntryValue(plTempHashedString(control.m_sBinding), control.m_fValue).ConvertTo<float>();
    if (plMath::IsEqual(fValue, control.m_fValue, 0.00001f))
      continue;

    control.m_fValue = fValue;

    if (control.m_OnValue)
    {
      ValueAction action = control.m_OnValue;
      action(fValue);
    }
  }
}

bool plFpsEngineUiPanel::IsPointerHeld() const
{
  // a release the surface never saw (the button let go over another window) must not freeze the panel
  const plTime now = plTime::Now();
  if (m_bPointerHeld)
    return (now - m_PointerPressTime).GetSeconds() < 2.0;

  // the canvas completes the click in its next update, which runs after this panel's
  return (now - m_PointerReleaseTime).GetSeconds() < 0.15;
}

void plFpsEngineUiPanel::OnPointer(const plEditorUiPointerEvent& e)
{
  using Type = plEditorUiPointerEvent::Type;

  if (e.m_Type == Type::Press)
  {
    m_bPointerHeld = true;
    m_PointerPressTime = plTime::Now();
  }
  else if (e.m_Type == Type::Release || e.m_Type == Type::Drop || e.m_Type == Type::DragCancel)
  {
    m_bPointerHeld = false;
    m_PointerReleaseTime = plTime::Now();
  }

  OnViewPointer(e);
}

void plFpsEngineUiPanel::ShowMenu(const plRectFloat& anchor, const plEditorUiMenu& menu, PickAction onPick)
{
  m_MenuPick = std::move(onPick);
  plEditorUiMenuView::Show(*GetSurface(), plVec2(anchor.x, anchor.y + anchor.height + 2.0f), menu, plMakeDelegate(&plFpsEngineUiPanel::OnMenuPick, this));
}

void plFpsEngineUiPanel::OnMenuPick(plUInt32 uiId)
{
  if (!m_MenuPick)
    return;

  PickAction action = std::move(m_MenuPick);
  m_MenuPick = PickAction();
  action(uiId);
}

void plFpsEngineUiPanel::Defer(Action action)
{
  std::weak_ptr<bool> alive = m_pAlive;
  plEditorUiRuntime::RunAfterFrame([alive, action = std::move(action)]()
    {
      if (!alive.expired())
        action(); });
}
