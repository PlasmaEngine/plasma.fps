#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorFramework/Actions/AssetActions.h>
#include <EditorFramework/Actions/ProjectActions.h>
#include <EditorFramework/Assets/AssetCurator.h>
#include <EditorFramework/EngineShell/WindowContent.h>
#include <EditorPluginFps/AssetEditors/FpsMovementProfileView.h>
#include <EditorPluginFps/AssetEditors/FpsToolView.h>
#include <EditorPluginFps/AssetEditors/FpsWeaponEditorView.h>
#include <EditorPluginFps/Assets/FpsAssetWindows.h>
#include <EditorPluginFps/GameModes/FpsGameModeEditor.h>
#include <EditorUi/DockManager.h>
#include <Foundation/Utilities/ConversionUtils.h>
#include <GuiFoundation/Action/ActionMapManager.h>
#include <GuiFoundation/Action/CommandHistoryActions.h>
#include <GuiFoundation/Action/DocumentActions.h>
#include <GuiFoundation/Action/EditActions.h>
#include <GuiFoundation/Action/StandardMenus.h>
#include <ToolsFoundation/Document/Document.h>

using namespace plFpsToolUi;

//////////////////////////////////////////////////////////////////////////
// title row

plFpsAssetTitleRow::plFpsAssetTitleRow(plDocument* pDocument, plStringView sKind, const plColorGammaUB& kindColor)
  : plEditorUiContent("FpsAssetTitle")
  , m_pDocument(pDocument)
  , m_sKind(sKind)
  , m_KindColor(kindColor)
{
}

void plFpsAssetTitleRow::OnUiUpdate()
{
  if (!IsReady() || GetSurface()->GetLogicalSize() == m_vBuiltSize)
    return;

  Build();
}

