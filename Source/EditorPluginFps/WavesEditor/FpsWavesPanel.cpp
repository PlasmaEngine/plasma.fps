#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorFramework/Assets/AssetCurator.h>
#include <EditorFramework/Document/GameObjectDocument.h>
#include <EditorFramework/EngineShell/EngineShell.h>
#include <EditorFramework/EditorApp/EditorApp.h>
#include <EditorPluginFps/GameModes/FpsGameModeEditor.h>
#include <EditorPluginFps/WavesEditor/FpsWavesPanel.h>
#include <Foundation/Reflection/ReflectionUtils.h>
#include <FpsGameFramework/GameMode/FpsLevelComponent.h>
#include <Foundation/Utilities/ConversionUtils.h>
#include <GuiFoundation/EngineUi/ApplicationPanels.h>
#include <ToolsFoundation/CommandHistory/CommandHistory.h>
#include <ToolsFoundation/Object/ObjectAccessorBase.h>
#include <ToolsFoundation/Selection/SelectionManager.h>

namespace FpsWavesDetail
{
  constexpr const char* s_szPanelId = "Panel.FpsWaves";

  // the window layout of the mockup, in surface units
  constexpr float s_fTitleHeight = 30.0f;
  constexpr float s_fHeaderHeight = 25.0f;
  constexpr float s_fPropsWidth = 300.0f;
  constexpr float s_fBarHeight = 36.0f;
  constexpr float s_fPropRow = 25.0f;
  constexpr float s_fControlWidth = 86.0f;
  constexpr float s_fSuffixWidth = 40.0f;

  // the timeline drawing
  constexpr float s_fTimelineLabel = 132.0f;
  constexpr float s_fTimelineRow = 26.0f;
  constexpr float s_fTimelineTop = 24.0f;
  constexpr float s_fGraphHeight = 84.0f;

  /// Picking radius of a spawn point marker on the map, at marker scale 1.
  constexpr float s_fPickRadius = 18.0f;

  /// Prefab assets offered by the wave prefab menu.
  plDynamicArray<plString> s_PrefabMenu;

  // the mockup's neutrals and lines on top of the theme
  plColorGammaUB Canvas() { return plEditorUi::Background(); }
  plColorGammaUB S0() { return plEditorUi::Surface(); }
  plColorGammaUB S1() { return plEditorUi::Plate(); }
  plColorGammaUB Line1() { return plEditorUi::Line(); }
  plColorGammaUB Line2() { return plEditorUi::Border(); }

  bool IsComponentOf(const plDocumentObject* pObject, const plRTTI* pType)
  {
    return pObject->GetType() != nullptr && pObject->GetType()->IsDerivedFrom(pType);
  }

  /// The component of a type on a game object.
  const plDocumentObject* FindComponentOn(const plDocumentObject* pObject, const plRTTI* pType)
  {
    if (IsComponentOf(pObject, pType))
      return pObject;

    for (const plDocumentObject* pChild : pObject->GetChildren())
    {
      if (pChild->GetParentProperty() == "Components" && IsComponentOf(pChild, pType))
        return pChild;
    }

    return nullptr;
  }

  /// Every component of a type below an object, depth first.
  void CollectComponents(const plDocumentObject* pObject, const plRTTI* pType, plDynamicArray<const plDocumentObject*>& out_components)
  {
    for (const plDocumentObject* pChild : pObject->GetChildren())
    {
      if (IsComponentOf(pChild, pType))
        out_components.PushBack(pChild);
      else
        CollectComponents(pChild, pType, out_components);
    }
  }

  /// Every component whose type has this name below an object (for types of other plugins).
  void CollectComponentsByName(const plDocumentObject* pObject, plStringView sTypeName, plDynamicArray<const plDocumentObject*>& out_components)
  {
    for (const plDocumentObject* pChild : pObject->GetChildren())
    {
      if (pChild->GetType() != nullptr && pChild->GetType()->GetTypeName() == sTypeName)
        out_components.PushBack(pChild);
      else
        CollectComponentsByName(pChild, sTypeName, out_components);
    }
  }

  plString GetObjectName(const plDocumentObject* pObject)
  {
    if (pObject == nullptr)
      return "?";

    plString sName = pObject->GetTypeAccessor().GetValue("Name").ConvertTo<plString>();
    return sName.IsEmpty() ? plString("(unnamed)") : sName;
  }

  /// The asset name of an asset reference (a GUID string or a path).
  plString GetAssetName(plStringView sReference)
  {
    if (sReference.IsEmpty())
      return "None";

    if (plAssetCurator* pCurator = plAssetCurator::GetSingleton())
    {
      plAssetCurator::plLockedSubAsset pAsset = pCurator->FindSubAsset(sReference);
      if (pAsset)
        return pAsset->GetName();
    }

    return plStringBuilder(sReference).GetFileName();
  }

  /// The name of an enum value of a reflected enum type ("plFpsGameRules::Waves" is "Waves").
  plString GetEnumName(const plRTTI* pType, plInt64 iValue)
  {
    for (const plAbstractProperty* pProp : pType->GetProperties())
    {
      if (pProp->GetCategory() != plPropertyCategory::Constant)
        continue;

      const plVariant constant = static_cast<const plAbstractConstantProperty*>(pProp)->GetConstant();
      if (constant.ConvertTo<plInt64>() != iValue)
        continue;

      plStringView sName = pProp->GetPropertyName();
      if (const char* szColons = sName.FindLastSubString("::"))
        sName = plStringView(szColons + 2, sName.GetEndPointer());

      // "Default" repeats another value's number: the value's own name comes later
      if (sName == "Default")
        continue;

      return sName;
    }

    return "?";
  }

  plStringView GetUseName(plFpsSpawnUse::Enum use)
  {
    switch (use)
    {
      case plFpsSpawnUse::Players:
        return "Players";
      case plFpsSpawnUse::Enemies:
        return "Enemies";
      default:
        return "Both";
    }
  }

  plColorGammaUB GetUseColor(plFpsSpawnUse::Enum use)
  {
    switch (use)
    {
      case plFpsSpawnUse::Players:
        return plFpsPanelUi::Gameplay();
      case plFpsSpawnUse::Enemies:
        return plFpsPanelUi::Ai();
      default:
        return plColorGammaUB(0xd8, 0xb0, 0xa0);
    }
  }

  /// "2:41"
  plString FormatClock(double fSeconds)
  {
    const plInt32 iSeconds = (plInt32)plMath::Round(plMath::Max(0.0, fSeconds));
    plStringBuilder s;
    s.SetFormat("{}:{}", iSeconds / 60, plArgI(iSeconds % 60, 2, true));
    return s;
  }

  /// A row of the properties' scroll body.
  plUiPanel* ListRow(plUiElement* pList, float fHeight)
  {
    plUiPanel* pRow = plEditorUi::Panel(pList);
    pRow->m_vAnchorMin = pRow->m_vAnchorMax = plVec2::MakeZero();
    pRow->m_vOffsets = plVec4(0, 0, 0, fHeight);
    pRow->m_Color = plColorGammaUB(0, 0, 0, 0);
    return pRow;
  }

  /// A group header of the properties: the coloured square and the uppercase title, with an optional tag.
  void GroupHeader(plUiElement* pList, float fWidth, plStringView sTitle, const plColorGammaUB& color, plStringView sTag = {})
  {
    using namespace plEditorUi;

    plUiPanel* pRow = ListRow(pList, 24.0f);

    plUiPanel* pSquare = Panel(pRow);
    SetRect(pSquare, plRectFloat(10, 12, 8, 8));
    pSquare->m_Color = color;
    pSquare->m_vCornerRadius = plVec4(2);

    plStringBuilder sUpper(sTitle);
    sUpper.ToUpper();
    const float fTitle = MeasureText(sUpper, MinFontSize + 1) + 4.0f;
    TextAt(pRow, sUpper, plRectFloat(24, 8, fTitle, 16), Dim(), MinFontSize + 1);

    if (!sTag.IsEmpty())
    {
      const float fTag = MeasureText(sTag, MinFontSize) + 10.0f;
      plUiPanel* pTag = Panel(pRow);
      SetRect(pTag, plRectFloat(28 + fTitle, 9, fTag, 15));
      pTag->m_Color = Dim();
      pTag->m_vCornerRadius = plVec4(2);
      TextAt(pTag, sTag, plRectFloat(5, 0, fTag - 6, 15), plColorGammaUB(0x11, 0x11, 0x11), MinFontSize);
    }
  }

  /// A dashed line of 3 unit dashes and gaps, drawn as separate segments.
  void DashedLine(plUiDrawListWriter& w, const plVec2& a, const plVec2& b, const plColorGammaUB& color, float fDash = 3.0f, float fGap = 3.0f)
  {
    plVec2 vDir = b - a;
    const float fLength = vDir.GetLength();
    if (fLength <= 0.0f)
      return;

    vDir /= fLength;
    for (float f = 0.0f; f < fLength; f += fDash + fGap)
      w.Line(a + vDir * f, a + vDir * plMath::Min(fLength, f + fDash), color);
  }

  /// A dashed rect outline.
  void DashedRect(plUiDrawListWriter& w, const plRectFloat& r, const plColorGammaUB& color)
  {
    DashedLine(w, plVec2(r.x, r.y), plVec2(r.x + r.width, r.y), color);
    DashedLine(w, plVec2(r.x, r.y + r.height), plVec2(r.x + r.width, r.y + r.height), color);
    DashedLine(w, plVec2(r.x, r.y), plVec2(r.x, r.y + r.height), color);
    DashedLine(w, plVec2(r.x + r.width, r.y), plVec2(r.x + r.width, r.y + r.height), color);
  }

  /// A section header strip: the plate, the uppercase title and the line below.
  void HeaderStrip(plUiDrawListWriter& w, const plRectFloat& r, plStringView sTitle)
  {
    w.Rect(r, S1());
    w.Line(plVec2(r.x, r.y + r.height - 0.5f), plVec2(r.x + r.width, r.y + r.height - 0.5f), Line1());

    plStringBuilder sUpper(sTitle);
    sUpper.ToUpper();
    w.Text(plRectFloat(r.x + 10, r.y, r.width - 20, r.height), sUpper, plEditorUi::Muted(), plEditorUi::MinFontSize + 1);
  }
} // namespace FpsWavesDetail

//////////////////////////////////////////////////////////////////////////
// plFpsWavesPanel

void plFpsWavesPanel::Register()
{
  plEditorUiApplicationPanelDesc desc;
  desc.m_sId = FpsWavesDetail::s_szPanelId;
  desc.m_Role = plEditorUiDockRole::Center;
  desc.m_sMenuIcon = plEditorUi::IconPath(plEditorUi::Icon::Sequence);
  desc.m_CreateContent = []() -> plUniquePtr<plEditorUiContent>
  { return PL_DEFAULT_NEW(plFpsWavesView); };

  plEditorUiApplicationPanels::SetIcon(FpsWavesDetail::s_szPanelId, desc.m_sMenuIcon);
  plEditorUiApplicationPanels::Register(desc);
}

void plFpsWavesPanel::Unregister()
{
  plEditorUiApplicationPanels::Unregister(FpsWavesDetail::s_szPanelId);
  FpsWavesDetail::s_PrefabMenu.Clear();
}

void plFpsWavesPanel::Open()
{
  plEditorUiEngineShell* pShell = plEditorUiEngineShell::GetSingleton();
  if (pShell == nullptr)
    return;

  pShell->GetDock().OpenPanel(FpsWavesDetail::s_szPanelId);
  pShell->GetDock().SetCurrentPanel(FpsWavesDetail::s_szPanelId);
}

//////////////////////////////////////////////////////////////////////////
// plFpsWavesView: the document

plFpsWavesView::plFpsWavesView()
  : plFpsEngineUiPanel("FpsWaves")
{
  if (!IsReady())
    return;

  plEditorUiServices::s_TickEvent.AddEventHandler(plMakeDelegate(&plFpsWavesView::OnTick, this));
  plDocumentManager::s_Events.AddEventHandler(plMakeDelegate(&plFpsWavesView::OnDocumentManagerEvent, this));

  AttachDocument(plFpsPanelUi::GetActiveSceneDocument());
}

