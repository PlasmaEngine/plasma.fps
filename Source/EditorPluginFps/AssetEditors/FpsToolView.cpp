#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorFramework/Assets/AssetCurator.h>
#include <EditorPluginFps/AssetEditors/FpsToolView.h>
#include <Foundation/IO/OSFile.h>
#include <Foundation/Serialization/AbstractObjectGraph.h>
#include <Foundation/Serialization/RttiConverter.h>
#include <Foundation/Utilities/ConversionUtils.h>
#include <ToolsFoundation/Document/Document.h>
#include <ToolsFoundation/Object/DocumentObjectManager.h>
#include <ToolsFoundation/Object/ObjectAccessorBase.h>
#include <ToolsFoundation/Serialization/DocumentObjectConverter.h>

namespace
{
  plString Entry(plStringView sName, plStringView sSuffix)
  {
    plStringBuilder entry(sName, sSuffix);
    return entry;
  }

  /// Prefab references create resource handles when they are set; the tools never need them.
  bool IsPrefabProperty(plStringView sProperty)
  {
    return sProperty.EndsWith("Prefab");
  }

  bool SkipPrefabs(const plDocumentObject* pObject, const plAbstractProperty* pProp)
  {
    PL_IGNORE_UNUSED(pObject);
    return !IsPrefabProperty(pProp->GetPropertyName());
  }

  void RemovePrefabProperties(plAbstractObjectGraph& ref_graph)
  {
    for (auto it = ref_graph.GetAllNodes().GetIterator(); it.IsValid(); ++it)
    {
      plAbstractObjectNode* pNode = it.Value();

      plHybridArray<plString, 8> prefabs;
      for (const auto& prop : pNode->GetProperties())
      {
        if (IsPrefabProperty(prop.m_sPropertyName))
          prefabs.PushBack(prop.m_sPropertyName);
      }

      for (const plString& sName : prefabs)
        pNode->RemoveProperty(sName);
    }
  }
} // namespace

//////////////////////////////////////////////////////////////////////////
// plFpsToolUi

namespace plFpsToolUi
{
  void PutText(plUiDrawListWriter& ref_writer, float x, float y, plStringView sText, const plColorGammaUB& color, plUInt32 uiSize, plUiTextHAlign::Enum align, bool bMonospace)
  {
    // a rect wide enough for any line, placed by the alignment
    const float fWidth = 900.0f;
    float fLeft = x;
    if (align == plUiTextHAlign::Center)
      fLeft = x - fWidth * 0.5f;
    else if (align == plUiTextHAlign::Right)
      fLeft = x - fWidth;

    ref_writer.Text(plRectFloat(fLeft, y - 9.0f, fWidth, 18.0f), sText, color, uiSize, align, plUiTextVAlign::Center, bMonospace);
  }

  plColorGammaUB StageColor()
  {
    return Mix(plEditorUi::Background(), plEditorUi::Surface(), 0.4f);
  }

  plColorGammaUB GridColor()
  {
    return Mix(StageColor(), plEditorUi::Raised(), 0.6f);
  }

  plColorGammaUB OnCategoryColor()
  {
    return plColorGammaUB(0x11, 0x11, 0x11);
  }

  plColorGammaUB GameplayColor()
  {
    return plColorGammaUB(0xE1, 0xAF, 0x82);
  }

  plColorGammaUB PhysicsColor()
  {
    return plColorGammaUB(0xD7, 0x82, 0x78);
  }

  plColorGammaUB AnimationColor()
  {
    return plColorGammaUB(0x64, 0xBE, 0xB9);
  }

  plColorGammaUB GoodColor()
  {
    return plColorGammaUB(0x9A, 0xD0, 0x8A);
  }

  plColorGammaUB BadColor()
  {
    return plColorGammaUB(0xEF, 0x8A, 0x78);
  }