void plFpsAssetTitleRow::Build()
{
  using namespace plEditorUi;

  m_vBuiltSize = GetSurface()->GetLogicalSize();
  const float fWidth = plMath::Max(m_vBuiltSize.x, 100.0f);
  const float fHeight = plMath::Max(m_vBuiltSize.y, Height);

  plUiPanel* pRoot = Panel();
  pRoot->m_Color = Surface();

  auto* pLine = Panel(pRoot);
  Place(pLine, plRectFloat(0.0f, fHeight - 1.0f, fWidth, 1.0f));
  pLine->m_Color = Line();

  // the kind: uppercase on the category colour
  plStringBuilder sKind(m_sKind);
  sKind.ToUpper();

  const float fPillWidth = plMath::Ceil(MeasureStrongText(sKind, s_uiTiny)) + 14.0f;
  const float fPillHeight = 18.0f;
  float x = s_fPad;

  auto* pPill = Panel(pRoot);
  Place(pPill, plRectFloat(x, (fHeight - fPillHeight) * 0.5f, fPillWidth, fPillHeight));
  pPill->m_Color = m_KindColor;
  pPill->m_vCornerRadius = plVec4(3.0f);

  plUiText* pKind = Text(pPill, sKind);
  Place(pKind, plRectFloat(0.0f, 0.0f, fPillWidth, fPillHeight));
  pKind->m_HAlign = plUiTextHAlign::Center;
  pKind->m_Color = OnCategoryColor();
  pKind->m_uiFontSize = s_uiTiny;
  pKind->m_hFont = GetStrongFont();
  pKind->m_Overflow = plUiTextOverflow::Overflow;
  x += fPillWidth + 10.0f;

  // the file name, then its folder and its users
  const plStringView sFileName = plPathUtils::GetFileNameAndExtension(m_pDocument->GetDocumentPath());
  const float fNameWidth = plMath::Ceil(MeasureStrongText(sFileName, s_uiNormal)) + 2.0f;

  plUiText* pName = Text(pRoot, sFileName);
  Place(pName, plRectFloat(x, 0.0f, fNameWidth, fHeight - 1.0f));
  pName->m_Color = Foreground();
  pName->m_uiFontSize = s_uiNormal;
  pName->m_hFont = GetStrongFont();
  x += fNameWidth + 8.0f;

  plStringBuilder sInfo;
  {
    auto pAsset = plAssetCurator::GetSingleton()->GetSubAsset(m_pDocument->GetGuid());
    if (pAsset.isValid() && pAsset->m_pAssetInfo->m_Path.IsValid())
    {
      plStringBuilder sFolder = pAsset->m_pAssetInfo->m_Path.GetDataDirParentRelativePath();
      sFolder = sFolder.GetFileDirectory();
      sInfo.AppendFormat("\xC2\xB7 {}", sFolder);
    }
  }

  // the assets that name this one: prefabs and scenes reference weapons and profiles as package dependencies, which
  // the curator's inverse tracking does not cover, so the known assets are asked directly
  plStringBuilder sGuid;
  plConversionUtils::ToString(m_pDocument->GetGuid(), sGuid);

  plDynamicArray<plString> users;
  {
    auto assets = plAssetCurator::GetSingleton()->GetKnownAssets();
    for (auto it = assets->GetIterator(); it.IsValid(); ++it)
    {
      const plAssetInfo* pInfo = it.Value();
      if (pInfo->m_Info == nullptr || it.Key() == m_pDocument->GetGuid())
        continue;

      if (pInfo->m_Info->m_PackageDependencies.Contains(sGuid) || pInfo->m_Info->m_TransformDependencies.Contains(sGuid))
        users.PushBack(plPathUtils::GetFileNameAndExtension(pInfo->m_Path.GetAbsolutePath()));
    }
  }

  users.Sort();

  if (!users.IsEmpty())
  {
    sInfo.AppendFormat(" \xC2\xB7 used by {}", users[0]);
    if (users.GetCount() > 1)
      sInfo.AppendFormat(" and {} more", users.GetCount() - 1);
  }
  else
  {
    sInfo.Append(" \xC2\xB7 not used by any asset");
  }

  plUiText* pInfo = Text(pRoot, sInfo);
  Place(pInfo, plRectFloat(x, 0.0f, plMath::Max(fWidth - x - s_fPad, 10.0f), fHeight - 1.0f));
  pInfo->m_Color = Muted();
  pInfo->m_uiFontSize = s_uiNormal;
  pInfo->m_Overflow = plUiTextOverflow::Ellipsis;

  SetDocument(Finish(pRoot));
}

//////////////////////////////////////////////////////////////////////////
// windows

plFpsWeaponAssetDocumentWindow::plFpsWeaponAssetDocumentWindow(plDocument* pDocument)
  : plDocumentWindow(pDocument)
{
  SetMenuBarActions("FpsWeaponAssetMenuBar");
  SetToolBarActions("FpsWeaponAssetToolBar");

  AddRow<plFpsAssetTitleRow>({"FpsWeaponTitleRow", "Weapon"}, plFpsAssetTitleRow::Height, pDocument, "Weapon", GameplayColor());
  AddPanel<plFpsWeaponEditorView>({ViewPanelId, "Weapon"}, pDocument);
  AddPropertiesPanel({PropertiesPanelId, "Properties", plEditorUiDockRole::Right});

  if (const plDocumentObject* pData = plFpsToolView::FindDataObject(pDocument))
    pDocument->GetSelectionManager()->SetSelection(pData);
}

plFpsWeaponAssetDocumentWindow::~plFpsWeaponAssetDocumentWindow()
{
  // the views follow the document, which goes after the window
  DestroyPanels();
}