plFpsWavesView::~plFpsWavesView()
{
  if (!IsReady())
    return;

  if (m_bDraggingSpawn)
    EndSpawnDrag(false);

  DetachDocument();

  plDocumentManager::s_Events.RemoveEventHandler(plMakeDelegate(&plFpsWavesView::OnDocumentManagerEvent, this));
  plEditorUiServices::s_TickEvent.RemoveEventHandler(plMakeDelegate(&plFpsWavesView::OnTick, this));
}

void plFpsWavesView::AttachDocument(const plGameObjectDocument* pDocument)
{
  if (pDocument == nullptr || pDocument == m_pDocument)
    return;

  DetachDocument();

  m_pDocument = pDocument;
  m_pDocument->GetObjectManager()->m_PropertyEvents.AddEventHandler(plMakeDelegate(&plFpsWavesView::OnPropertyEvent, this));
  m_pDocument->GetObjectManager()->m_StructureEvents.AddEventHandler(plMakeDelegate(&plFpsWavesView::OnStructureEvent, this));
  m_pDocument->GetSelectionManager()->m_Events.AddEventHandler(plMakeDelegate(&plFpsWavesView::OnSelectionEvent, this));

  m_bModelDirty = true;
  m_iSelectedSpawn = -1;
  RequestRedraw();
}

void plFpsWavesView::DetachDocument()
{
  if (m_pDocument == nullptr)
    return;

  if (m_bDraggingSpawn)
    EndSpawnDrag(false);

  m_pDocument->GetSelectionManager()->m_Events.RemoveEventHandler(plMakeDelegate(&plFpsWavesView::OnSelectionEvent, this));
  m_pDocument->GetObjectManager()->m_StructureEvents.RemoveEventHandler(plMakeDelegate(&plFpsWavesView::OnStructureEvent, this));
  m_pDocument->GetObjectManager()->m_PropertyEvents.RemoveEventHandler(plMakeDelegate(&plFpsWavesView::OnPropertyEvent, this));
  m_pDocument = nullptr;

  m_bModelDirty = true;
  m_bPlaying = false;
  m_fPlayhead = 0.0;
  RequestRedraw();
}

void plFpsWavesView::OnTick(const plEditorUiServices::TickEvent& e)
{
  // other documents (assets) leave the panel on the last scene
  if (e.m_Type == plEditorUiServices::TickEvent::Type::BeforeFrame)
    AttachDocument(plFpsPanelUi::GetActiveSceneDocument());
}

void plFpsWavesView::OnDocumentManagerEvent(const plDocumentManager::Event& e)
{
  // the scene document replaces its object manager when it is destroyed: unhook while it is still the same
  if (e.m_Type == plDocumentManager::Event::Type::DocumentClosing && e.m_pDocument == m_pDocument)
    DetachDocument();
}

void plFpsWavesView::OnSelectionEvent(const plSelectionManagerEvent& e)
{
  m_bModelDirty = true;
  RequestRedraw();
}

void plFpsWavesView::OnPropertyEvent(const plDocumentObjectPropertyEvent& e)
{
  m_bModelDirty = true;
  RequestRedraw();
}

void plFpsWavesView::OnStructureEvent(const plDocumentObjectStructureEvent& e)
{
  m_bModelDirty = true;
  RequestRedraw();
}

//////////////////////////////////////////////////////////////////////////
// plFpsWavesView: the model

const plDocumentObject* plFpsWavesView::FindGameModeComponent(bool& out_bSelected) const
{
  using namespace FpsWavesDetail;

  out_bSelected = false;
  if (m_pDocument == nullptr)
    return nullptr;

  // a Wave Spawner, else a level made with the deprecated game mode component
  const plRTTI* types[] = {plGetStaticRTTI<plFpsWaveSpawnerComponent>(), plGetStaticRTTI<plFpsGameModeComponent>()};

  for (const plDocumentObject* pSelected : m_pDocument->GetSelectionManager()->GetSelection())
  {
    for (const plRTTI* pType : types)
    {
      if (const plDocumentObject* pComponent = FindComponentOn(pSelected, pType))
      {
        out_bSelected = true;
        return pComponent;
      }
    }
  }

  // the component shown stays while other objects are selected
  if (const plDocumentObject* pShown = GetGameModeComponent())
    return pShown;

  for (const plRTTI* pType : types)
  {
    plDynamicArray<const plDocumentObject*> components;
    CollectComponents(m_pDocument->GetObjectManager()->GetRootObject(), pType, components);
    if (!components.IsEmpty())
      return components[0];
  }

  return nullptr;
}

const plDocumentObject* plFpsWavesView::GetGameModeComponent() const
{
  if (m_pDocument == nullptr || !m_GameMode.IsValid())
    return nullptr;

  return m_pDocument->GetObjectManager()->GetObject(m_GameMode);
}

plVariant plFpsWavesView::GetModeValue(plStringView sProperty) const
{
  auto it = m_ModeValues.Find(sProperty);
  return it.IsValid() ? it.Value() : plVariant();
}

double plFpsWavesView::GetModeNumber(plStringView sProperty) const
{
  const plVariant value = GetModeValue(sProperty);
  if (value.IsA<plTime>())
    return value.Get<plTime>().GetSeconds();

  return value.CanConvertTo<double>() ? value.ConvertTo<double>() : 0.0;
}

void plFpsWavesView::ReadModel()
{
  using namespace FpsWavesDetail;

  // the selection follows its object, wherever the document lists it after the change
  const plUuid selectedObject = (m_iSelectedSpawn >= 0 && m_iSelectedSpawn < (plInt32)m_SpawnPoints.GetCount()) ? m_SpawnPoints[m_iSelectedSpawn].m_Object : plUuid();

  plUuid newMode;
  m_sGameModeName.Clear();
  m_bGameModeSelected = false;
  m_bSpawnerTarget = false;
  m_sModeAsset.Clear();
  m_sModeName.Clear();
  m_ModeValues.Clear();
  m_Settings = plFpsWaveTimelineSettings();
  m_SpawnPoints.Clear();
  m_EnemySpawnPoints.Clear();

  if (m_pDocument != nullptr)
  {
    if (const plDocumentObject* pMode = FindGameModeComponent(m_bGameModeSelected))
    {
      const plIReflectedTypeAccessor& a = pMode->GetTypeAccessor();

      newMode = pMode->GetGuid();
      m_sGameModeName = GetObjectName(pMode->GetParent());
      m_bSpawnerTarget = pMode->GetType()->IsDerivedFrom<plFpsWaveSpawnerComponent>();

      if (m_bSpawnerTarget)
      {
        // the rules come from the mode the level runs (its override, else its first supported mode)
        plDynamicArray<const plDocumentObject*> levels;
        CollectComponents(m_pDocument->GetObjectManager()->GetRootObject(), plGetStaticRTTI<plFpsLevelComponent>(), levels);

        if (!levels.IsEmpty())
        {
          const plIReflectedTypeAccessor& level = levels[0]->GetTypeAccessor();
          m_sModeAsset = level.GetValue("GameModeOverride").ConvertTo<plString>();
          if (m_sModeAsset.IsEmpty() && level.GetCount("SupportedModes") > 0)
            m_sModeAsset = level.GetValue("SupportedModes", 0).ConvertTo<plString>();
        }

        plUniquePtr<plFpsGameMode> pLevelMode = plFpsGameModeEditor::CreateEffectiveMode(m_sModeAsset, &m_sModeName);
        if (pLevelMode != nullptr)
        {
          const auto properties = pLevelMode->GetDynamicRTTI()->GetAllProperties();
          for (const plAbstractProperty* pProp : properties)
          {
            if (pProp->GetCategory() == plPropertyCategory::Member)
              m_ModeValues[pProp->GetPropertyName()] = plReflectionUtils::GetMemberPropertyValue(static_cast<const plAbstractMemberProperty*>(pProp), pLevelMode.Borrow());
          }
        }

        // the simulation knows the deprecated component's rules; a mode that plays waves is "Waves" there
        m_Settings.m_Rules = plDynamicCast<plFpsWavesMode*>(pLevelMode.Borrow()) != nullptr ? plFpsGameRules::Waves : plFpsGameRules::SinglePlayer;
      }
      else
      {
        for (const plAbstractProperty* pProp : pMode->GetType()->GetProperties())
        {
          if (pProp->GetCategory() == plPropertyCategory::Member)
            m_ModeValues[pProp->GetPropertyName()] = a.GetValue(pProp->GetPropertyName());
        }

        m_Settings.m_Rules = static_cast<plFpsGameRules::Enum>(a.GetValue("Rules").ConvertTo<plInt32>());
      }

      m_Settings.m_fWaveDelay = GetModeValue("WaveDelay").ConvertTo<plTime>().GetSeconds();
      m_Settings.m_fSpawnInterval = GetModeValue("SpawnInterval").ConvertTo<plTime>().GetSeconds();
      m_Settings.m_uiMaxAlive = GetModeValue("MaxAlive").ConvertTo<plUInt32>();
      m_Settings.m_fTimeLimit = GetModeValue("TimeLimit").ConvertTo<plTime>().GetSeconds();

      const plInt32 iWaves = a.GetCount("Waves");
      for (plInt32 i = 0; i < iWaves; ++i)
      {
        plFpsWave& wave = m_Settings.m_Waves.ExpandAndGetRef();

        const plDocumentObject* pWave = m_pDocument->GetObjectManager()->GetObject(a.GetValue("Waves", i).ConvertTo<plUuid>());
        if (pWave != nullptr)
        {
          wave.m_sEnemyPrefab = pWave->GetTypeAccessor().GetValue("EnemyPrefab").ConvertTo<plString>();
          wave.m_uiCount = pWave->GetTypeAccessor().GetValue("Count").ConvertTo<plUInt32>();
          const plInt32 iGroups = pWave->GetTypeAccessor().GetCount("Groups");
          for (plInt32 g = 0; g < iGroups; ++g)
          {
            const plDocumentObject* pGroup = m_pDocument->GetObjectManager()->GetObject(pWave->GetTypeAccessor().GetValue("Groups", g).ConvertTo<plUuid>());
            if (pGroup != nullptr)
            {
              plFpsWaveGroup& grp = wave.m_Groups.ExpandAndGetRef();
              grp.m_sEnemyPrefab = pGroup->GetTypeAccessor().GetValue("EnemyPrefab").ConvertTo<plString>();
              grp.m_uiCount = pGroup->GetTypeAccessor().GetValue("Count").ConvertTo<plUInt32>();
              grp.m_SpawnDelay = pGroup->GetTypeAccessor().GetValue("SpawnDelay").ConvertTo<plTime>();
              grp.m_uiMaxConcurrent = pGroup->GetTypeAccessor().GetValue("MaxConcurrent").ConvertTo<plUInt32>();
              grp.m_bBoss = pGroup->GetTypeAccessor().GetValue("Boss").ConvertTo<bool>();
            }
          }
        }
      }
    }

    plDynamicArray<const plDocumentObject*> spawns;
    CollectComponents(m_pDocument->GetObjectManager()->GetRootObject(), plGetStaticRTTI<plFpsSpawnPointComponent>(), spawns);

    for (const plDocumentObject* pSpawn : spawns)
    {
      const plDocumentObject* pOwner = pSpawn->GetParent();
      if (pOwner == nullptr)
        continue;

      const plTransform t = m_pDocument->GetGlobalTransform(pOwner);

      SpawnPoint& point = m_SpawnPoints.ExpandAndGetRef();
      point.m_Object = pOwner->GetGuid();
      point.m_Component = pSpawn->GetGuid();
      point.m_sName = GetObjectName(pOwner);
      point.m_vPosition = t.m_vPosition;
      point.m_vForward = t.m_qRotation * plVec3::MakeAxisX();
      point.m_Use = static_cast<plFpsSpawnUse::Enum>(pSpawn->GetTypeAccessor().GetValue("Use").ConvertTo<plInt32>());
      point.m_uiTeam = pSpawn->GetTypeAccessor().GetValue("Team").ConvertTo<plUInt16>();

      if (plFpsSpawnCheck::AllowsEnemies(point.m_Use))
        m_EnemySpawnPoints.PushBack(m_SpawnPoints.GetCount() - 1);
    }
  }

  m_GameMode = newMode;

  ReadLevel();

  plHybridArray<plFpsSpawnPointInfo, 16> infos;
  for (const SpawnPoint& point : m_SpawnPoints)
  {
    plFpsSpawnPointInfo& info = infos.ExpandAndGetRef();
    info.m_vPosition = point.m_vPosition;
    info.m_Use = point.m_Use;
  }
  plFpsSpawnCheck::Compute(infos.GetArrayPtr(), plFpsSpawnCheck::DefaultMinDistance, m_SpawnDistances);

  m_iSelectedSpawn = -1;
  for (plUInt32 i = 0; i < m_SpawnPoints.GetCount() && selectedObject.IsValid(); ++i)
  {
    if (m_SpawnPoints[i].m_Object == selectedObject)
      m_iSelectedSpawn = (plInt32)i;
  }

  // a spawn point is always selected, the first enemy spawn to begin with
  if (m_iSelectedSpawn < 0 && !m_SpawnPoints.IsEmpty())
  {
    m_iSelectedSpawn = 0;
    for (plUInt32 i = 0; i < m_SpawnPoints.GetCount(); ++i)
    {
      if (m_SpawnPoints[i].m_Use == plFpsSpawnUse::Enemies)
      {
        m_iSelectedSpawn = (plInt32)i;
        break;
      }
    }
  }

  // the map follows the level; while a spawn point is dragged it keeps its scale, so the point stays under the pointer
  if (!m_bDraggingSpawn)
    FitMap();

  Resimulate();

  const plString sSignature = MakeSignature();
  if (sSignature != m_sSignature)
  {
    m_sSignature = sSignature;
    Invalidate();
  }

  PublishAll();
}