  plColorGammaUB HoldColor()
  {
    return plColorGammaUB(0xE6, 0xC2, 0x7A);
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

  plString Format(double fValue, plUInt32 uiDecimals)
  {
    plStringBuilder sText;
    sText.SetFormat("{}", plArgF(fValue, uiDecimals));
    return sText;
  }

  bool ParseNumber(plStringView sText, double& out_fValue)
  {
    plStringBuilder sTrimmed(sText);
    sTrimmed.Trim(" \t");
    return !sTrimmed.IsEmpty() && plConversionUtils::StringToFloat(sTrimmed, out_fValue).Succeeded();
  }

  void Place(plUiElement* pElement, const plRectFloat& rect)
  {
    pElement->m_vAnchorMin = pElement->m_vAnchorMax = plVec2::MakeZero();
    pElement->m_vOffsets = plVec4(rect.x, rect.y, rect.width, rect.height);
  }

  float TextWidth(plStringView sText, plUInt32 uiFontSize)
  {
    return plMath::Ceil(plEditorUi::MeasureText(sText, uiFontSize)) + 2.0f;
  }

  float CodeWidth(plStringView sText, plUInt32 uiFontSize)
  {
    return plMath::Ceil(plEditorUi::MeasureCodeText(sText, uiFontSize)) + 2.0f;
  }

  void SectionHeader(plUiElement* pParent, const plRectFloat& rect, plStringView sTitle)
  {
    using namespace plEditorUi;

    auto* pStrip = Panel(pParent);
    Place(pStrip, rect);
    pStrip->m_Color = Plate();

    auto* pLine = Panel(pStrip);
    Place(pLine, plRectFloat(0.0f, rect.height - 1.0f, rect.width, 1.0f));
    pLine->m_Color = Line();

    plStringBuilder sUpper(sTitle);
    sUpper.ToUpper();

    plUiText* pText = Text(pStrip, sUpper);
    Place(pText, plRectFloat(s_fPad, 0.0f, plMath::Max(rect.width - 2.0f * s_fPad, 10.0f), rect.height - 1.0f));
    pText->m_Color = Muted();
    pText->m_uiFontSize = s_uiTiny;
    pText->m_hFont = GetStrongFont();
  }

  void BarStrip(plUiElement* pParent, const plRectFloat& rect)
  {
    using namespace plEditorUi;

    auto* pStrip = Panel(pParent);
    Place(pStrip, rect);
    pStrip->m_Color = Surface();

    auto* pLine = Panel(pStrip);
    Place(pLine, plRectFloat(0.0f, 0.0f, rect.width, 1.0f));
    pLine->m_Color = Line();
  }
} // namespace plFpsToolUi

//////////////////////////////////////////////////////////////////////////
// plFpsFlowLayout

plFpsFlowLayout::plFpsFlowLayout(float fLeft, float fTop, float fRight, float fLineHeight, float fGap)
  : m_fLeft(fLeft)
  , m_fRight(fRight)
  , m_fX(fLeft)
  , m_fY(fTop)
  , m_fLineHeight(fLineHeight)
  , m_fGap(fGap)
{
}

plRectFloat plFpsFlowLayout::Take(float fWidth, float fHeight)
{
  if (!m_bLineEmpty && m_fX + fWidth > m_fRight)
    NewLine();

  const plRectFloat rect(m_fX, m_fY + (m_fLineHeight - fHeight) * 0.5f, fWidth, fHeight);
  m_fX += fWidth + m_fGap;
  m_bLineEmpty = false;
  return rect;
}

void plFpsFlowLayout::NewLine()
{
  if (m_bLineEmpty)
    return;

  m_fY += m_fLineHeight + m_fGap;
  m_fX = m_fLeft;
  m_bLineEmpty = true;
}

//////////////////////////////////////////////////////////////////////////
// plFpsToolView: reading reflected objects

bool plFpsToolView::ReadDocumentObject(const plDocumentObject* pObject, const plRTTI* pType, void* pNative)
{
  if (pObject == nullptr || pObject->GetType() != pType)
    return false;

  plAbstractObjectGraph graph;
  plDocumentObjectConverterWriter writer(&graph, pObject->GetDocumentObjectManager(), plMakeDelegate(&SkipPrefabs));
  plAbstractObjectNode* pNode = writer.AddObjectToGraph(pObject);

  plRttiConverterContext context;
  plRttiConverterReader reader(&graph, &context);
  reader.ApplyPropertiesToObject(pNode, pType, pNative);
  return true;
}

bool plFpsToolView::ReadAssetFile(plStringView sAbsolutePath, const plRTTI* pType, void* pNative)
{
  plUniquePtr<plAbstractObjectGraph> pHeader;
  plUniquePtr<plAbstractObjectGraph> pObjects;
  plUniquePtr<plAbstractObjectGraph> pTypes;

  if (plDocument::ReadDocument(sAbsolutePath, pHeader, pObjects, pTypes).Failed())
    return false;

  RemovePrefabProperties(*pObjects);

  for (auto it = pObjects->GetAllNodes().GetIterator(); it.IsValid(); ++it)
  {
    if (it.Value()->GetType() != pType->GetTypeName())
      continue;

    plRttiConverterContext context;
    plRttiConverterReader reader(pObjects.Borrow(), &context);
    reader.ApplyPropertiesToObject(it.Value(), pType, pNative);
    return true;
  }

  return false;
}

bool plFpsToolView::ReadAsset(plStringView sAssetGuidOrPath, const plRTTI* pType, void* pNative)
{
  if (sAssetGuidOrPath.IsEmpty())
    return false;

  plUuid assetGuid;
  plStringBuilder sAbsolutePath;
  {
    auto pAsset = plAssetCurator::GetSingleton()->FindSubAsset(sAssetGuidOrPath);
    if (!pAsset.isValid())
      return false;

    assetGuid = pAsset->m_Data.m_Guid;
    sAbsolutePath = pAsset->m_pAssetInfo->m_Path.GetAbsolutePath();
  }

  // an open document may have changes that are not saved yet
  if (const plDocument* pOpen = plDocumentManager::GetDocumentByGuid(assetGuid))
  {
    if (ReadDocumentObject(FindDataObject(pOpen), pType, pNative))
      return true;
  }

  return ReadAssetFile(sAbsolutePath, pType, pNative);
}

const plDocumentObject* plFpsToolView::FindDataObject(const plDocument* pDocument)
{
  if (pDocument == nullptr)
    return nullptr;

  const auto& children = pDocument->GetObjectManager()->GetRootObject()->GetChildren();
  if (children.IsEmpty())
    return nullptr;

  if (pDocument->GetDocumentTypeName() != "CustomData")
    return children[0];

  // a Custom Data asset's properties object points to the data object with its Type property
  const plDocumentObject* pProperties = children[0];
  const plVariant type = pProperties->GetTypeAccessor().GetValue("Type");
  if (!type.IsA<plUuid>())
    return nullptr;

  return pProperties->GetChild(type.Get<plUuid>());
}

//////////////////////////////////////////////////////////////////////////
// plFpsToolView: life time and updates

plFpsToolView::plFpsToolView(const char* szSurfaceName, plDocument* pDocument)
  : plEditorUiContent(szSurfaceName)
  , m_pDocument(pDocument)
  , m_pAlive(std::make_shared<bool>(true))
{
  if (!IsReady())
    return;

  m_PointerSubscription = GetSurface()->m_PointerEvents.AddEventHandler(plMakeDelegate(&plFpsToolView::OnPointer, this));

  if (m_pDocument != nullptr)
  {
    m_PropertySubscription = m_pDocument->GetObjectManager()->m_PropertyEvents.AddEventHandler(plMakeDelegate(&plFpsToolView::OnPropertyEvent, this));
    m_StructureSubscription = m_pDocument->GetObjectManager()->m_StructureEvents.AddEventHandler(plMakeDelegate(&plFpsToolView::OnStructureEvent, this));
  }
}

plFpsToolView::~plFpsToolView()
{
  if (!IsReady())
    return;

  if (m_bDragging)
    EndDataDrag();

  if (m_pDocument != nullptr)
  {
    m_pDocument->GetObjectManager()->m_PropertyEvents.RemoveEventHandler(m_PropertySubscription);
    m_pDocument->GetObjectManager()->m_StructureEvents.RemoveEventHandler(m_StructureSubscription);
    m_pDocument = nullptr;
  }

  GetSurface()->m_PointerEvents.RemoveEventHandler(m_PointerSubscription);
}

void plFpsToolView::Invalidate()
{
  m_bRebuild = true;
  RequestRedraw();
}

void plFpsToolView::RequestRefresh()
{
  m_bRefresh = true;
  RequestRedraw();
}

void plFpsToolView::OnUiUpdate()
{
  if (!IsReady())
    return;

  if (m_bDataDirty)
  {
    m_bDataDirty = false;
    OnDataChanged();
    m_bRefresh = true;
  }

  if ((m_bRebuild || GetSurface()->GetLogicalSize() != m_vBuiltSize) && !IsPointerHeld())
    Rebuild();

  if (m_bRefresh)
  {
    m_bRefresh = false;
    Refresh();
  }

  PollFocus();
  PollSliders();
  OnViewUpdate();
}

void plFpsToolView::Rebuild()
{
  m_bRebuild = false;
  m_bRefresh = true;
  m_vBuiltSize = GetSurface()->GetLogicalSize();

  // a field being edited keeps its text and focus
  m_sKeepFocus = GetSurface()->GetCanvas().GetFocusedElementName();
  m_Controls.Clear();

  plUiPanel* pRoot = plEditorUi::Panel();
  pRoot->m_Color = plEditorUi::Surface();

  BuildContent(pRoot, plVec2(plMath::Max(m_vBuiltSize.x, 160.0f), plMath::Max(m_vBuiltSize.y, 120.0f)));

  SetDocument(plEditorUi::Finish(pRoot));

  if (!m_sKeepFocus.IsEmpty() && m_Controls.Contains(m_sKeepFocus))
    GetSurface()->GetCanvas().FocusElement(m_sKeepFocus, GetSurface()->GetLogicalSize());

  m_sKeepFocus.Clear();
}

//////////////////////////////////////////////////////////////////////////
// plFpsToolView: the document

void plFpsToolView::OnPropertyEvent(const plDocumentObjectPropertyEvent& e)
{
  PL_IGNORE_UNUSED(e);
  m_bDataDirty = true;
  RequestRedraw();
}

void plFpsToolView::OnStructureEvent(const plDocumentObjectStructureEvent& e)
{
  // a new fire mode, or an array entry added or removed
  PL_IGNORE_UNUSED(e);
  m_bDataDirty = true;
  m_bRebuild = true;
  RequestRedraw();
}

const plDocumentObject* plFpsToolView::GetDataObject() const
{
  return FindDataObject(m_pDocument);
}

plString plFpsToolView::GetDocumentName() const
{
  if (m_pDocument == nullptr)
    return plString();

  return plPathUtils::GetFileName(m_pDocument->GetDocumentPath());
}

plObjectAccessorBase* plFpsToolView::GetAccessor() const
{
  return m_pDocument != nullptr && !m_pDocument->IsReadOnly() ? m_pDocument->GetObjectAccessor() : nullptr;
}

void plFpsToolView::SetDataProperty(plStringView sProperty, const plVariant& value, plStringView sUndoText)
{
  plObjectAccessorBase* pAccessor = GetAccessor();
  const plDocumentObject* pObject = GetDataObject();
  if (pAccessor == nullptr || pObject == nullptr)
    return;

  pAccessor->StartTransaction(sUndoText);
  if (pAccessor->SetValueByName(pObject, sProperty, value).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsToolView::SetDataArrayValue(plStringView sProperty, plUInt32 uiIndex, const plVariant& value, plStringView sUndoText)
{
  plObjectAccessorBase* pAccessor = GetAccessor();
  const plDocumentObject* pObject = GetDataObject();
  if (pAccessor == nullptr || pObject == nullptr)
    return;

  pAccessor->StartTransaction(sUndoText);
  if (pAccessor->SetValueByName(pObject, sProperty, value, static_cast<plInt32>(uiIndex)).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsToolView::InsertDataArrayValue(plStringView sProperty, plUInt32 uiIndex, const plVariant& value, plStringView sUndoText)
{
  plObjectAccessorBase* pAccessor = GetAccessor();
  const plDocumentObject* pObject = GetDataObject();
  if (pAccessor == nullptr || pObject == nullptr)
    return;

  pAccessor->StartTransaction(sUndoText);
  if (pAccessor->InsertValueByName(pObject, sProperty, value, static_cast<plInt32>(uiIndex)).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsToolView::RemoveDataArrayValue(plStringView sProperty, plUInt32 uiIndex, plStringView sUndoText)
{
  plObjectAccessorBase* pAccessor = GetAccessor();
  const plDocumentObject* pObject = GetDataObject();
  if (pAccessor == nullptr || pObject == nullptr)
    return;

  pAccessor->StartTransaction(sUndoText);
  if (pAccessor->RemoveValueByName(pObject, sProperty, static_cast<plInt32>(uiIndex)).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsToolView::BeginDataDrag(plStringView sUndoText)
{
  plObjectAccessorBase* pAccessor = GetAccessor();
  if (pAccessor == nullptr || m_bDragging)
    return;

  pAccessor->BeginTemporaryCommands(sUndoText);
  m_bDragging = true;
  m_bDragChanged = false;
}

void plFpsToolView::DragSetProperty(plStringView sProperty, const plVariant& value)
{
  plObjectAccessorBase* pAccessor = GetAccessor();
  const plDocumentObject* pObject = GetDataObject();
  if (!m_bDragging || pAccessor == nullptr || pObject == nullptr)
    return;

  pAccessor->StartTransaction("Drag");
  if (pAccessor->SetValueByName(pObject, sProperty, value).Failed())
  {
    pAccessor->CancelTransaction();
  }
  else
  {
    pAccessor->FinishTransaction();
    m_bDragChanged = true;
  }
}

void plFpsToolView::DragSetArrayValue(plStringView sProperty, plUInt32 uiIndex, const plVariant& value)
{
  plObjectAccessorBase* pAccessor = GetAccessor();
  const plDocumentObject* pObject = GetDataObject();
  if (!m_bDragging || pAccessor == nullptr || pObject == nullptr)
    return;

  pAccessor->StartTransaction("Drag");
  if (pAccessor->SetValueByName(pObject, sProperty, value, static_cast<plInt32>(uiIndex)).Failed())
  {
    pAccessor->CancelTransaction();
  }
  else
  {
    pAccessor->FinishTransaction();
    m_bDragChanged = true;
  }
}

void plFpsToolView::EndDataDrag()
{
  if (!m_bDragging)
    return;

  m_bDragging = false;

  plObjectAccessorBase* pAccessor = GetAccessor();
  if (pAccessor == nullptr)
    return;

  // a press without a move changes nothing and must not add an undo step
  if (m_bDragChanged)
    pAccessor->FinishTemporaryCommands();
  else
    pAccessor->CancelTemporaryCommands();
}

//////////////////////////////////////////////////////////////////////////
// plFpsToolView: controls

plFpsToolView::Control& plFpsToolView::Register(plStringView sName, Kind kind, const plRectFloat& rect, plStringView sTooltip, bool bEnabled)
{
  Control& control = m_Controls[sName];
  control = Control();
  control.m_Kind = kind;
  control.m_Rect = rect;
  control.m_bEnabled = bEnabled;

  plEditorUi::SetToolTip(GetBoard(), sName, sTooltip);
  GetBoard().SetEntryValue(Entry(sName, ".Off"), !bEnabled);
  return control;
}

plUiText* plFpsToolView::AddLabel(plUiElement* pParent, const plRectFloat& rect, plStringView sText, const plColorGammaUB& color, plUInt32 uiFontSize, bool bCode)
{
  plUiText* pText = plEditorUi::Text(pParent, sText);
  plFpsToolUi::Place(pText, rect);
  pText->m_Color = color;
  pText->m_uiFontSize = uiFontSize;

  if (bCode)
    pText->m_hFont = plEditorUi::GetCodeFont();

  return pText;
}

plUiText* plFpsToolView::AddBoundLabel(plUiElement* pParent, const plRectFloat& rect, plStringView sBinding, const plColorGammaUB& color, plUInt32 uiFontSize, bool bCode)
{
  plUiText* pText = plEditorUi::Text(pParent, plStringView(), sBinding);
  plFpsToolUi::Place(pText, rect);
  pText->m_Color = color;
  pText->m_uiFontSize = uiFontSize;

  if (bCode)
    pText->m_hFont = plEditorUi::GetCodeFont();

  return pText;
}

void plFpsToolView::SetBoundText(plStringView sBinding, plStringView sText)
{
  GetBoard().SetEntryValue(plString(sBinding), plString(sText));
}

plUiButton* plFpsToolView::AddTextButton(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, plStringView sTooltip, Action onClick, bool bPrimary, bool bEnabled, bool bOn)
{
  using namespace plEditorUi;
  using namespace plFpsToolUi;

  Control& control = Register(sName, Kind::Button, rect, sTooltip, bEnabled);
  control.m_OnClick = std::move(onClick);

  plUiButton* pButton = TextButton(pParent, sLabel, sName);
  Place(pButton, rect);
  pButton->m_sDisabledBinding = Entry(sName, ".Off");
  pButton->m_vCornerRadius = plVec4(4.0f);
  pButton->m_fBorderWidth = 1.0f;
  pButton->m_Color = Raised();
  pButton->m_HoverColor = Mix(Raised(), Foreground(), 0.06f);
  pButton->m_BorderColor = Border();

  auto* pText = static_cast<plUiText*>(pButton->m_Children[0]);
  pText->m_Color = bEnabled ? Foreground() : Dim();
  pText->m_uiFontSize = s_uiName;

  if (bPrimary && bEnabled)
  {
    // the view's main action: a deep plate of the accent
    pButton->m_Color = Mix(Surface(), Accent(), 0.36f);
    pButton->m_HoverColor = Mix(Surface(), Accent(), 0.48f);
    pButton->m_BorderColor = Mix(Surface(), Accent(), 0.62f);
  }
  else if (bOn)
  {
    // a toggle that is on: the accent plate
    pButton->m_Color = Mix(Raised(), Accent(), 0.2f);
    pButton->m_HoverColor = Mix(Raised(), Accent(), 0.28f);
    pButton->m_BorderColor = Accent();
  }

  return pButton;
}

float plFpsToolView::ButtonWidth(plStringView sLabel)
{
  return plFpsToolUi::TextWidth(sLabel, plFpsToolUi::s_uiName) + 20.0f;
}

float plFpsToolView::SelectWidth(plArrayPtr<const plString> choices)
{
  float fWidest = 0.0f;
  for (const plString& sChoice : choices)
    fWidest = plMath::Max(fWidest, plFpsToolUi::TextWidth(sChoice, plFpsToolUi::s_uiName));

  return fWidest + 30.0f;
}

void plFpsToolView::AddSelect(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plArrayPtr<const plString> choices, plUInt32 uiCurrent, plStringView sTooltip, std::function<void(plUInt32)> onPick)
{
  using namespace plEditorUi;
  using namespace plFpsToolUi;

  // the field: the current choice and a chevron
  auto* pField = Panel(pParent);
  Place(pField, rect);
  pField->m_Color = Raised();
  pField->m_vCornerRadius = plVec4(3.0f);
  pField->m_fBorderWidth = 1.0f;
  pField->m_BorderColor = Border();

  const plStringView sCurrent = uiCurrent < choices.GetCount() ? choices[uiCurrent].GetView() : plStringView();
  plUiText* pText = AddLabel(pField, plRectFloat(5.0f, 0.0f, plMath::Max(rect.width - 24.0f, 4.0f), rect.height), sCurrent, Foreground(), s_uiName);
  pText->m_Overflow = plUiTextOverflow::Ellipsis;

  plUiImage* pChevron = SvgImage(pField, IconPath(Icon::Expand));
  Place(pChevron, plRectFloat(rect.width - 17.0f, rect.height * 0.5f - 6.0f, 12.0f, 12.0f));
  pChevron->m_Color = Muted();

  // the menu lists every choice, the current one checked
  plDynamicArray<plString> menuChoices;
  menuChoices.PushBackRange(choices);
  const plString sAnchor(sName);

  AddClickArea(pParent, rect, sName, sTooltip, [this, sAnchor, menuChoices, uiCurrent, onPick]()
    {
      plEditorUiMenu menu;
      for (plUInt32 i = 0; i < menuChoices.GetCount(); ++i)
      {
        plEditorUiMenuItem& item = menu.AddAction(menuChoices[i], i);
        item.m_bCheckable = true;
        item.m_bChecked = i == uiCurrent;
      }

      ShowMenu(sAnchor, menu, onPick); });
}

float plFpsToolView::CheckBoxWidth(plStringView sLabel)
{
  return 13.0f + 6.0f + plFpsToolUi::TextWidth(sLabel, plFpsToolUi::s_uiNormal);
}

void plFpsToolView::AddCheckBox(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, bool bChecked, plStringView sTooltip, Action onToggle)
{
  using namespace plEditorUi;
  using namespace plFpsToolUi;

  constexpr float fBox = 13.0f;
  auto* pBox = Panel(pParent);
  Place(pBox, plRectFloat(rect.x, rect.y + (rect.height - fBox) * 0.5f, fBox, fBox));
  pBox->m_vCornerRadius = plVec4(2.0f);
  pBox->m_fBorderWidth = 1.0f;
  pBox->m_Color = bChecked ? Accent() : Raised();
  pBox->m_BorderColor = bChecked ? Accent() : Border();

  if (bChecked)
  {
    plUiImage* pCheck = SvgImage(pBox, IconPath(Icon::Check));
    Place(pCheck, plRectFloat(1.0f, 1.0f, fBox - 2.0f, fBox - 2.0f));
    pCheck->m_Color = Background();
  }

  AddLabel(pParent, plRectFloat(rect.x + fBox + 6.0f, rect.y, plMath::Max(rect.width - fBox - 6.0f, 4.0f), rect.height), sLabel, Muted(), s_uiNormal);
  AddClickArea(pParent, rect, sName, sTooltip, std::move(onToggle));
}

float plFpsToolView::TabWidth(plStringView sLabel)
{
  return plFpsToolUi::TextWidth(sLabel, plFpsToolUi::s_uiName) + 20.0f;
}

plUiButton* plFpsToolView::AddTab(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, bool bCurrent, Action onClick)
{
  using namespace plEditorUi;

  plUiText* pText = AddLabel(pParent, rect, sLabel, bCurrent ? Foreground() : Muted(), plFpsToolUi::s_uiName);
  pText->m_HAlign = plUiTextHAlign::Center;

  if (bCurrent)
  {
    auto* pLine = Panel(pParent);
    plFpsToolUi::Place(pLine, plRectFloat(rect.x, rect.y + rect.height - 2.0f, rect.width, 2.0f));
    pLine->m_Color = Accent();
  }

  return AddClickArea(pParent, rect, sName, {}, std::move(onClick));
}

plUiTextInput* plFpsToolView::AddNumberField(plUiElement* pParent, const plRectFloat& rect, plStringView sName, double fValue, plUInt32 uiDecimals, plStringView sLetter, plStringView sUnit, plStringView sTooltip, TextAction onCommit)
{
  const plString sText = plFpsToolUi::Format(fValue, uiDecimals);

  Control& control = Register(sName, Kind::Field, rect, sTooltip, true);
  control.m_sBinding = Entry(sName, ".Text");
  control.m_sCommitted = sText;
  control.m_OnCommit = std::move(onCommit);

  if (sName != m_sKeepFocus)
    GetBoard().SetEntryValue(control.m_sBinding, sText);

  return plEditorUi::NumberField(pParent, rect, sName, control.m_sBinding, Entry(sName, ".Submit"), sLetter, sUnit);
}

plUiTextInput* plFpsToolView::AddTextField(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sText, plStringView sPlaceholder, plStringView sTooltip, TextAction onCommit, bool bEnabled)
{
  // a field that cannot be edited is its text
  if (!bEnabled)
  {
    AddLabel(pParent, rect, sText.IsEmpty() ? sPlaceholder : sText, sText.IsEmpty() ? plEditorUi::Dim() : plEditorUi::Foreground(), plFpsToolUi::s_uiNormal);
    return nullptr;
  }

  Control& control = Register(sName, Kind::Field, rect, sTooltip, bEnabled);
  control.m_sBinding = Entry(sName, ".Text");
  control.m_sCommitted = sText;
  control.m_OnCommit = std::move(onCommit);

  if (sName != m_sKeepFocus)
    GetBoard().SetEntryValue(control.m_sBinding, plString(sText));

  plUiTextInput* pInput = plEditorUi::Input(pParent, sName, control.m_sBinding, sPlaceholder, Entry(sName, ".Submit"));
  plFpsToolUi::Place(pInput, rect);
  return pInput;
}

void plFpsToolView::SetNumberField(plStringView sName, double fValue, plUInt32 uiDecimals)
{
  auto it = m_Controls.Find(sName);
  if (!it.IsValid() || it.Value().m_Kind != Kind::Field || m_sFocusedField == sName)
    return;

  const plString sText = plFpsToolUi::Format(fValue, uiDecimals);
  it.Value().m_sCommitted = sText;
  GetBoard().SetEntryValue(it.Value().m_sBinding, sText);
}

plUiSlider* plFpsToolView::AddSlider(plUiElement* pParent, const plRectFloat& rect, plStringView sName, float fMin, float fMax, float fValue, plStringView sTooltip, ValueAction onValue)
{
  using namespace plEditorUi;

  Control& control = Register(sName, Kind::Slider, rect, sTooltip, true);
  control.m_sBinding = Entry(sName, ".Value");
  control.m_fValue = fValue;
  control.m_OnValue = std::move(onValue);
  GetBoard().SetEntryValue(control.m_sBinding, fValue);

  plUiSlider* pSlider = PL_DEFAULT_NEW(plUiSlider);
  pParent->m_Children.PushBack(pSlider);
  pSlider->m_sName = sName;
  plFpsToolUi::Place(pSlider, plRectFloat(rect.x, rect.y + rect.height * 0.5f - 4.0f, rect.width, 8.0f));
  pSlider->m_fMin = fMin;
  pSlider->m_fMax = fMax;
  pSlider->m_sValueBinding = control.m_sBinding;
  pSlider->m_Color = Border();
  pSlider->m_FillColor = Accent();
  pSlider->m_HandleColor = Accent();
  pSlider->m_vCornerRadius = plVec4(4);
  return pSlider;
}

plUiButton* plFpsToolView::AddClickArea(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sTooltip, Action onClick)
{
  Control& control = Register(sName, Kind::Button, rect, sTooltip, true);
  control.m_OnClick = std::move(onClick);

  plUiButton* pButton = plEditorUi::Button(pParent, plStringView(), sName);
  plFpsToolUi::Place(pButton, rect);
  pButton->m_Color = pButton->m_HoverColor = pButton->m_PressedColor = plColorGammaUB(0, 0, 0, 0);
  pButton->ClearChildren();
  return pButton;
}

plUiDrawList* plFpsToolView::AddCanvas(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sTooltip)
{
  plUiDrawList* pList = plEditorUi::DrawList(pParent, sName, sName);
  plFpsToolUi::Place(pList, rect);

  // the area on top reports presses and drags; the canvas keeps the rect for the drawing code
  const plString sHit = Entry(sName, ".Hit");
  AddClickArea(pParent, rect, sHit, sTooltip, {});

  Control& control = Register(sName, Kind::Canvas, rect, {}, true);
  PL_IGNORE_UNUSED(control);
  return pList;
}

plRectFloat plFpsToolView::GetCanvasRect(plStringView sName) const
{
  auto it = m_Controls.Find(sName);
  return it.IsValid() ? it.Value().m_Rect : plRectFloat(0, 0, 0, 0);
}

void plFpsToolView::Publish(const plUiDrawListWriter& writer, plStringView sName)
{
  plHashedString sEntry;
  sEntry.Assign(sName);
  plUiPublishDrawList(GetBoard(), sEntry, writer);
}

void plFpsToolView::AddEmptyState(plUiElement* pRoot, plEditorUi::Icon icon, plStringView sTitle, plStringView sLine)
{
  plEditorUi::EmptyState(pRoot, icon, sTitle, sLine);
}

void plFpsToolView::ShowMenu(plStringView sAnchor, const plEditorUiMenu& menu, std::function<void(plUInt32)> onPick)
{
  plVec2 vPosition = GetSurface()->GetLogicalSize() * 0.5f;

  // under the control that was clicked, where it is on screen now; else where it was built
  auto it = m_Controls.Find(sAnchor);
  if (m_sPressedElement == sAnchor && m_PressedRect.width > 0.0f)
    vPosition = plVec2(m_PressedRect.x, m_PressedRect.y + m_PressedRect.height + 2.0f);
  else if (it.IsValid())
    vPosition = plVec2(it.Value().m_Rect.x, it.Value().m_Rect.y + it.Value().m_Rect.height + 2.0f);

  m_MenuPick = std::move(onPick);
  plEditorUiMenuView::Show(*GetSurface(), vPosition, menu, plMakeDelegate(&plFpsToolView::OnMenuPick, this));
}

void plFpsToolView::OnMenuPick(plUInt32 uiId)
{
  if (!m_MenuPick)
    return;

  std::function<void(plUInt32)> action = std::move(m_MenuPick);
  m_MenuPick = {};
  action(uiId);
}

void plFpsToolView::Defer(Action action)
{
  std::weak_ptr<bool> alive = m_pAlive;
  plEditorUiRuntime::RunAfterFrame([alive, action = std::move(action)]()
    {
      if (!alive.expired())
        action(); });
}

//////////////////////////////////////////////////////////////////////////
// plFpsToolView: input

void plFpsToolView::OnUiEvent(const plMsgUiEvent& event)
{
  const plStringView sId = event.m_sIdentifier.GetView();

  // fields commit on Enter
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

void plFpsToolView::CommitField(const plString& sName)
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

void plFpsToolView::PollFocus()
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

void plFpsToolView::PollSliders()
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

void plFpsToolView::OnFocusLost()
{
  m_bPointerHeld = false;

  // another panel or window took the keys: the field being typed in commits
  const plString sLeft = m_sFocusedField;
  m_sFocusedField.Clear();

  if (!sLeft.IsEmpty())
    CommitField(sLeft);
}

bool plFpsToolView::IsPointerHeld() const
{
  // a release the surface never saw (the button let go over another window) must not freeze the view
  const plTime now = plTime::Now();
  if (m_bPointerHeld)
    return (now - m_PointerPressTime).GetSeconds() < 2.0 || m_bDragging;

  // the canvas completes the click in its next update, which runs after this view's
  return (now - m_PointerReleaseTime).GetSeconds() < 0.15;
}

void plFpsToolView::OnPointer(const plEditorUiPointerEvent& e)
{
  using Type = plEditorUiPointerEvent::Type;

  const bool bEnd = e.m_Type == Type::Release || e.m_Type == Type::Drop || e.m_Type == Type::DragCancel;

  if (e.m_Type == Type::Press)
  {
    m_bPointerHeld = true;
    m_PointerPressTime = plTime::Now();

    // where the pressed element really is (inside a scrolled list its rect is not the one it was built with)
    m_sPressedElement = e.m_sElement;
    m_PressedRect = e.m_ElementRect;

    // a press on a canvas's hit area: the canvas gets the gesture until the release
    m_sPointerCanvas.Clear();
    if (e.m_sElement.GetView().EndsWith(".Hit"))
    {
      const plString sCanvas(plStringView(e.m_sElement.GetData(), e.m_sElement.GetElementCount() - 4));
      auto it = m_Controls.Find(sCanvas);
      if (it.IsValid() && it.Value().m_Kind == Kind::Canvas)
        m_sPointerCanvas = sCanvas;
    }
  }
  else if (bEnd)
  {
    m_bPointerHeld = false;
    m_PointerReleaseTime = plTime::Now();
  }

  if (!m_sPointerCanvas.IsEmpty())
  {
    const plRectFloat rect = GetCanvasRect(m_sPointerCanvas);
    const plString sCanvas = m_sPointerCanvas;

    if (bEnd)
      m_sPointerCanvas.Clear();

    OnCanvasPointer(sCanvas, e, e.m_vPosition - plVec2(rect.x, rect.y));
  }
}