plFpsMovementProfileAssetDocumentWindow::plFpsMovementProfileAssetDocumentWindow(plDocument* pDocument)
  : plDocumentWindow(pDocument)
{
  SetMenuBarActions("FpsMovementProfileAssetMenuBar");
  SetToolBarActions("FpsMovementProfileAssetToolBar");

  AddRow<plFpsAssetTitleRow>({"FpsMovementProfileTitleRow", "Movement Profile"}, plFpsAssetTitleRow::Height, pDocument, "Movement Profile", GameplayColor());
  AddPanel<plFpsMovementProfileView>({ViewPanelId, "Movement Profile"}, pDocument);
  AddPropertiesPanel({PropertiesPanelId, "Properties", plEditorUiDockRole::Right});

  if (const plDocumentObject* pData = plFpsToolView::FindDataObject(pDocument))
    pDocument->GetSelectionManager()->SetSelection(pData);
}

plFpsMovementProfileAssetDocumentWindow::~plFpsMovementProfileAssetDocumentWindow()
{
  DestroyPanels();
}

//////////////////////////////////////////////////////////////////////////
// registration

namespace
{
  void RegisterActionMaps(const char* szAsset)
  {
    plStringBuilder sMapping;

    sMapping.SetFormat("{}MenuBar", szAsset);
    plActionMapManager::RegisterActionMap(sMapping).AssertSuccess();
    plStandardMenus::MapActions(sMapping, plStandardMenuTypes::Default | plStandardMenuTypes::Edit);
    plProjectActions::MapActions(sMapping);
    plDocumentActions::MapMenuActions(sMapping);
    plAssetActions::MapMenuActions(sMapping);
    plDocumentActions::MapToolsActions(sMapping);
    plCommandHistoryActions::MapActions(sMapping);

    sMapping.SetFormat("{}ToolBar", szAsset);
    plActionMapManager::RegisterActionMap(sMapping).AssertSuccess();
    plDocumentActions::MapToolbarActions(sMapping);
    plCommandHistoryActions::MapActions(sMapping, "");
    plAssetActions::MapToolBarActions(sMapping, true);
  }

  void UnregisterActionMaps(const char* szAsset)
  {
    plStringBuilder sMapping;
    sMapping.SetFormat("{}MenuBar", szAsset);
    plActionMapManager::UnregisterActionMap(sMapping).IgnoreResult();
    sMapping.SetFormat("{}ToolBar", szAsset);
    plActionMapManager::UnregisterActionMap(sMapping).IgnoreResult();
  }

  // The property grid takes the right quarter, as the mockups' 300 px column does in a 1240 px window; the view gets
  // the rest.

  void ArrangeWeapon(plEditorUiDockManager& ref_panels)
  {
    ref_panels.DockPanel(plFpsWeaponAssetDocumentWindow::PropertiesPanelId, plFpsWeaponAssetDocumentWindow::ViewPanelId, plEditorUiDockSide::Right, 0.25f);
  }

  void ArrangeMovement(plEditorUiDockManager& ref_panels)
  {
    ref_panels.DockPanel(plFpsMovementProfileAssetDocumentWindow::PropertiesPanelId, plFpsMovementProfileAssetDocumentWindow::ViewPanelId, plEditorUiDockSide::Right, 0.24f);
  }
} // namespace

void plFpsAssetWindows::Register()
{
  RegisterActionMaps("FpsWeaponAsset");
  RegisterActionMaps("FpsMovementProfileAsset");
  RegisterActionMaps("FpsGameModeAsset");
  RegisterActionMaps("FpsPlaylistAsset");

  plWindowContentProvider::SetDefaultArrangement("FpsWeapon", &ArrangeWeapon);
  plWindowContentProvider::SetDefaultArrangement("FpsMovementProfile", &ArrangeMovement);
}

void plFpsAssetWindows::Unregister()
{
  plWindowContentProvider::SetDefaultArrangement("FpsWeapon", nullptr);
  plWindowContentProvider::SetDefaultArrangement("FpsMovementProfile", nullptr);

  UnregisterActionMaps("FpsPlaylistAsset");
  UnregisterActionMaps("FpsGameModeAsset");
  UnregisterActionMaps("FpsWeaponAsset");
  UnregisterActionMaps("FpsMovementProfileAsset");
}