void plFpsWavesView::ReadLevel()
{
  using namespace FpsWavesDetail;

  m_LevelBoxes.Clear();

  if (m_pDocument == nullptr)
    return;

  // the grey boxes are the level's blockout: their footprints draw the map
  plDynamicArray<const plDocumentObject*> boxes;
  CollectComponentsByName(m_pDocument->GetObjectManager()->GetRootObject(), "plGreyBoxComponent", boxes);

  for (const plDocumentObject* pBox : boxes)
  {
    const plDocumentObject* pOwner = pBox->GetParent();
    if (pOwner == nullptr)
      continue;

    // every shape (box, ramp, stairs ...) fills the box of its extents, which is what the top view needs
    const plIReflectedTypeAccessor& a = pBox->GetTypeAccessor();
    const plVec3 vNeg(a.GetValue("SizeNegX").ConvertTo<float>(), a.GetValue("SizeNegY").ConvertTo<float>(), a.GetValue("SizeNegZ").ConvertTo<float>());
    const plVec3 vPos(a.GetValue("SizePosX").ConvertTo<float>(), a.GetValue("SizePosY").ConvertTo<float>(), a.GetValue("SizePosZ").ConvertTo<float>());

    m_LevelBoxes.PushBack(plFpsLevelMap::MakeBox(m_pDocument->GetGlobalTransform(pOwner), vNeg, vPos));
  }

  // the level's area: every box and every spawn point
  bool bAny = false;
  plVec2 vMin(0.0f), vMax(0.0f);

  auto add = [&](const plVec2& v)
  {
    vMin = bAny ? vMin.CompMin(v) : v;
    vMax = bAny ? vMax.CompMax(v) : v;
    bAny = true;
  };

  // the ground can reach far past the playable level: walls and obstacles decide the area, floors only without them
  // the ground is where the spawn points stand; without spawn points, the lowest top of a box
  m_fGroundZ = 0.0f;
  if (!m_SpawnPoints.IsEmpty())
  {
    m_fGroundZ = m_SpawnPoints[0].m_vPosition.z;
    for (const SpawnPoint& point : m_SpawnPoints)
      m_fGroundZ = plMath::Min(m_fGroundZ, point.m_vPosition.z);
  }
  else if (!m_LevelBoxes.IsEmpty())
  {
    m_fGroundZ = m_LevelBoxes[0].m_fTop;
    for (const plFpsLevelBox& box : m_LevelBoxes)
      m_fGroundZ = plMath::Min(m_fGroundZ, box.m_fTop);
  }

  bool bHasStanding = false;
  for (const plFpsLevelBox& box : m_LevelBoxes)
    bHasStanding = bHasStanding || box.GetKind(m_fGroundZ) != plFpsLevelBox::Kind::Floor;

  for (const plFpsLevelBox& box : m_LevelBoxes)
  {
    if (bHasStanding && box.GetKind(m_fGroundZ) == plFpsLevelBox::Kind::Floor)
      continue;

    for (const plVec2& v : box.m_vCorners)
      add(v);
  }

  for (const SpawnPoint& point : m_SpawnPoints)
    add(point.m_vPosition.GetAsVec2());

  if (!bAny)
  {
    vMin = plVec2(-10.0f);
    vMax = plVec2(10.0f);
  }

  m_vLevelMin = vMin;
  m_vLevelMax = vMax;
}

plString plFpsWavesView::MakeSignature() const
{
  // everything the document (not the drawings) shows
  plStringBuilder sGuid, s;
  plConversionUtils::ToString(m_GameMode, sGuid);
  s.SetFormat("{}|{}|{}|{}|{}|{}|{}", m_pDocument != nullptr, sGuid, m_sGameModeName, m_bGameModeSelected, m_bPlaying, m_iSelectedSpawn, m_SpawnPoints.GetCount());

  for (auto it = m_ModeValues.GetIterator(); it.IsValid(); ++it)
  {
    if (it.Value().CanConvertTo<plString>())
      s.AppendFormat("|{}={}", it.Key(), it.Value().ConvertTo<plString>());
  }

  for (const plFpsWave& w : m_Settings.m_Waves)
    s.AppendFormat("|{}:{}", w.m_sEnemyPrefab, w.m_uiCount);

  if (m_iSelectedSpawn >= 0)
    s.AppendFormat("|sp{}:{}", (int)m_SpawnPoints[m_iSelectedSpawn].m_Use, m_SpawnPoints[m_iSelectedSpawn].m_uiTeam);

  return s;
}

void plFpsWavesView::Resimulate()
{
  m_Settings.m_fKillInterval = m_fKillInterval;
  m_Settings.m_uiEnemySpawnPoints = m_EnemySpawnPoints.GetCount();
  plFpsWaveSimulation::Simulate(m_Settings, m_Timeline);

  // a changed match starts over: the playback stops and the playhead goes back to 0 s
  m_bPlaying = false;
  m_fPlayhead = 0.0;
}

//////////////////////////////////////////////////////////////////////////
// plFpsWavesView: edits

void plFpsWavesView::SetGameModeValue(plStringView sProperty, const plVariant& value, plStringView sUndoText)
{
  const plDocumentObject* pMode = GetGameModeComponent();
  if (pMode == nullptr)
    return;

  plObjectAccessorBase* pAccessor = m_pDocument->GetObjectAccessor();
  pAccessor->StartTransaction(sUndoText);

  if (pAccessor->SetValueByName(pMode, sProperty, value).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsWavesView::SetGameModeNumber(plStringView sProperty, double fValue)
{
  const plVariant current = GetModeValue(sProperty);
  plStringBuilder sUndo("Set ", sProperty);

  if (current.IsA<plTime>())
  {
    SetGameModeValue(sProperty, plTime::MakeFromSeconds(plMath::Max(0.0, fValue)), sUndo);
    return;
  }

  if (!current.IsValid())
    return;

  // integers round; the type stays the property's
  const bool bInteger = current.IsNumber() && !current.IsFloatingPoint();
  const plVariant value = plVariant(bInteger ? plMath::Round(fValue) : fValue).ConvertTo(current.GetType());
  SetGameModeValue(sProperty, value, sUndo);
}

void plFpsWavesView::SetWaveValue(plUInt32 uiWave, plStringView sProperty, const plVariant& value, plStringView sUndoText)
{
  const plDocumentObject* pMode = GetGameModeComponent();
  if (pMode == nullptr)
    return;

  plObjectAccessorBase* pAccessor = m_pDocument->GetObjectAccessor();
  pAccessor->StartTransaction(sUndoText);

  const plDocumentObject* pWave = pAccessor->GetChildObjectByName(pMode, "Waves", uiWave);
  if (pWave == nullptr || pAccessor->SetValueByName(pWave, sProperty, value).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsWavesView::SetSpawnValue(plUInt32 uiSpawn, plStringView sProperty, const plVariant& value, plStringView sUndoText)
{
  if (m_pDocument == nullptr || uiSpawn >= m_SpawnPoints.GetCount())
    return;

  plObjectAccessorBase* pAccessor = m_pDocument->GetObjectAccessor();
  const plDocumentObject* pComponent = pAccessor->GetObject(m_SpawnPoints[uiSpawn].m_Component);
  if (pComponent == nullptr)
    return;

  const plVariant current = pComponent->GetTypeAccessor().GetValue(sProperty);

  pAccessor->StartTransaction(sUndoText);
  if (pAccessor->SetValueByName(pComponent, sProperty, current.IsValid() ? value.ConvertTo(current.GetType()) : value).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsWavesView::AddWave()
{
  const plDocumentObject* pMode = GetGameModeComponent();
  if (pMode == nullptr)
    return;

  plObjectAccessorBase* pAccessor = m_pDocument->GetObjectAccessor();
  pAccessor->StartTransaction("Add Wave");

  plUuid guid;
  plStatus status = pAccessor->AddObjectByName(pMode, "Waves", -1, plGetStaticRTTI<plFpsWave>(), guid);

  // a new wave sends the same enemies as the last one
  if (status.Succeeded() && !m_Settings.m_Waves.IsEmpty())
  {
    if (const plDocumentObject* pWave = pAccessor->GetObject(guid))
      status = pAccessor->SetValueByName(pWave, "EnemyPrefab", m_Settings.m_Waves.PeekBack().m_sEnemyPrefab);
  }

  if (status.Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsWavesView::RemoveWave(plUInt32 uiWave)
{
  const plDocumentObject* pMode = GetGameModeComponent();
  if (pMode == nullptr)
    return;

  plObjectAccessorBase* pAccessor = m_pDocument->GetObjectAccessor();
  pAccessor->StartTransaction("Remove Wave");

  const plDocumentObject* pWave = pAccessor->GetChildObjectByName(pMode, "Waves", uiWave);
  if (pWave == nullptr || pAccessor->RemoveObject(pWave).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsWavesView::ShowPrefabMenu(plUInt32 uiWave)
{
  using namespace FpsWavesDetail;

  struct Entry
  {
    plString m_sName;
    plString m_sGuid;
  };

  plDynamicArray<Entry> prefabs;

  if (plAssetCurator* pCurator = plAssetCurator::GetSingleton())
  {
    auto pTable = pCurator->GetKnownSubAssets();
    for (auto it = pTable->GetIterator(); it.IsValid(); ++it)
    {
      const plSubAsset& asset = it.Value();
      if (asset.m_Data.m_sSubAssetsDocumentTypeName.GetView() != "Prefab")
        continue;

      plStringBuilder sGuid;
      plConversionUtils::ToString(it.Key(), sGuid);

      Entry& e = prefabs.ExpandAndGetRef();
      e.m_sName = asset.GetName();
      e.m_sGuid = sGuid;
    }
  }

  prefabs.Sort([](const Entry& a, const Entry& b)
    { return a.m_sName.Compare_NoCase(b.m_sName) < 0; });

  plEditorUiMenu menu;
  menu.AddHeader("EnemyPrefab");
  menu.AddAction("None", 0);

  s_PrefabMenu.Clear();
  s_PrefabMenu.PushBack(plString());

  for (const Entry& e : prefabs)
  {
    s_PrefabMenu.PushBack(e.m_sGuid);

    plEditorUiMenuItem& item = menu.AddAction(e.m_sName, s_PrefabMenu.GetCount() - 1);
    item.m_bCheckable = true;
    item.m_bChecked = uiWave < m_Settings.m_Waves.GetCount() && m_Settings.m_Waves[uiWave].m_sEnemyPrefab == e.m_sGuid;
  }

  if (prefabs.IsEmpty())
    menu.AddHeader("The project has no prefab assets");

  const plVec2 vPointer = GetSurface()->GetLastPointerPosition();
  ShowMenu(plRectFloat(vPointer.x, vPointer.y, 0, 0), menu, [this, uiWave](plUInt32 uiId)
    {
      if (uiId < s_PrefabMenu.GetCount())
        SetWaveValue(uiWave, "EnemyPrefab", s_PrefabMenu[uiId], "Set Wave EnemyPrefab"); });
}

void plFpsWavesView::ShowEnumMenu(plStringView sProperty, const plRTTI* pEnumType)
{
  const plInt64 iCurrent = GetModeValue(sProperty).ConvertTo<plInt64>();

  plEditorUiMenu menu;
  for (const plAbstractProperty* pProp : pEnumType->GetProperties())
  {
    if (pProp->GetCategory() != plPropertyCategory::Constant)
      continue;

    if (plStringView(pProp->GetPropertyName()).EndsWith("::Default"))
      continue;

    const plInt64 iValue = static_cast<const plAbstractConstantProperty*>(pProp)->GetConstant().ConvertTo<plInt64>();
    plEditorUiMenuItem& item = menu.AddAction(FpsWavesDetail::GetEnumName(pEnumType, iValue), (plUInt32)iValue);
    item.m_bCheckable = true;
    item.m_bChecked = iValue == iCurrent;
  }

  const plString sName = sProperty;
  const plVec2 vPointer = GetSurface()->GetLastPointerPosition();
  ShowMenu(plRectFloat(vPointer.x, vPointer.y, 0, 0), menu, [this, sName](plUInt32 uiId)
    { SetGameModeNumber(sName, (double)uiId); });
}

void plFpsWavesView::ShowUseMenu()
{
  if (m_iSelectedSpawn < 0)
    return;

  plEditorUiMenu menu;
  const plFpsSpawnUse::Enum uses[] = {plFpsSpawnUse::Players, plFpsSpawnUse::Enemies, plFpsSpawnUse::Both};
  for (plFpsSpawnUse::Enum use : uses)
  {
    plEditorUiMenuItem& item = menu.AddAction(FpsWavesDetail::GetUseName(use), (plUInt32)use);
    item.m_bCheckable = true;
    item.m_bChecked = m_SpawnPoints[m_iSelectedSpawn].m_Use == use;
  }

  const plUInt32 uiSpawn = (plUInt32)m_iSelectedSpawn;
  ShowMenu(GetControlRect("Waves.Spawn.Use"), menu, [this, uiSpawn](plUInt32 uiId)
    { SetSpawnValue(uiSpawn, "Use", plVariant((plInt64)uiId), "Set Spawn Point Use"); });
}

void plFpsWavesView::BeginSpawnDrag()
{
  if (m_pDocument == nullptr || m_bDraggingSpawn)
    return;

  m_pDocument->GetCommandHistory()->StartTransaction("Move Spawn Point");
  m_bDraggingSpawn = true;
}

void plFpsWavesView::DragSpawnTo(const plVec2& vSurface)
{
  if (!m_bDraggingSpawn || m_iSelectedSpawn < 0 || m_iSelectedSpawn >= (plInt32)m_SpawnPoints.GetCount())
    return;

  const plDocumentObject* pObject = m_pDocument->GetObjectManager()->GetObject(m_SpawnPoints[m_iSelectedSpawn].m_Object);
  if (pObject == nullptr)
    return;

  // the spawn point keeps its height; the map moves it in X and Y, to a tenth of a metre
  const plVec2 vWorld = MapToWorld(vSurface - m_vDragGrabOffset);

  plTransform t = m_pDocument->GetGlobalTransform(pObject);
  t.m_vPosition.x = plMath::RoundToMultiple(vWorld.x, 0.1f);
  t.m_vPosition.y = plMath::RoundToMultiple(vWorld.y, 0.1f);
  m_pDocument->SetGlobalTransform(pObject, t, TransformationChanges::Translation);
}

void plFpsWavesView::EndSpawnDrag(bool bCommit)
{
  if (!m_bDraggingSpawn)
    return;

  m_bDraggingSpawn = false;

  plCommandHistory* pHistory = m_pDocument != nullptr ? m_pDocument->GetCommandHistory() : nullptr;
  if (pHistory == nullptr || !pHistory->IsInTransaction())
    return;

  if (bCommit)
    pHistory->FinishTransaction();
  else
    pHistory->CancelTransaction();
}

void plFpsWavesView::TogglePlaying()
{
  m_bPlaying = !m_bPlaying;

  // Simulate starts over from the beginning unless it was paused part way
  if (m_bPlaying)
  {
    if (m_fPlayhead >= m_Timeline.m_fEnd)
      m_fPlayhead = 0.0;
    m_PlayStart = plTime::Now() - plTime::MakeFromSeconds(m_fPlayhead / m_fSpeed);
  }

  m_sSignature = MakeSignature();
  Invalidate();
}

//////////////////////////////////////////////////////////////////////////
// plFpsWavesView: building

void plFpsWavesView::BuildContent(plUiPanel* pRoot, const plVec2& vSize)
{
  using namespace plEditorUi;
  using namespace FpsWavesDetail;

  // the frame (title bar, header strips, lines) draws behind everything
  m_TitleRect = plRectFloat(0, 0, vSize.x, vSize.y);
  AddDrawList(pRoot, m_TitleRect, "Waves.Frame");

  // the title bar: the scene's name in the strong face
  {
    const plString sScene = m_pDocument != nullptr ? plStringBuilder(m_pDocument->GetDocumentPath()).GetFileNameAndExtension() : plStringView("No scene");
    const float fPill = MeasureText("SCENE", MinFontSize) + 14.0f;
    plUiText* pName = AddLabel(pRoot, plRectFloat(18 + fPill, 0, MeasureStrongText(sScene, FontSize - 1) + 6, s_fTitleHeight), sScene, Foreground(), FontSize - 1);
    pName->m_hFont = GetStrongFont();
  }

  const float fBodyTop = s_fTitleHeight;
  const float fMainWidth = plMath::Max(200.0f, vSize.x - s_fPropsWidth);
  const float fBodyHeight = plMath::Max(100.0f, vSize.y - fBodyTop);

  // the properties column
  BuildProperties(pRoot, plRectFloat(fMainWidth + 1, fBodyTop + s_fHeaderHeight, s_fPropsWidth - 1, fBodyHeight - s_fHeaderHeight));

  if (!m_GameMode.IsValid())
  {
    // the empty state fills the main area
    plUiPanel* pEmpty = Panel(pRoot);
    SetRect(pEmpty, plRectFloat(0, fBodyTop, fMainWidth, fBodyHeight));
    pEmpty->m_Color = plColorGammaUB(0, 0, 0, 0);
    if (m_pDocument == nullptr)
      EmptyState(pEmpty, Icon::Sequence, "No scene", "Open a level with an FPS Wave Spawner to edit its waves.");
    else
      EmptyState(pEmpty, Icon::Sequence, "No waves in this scene", "Add an FPS Wave Spawner to an object (next to the FPS Level), or select the object that has one.");

    m_MapRect = m_HudRect = m_SpawnInfoRect = m_TimelineRect = m_StatRect = plRectFloat(0, 0, 0, 0);
    PublishAll();
    return;
  }

  // the top row: the map (1.3 parts) beside the HUD preview and the spawn point (1 part)
  const float fMapWidth = plMath::Floor((fMainWidth - 1.0f) * 1.3f / 2.3f);
  const float fInfoX = fMapWidth + 1.0f;
  const float fInfoWidth = fMainWidth - fInfoX;

  const plUInt32 uiWaves = plMath::Max(1u, m_Settings.m_Waves.GetCount());
  const float fTimelineCanvas = s_fTimelineTop + uiWaves * s_fTimelineRow + 22.0f + s_fGraphHeight + 30.0f;
  const float fTimelineNeeded = s_fBarHeight + 12.0f + fTimelineCanvas;

  const float fMapWanted = plMath::Floor(fMapWidth * 2.0f / 3.0f);
  const float fMapRoom = fBodyHeight - s_fHeaderHeight - 1.0f - fTimelineNeeded;
  const float fMapHeight = plMath::Max(160.0f, plMath::Min(fMapWanted, fMapRoom));

  m_MapRect = plRectFloat(0, fBodyTop + s_fHeaderHeight, fMapWidth, fMapHeight);
  m_HudRect = plRectFloat(fInfoX, fBodyTop + s_fHeaderHeight, fInfoWidth, 76.0f);

  const float fTopRowBottom = m_MapRect.y + m_MapRect.height;
  m_SpawnInfoRect = plRectFloat(fInfoX, m_HudRect.y + m_HudRect.height + 4.0f, fInfoWidth, plMath::Max(40.0f, fTopRowBottom - m_HudRect.y - m_HudRect.height - 4.0f));

  const float fBarY = fTopRowBottom + 1.0f;
  m_TimelineRect = plRectFloat(6, fBarY + s_fBarHeight + 6.0f, fMainWidth - 12.0f, plMath::Max(fTimelineCanvas, fBodyTop + fBodyHeight - fBarY - s_fBarHeight - 12.0f));

  AddDrawList(pRoot, m_MapRect, "Waves.Map");
  AddDrawList(pRoot, m_HudRect, "Waves.Hud");
  AddDrawList(pRoot, m_SpawnInfoRect, "Waves.SpawnInfo");
  AddDrawList(pRoot, m_TimelineRect, "Waves.Timeline");

  BuildSpawnInfo(pRoot, m_SpawnInfoRect);
  BuildTimelineBar(pRoot, plRectFloat(0, fBarY, fMainWidth, s_fBarHeight));

  if (!m_bDraggingSpawn)
    FitMap();

  PublishAll();
}

void plFpsWavesView::BuildTimelineBar(plUiPanel* pRoot, const plRectFloat& rect)
{
  using namespace plEditorUi;
  using namespace FpsWavesDetail;

  float x = rect.x + 10.0f;
  const float y = rect.y + (rect.height - ControlHeight) * 0.5f;
  const bool bCanSimulate = !m_Timeline.m_bWavesUnused;

  const float fSimulate = PushButtonWidth("Simulate", false, ButtonStyle::Primary);
  plUiButton* pSimulate = AddButton(pRoot, plRectFloat(x, y, fSimulate, ControlHeight), "Waves.Simulate", m_bPlaying ? "Stop" : "Simulate", "Plays the timeline with the HUD objective line and the enemies on the map.", [this]()
    { TogglePlaying(); },
    bCanSimulate, true);

  // the primary action in the selection blue, as every FPS tool window
  if (pSimulate != nullptr && bCanSimulate)
  {
    pSimulate->m_Color = plColorGammaUB(0x2d, 0x4e, 0x7d);
    pSimulate->m_HoverColor = plColorGammaUB(0x3d, 0x6f, 0xb8);
    if (!pSimulate->m_Children.IsEmpty())
    {
      if (plUiText* pCaption = plDynamicCast<plUiText*>(pSimulate->m_Children[0]))
        pCaption->m_Color = plEditorUi::Foreground();
    }
  }
  x += fSimulate + 8.0f;

  const float fSpeedLabel = MeasureText("Speed", FontSize - 1) + 5.0f;
  AddLabel(pRoot, plRectFloat(x, rect.y, fSpeedLabel, rect.height), "Speed", Muted());
  x += fSpeedLabel;

  plStringBuilder sSpeed;
  sSpeed.SetFormat("{}x", m_fSpeed);
  AddDropdown(pRoot, plRectFloat(x, y, 56.0f, ControlHeight), "Waves.Speed", sSpeed, "Playback speed of Simulate.", [this]()
    {
      plEditorUiMenu menu;
      const double speeds[] = {2.0, 4.0, 8.0};
      for (plUInt32 i = 0; i < PL_ARRAY_SIZE(speeds); ++i)
      {
        plStringBuilder s;
        s.SetFormat("{}x", speeds[i]);
        plEditorUiMenuItem& item = menu.AddAction(s, i);
        item.m_bCheckable = true;
        item.m_bChecked = speeds[i] == m_fSpeed;
      }

      ShowMenu(GetControlRect("Waves.Speed"), menu, [this](plUInt32 uiId)
        {
          const double speeds[] = {2.0, 4.0, 8.0};
          if (uiId >= PL_ARRAY_SIZE(speeds))
            return;

          // the playhead stays where it is
          m_fSpeed = speeds[uiId];
          m_PlayStart = plTime::Now() - plTime::MakeFromSeconds(m_fPlayhead / m_fSpeed);
          Invalidate(); }); });
  x += 64.0f;

  // the enemy the stand-in combat kills: the first wave's prefab
  plStringBuilder sKill;
  sKill.SetFormat("Player kills one {} every", m_Settings.m_Waves.IsEmpty() ? plString("enemy") : GetAssetName(m_Settings.m_Waves[0].m_sEnemyPrefab));
  const float fKill = MeasureText(sKill, FontSize - 1) + 5.0f;
  AddLabel(pRoot, plRectFloat(x, rect.y, fKill, rect.height), sKill, Muted());
  x += fKill;

  AddNumberField(pRoot, plRectFloat(x, y, 56.0f, ControlHeight), "Waves.KillEvery", plFpsPanelUi::FormatNumber(m_fKillInterval), "",
    "The simulation's stand-in for combat: the oldest enemy alive dies this often.", [this](const plString& sText)
    {
      double f = 0.0;
      if (plFpsPanelUi::ParseNumber(sText, f))
      {
        m_fKillInterval = plMath::Clamp(f, 0.3, 10.0);
        Resimulate();
        PublishAll();
      }
      Invalidate(); });
  x += 60.0f;

  AddLabel(pRoot, plRectFloat(x, rect.y, 14.0f, rect.height), "s", Muted());
  x += 18.0f;

  m_StatRect = plRectFloat(x, rect.y, plMath::Max(10.0f, rect.x + rect.width - x - 10.0f), rect.height);
  AddDrawList(pRoot, m_StatRect, "Waves.Stat");
}

void plFpsWavesView::BuildSpawnInfo(plUiPanel* pRoot, const plRectFloat& rect)
{
  using namespace plEditorUi;
  using namespace FpsWavesDetail;

  if (m_iSelectedSpawn < 0 || m_iSelectedSpawn >= (plInt32)m_SpawnPoints.GetCount())
    return;

  const SpawnPoint& point = m_SpawnPoints[m_iSelectedSpawn];

  // the rows below the group header: Use and Team, as the properties
  const float fRight = rect.x + rect.width - 10.0f;
  const float fControlX = fRight - s_fSuffixWidth - 6.0f - s_fControlWidth;
  const float fUseY = rect.y + 30.0f;

  AddLabel(pRoot, plRectFloat(rect.x + 10, fUseY, fControlX - rect.x - 16, s_fPropRow), "Use", Muted(), MinFontSize + 1);
  AddDropdown(pRoot, plRectFloat(fControlX, fUseY + 1, s_fControlWidth + 6 + s_fSuffixWidth, ControlHeight - 2), "Waves.Spawn.Use", GetUseName(point.m_Use), "Who spawns here.", [this]()
    { ShowUseMenu(); });

  const float fTeamY = fUseY + s_fPropRow;
  AddLabel(pRoot, plRectFloat(rect.x + 10, fTeamY, fControlX - rect.x - 16, s_fPropRow), "Team", Muted(), MinFontSize + 1);

  plStringBuilder sTeam;
  sTeam.SetFormat("{}", point.m_uiTeam);
  const plUInt32 uiSpawn = (plUInt32)m_iSelectedSpawn;
  AddNumberField(pRoot, plRectFloat(fControlX, fTeamY + 1, s_fControlWidth, ControlHeight - 2), "Waves.Spawn.Team", sTeam, "", "The team of the players spawned here.", [this, uiSpawn](const plString& sText)
    {
      double f = 0.0;
      if (plFpsPanelUi::ParseNumber(sText, f))
        SetSpawnValue(uiSpawn, "Team", plVariant((plInt64)plMath::Clamp(plMath::Round(f), 0.0, 65535.0)), "Set Spawn Point Team");
      Invalidate(); });
}

void plFpsWavesView::BuildProperties(plUiPanel* pRoot, const plRectFloat& rect)
{
  using namespace plEditorUi;
  using namespace FpsWavesDetail;

  plUiScrollView* pList = PL_DEFAULT_NEW(plUiScrollView);
  pRoot->m_Children.PushBack(pList);
  pList->m_sName = "Waves.Properties";
  SetRect(pList, rect);
  pList->m_Direction = plUiStackDirection::Vertical;
  pList->m_Alignment = plUiStackAlignment::Stretch;
  pList->m_fSpacing = 0.0f;
  pList->m_vPadding = plVec4(0, 0, ScrollbarGutter, 8);
  pList->m_Color = plColorGammaUB(0, 0, 0, 0);
  pList->m_bClipChildren = true;

  const float fWidth = rect.width - ScrollbarGutter;
  const float fControlX = fWidth - 10.0f - s_fSuffixWidth - 6.0f - s_fControlWidth;

  if (!m_GameMode.IsValid())
  {
    plUiPanel* pRow = ListRow(pList, 60.0f);
    WrappedText(pRow, m_pDocument == nullptr ? "Open a scene to edit its waves." : "Add an FPS Wave Spawner to the level, or select the object that has one.", plRectFloat(10, 8, fWidth - 20, 48), Dim(), FontSize - 2);
    return;
  }

  auto label = [&](plUiPanel* pRow, plStringView sLabel, float fIndent = 10.0f)
  { AddLabel(pRow, plRectFloat(fIndent, 0, fControlX - fIndent - 6.0f, s_fPropRow), sLabel, Muted(), MinFontSize + 1); };

  auto numberRow = [&](plStringView sProperty, plStringView sSuffix, plUInt32 uiDecimals)
  {
    plUiPanel* pRow = ListRow(pList, s_fPropRow);
    label(pRow, sProperty);

    plStringBuilder sName("Waves.Prop.", sProperty);
    const plString sProp = sProperty;
    AddNumberField(pRow, plRectFloat(fControlX, 1, s_fControlWidth, ControlHeight - 2), sName, plFpsPanelUi::FormatNumber(GetModeNumber(sProperty), uiDecimals), "", sProperty, [this, sProp](const plString& sText)
      {
        double f = 0.0;
        if (plFpsPanelUi::ParseNumber(sText, f))
          SetGameModeNumber(sProp, f);
        Invalidate(); });

    if (!sSuffix.IsEmpty())
      AddLabel(pRow, plRectFloat(fControlX + s_fControlWidth + 6, 0, s_fSuffixWidth, s_fPropRow), sSuffix, Dim(), MinFontSize + 1);
  };

  auto enumRow = [&](plStringView sProperty, const plRTTI* pEnumType)
  {
    plUiPanel* pRow = ListRow(pList, s_fPropRow);
    label(pRow, sProperty);

    plStringBuilder sName("Waves.Prop.", sProperty);
    const plString sProp = sProperty;
    AddDropdown(pRow, plRectFloat(fControlX, 1, s_fControlWidth + 6 + s_fSuffixWidth, ControlHeight - 2), sName, GetEnumName(pEnumType, GetModeValue(sProperty).ConvertTo<plInt64>()), sProperty, [this, sProp, pEnumType]()
      { ShowEnumMenu(sProp, pEnumType); });
  };

  auto boolRow = [&](plStringView sProperty)
  {
    plUiPanel* pRow = ListRow(pList, s_fPropRow);
    label(pRow, sProperty);

    plStringBuilder sName("Waves.Prop.", sProperty);
    const plString sProp = sProperty;
    const bool bValue = GetModeValue(sProperty).ConvertTo<bool>();
    AddCheck(pRow, plRectFloat(fControlX, 1, ControlHeight, ControlHeight - 2), sName, "", bValue, sProperty, [this, sProp, bValue]()
      {
        plStringBuilder sUndo("Set ", sProp);
        SetGameModeValue(sProp, !bValue, sUndo); });
  };

  // a Wave Spawner: the rules belong to the Game Mode asset, shown here as they are
  if (m_bSpawnerTarget)
  {
    auto valueRow = [&](plStringView sProperty, plStringView sSuffix, plUInt32 uiDecimals)
    {
      plUiPanel* pRow = ListRow(pList, s_fPropRow);
      label(pRow, sProperty);

      plStringBuilder sValue = GetModeValue(sProperty).IsValid() ? plStringView(plFpsPanelUi::FormatNumber(GetModeNumber(sProperty), uiDecimals)) : plStringView("-");
      if (!sSuffix.IsEmpty() && GetModeValue(sProperty).IsValid())
        sValue.Append(" ", sSuffix);
      AddLabel(pRow, plRectFloat(fControlX, 0, fWidth - fControlX - 10, s_fPropRow), sValue, Muted(), MinFontSize + 1, true);
    };

    {
      plUiPanel* pRow = ListRow(pList, 44.0f);
      plStringBuilder sText;
      if (m_sModeAsset.IsEmpty())
        sText = "The level names no game mode: give its FPS Level a Game Mode Override or a Supported Mode.";
      else
        sText.SetFormat("Rules from the Game Mode asset {}. Edit them there; the waves below belong to this level.", m_sModeName.IsEmpty() ? plStringView("(missing)") : m_sModeName.GetView());
      WrappedText(pRow, sText, plRectFloat(10, 4, fWidth - 20, 38), Muted(), FontSize - 2);
    }

    if (!m_sModeAsset.IsEmpty())
    {
      plUiPanel* pRow = ListRow(pList, s_fPropRow + 4.0f);
      const plString sAsset = m_sModeAsset;
      AddButton(pRow, plRectFloat(10, 3, PushButtonWidth("Open game mode"), ControlHeight - 2), "Waves.OpenMode", "Open game mode", "Opens the level's Game Mode asset.", [sAsset]()
        {
          if (auto pAsset = plAssetCurator::GetSingleton()->FindSubAsset(sAsset); pAsset.isValid())
            plEditorApp::GetSingleton()->OpenDocumentQueued(pAsset->m_pAssetInfo->m_Path.GetAbsolutePath()); });
    }

    GroupHeader(pList, fWidth, "Rules", plFpsPanelUi::Gameplay());
    valueRow("RespawnDelay", "s", 2);
    valueRow("Lives", "", 0);
    valueRow("TimeLimit", "s", 2);
    valueRow("WaveDelay", "s", 2);
    valueRow("SpawnInterval", "s", 3);
    valueRow("MaxAlive", "", 0);
    valueRow("EnemyTeam", "", 0);

    plStringBuilder sUnused;
    if (m_Settings.m_Rules != plFpsGameRules::Waves)
      sUnused = "unused: the mode plays no waves";
    GroupHeader(pList, fWidth, "Waves", plFpsPanelUi::Ai(), sUnused);
  }
  else
  {
    enumRow("Rules", plGetStaticRTTI<plFpsGameRules>());
  }

  // the deprecated game mode component keeps its rules on the component
  if (!m_bSpawnerTarget)
  {
    GroupHeader(pList, fWidth, "Players", plFpsPanelUi::Gameplay());
    numberRow("RespawnDelay", "s", 2);
    numberRow("Lives", "", 0);
    enumRow("SpawnSelection", plGetStaticRTTI<plFpsSpawnSelection>());
    boolRow("SpawnPlayersAtStart");
    boolRow("FriendlyFire");

    GroupHeader(pList, fWidth, "Score", plFpsPanelUi::Gameplay());
    numberRow("KillScore", "", 0);
    numberRow("HeadshotBonus", "", 0);
    numberRow("ScoreLimit", "", 0);
    numberRow("TimeLimit", "s", 2);

    plStringBuilder sUnused;
    if (m_Settings.m_Rules != plFpsGameRules::Waves)
      sUnused.SetFormat("unused by {}", GetEnumName(plGetStaticRTTI<plFpsGameRules>(), (plInt64)m_Settings.m_Rules));
    GroupHeader(pList, fWidth, "Waves", plFpsPanelUi::Ai(), sUnused);
  }

  // the Waves array: one row per element, the prefab, the count and a remove button
  {
    plUiPanel* pRow = ListRow(pList, s_fPropRow);
    label(pRow, "Waves");

    plStringBuilder sCount;
    sCount.SetFormat("{} elements", m_Settings.m_Waves.GetCount());
    AddLabel(pRow, plRectFloat(fControlX, 0, fWidth - fControlX - 10, s_fPropRow), sCount, Dim(), MinFontSize + 1, true);
  }

  for (plUInt32 i = 0; i < m_Settings.m_Waves.GetCount(); ++i)
  {
    const plFpsWave& wave = m_Settings.m_Waves[i];
    plUiPanel* pRow = ListRow(pList, s_fPropRow);

    // [i] | prefab | count | remove, as the mockup's wave rows
    const float fIndexX = 18.0f;
    const float fRemoveX = fWidth - 10.0f - 22.0f;
    const float fCountX = fRemoveX - 5.0f - 52.0f;
    const float fPrefabX = fIndexX + 22.0f + 5.0f;
    const float fPrefabWidth = plMath::Max(40.0f, fCountX - 5.0f - fPrefabX);

    plStringBuilder sIndex, sName;
    sIndex.SetFormat("[{}]", i);
    AddLabel(pRow, plRectFloat(fIndexX, 0, 24, s_fPropRow), sIndex, Dim(), MinFontSize + 1, true);

    sName.SetFormat("Waves.Prefab.{}", i);
    AddDropdown(pRow, plRectFloat(fPrefabX, 2, fPrefabWidth, ControlHeight - 3), sName, GetAssetName(wave.m_sEnemyPrefab), "EnemyPrefab: the prefab this wave spawns.", [this, i]()
      { ShowPrefabMenu(i); });

    sName.SetFormat("Waves.Count.{}", i);
    plStringBuilder sCount;
    sCount.SetFormat("{}", wave.m_uiCount);
    AddNumberField(pRow, plRectFloat(fCountX, 2, 52.0f, ControlHeight - 3), sName, sCount, "", "Count: how many enemies the wave spawns.", [this, i](const plString& sText)
      {
        double f = 0.0;
        if (plFpsPanelUi::ParseNumber(sText, f))
          SetWaveValue(i, "Count", plVariant(static_cast<plUInt32>(plMath::Clamp(plMath::Round(f), 1.0, 1000.0))), "Set Wave Count");
        Invalidate(); });

    sName.SetFormat("Waves.Remove.{}", i);
    AddIconButton(pRow, plRectFloat(fRemoveX, 2, 22.0f, ControlHeight - 3), sName, plEditorUi::Icon::Remove, "Removes the wave.", [this, i]()
      { Defer([this, i]()
          { RemoveWave(i); }); });
  }

  {
    plUiPanel* pRow = ListRow(pList, s_fPropRow + 4.0f);
    AddButton(pRow, plRectFloat(18, 3, PushButtonWidth("Add wave"), ControlHeight - 2), "Waves.Add", "Add wave", "Adds a wave with the last wave's enemy prefab.", [this]()
      { Defer([this]()
          { AddWave(); }); });
  }

  if (!m_bSpawnerTarget)
  {
    numberRow("WaveDelay", "s", 2);
    numberRow("SpawnInterval", "s", 3);
    numberRow("MaxAlive", "", 0);
    numberRow("EnemyTeam", "", 0);
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsWavesView: input and playback

void plFpsWavesView::OnViewUpdate()
{
  if (m_bModelDirty)
  {
    m_bModelDirty = false;
    ReadModel();
  }

  if (m_bPlaying)
  {
    m_fPlayhead = (plTime::Now() - m_PlayStart).GetSeconds() * m_fSpeed;

    if (m_fPlayhead >= m_Timeline.m_fEnd)
    {
      m_fPlayhead = m_Timeline.m_fEnd;
      m_bPlaying = false;
      m_sSignature = MakeSignature();
      Invalidate();
    }

    PublishMap();
    PublishTimeline();
    PublishHud();
    RequestRedraw();
  }
}

double plFpsWavesView::TimelineTimeAt(float fSurfaceX) const
{
  const float fTracks = m_TimelineRect.width - FpsWavesDetail::s_fTimelineLabel - 12.0f;
  const double fSpan = plMath::Max(10.0, m_Timeline.m_fEnd + 2.0);
  return (fSurfaceX - m_TimelineRect.x - FpsWavesDetail::s_fTimelineLabel) / plMath::Max(1.0f, fTracks) * fSpan;
}

void plFpsWavesView::OnViewPointer(const plEditorUiPointerEvent& e)
{
  using Type = plEditorUiPointerEvent::Type;

  if (e.m_Type == Type::Press && e.m_Button == plEditorUiPointerEvent::Button::Left)
  {
    if (m_MapRect.Contains(e.m_vPosition))
    {
      m_iPressedSpawn = PickSpawnPoint(e.m_vPosition);
      if (m_iPressedSpawn >= 0 && m_iPressedSpawn != m_iSelectedSpawn)
      {
        // the spawn point's rows beside the map follow the selection
        m_iSelectedSpawn = m_iPressedSpawn;
        m_sSignature = MakeSignature();
        Invalidate();
      }

      if (m_iPressedSpawn >= 0)
        m_vDragGrabOffset = e.m_vPosition - WorldToMap(m_SpawnPoints[m_iSelectedSpawn].m_vPosition);

      PublishMap();
      PublishSpawnInfo();
    }
    else if (m_TimelineRect.Contains(e.m_vPosition) && !m_Timeline.m_bWavesUnused)
    {
      // scrubbing: the playhead follows the pointer
      m_bPlaying = false;
      m_bScrubbing = true;
      m_fPlayhead = plMath::Clamp(TimelineTimeAt(e.m_vPosition.x), 0.0, m_Timeline.m_fEnd);
      PublishAll();
    }
    return;
  }

  if (e.m_Type == Type::DragStart && m_iPressedSpawn >= 0)
  {
    BeginSpawnDrag();
    DragSpawnTo(e.m_vPosition);
  }
  else if (e.m_Type == Type::DragMove && m_bDraggingSpawn)
  {
    DragSpawnTo(e.m_vPosition);
  }
  else if (e.m_Type == Type::DragMove && m_bScrubbing)
  {
    m_fPlayhead = plMath::Clamp(TimelineTimeAt(e.m_vPosition.x), 0.0, m_Timeline.m_fEnd);
    PublishAll();
  }
  else if (e.m_Type == Type::Drop && m_bDraggingSpawn)
  {
    EndSpawnDrag(true);
  }
  else if (e.m_Type == Type::DragCancel && m_bDraggingSpawn)
  {
    EndSpawnDrag(false);
  }

  if (e.m_Type == Type::Release || e.m_Type == Type::Drop || e.m_Type == Type::DragCancel)
  {
    m_iPressedSpawn = -1;
    m_bScrubbing = false;

    if (!m_bDraggingSpawn)
      PublishAll();
  }
}

float plFpsWavesView::GetMarkerScale() const
{
  // the mockup draws its markers on a 600 unit wide map
  return plMath::Clamp(m_MapRect.width / 600.0f, 0.8f, 1.4f);
}

plInt32 plFpsWavesView::PickSpawnPoint(const plVec2& vSurface) const
{
  plInt32 iBest = -1;
  float fBest = FpsWavesDetail::s_fPickRadius * GetMarkerScale();

  for (plUInt32 i = 0; i < m_SpawnPoints.GetCount(); ++i)
  {
    const float fDistance = (WorldToMap(m_SpawnPoints[i].m_vPosition) - vSurface).GetLength();
    if (fDistance <= fBest)
    {
      fBest = fDistance;
      iBest = (plInt32)i;
    }
  }

  return iBest;
}

//////////////////////////////////////////////////////////////////////////
// plFpsWavesView: the map

void plFpsWavesView::FitMap()
{
  if (m_MapRect.width <= 0.0f || m_MapRect.height <= 0.0f)
    return;

  // the level fills the map, with room for the spawn point names at the edges
  const plVec2 vExtent = m_vLevelMax - m_vLevelMin;
  m_vMapCenter = (m_vLevelMin + m_vLevelMax) * 0.5f;
  m_fMapScale = plFpsLevelMap::FitScale(m_vLevelMin, m_vLevelMax, plVec2(m_MapRect.width, m_MapRect.height), 22.0f);

  // about ten squares across the map
  m_fGridStep = plFpsLevelMap::ChooseGridStep(m_MapRect.width / m_fMapScale);

  PL_IGNORE_UNUSED(vExtent);
}

plVec2 plFpsWavesView::WorldToMap(const plVec3& vWorld) const
{
  // top view: X to the right, Y up
  const plVec2 vCenter(m_MapRect.x + m_MapRect.width * 0.5f, m_MapRect.y + m_MapRect.height * 0.5f);
  return plVec2(vCenter.x + (vWorld.x - m_vMapCenter.x) * m_fMapScale, vCenter.y - (vWorld.y - m_vMapCenter.y) * m_fMapScale);
}

plVec2 plFpsWavesView::MapToWorld(const plVec2& vSurface) const
{
  const plVec2 vCenter(m_MapRect.x + m_MapRect.width * 0.5f, m_MapRect.y + m_MapRect.height * 0.5f);
  return plVec2(m_vMapCenter.x + (vSurface.x - vCenter.x) / m_fMapScale, m_vMapCenter.y - (vSurface.y - vCenter.y) / m_fMapScale);
}

void plFpsWavesView::PublishAll()
{
  if (!IsReady())
    return;

  PublishTitle();
  PublishMap();
  PublishSpawnInfo();
  PublishTimeline();
  PublishHud();
  PublishStat();
}

void plFpsWavesView::PublishTitle()
{
  using namespace plEditorUi;
  using namespace FpsWavesDetail;

  plUiDrawListWriter w;
  const plVec2 vSize = GetSurface()->GetLogicalSize();
  const float fMainWidth = plMath::Max(200.0f, vSize.x - s_fPropsWidth);

  w.Rect(plRectFloat(0, 0, vSize.x, vSize.y), plEditorUi::Surface());

  // the title bar: the pill, the scene's name (a label on top) and what the panel edits
  w.Rect(plRectFloat(0, 0, vSize.x, s_fTitleHeight), S0());
  w.Line(plVec2(0, s_fTitleHeight - 0.5f), plVec2(vSize.x, s_fTitleHeight - 0.5f), Line1());

  const float fPill = MeasureText("SCENE", MinFontSize) + 14.0f;
  w.Rect(plRectFloat(10, 7, fPill, 16), plFpsPanelUi::Gameplay(), 3.0f);
  w.Text(plRectFloat(10, 7, fPill, 16), "SCENE", plColorGammaUB(0x11, 0x11, 0x11), MinFontSize, plUiTextHAlign::Center);

  if (m_pDocument != nullptr)
  {
    const plString sScene = plStringBuilder(m_pDocument->GetDocumentPath()).GetFileNameAndExtension();
    const float fName = MeasureStrongText(sScene, FontSize - 1) + 6.0f;

    plStringBuilder s;
    if (m_GameMode.IsValid() && m_bSpawnerTarget)
      s.SetFormat("\xC2\xB7 {} object \xC2\xB7 FPS Wave Spawner \xC2\xB7 {}", m_sGameModeName, m_sModeName.IsEmpty() ? plStringView("no game mode") : m_sModeName.GetView());
    else if (m_GameMode.IsValid())
      s.SetFormat("\xC2\xB7 {} object \xC2\xB7 plFpsGameModeComponent (deprecated)", m_sGameModeName);
    else
      s = "\xC2\xB7 no FPS Wave Spawner";
    w.Text(plRectFloat(18 + fPill + fName + 6, 0, vSize.x, s_fTitleHeight), s, Muted(), FontSize - 1);
  }

  // the properties column
  w.Rect(plRectFloat(fMainWidth, s_fTitleHeight, vSize.x - fMainWidth, vSize.y - s_fTitleHeight), S0());
  w.Line(plVec2(fMainWidth + 0.5f, s_fTitleHeight), plVec2(fMainWidth + 0.5f, vSize.y), Line1());
  HeaderStrip(w, plRectFloat(fMainWidth + 1, s_fTitleHeight, vSize.x - fMainWidth - 1, s_fHeaderHeight), "Properties");

  if (m_MapRect.width > 0.0f)
  {
    // the top row's headers, the info column and the lines between the parts
    HeaderStrip(w, plRectFloat(0, s_fTitleHeight, m_MapRect.width, s_fHeaderHeight), "Level \xC2\xB7 top view \xC2\xB7 drag spawn points");
    w.Rect(plRectFloat(m_HudRect.x, s_fTitleHeight, m_HudRect.width, m_MapRect.y + m_MapRect.height - s_fTitleHeight), S0());
    HeaderStrip(w, plRectFloat(m_HudRect.x, s_fTitleHeight, m_HudRect.width, s_fHeaderHeight), "HUD preview \xC2\xB7 FpsHud.Objective 460x40");
    w.Line(plVec2(m_MapRect.width + 0.5f, s_fTitleHeight), plVec2(m_MapRect.width + 0.5f, m_MapRect.y + m_MapRect.height), Line1());

    // the timeline: its bar and its canvas
    const float fBarY = m_MapRect.y + m_MapRect.height;
    w.Line(plVec2(0, fBarY + 0.5f), plVec2(fMainWidth, fBarY + 0.5f), Line1());
    w.Rect(plRectFloat(0, fBarY + 1, fMainWidth, s_fBarHeight), S0());
    w.Line(plVec2(0, fBarY + 1 + s_fBarHeight - 0.5f), plVec2(fMainWidth, fBarY + 1 + s_fBarHeight - 0.5f), Line1());
    w.Rect(plRectFloat(0, fBarY + 1 + s_fBarHeight, fMainWidth, vSize.y - fBarY - 1 - s_fBarHeight), Canvas());
  }

  Publish(w, "Waves.Frame");
}

void plFpsWavesView::PublishMap()
{
  using namespace plEditorUi;
  using namespace FpsWavesDetail;

  if (m_MapRect.width <= 0.0f)
    return;

  plUiDrawListWriter w;
  const plRectFloat local(0, 0, m_MapRect.width, m_MapRect.height);
  const plVec2 vOrigin(m_MapRect.x, m_MapRect.y);
  const float k = GetMarkerScale();

  w.Rect(local, plFpsPanelUi::Mix(Canvas(), S0(), 0.35f));
  w.PushClip(local);

  // the level: floors, then obstacles, then walls
  const plColorGammaUB floorFill = plFpsPanelUi::Mix(Canvas(), S1(), 0.45f);
  const plColorGammaUB obstacleFill = plFpsPanelUi::Mix(S0(), S1(), 0.6f);
  const plColorGammaUB wallFill = plFpsPanelUi::Mix(S1(), Line1(), 0.35f);

  for (plFpsLevelBox::Kind kind : {plFpsLevelBox::Kind::Floor, plFpsLevelBox::Kind::Obstacle, plFpsLevelBox::Kind::Wall})
  {
    for (const plFpsLevelBox& box : m_LevelBoxes)
    {
      if (box.GetKind(m_fGroundZ) != kind)
        continue;

      plVec2 p[4];
      for (plUInt32 i = 0; i < 4; ++i)
        p[i] = WorldToMap(plVec3(box.m_vCorners[i].x, box.m_vCorners[i].y, 0)) - vOrigin;

      const plVec2 tris[] = {p[0], p[1], p[2], p[0], p[2], p[3]};
      const plColorGammaUB fill = kind == plFpsLevelBox::Kind::Floor ? floorFill : kind == plFpsLevelBox::Kind::Wall ? wallFill
                                                                                                                       : obstacleFill;
      w.Triangles(plUiPoints(plMakeArrayPtr(tris)), fill);

      if (kind != plFpsLevelBox::Kind::Floor)
      {
        const plVec2 outline[] = {p[0], p[1], p[2], p[3], p[0]};
        w.Polyline(plUiPoints(plMakeArrayPtr(outline)), kind == plFpsLevelBox::Kind::Wall ? Line1() : plFpsPanelUi::Mix(S1(), Line1(), 0.6f));
      }
    }
  }

  // the grid, as the mockup: a vertical line every square, aligned to world metres
  const plColorGammaUB grid = plFpsPanelUi::WithAlpha(Line1(), 110);
  const plVec2 vWorldMin = MapToWorld(vOrigin + plVec2(0, local.height));
  const plVec2 vWorldMax = MapToWorld(vOrigin + plVec2(local.width, 0));

  for (float x = plMath::Floor(vWorldMin.x / m_fGridStep) * m_fGridStep; x <= vWorldMax.x; x += m_fGridStep)
  {
    const float sx = WorldToMap(plVec3(x, 0, 0)).x - vOrigin.x;
    w.Line(plVec2(sx, 0), plVec2(sx, local.height), grid);
  }

  w.Text(plRectFloat(10, local.height - 18, local.width - 20, 16), plFpsLevelMap::FormatScale(m_vLevelMax - m_vLevelMin, m_fGridStep), Dim(), MinFontSize);

  if (m_SpawnPoints.IsEmpty())
    w.Text(local, "No plFpsSpawnPointComponent in this scene", Muted(), FontSize - 1, plUiTextHAlign::Center);

  // the simulated enemies walk from their spawn point towards the first player spawn
  if (m_bPlaying || m_fPlayhead > 0.0)
  {
    plInt32 iPlayer = -1;
    for (plUInt32 i = 0; i < m_SpawnPoints.GetCount() && iPlayer < 0; ++i)
    {
      if (plFpsSpawnCheck::AllowsPlayers(m_SpawnPoints[i].m_Use))
        iPlayer = (plInt32)i;
    }

    for (plUInt32 i = 0; i < m_Timeline.m_Enemies.GetCount(); ++i)
    {
      const plFpsWaveTimeline::Enemy& e = m_Timeline.m_Enemies[i];
      if (e.m_fSpawn > m_fPlayhead || (e.m_fDeath >= 0.0 && e.m_fDeath <= m_fPlayhead) || e.m_uiSpawnPoint >= m_EnemySpawnPoints.GetCount())
        continue;

      const plUInt32 uiPoint = m_EnemySpawnPoints[e.m_uiSpawnPoint];
      const plVec3 vFrom = m_SpawnPoints[uiPoint].m_vPosition;
      const plVec3 vTo = iPlayer >= 0 ? m_SpawnPoints[iPlayer].m_vPosition : vFrom;

      const float t = plMath::Min(1.0f, (float)(m_fPlayhead - e.m_fSpawn) / 10.0f) * 0.55f;
      const plVec2 vJitter((float)((i * 37) % 30) - 15.0f, (float)((i * 53) % 30) - 15.0f);
      const plVec2 p = WorldToMap(plMath::Lerp(vFrom, vTo, t)) - vOrigin + vJitter * k;
      w.Circle(p, 5.0f * k, plFpsPanelUi::WithAlpha(plFpsPanelUi::Ai(), 230));
    }
  }

  for (plUInt32 i = 0; i < m_SpawnPoints.GetCount(); ++i)
  {
    const SpawnPoint& point = m_SpawnPoints[i];
    const plVec2 p = WorldToMap(point.m_vPosition) - vOrigin;
    const plColorGammaUB color = GetUseColor(point.m_Use);

    if ((plInt32)i == m_iSelectedSpawn)
      w.Circle(p, 17.0f * k, plColorGammaUB(0, 0, 0, 0), plFpsPanelUi::Accent(), 2.0f);

    switch (point.m_Use)
    {
      case plFpsSpawnUse::Players:
      {
        const plVec2 tri[] = {p + plVec2(-9, 8) * k, p + plVec2(9, 8) * k, p + plVec2(0, -10) * k};
        w.Triangles(plUiPoints(plMakeArrayPtr(tri)), color);
        break;
      }
      case plFpsSpawnUse::Enemies:
        w.Diamond(p, 11.0f * k, color);
        break;
      default:
        w.Rect(plRectFloat(p.x - 8 * k, p.y - 8 * k, 16 * k, 16 * k), color);
        break;
    }

    // the facing + sightline danger cone for player spawns (Phase 5B)
    plVec2 vDir(point.m_vForward.x, -point.m_vForward.y);
    vDir.NormalizeIfNotZero(plVec2(1, 0)).IgnoreResult();
    if (plFpsSpawnCheck::AllowsPlayers(point.m_Use))
    {
      const float fConeDist = 18.0f * m_fMapScale;
      const float fHalfAngle = plAngle::MakeFromDegree(30.0f).GetRadian();
      const float c = plMath::Cos(plAngle::MakeFromRadian(fHalfAngle));
      const float sn = plMath::Sin(plAngle::MakeFromRadian(fHalfAngle));
      const plVec2 vLeft(vDir.x * c - vDir.y * sn, vDir.x * sn + vDir.y * c);
      const plVec2 vRight(vDir.x * c + vDir.y * sn, -vDir.x * sn + vDir.y * c);
      const plVec2 wedge[] = {p, p + vLeft * fConeDist, p + vRight * fConeDist};
      w.Triangles(plUiPoints(plMakeArrayPtr(wedge)), plFpsPanelUi::WithAlpha(plFpsPanelUi::Hold(), 28));
      w.Line(p, p + vLeft * fConeDist, plFpsPanelUi::WithAlpha(plFpsPanelUi::Hold(), 90), 1.0f);
      w.Line(p, p + vRight * fConeDist, plFpsPanelUi::WithAlpha(plFpsPanelUi::Hold(), 90), 1.0f);

      // Highlight enemy spawn points inside this player spawn's sightline cone or within 12 m
      for (const SpawnPoint& enemySp : m_SpawnPoints)
      {
        if (enemySp.m_Use != plFpsSpawnUse::Enemies)
          continue;
        const plVec3 vDelta3 = enemySp.m_vPosition - point.m_vPosition;
        const float fDist = vDelta3.GetLength();
        plVec2 vToEnemy(vDelta3.x, -vDelta3.y);
        const bool bInCone = fDist > 0.01f && fDist < 18.0f && (vToEnemy.GetNormalized().Dot(vDir) >= c);
        if (fDist < 12.0f || bInCone)
        {
          const plVec2 ep = WorldToMap(enemySp.m_vPosition) - vOrigin;
          w.Line(p, ep, plFpsPanelUi::WithAlpha(plFpsPanelUi::Bad(), 150), 1.0f, 4.0f, 3.0f);
          w.Circle(ep, 15.0f * k, plColorGammaUB(0, 0, 0, 0), plFpsPanelUi::Bad(), 1.5f);
        }
      }
    }
    w.Line(p, p + vDir * 22.0f * k, color, 2.0f);

    w.Text(plRectFloat(p.x - 70, p.y + 19 * k, 140, 15), point.m_sName, Muted(), MinFontSize + 1, plUiTextHAlign::Center);
  }

  w.PopClip();
  Publish(w, "Waves.Map");
}

void plFpsWavesView::PublishSpawnInfo()
{
  using namespace plEditorUi;
  using namespace FpsWavesDetail;

  if (m_SpawnInfoRect.width <= 0.0f)
    return;

  plUiDrawListWriter w;
  const float fWidth = m_SpawnInfoRect.width;
  plStringBuilder s;

  if (m_iSelectedSpawn < 0 || m_iSelectedSpawn >= (plInt32)m_SpawnPoints.GetCount())
  {
    w.Text(plRectFloat(10, 4, fWidth - 20, 18), m_SpawnPoints.IsEmpty() ? "No spawn points: add a plFpsSpawnPointComponent." : "Click a spawn point on the map.", Dim(), FontSize - 2);
    Publish(w, "Waves.SpawnInfo");
    return;
  }

  const SpawnPoint& point = m_SpawnPoints[m_iSelectedSpawn];
  const plFpsSpawnDistance& d = m_SpawnDistances[m_iSelectedSpawn];

  // the group header: the gameplay square and the spawn point's name
  w.Rect(plRectFloat(10, 12, 8, 8), plFpsPanelUi::Gameplay(), 2.0f);
  s.SetFormat("{} \xC2\xB7 plFpsSpawnPointComponent", point.m_sName);
  s.ToUpper();
  w.Text(plRectFloat(24, 8, fWidth - 34, 16), s, Dim(), MinFontSize + 1);

  // the note below the Use and Team rows
  const plStringView sOther = point.m_Use == plFpsSpawnUse::Players ? "enemy" : "player";
  const plRectFloat note(10, 30 + s_fPropRow * 2 + 4, fWidth - 20, 18);

  if (d.m_iNearest < 0)
  {
    s.SetFormat("No {} spawn point to measure against.", sOther);
    w.Text(note, s, Dim(), MinFontSize + 1);
  }
  else if (d.m_bTooClose)
  {
    s.SetFormat("Only {} m from the nearest {} spawn: enemies may appear in view.", plArgF(d.m_fDistance, 1), sOther);
    w.Text(note, s, plFpsPanelUi::Bad(), MinFontSize + 1);
  }
  else
  {
    s.SetFormat("Nearest {} spawn: {} m.", sOther, plArgF(d.m_fDistance, 1));
    w.Text(note, s, Dim(), MinFontSize + 1);
  }

  Publish(w, "Waves.SpawnInfo");
}

void plFpsWavesView::PublishHud()
{
  using namespace plEditorUi;
  using namespace FpsWavesDetail;

  if (m_HudRect.width <= 0.0f)
    return;

  plUiDrawListWriter w;
  const plRectFloat box(10, 10, m_HudRect.width - 20, 40);

  // the HUD's objective element: dark glass over the game
  w.Rect(box, plColorGammaUB(0, 0, 0, 140), 4.0f);
  w.RectOutline(box, plColorGammaUB(0x2c, 0x2c, 0x31), 1.0f, 4.0f);

  plStringView sText = m_Timeline.m_bWavesUnused ? plStringView() : m_Timeline.GetObjectiveAt(m_fPlayhead);
  w.Text(box, sText.IsEmpty() ? plStringView("(no objective line)") : sText, sText.IsEmpty() ? Dim() : plColorGammaUB(0xf2, 0xf2, 0xf2), FontSize + 2, plUiTextHAlign::Center);

  plStringBuilder s;
  s.SetFormat("Fps.Objective at {} s \xC2\xB7 {} alive", plArgF(m_fPlayhead, 1), m_Timeline.GetAliveAt(m_fPlayhead));
  w.Text(plRectFloat(10, 54, m_HudRect.width - 20, 16), s, Dim(), MinFontSize + 1);

  Publish(w, "Waves.Hud");
}

void plFpsWavesView::PublishStat()
{
  using namespace plEditorUi;

  if (m_StatRect.width <= 0.0f)
    return;

  plUiDrawListWriter w;
  if (!m_Timeline.m_bWavesUnused)
  {
    plStringBuilder s;
    s.SetFormat("match {}{} \xC2\xB7 peak {} alive \xC2\xB7 held {} s", FpsWavesDetail::FormatClock(m_Timeline.m_fEnd), m_Timeline.m_bCutOff ? "+" : "", m_Timeline.m_uiPeakAlive, plArgF(m_Timeline.GetHeldSeconds(), 1));
    w.Text(plRectFloat(0, 0, m_StatRect.width, m_StatRect.height), s, Muted(), FontSize - 1, plUiTextHAlign::Right, plUiTextVAlign::Center, true);
  }

  Publish(w, "Waves.Stat");
}

void plFpsWavesView::PublishTimeline()
{
  using namespace plEditorUi;
  using namespace FpsWavesDetail;

  if (m_TimelineRect.width <= 0.0f)
    return;

  plUiDrawListWriter w;
  const plFpsWaveTimeline& tl = m_Timeline;
  const plUInt32 uiWaves = m_Settings.m_Waves.GetCount();
  const float L = s_fTimelineLabel;
  const float fRowH = s_fTimelineRow;
  const float fTop = s_fTimelineTop;
  const float gh = s_fGraphHeight;
  const float fHeight = fTop + plMath::Max(1u, uiWaves) * fRowH + 22.0f + gh + 30.0f;
  const plRectFloat local(0, 0, m_TimelineRect.width, fHeight);

  w.Rect(local, Canvas());
  w.PushClip(plRectFloat(0, 0, m_TimelineRect.width, m_TimelineRect.height));

  const double T = plMath::Max(10.0, tl.m_fEnd + 2.0);
  const float fTracks = local.width - L - 12.0f;
  auto X = [&](double t)
  { return L + (float)(t / T) * fTracks; };

  // seconds: a line every 5, 10 or 20 s
  const double fStep = T > 120.0 ? 20.0 : T > 60.0 ? 10.0
                                                   : 5.0;
  const plColorGammaUB grid = plFpsPanelUi::Mix(Canvas(), Line1(), 0.45f);
  plStringBuilder s;

  for (double t = 0.0; t <= T; t += fStep)
  {
    w.Line(plVec2(X(t), 14), plVec2(X(t), local.height - 24), grid);
    s.SetFormat("{} s", (plInt32)t);
    w.Text(plRectFloat(X(t) - 30, local.height - 18, 60, 16), s, Dim(), MinFontSize, plUiTextHAlign::Center);
  }

  if (tl.m_bWavesUnused)
  {
    if (m_Settings.m_Rules != plFpsGameRules::Waves)
      s.SetFormat("Rules is {}: the waves are not used", GetEnumName(plGetStaticRTTI<plFpsGameRules>(), (plInt64)m_Settings.m_Rules));
    else
      s = "No waves: add one in the properties";
    w.Text(plRectFloat(0, 40, local.width, 20), s, plFpsPanelUi::Bad(), FontSize - 1, plUiTextHAlign::Center);
    w.PopClip();
    Publish(w, "Waves.Timeline");
    return;
  }

  if (tl.m_bNoEnemySpawnPoint)
    w.Text(plRectFloat(0, 40, local.width, 20), "No spawn point allows Enemies", plFpsPanelUi::Bad(), FontSize - 1, plUiTextHAlign::Center);

  const float fBlock = plMath::Max(3.0f, X(m_Settings.m_fSpawnInterval) - X(0.0) - 1.0f);

  for (plUInt32 i = 0; i < uiWaves; ++i)
  {
    const float y = fTop + i * fRowH;
    const plFpsWaveTimeline::Wave& wave = tl.m_Waves[i];

    const plFpsWave& waveDef = m_Settings.m_Waves[i];
    bool bHasBoss = false;
    for (const plFpsWaveGroup& g : waveDef.m_Groups)
      bHasBoss = bHasBoss || g.m_bBoss;
    if (!waveDef.m_Groups.IsEmpty())
      s.SetFormat("W{}  {} sq \xC2\xB7 x{}{}", i + 1, waveDef.m_Groups.GetCount(), waveDef.GetTotalCount(), bHasBoss ? " [BOSS]" : "");
    else
      s.SetFormat("W{}  {} x{}", i + 1, GetAssetName(waveDef.m_sEnemyPrefab), waveDef.m_uiCount);
    w.Text(plRectFloat(8, y + 3, L - 12, fRowH - 6), s, bHasBoss ? plFpsPanelUi::Hold() : Muted(), MinFontSize + 1);

    // the countdown before the wave
    if (wave.m_fDelayStart >= 0.0)
    {
      const double fDelayEnd = wave.m_fStart >= 0.0 ? wave.m_fStart : tl.m_fEnd;
      const plRectFloat box(X(wave.m_fDelayStart), y + 3, plMath::Max(1.0f, X(fDelayEnd) - X(wave.m_fDelayStart)), fRowH - 6);
      w.Rect(box, plFpsPanelUi::Mix(Canvas(), plColorGammaUB(255, 255, 255), 0.035f));
      DashedRect(w, plRectFloat(box.x + 0.5f, box.y + 0.5f, box.width - 1, box.height - 1), Line2());

      if (box.width > 60.0f)
      {
        s.SetFormat("WaveDelay {} s", plFpsPanelUi::FormatNumber(m_Settings.m_fWaveDelay));
        w.Text(box, s, Dim(), MinFontSize, plUiTextHAlign::Center);
      }
    }

    if (wave.m_fStart < 0.0)
      continue;

    const double fEnd = wave.m_fEnd >= 0.0 ? wave.m_fEnd : tl.m_fEnd;
    w.Rect(plRectFloat(X(wave.m_fStart), y + 3, plMath::Max(1.0f, X(fEnd) - X(wave.m_fStart)), fRowH - 6), plFpsPanelUi::WithAlpha(plFpsPanelUi::Ai(), 31));

    for (const plFpsWaveTimeline::Held& h : tl.m_Held)
    {
      if (h.m_uiWave == i)
        w.Rect(plRectFloat(X(h.m_fStart), y + 3, plMath::Max(1.0f, X(h.m_fEnd) - X(h.m_fStart)), fRowH - 6), plFpsPanelUi::WithAlpha(plFpsPanelUi::Hold(), 56));
    }

    for (const plFpsWaveTimeline::Enemy& e : tl.m_Enemies)
    {
      if (e.m_uiWave != i)
        continue;

      // spawned by the playhead: full colour; still to come: lighter
      const bool bOn = m_fPlayhead >= e.m_fSpawn;
      const double fDeath = e.m_fDeath >= 0.0 ? e.m_fDeath : tl.m_fEnd;
      w.Rect(plRectFloat(X(e.m_fSpawn), y + 6, fBlock, fRowH - 12), bOn ? plFpsPanelUi::Ai() : plFpsPanelUi::WithAlpha(plFpsPanelUi::Ai(), 140));
      w.Line(plVec2(X(e.m_fSpawn), y + fRowH - 5), plVec2(X(fDeath), y + fRowH - 5), plFpsPanelUi::WithAlpha(plFpsPanelUi::Ai(), 90));
    }
  }

  // enemies alive over time, with the MaxAlive cap
  const float gy = fTop + plMath::Max(1u, uiWaves) * fRowH + 18.0f;
  const float fMaxA = (float)plMath::Max(m_Settings.m_uiMaxAlive + 2, tl.m_uiPeakAlive + 1);
  auto Y = [&](plUInt32 a)
  { return gy + gh - (float)a / fMaxA * gh; };

  // the graph's name moves to its foot when the MaxAlive label would cover it
  const float fCapY = Y(m_Settings.m_uiMaxAlive);
  const float fNameY = plMath::Abs(fCapY - (gy + 10.0f)) < 16.0f ? gy + gh - 18.0f : gy + 2.0f;
  w.Text(plRectFloat(8, fNameY, L - 12, 16), "Enemies alive", Muted(), MinFontSize + 1);
  w.RectOutline(plRectFloat(L, gy, fTracks, gh), Line1());

  plHybridArray<plVec2, 256> steps;
  plUInt32 uiPrev = 0;
  double fPrevT = 0.0;
  steps.PushBack(plVec2(X(0.0), Y(0)));

  for (const plFpsWaveTimeline::Sample& sample : tl.m_Samples)
  {
    if (sample.m_uiAlive == uiPrev)
      continue;

    if (uiPrev > 0)
      w.Rect(plRectFloat(X(fPrevT), Y(uiPrev), plMath::Max(0.5f, X(sample.m_fTime) - X(fPrevT)), Y(0) - Y(uiPrev)), plFpsPanelUi::WithAlpha(plFpsPanelUi::Ai(), 64));

    steps.PushBack(plVec2(X(sample.m_fTime), Y(uiPrev)));
    steps.PushBack(plVec2(X(sample.m_fTime), Y(sample.m_uiAlive)));
    uiPrev = sample.m_uiAlive;
    fPrevT = sample.m_fTime;
  }

  if (uiPrev > 0)
    w.Rect(plRectFloat(X(fPrevT), Y(uiPrev), plMath::Max(0.5f, X(tl.m_fEnd) - X(fPrevT)), Y(0) - Y(uiPrev)), plFpsPanelUi::WithAlpha(plFpsPanelUi::Ai(), 64));

  steps.PushBack(plVec2(X(tl.m_fEnd), Y(uiPrev)));
  steps.PushBack(plVec2(X(tl.m_fEnd), Y(0)));
  w.Polyline(plUiPoints(steps.GetArrayPtr()), plFpsPanelUi::Ai(), 1.0f);

  w.Line(plVec2(L, Y(m_Settings.m_uiMaxAlive)), plVec2(L + fTracks, Y(m_Settings.m_uiMaxAlive)), Foreground(), 1.0f, 5.0f, 4.0f);
  s.SetFormat("MaxAlive {}", m_Settings.m_uiMaxAlive);
  w.Text(plRectFloat(8, Y(m_Settings.m_uiMaxAlive) - 8, L - 12, 16), s, Foreground(), MinFontSize + 1);

  // the captions above the rows
  s.SetFormat("SpawnInterval {} s per block", plFpsPanelUi::FormatNumber(m_Settings.m_fSpawnInterval));
  w.Text(plRectFloat(L, 2, fTracks * 0.5f, 16), s, Dim(), MinFontSize);

  if (!tl.m_Held.IsEmpty())
    w.Text(plRectFloat(L + fTracks * 0.5f, 2, fTracks * 0.5f, 16), "yellow = spawns held by MaxAlive", plFpsPanelUi::Hold(), MinFontSize, plUiTextHAlign::Right);

  if (tl.m_bCutOff)
  {
    s.SetFormat("Stopped at {}: the waves never clear at this kill rate", FormatClock(tl.m_fEnd));
    w.Text(plRectFloat(L, gy - 18, fTracks, 16), s, plFpsPanelUi::Bad(), MinFontSize + 1, plUiTextHAlign::Right);
  }

  // the playhead
  if (m_fPlayhead > 0.0)
    w.Line(plVec2(X(m_fPlayhead), 14), plVec2(X(m_fPlayhead), gy + gh), plFpsPanelUi::Accent(), 2.0f);

  w.PopClip();
  Publish(w, "Waves.Timeline");
}
