#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorEngineProcessFramework/EngineProcess/EngineProcessMessages.h>
#include <EditorFramework/Assets/AssetCurator.h>
#include <EditorFramework/Assets/EngineAssetPicker.h>
#include <EditorFramework/EditorApp/EditorApp.h>
#include <GameUiPlugin/Elements/UiElements.h>
#include <EditorFramework/IPC/EngineProcessConnection.h>
#include <EditorPluginFps/Assets/FpsAssetWindows.h>
#include <EditorPluginFps/GameModes/FpsGameModeEditor.h>
#include <Foundation/Reflection/ReflectionUtils.h>
#include <Foundation/Serialization/ReflectionSerializer.h>
#include <Foundation/Utilities/ConversionUtils.h>
#include <FpsGameFramework/GameMode/FpsGameModeData.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/GameMode/FpsPlaylist.h>
#include <GuiFoundation/PropertyGrid/DefaultState.h>
#include <ToolsFoundation/Document/DocumentManager.h>
#include <ToolsFoundation/Object/ObjectAccessorBase.h>

using namespace plFpsToolUi;

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGameModeAssetDocument, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsPlaylistAssetDocument, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

namespace
{
  /// The member properties of a mode type that a Game Mode asset sets (writable member properties).
  void GetModeProperties(const plRTTI* pType, plDynamicArray<const plAbstractMemberProperty*>& out_properties)
  {
    plHybridArray<const plAbstractProperty*, 32> all;
    pType->GetAllProperties(all);

    for (const plAbstractProperty* pProp : all)
    {
      if (pProp->GetCategory() == plPropertyCategory::Member && !pProp->GetFlags().IsSet(plPropertyFlags::ReadOnly))
        out_properties.PushBack(static_cast<const plAbstractMemberProperty*>(pProp));
    }
  }

  bool Contains(const plDynamicArray<plString>& list, plStringView sName)
  {
    for (const plString& s : list)
    {
      if (s == sName)
        return true;
    }
    return false;
  }

  /// Two property values are the same (number types may differ between the document and the native object).
  bool IsSameValue(const plVariant& a, const plVariant& b)
  {
    if (a == b)
      return true;

    if (a.IsNumber() && b.IsNumber())
      return a.ConvertTo<double>() == b.ConvertTo<double>();

    return false;
  }

  // a static string on the statics allocator: the leak check at shutdown runs before static destructors
  plHybridString<64, plStaticsAllocatorWrapper> s_sPlayAs;
  plEventSubscriptionID s_EngineEvents = 0;

  void SendPlayAs()
  {
    plEditorEngineProcessConnection* pConnection = plEditorEngineProcessConnection::GetSingleton();
    if (pConnection == nullptr || pConnection->IsProcessCrashed())
      return;

    plChangeCVarMsgToEngine msg;
    msg.m_sCVarName = "Fps.PlayAs";
    msg.m_NewValue = plString(s_sPlayAs.GetView());
    pConnection->SendMessage(&msg);
  }

  void OnEngineEvent(const plEditorEngineProcessConnection::Event& e)
  {
    // a new engine process starts without the cvar
    if ((e.m_Type == plEditorEngineProcessConnection::Event::Type::ProcessStarted || e.m_Type == plEditorEngineProcessConnection::Event::Type::ProcessRestarted) && !s_sPlayAs.IsEmpty())
      SendPlayAs();
  }

  //////////////////////////////////////////////////////////////////////////
  // Based On defaults for the property grid

  class plFpsBasedOnDefaultStateProvider : public plDefaultStateProvider
  {
  public:
    static plSharedPtr<plDefaultStateProvider> CreateProvider(plObjectAccessorBase* pAccessor, const plDocumentObject* pObject, const plAbstractProperty* pProp)
    {
      PL_IGNORE_UNUSED(pAccessor);
      PL_IGNORE_UNUSED(pProp);

      if (pObject == nullptr || pObject->GetType() == nullptr || !pObject->GetType()->IsDerivedFrom<plFpsGameMode>())
        return nullptr;

      const auto* pDoc = plDynamicCast<const plFpsGameModeAssetDocument*>(pObject->GetDocumentObjectManager()->GetDocument());
      if (pDoc == nullptr)
        return nullptr;

      const plString sBasedOn = pDoc->GetBasedOn();
      if (sBasedOn.IsEmpty())
        return nullptr;

      plUniquePtr<plFpsGameMode> pBase = plFpsGameModeEditor::CreateEffectiveMode(sBasedOn);
      if (pBase == nullptr)
        return nullptr;

      return PL_DEFAULT_NEW(plFpsBasedOnDefaultStateProvider, std::move(pBase));
    }

    plFpsBasedOnDefaultStateProvider(plUniquePtr<plFpsGameMode>&& pBase)
      : m_pBase(std::move(pBase))
    {
    }

    virtual plInt32 GetRootDepth() const override { return 0; }
    virtual plColorGammaUB GetBackgroundColor() const override { return plColorGammaUB(0xE1, 0xAF, 0x82, 255); }
    virtual plString GetStateProviderName() const override { return "Based On"; }

    virtual plVariant GetDefaultValue(SuperArray superPtr, plObjectAccessorBase* pAccessor, const plDocumentObject* pObject, const plAbstractProperty* pProp, plVariant index = plVariant()) override
    {
      if (index.IsValid() || pProp->GetCategory() != plPropertyCategory::Member)
        return superPtr[0]->GetDefaultValue(superPtr.GetSubArray(1), pAccessor, pObject, pProp, index);

      // the base's value, if the base's class has the property
      const auto* pBaseProp = plReflectionUtils::GetMemberProperty(m_pBase->GetDynamicRTTI(), pProp->GetPropertyName());
      if (pBaseProp == nullptr)
        return superPtr[0]->GetDefaultValue(superPtr.GetSubArray(1), pAccessor, pObject, pProp, index);

      plVariant value = plReflectionUtils::GetMemberPropertyValue(pBaseProp, m_pBase.Borrow());

      // in the document's type (an enum is an integer there)
      plVariant current;
      pAccessor->GetValue(pObject, pProp, current).IgnoreResult();
      if (current.IsValid() && current.GetType() != value.GetType() && value.CanConvertTo(current.GetType()))
        value = value.ConvertTo(current.GetType());

      return value;
    }

    virtual plStatus CreateRevertContainerDiff(SuperArray superPtr, plObjectAccessorBase* pAccessor, const plDocumentObject* pObject, const plAbstractProperty* pProp, plDeque<plAbstractGraphDiffOperation>& out_diff) override
    {
      return superPtr[0]->CreateRevertContainerDiff(superPtr.GetSubArray(1), pAccessor, pObject, pProp, out_diff);
    }

  private:
    plUniquePtr<plFpsGameMode> m_pBase;
  };
} // namespace

//////////////////////////////////////////////////////////////////////////
// plFpsGameModeAssetDocument

plFpsGameModeAssetDocument::plFpsGameModeAssetDocument(plStringView sDocumentPath)
  : plFpsDataAssetDocument(sDocumentPath, PL_DEFAULT_NEW(plSimpleDocumentObjectManager<plFpsGameModeData>), plGetStaticRTTI<plFpsGameModeData>())
{
}

const plDocumentObject* plFpsGameModeAssetDocument::GetModeObject() const
{
  const plDocumentObject* pData = const_cast<plFpsGameModeAssetDocument*>(this)->GetDataObject();
  if (pData == nullptr)
    return nullptr;

  const plVariant mode = pData->GetTypeAccessor().GetValue("Mode");
  if (!mode.IsA<plUuid>() || !mode.Get<plUuid>().IsValid())
    return nullptr;

  return pData->GetChild(mode.Get<plUuid>());
}

plString plFpsGameModeAssetDocument::GetBasedOn() const
{
  const plDocumentObject* pData = const_cast<plFpsGameModeAssetDocument*>(this)->GetDataObject();
  return pData ? pData->GetTypeAccessor().GetValue("BasedOn").ConvertTo<plString>() : plString();
}

void plFpsGameModeAssetDocument::ComputeOverrides(plDynamicArray<plString>& out_properties) const
{
  out_properties.Clear();

  const plDocumentObject* pMode = GetModeObject();
  if (pMode == nullptr)
    return;

  plDynamicArray<const plAbstractMemberProperty*> properties;
  GetModeProperties(pMode->GetType(), properties);

  const plString sBasedOn = GetBasedOn();
  plUniquePtr<plFpsGameMode> pBase = sBasedOn.IsEmpty() ? plUniquePtr<plFpsGameMode>() : plFpsGameModeEditor::CreateEffectiveMode(sBasedOn);

  // the difficulty table is set here as a whole: without a base, or once the editor copied it to change it
  if (pBase == nullptr || Contains(m_LoadedOverrides, "Difficulties"))
    out_properties.PushBack("Difficulties");

  for (const plAbstractMemberProperty* pProp : properties)
  {
    const plVariant value = pMode->GetTypeAccessor().GetValue(pProp->GetPropertyName());

    const plAbstractMemberProperty* pBaseProp = pBase ? plReflectionUtils::GetMemberProperty(pBase->GetDynamicRTTI(), pProp->GetPropertyName()) : nullptr;
    if (pBaseProp == nullptr)
    {
      // nothing to inherit it from: it is this asset's
      out_properties.PushBack(pProp->GetPropertyName());
      continue;
    }

    const plVariant baseValue = plReflectionUtils::GetMemberPropertyValue(pBaseProp, pBase.Borrow());
    if (IsSameValue(value, baseValue))
      continue;

    // a value still at the base's value of the last sync did not change here, the base did
    const plVariant* pSynced = m_SyncedBase.GetValue(pProp->GetPropertyName());
    if (pSynced != nullptr && IsSameValue(value, *pSynced) && !Contains(m_LoadedOverrides, pProp->GetPropertyName()))
      continue;

    out_properties.PushBack(pProp->GetPropertyName());
  }
}

void plFpsGameModeAssetDocument::SyncWithBase()
{
  m_SyncedBase.Clear();

  const plDocumentObject* pMode = GetModeObject();
  const plString sBasedOn = GetBasedOn();
  if (pMode == nullptr || sBasedOn.IsEmpty())
    return;

  plUniquePtr<plFpsGameMode> pBase = plFpsGameModeEditor::CreateEffectiveMode(sBasedOn);
  if (pBase == nullptr)
    return;

  plDynamicArray<const plAbstractMemberProperty*> properties;
  GetModeProperties(pMode->GetType(), properties);

  for (const plAbstractMemberProperty* pProp : properties)
  {
    const auto* pBaseProp = plReflectionUtils::GetMemberProperty(pBase->GetDynamicRTTI(), pProp->GetPropertyName());
    if (pBaseProp == nullptr)
      continue;

    plVariant baseValue = plReflectionUtils::GetMemberPropertyValue(pBaseProp, pBase.Borrow());
    const plVariant current = pMode->GetTypeAccessor().GetValue(pProp->GetPropertyName());
    if (current.IsValid() && current.GetType() != baseValue.GetType() && baseValue.CanConvertTo(current.GetType()))
      baseValue = baseValue.ConvertTo(current.GetType());

    m_SyncedBase.Insert(pProp->GetPropertyName(), baseValue);

    // an inherited value follows the base; this happens on load, outside the undo history
    if (!Contains(m_LoadedOverrides, pProp->GetPropertyName()) && !IsSameValue(current, baseValue))
      const_cast<plDocumentObject*>(pMode)->GetTypeAccessor().SetValue(pProp->GetPropertyName(), baseValue);
  }
}

void plFpsGameModeAssetDocument::SetDifficultiesSetHere(bool bSetHere)
{
  m_LoadedOverrides.RemoveAndCopy("Difficulties");
  if (bSetHere)
    m_LoadedOverrides.PushBack("Difficulties");
}

void plFpsGameModeAssetDocument::RememberOverrides(const plDynamicArray<plString>& overrides)
{
  m_LoadedOverrides = overrides;
  m_SyncedBase.Clear();

  const plDocumentObject* pMode = GetModeObject();
  const plString sBasedOn = GetBasedOn();
  if (pMode == nullptr || sBasedOn.IsEmpty())
    return;

  plUniquePtr<plFpsGameMode> pBase = plFpsGameModeEditor::CreateEffectiveMode(sBasedOn);
  if (pBase == nullptr)
    return;

  plDynamicArray<const plAbstractMemberProperty*> properties;
  GetModeProperties(pMode->GetType(), properties);
  for (const plAbstractMemberProperty* pProp : properties)
  {
    if (const auto* pBaseProp = plReflectionUtils::GetMemberProperty(pBase->GetDynamicRTTI(), pProp->GetPropertyName()))
      m_SyncedBase.Insert(pProp->GetPropertyName(), plReflectionUtils::GetMemberPropertyValue(pBaseProp, pBase.Borrow()));
  }
}

void plFpsGameModeAssetDocument::InitializeAfterLoading(bool bFirstTimeCreation)
{
  SUPER::InitializeAfterLoading(bFirstTimeCreation);

  m_LoadedOverrides.Clear();
  if (const plDocumentObject* pData = GetDataObject())
  {
    const plInt32 iCount = pData->GetTypeAccessor().GetCount("OverriddenProperties");
    for (plInt32 i = 0; i < iCount; ++i)
      m_LoadedOverrides.PushBack(pData->GetTypeAccessor().GetValue("OverriddenProperties", i).ConvertTo<plString>());
  }

  SyncWithBase();
}

void plFpsGameModeAssetDocument::PatchDataNode(plAbstractObjectGraph& ref_graph, plAbstractObjectNode& ref_dataNode) const
{
  PL_IGNORE_UNUSED(ref_graph);

  plDynamicArray<plString> overrides;
  ComputeOverrides(overrides);

  plVariantArray values;
  for (const plString& s : overrides)
    values.PushBack(s);

  if (ref_dataNode.FindProperty("OverriddenProperties") != nullptr)
    ref_dataNode.ChangeProperty("OverriddenProperties", values);
  else
    ref_dataNode.AddProperty("OverriddenProperties", values);
}

//////////////////////////////////////////////////////////////////////////
// plFpsPlaylistAssetDocument

plFpsPlaylistAssetDocument::plFpsPlaylistAssetDocument(plStringView sDocumentPath)
  : plFpsDataAssetDocument(sDocumentPath, PL_DEFAULT_NEW(plSimpleDocumentObjectManager<plFpsPlaylistData>), plGetStaticRTTI<plFpsPlaylistData>())
{
}

//////////////////////////////////////////////////////////////////////////
// plFpsGameModeEditor

plUniquePtr<plFpsGameMode> plFpsGameModeEditor::CreateEffectiveMode(plStringView sAsset, plString* out_pDisplayName, plUInt32 uiDepth)
{
  if (sAsset.IsEmpty() || uiDepth >= 8)
    return {};

  plFpsGameModeData data;
  if (!plFpsToolView::ReadAsset(sAsset, plGetStaticRTTI<plFpsGameModeData>(), &data))
    return {};

  // an open document knows its overrides better than its last save
  if (auto pAsset = plAssetCurator::GetSingleton()->FindSubAsset(sAsset); pAsset.isValid())
  {
    if (const auto* pOpen = plDynamicCast<const plFpsGameModeAssetDocument*>(plDocumentManager::GetDocumentByGuid(pAsset->m_Data.m_Guid)))
      pOpen->ComputeOverrides(data.m_OverriddenProperties);
  }

  plString sBaseName;
  plUniquePtr<plFpsGameMode> pBase = data.m_sBasedOn.IsEmpty() ? plUniquePtr<plFpsGameMode>() : CreateEffectiveMode(data.m_sBasedOn, &sBaseName, uiDepth + 1);

  plUniquePtr<plFpsGameMode> pMode;
  if (data.m_pMode != nullptr && data.m_pMode->GetDynamicRTTI()->GetAllocator()->CanAllocate())
  {
    const plRTTI* pType = data.m_pMode->GetDynamicRTTI();
    pMode = pType->GetAllocator()->Allocate<plFpsGameMode>();
    plReflectionSerializer::Clone(data.m_pMode, pMode.Borrow(), pType);

    if (pBase != nullptr)
    {
      const plRTTI* pCommon = plReflectionUtils::GetCommonBaseType(pBase->GetDynamicRTTI(), pType);
      if (pCommon != nullptr && pCommon->IsDerivedFrom<plFpsGameMode>())
        plFpsGameModes::CopyProperties(pBase.Borrow(), pMode.Borrow(), pCommon, data.m_OverriddenProperties);
    }
  }
  else
  {
    pMode = std::move(pBase);
  }

  if (out_pDisplayName != nullptr)
  {
    if (!data.m_sDisplayName.IsEmpty())
      *out_pDisplayName = data.m_sDisplayName;
    else if (!sBaseName.IsEmpty())
      *out_pDisplayName = sBaseName;
    else
      *out_pDisplayName = GetAssetName(sAsset);
  }

  return pMode;
}

void plFpsGameModeEditor::FindModeAssets(plDynamicArray<ModeAsset>& out_assets)
{
  out_assets.Clear();

  plDynamicArray<plUuid> guids;
  {
    auto assets = plAssetCurator::GetSingleton()->GetKnownAssets();
    for (auto it = assets->GetIterator(); it.IsValid(); ++it)
    {
      const plAssetInfo* pInfo = it.Value();
      if (pInfo->m_pDocumentTypeDescriptor != nullptr && pInfo->m_pDocumentTypeDescriptor->m_sDocumentTypeName == "FpsGameMode")
        guids.PushBack(it.Key());
    }
  }

  for (const plUuid& guid : guids)
  {
    ModeAsset& asset = out_assets.ExpandAndGetRef();
    asset.m_Guid = guid;

    plStringBuilder sGuid;
    plConversionUtils::ToString(guid, sGuid);
    asset.m_sGuid = sGuid;
    asset.m_sName = GetAssetName(sGuid);

    plFpsGameModeData data;
    if (plFpsToolView::ReadAsset(sGuid, plGetStaticRTTI<plFpsGameModeData>(), &data) && data.m_pMode != nullptr)
      asset.m_sClass = plFpsGameModes::MakeDisplayName(data.m_pMode->GetDynamicRTTI());

    if (auto pAsset = plAssetCurator::GetSingleton()->FindSubAsset(sGuid); pAsset.isValid())
      asset.m_bInPackage = pAsset->m_pAssetInfo->m_Path.GetAbsolutePath().FindSubString("plasma.fps") != nullptr;
  }

  out_assets.Sort([](const ModeAsset& a, const ModeAsset& b)
    { return a.m_sName.Compare(b.m_sName) < 0; });
}

plString plFpsGameModeEditor::GetAssetName(plStringView sAsset)
{
  if (sAsset.IsEmpty())
    return "None";

  plFpsGameModeData data;
  if (plFpsToolView::ReadAsset(sAsset, plGetStaticRTTI<plFpsGameModeData>(), &data) && !data.m_sDisplayName.IsEmpty())
    return data.m_sDisplayName;

  if (auto pAsset = plAssetCurator::GetSingleton()->FindSubAsset(sAsset); pAsset.isValid())
    return plPathUtils::GetFileName(pAsset->m_pAssetInfo->m_Path.GetAbsolutePath());

  return plPathUtils::GetFileName(sAsset);
}

plStringView plFpsGameModeEditor::GetPlayAs()
{
  return s_sPlayAs;
}

void plFpsGameModeEditor::SetPlayAs(plStringView sAsset)
{
  s_sPlayAs = sAsset;
  SendPlayAs();
}

void plFpsGameModeEditor::Register()
{
  plDefaultState::RegisterDefaultStateProvider(plFpsBasedOnDefaultStateProvider::CreateProvider);
  s_EngineEvents = plEditorEngineProcessConnection::s_Events.AddEventHandler(&OnEngineEvent);
}

void plFpsGameModeEditor::Unregister()
{
  plEditorEngineProcessConnection::s_Events.RemoveEventHandler(s_EngineEvents);
  plDefaultState::UnregisterDefaultStateProvider(plFpsBasedOnDefaultStateProvider::CreateProvider);

  s_sPlayAs.Clear();
}

//////////////////////////////////////////////////////////////////////////
// plFpsGameModeView

namespace
{
  constexpr float s_fRow = 26.0f;

  plString FormatValue(const plAbstractMemberProperty* pProp, const plVariant& value)
  {
    const plRTTI* pType = pProp->GetSpecificType();

    if (pProp->GetFlags().IsAnySet(plPropertyFlags::IsEnum | plPropertyFlags::Bitflags))
    {
      plStringBuilder sName;
      if (plReflectionUtils::EnumerationToString(pType, value.ConvertTo<plInt64>(), sName))
      {
        // "plFpsSpawnSelection::FarthestFromEnemy" reads as "FarthestFromEnemy"
        if (const char* szColon = sName.FindLastSubString("::"))
          return plString(plStringView(szColon + 2, sName.GetData() + sName.GetElementCount()));
        return sName;
      }
    }

    if (value.IsA<plTime>())
    {
      const double fSeconds = value.Get<plTime>().GetSeconds();
      return fSeconds == 0.0 ? plString("none") : Fmt("{} s", plArgF(fSeconds, fSeconds == plMath::Round(fSeconds) ? 0 : 2));
    }

    if (value.IsA<bool>())
      return value.Get<bool>() ? "on" : "off";

    return value.ConvertTo<plString>();
  }
} // namespace

plFpsGameModeView::plFpsGameModeView(plDocument* pDocument)
  : plFpsToolView("FpsGameModeView", pDocument)
{
}

plFpsGameModeView::~plFpsGameModeView() = default;

void plFpsGameModeView::OnDataChanged()
{
  const auto* pDoc = static_cast<const plFpsGameModeAssetDocument*>(GetDocument());
  const plString sBasedOn = pDoc->GetBasedOn();

  m_sBaseName.Clear();
  m_pBase = sBasedOn.IsEmpty() ? plUniquePtr<plFpsGameMode>() : plFpsGameModeEditor::CreateEffectiveMode(sBasedOn, &m_sBaseName);

  Invalidate();
}

void plFpsGameModeView::Refresh() {}

void plFpsGameModeView::ResetProperty(const plString& sProperty)
{
  const auto* pDoc = static_cast<const plFpsGameModeAssetDocument*>(GetDocument());
  const plDocumentObject* pMode = pDoc->GetModeObject();
  if (pMode == nullptr || m_pBase == nullptr)
    return;

  const auto* pBaseProp = plReflectionUtils::GetMemberProperty(m_pBase->GetDynamicRTTI(), sProperty);
  if (pBaseProp == nullptr)
    return;

  plVariant value = plReflectionUtils::GetMemberPropertyValue(pBaseProp, m_pBase.Borrow());
  const plVariant current = pMode->GetTypeAccessor().GetValue(sProperty);
  if (current.IsValid() && current.GetType() != value.GetType() && value.CanConvertTo(current.GetType()))
    value = value.ConvertTo(current.GetType());

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction(Fmt("Inherit {}", sProperty));
  pAccessor->SetValueByName(pMode, sProperty, value).LogFailure();
  pAccessor->FinishTransaction();
}

namespace
{
  /// A scrolling body filling rect: rows stack in it, top to bottom.
  plUiScrollView* ScrollBody(plUiElement* pParent, const plRectFloat& rect, plStringView sName)
  {
    plUiScrollView* pBody = PL_DEFAULT_NEW(plUiScrollView);
    pParent->m_Children.PushBack(pBody);
    pBody->m_sName = sName;
    Place(pBody, rect);
    pBody->m_Direction = plUiStackDirection::Vertical;
    pBody->m_Alignment = plUiStackAlignment::Stretch;
    pBody->m_fSpacing = 0.0f;
    pBody->m_vPadding = plVec4(0, 0, plEditorUi::ScrollbarGutter, 12);
    pBody->m_Color = plColorGammaUB(0, 0, 0, 0);
    pBody->m_bClipChildren = true;
    return pBody;
  }

  /// A row of a scrolling body: its controls are placed in it.
  plUiPanel* BodyRow(plUiElement* pBody, float fHeight, const plColorGammaUB& color = plColorGammaUB(0, 0, 0, 0))
  {
    plUiPanel* pRow = plEditorUi::Panel(pBody);
    pRow->m_vAnchorMin = pRow->m_vAnchorMax = plVec2::MakeZero();
    pRow->m_vOffsets = plVec4(0, 0, 0, fHeight);
    pRow->m_Color = color;
    return pRow;
  }

  plColorGammaUB Dimmed(const plColorGammaUB& c) { return WithAlpha(c, 150); }

  /// "plFpsSpawnSelection::FarthestFromEnemy" reads as "FarthestFromEnemy".
  plString ShortEnumName(plStringView sKey)
  {
    if (const char* szColon = sKey.FindLastSubString("::"))
      return plString(plStringView(szColon + 2, sKey.GetEndPointer()));
    return sKey;
  }

  plString GroupOf(const plAbstractProperty* pProp)
  {
    const plGroupAttribute* pGroup = pProp->GetAttributeByType<plGroupAttribute>();
    return pGroup != nullptr ? plString(pGroup->GetGroup()) : plString("General");
  }

  /// Readable property names: "RespawnDelay" is "Respawn Delay".
  plString Spaced(plStringView sName)
  {
    plStringBuilder s;
    plUInt32 uiPrev = 0;
    for (auto it = sName.GetIteratorFront(); it.IsValid(); ++it)
    {
      const plUInt32 c = it.GetCharacter();
      if (uiPrev != 0 && plStringUtils::ToLowerChar(c) != c && plStringUtils::ToLowerChar(uiPrev) == uiPrev)
        s.Append(' ');
      s.Append(c);
      uiPrev = c;
    }
    return s;
  }

  plString AbsolutePathOf(plStringView sAsset)
  {
    auto pAsset = plAssetCurator::GetSingleton()->FindSubAsset(sAsset);
    return pAsset.isValid() ? pAsset->m_pAssetInfo->m_Path.GetAbsolutePath() : plString();
  }

  void OpenAsset(plStringView sAsset)
  {
    const plString sPath = AbsolutePathOf(sAsset);
    if (!sPath.IsEmpty())
      plEditorApp::GetSingleton()->OpenDocumentQueued(sPath);
  }
} // namespace

void plFpsGameModeView::SetModeValue(const plString& sProperty, const plVariant& value)
{
  const auto* pDoc = static_cast<const plFpsGameModeAssetDocument*>(GetDocument());
  const plDocumentObject* pMode = pDoc->GetModeObject();
  if (pMode == nullptr || GetDocument()->IsReadOnly())
    return;

  // in the document's type: an enum is an integer, a count unsigned
  plVariant converted = value;
  const plVariant current = pMode->GetTypeAccessor().GetValue(sProperty);
  if (current.IsValid() && current.GetType() != value.GetType() && value.CanConvertTo(current.GetType()))
    converted = value.ConvertTo(current.GetType());

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction(Fmt("Set {}", Spaced(sProperty)));
  if (pAccessor->SetValueByName(pMode, sProperty, converted).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsGameModeView::SetBasedOn(const plString& sAsset)
{
  auto* pDoc = static_cast<plFpsGameModeAssetDocument*>(GetDocument());
  const plDocumentObject* pData = GetDataObject();
  const plDocumentObject* pMode = pDoc->GetModeObject();
  if (pData == nullptr || GetDocument()->IsReadOnly())
    return;

  // what is set here stays; everything else follows the new base
  plDynamicArray<plString> overrides;
  pDoc->ComputeOverrides(overrides);

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction("Set Based On");
  pAccessor->SetValueByName(pData, "BasedOn", sAsset).LogFailure();

  if (pMode != nullptr && !sAsset.IsEmpty())
  {
    if (plUniquePtr<plFpsGameMode> pBase = plFpsGameModeEditor::CreateEffectiveMode(sAsset))
    {
      plDynamicArray<const plAbstractMemberProperty*> properties;
      GetModeProperties(pMode->GetType(), properties);

      for (const plAbstractMemberProperty* pProp : properties)
      {
        const auto* pBaseProp = plReflectionUtils::GetMemberProperty(pBase->GetDynamicRTTI(), pProp->GetPropertyName());
        if (pBaseProp == nullptr || Contains(overrides, pProp->GetPropertyName()))
          continue;

        plVariant value = plReflectionUtils::GetMemberPropertyValue(pBaseProp, pBase.Borrow());
        const plVariant current = pMode->GetTypeAccessor().GetValue(pProp->GetPropertyName());
        if (current.IsValid() && current.GetType() != value.GetType() && value.CanConvertTo(current.GetType()))
          value = value.ConvertTo(current.GetType());

        pAccessor->SetValueByName(pMode, pProp->GetPropertyName(), value).LogFailure();
      }
    }
  }

  pAccessor->FinishTransaction();
  pDoc->RememberOverrides(overrides);
}

void plFpsGameModeView::SetModeClass(const plRTTI* pType)
{
  auto* pDoc = static_cast<plFpsGameModeAssetDocument*>(GetDocument());
  const plDocumentObject* pData = GetDataObject();
  if (pData == nullptr || pType == nullptr || GetDocument()->IsReadOnly())
    return;

  const plDocumentObject* pOld = pDoc->GetModeObject();
  if (pOld != nullptr && pOld->GetType() == pType)
    return;

  // the old values by name: a property both classes have keeps its value
  plDynamicArray<plString> overrides;
  pDoc->ComputeOverrides(overrides);

  plHashTable<plString, plVariant> oldValues;
  if (pOld != nullptr)
  {
    plDynamicArray<const plAbstractMemberProperty*> properties;
    GetModeProperties(pOld->GetType(), properties);
    for (const plAbstractMemberProperty* pProp : properties)
      oldValues.Insert(pProp->GetPropertyName(), pOld->GetTypeAccessor().GetValue(pProp->GetPropertyName()));
  }

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction("Set Mode Class");

  if (pOld != nullptr)
    pAccessor->RemoveObject(pOld).LogFailure();

  plUuid guid = plUuid::MakeUuid();
  if (pAccessor->AddObjectByName(pData, "Mode", plVariant(), pType, guid).Failed())
  {
    pAccessor->CancelTransaction();
    return;
  }

  if (const plDocumentObject* pNew = GetDocument()->GetObjectManager()->GetObject(guid))
  {
    plUniquePtr<plFpsGameMode> pBase = pDoc->GetBasedOn().IsEmpty() ? plUniquePtr<plFpsGameMode>() : plFpsGameModeEditor::CreateEffectiveMode(pDoc->GetBasedOn());

    plDynamicArray<const plAbstractMemberProperty*> properties;
    GetModeProperties(pType, properties);

    for (const plAbstractMemberProperty* pProp : properties)
    {
      const plString sName = pProp->GetPropertyName();
      const plVariant current = pNew->GetTypeAccessor().GetValue(sName);

      plVariant value;
      const auto* pBaseProp = pBase ? plReflectionUtils::GetMemberProperty(pBase->GetDynamicRTTI(), sName) : nullptr;

      if (const plVariant* pOldValue = oldValues.GetValue(sName); pOldValue != nullptr && (pBaseProp == nullptr || Contains(overrides, sName)))
        value = *pOldValue;
      else if (pBaseProp != nullptr)
        value = plReflectionUtils::GetMemberPropertyValue(pBaseProp, pBase.Borrow());

      if (!value.IsValid())
        continue;

      if (current.IsValid() && current.GetType() != value.GetType() && value.CanConvertTo(current.GetType()))
        value = value.ConvertTo(current.GetType());

      pAccessor->SetValueByName(pNew, sName, value).LogFailure();
    }
  }

  pAccessor->FinishTransaction();
  pDoc->RememberOverrides(overrides);
}

//////////////////////////////////////////////////////////////////////////
// plFpsGameModeView: the difficulty table

plDynamicArray<const plDocumentObject*> plFpsGameModeView::GetDifficultyObjects() const
{
  plDynamicArray<const plDocumentObject*> objects;

  const auto* pDoc = static_cast<const plFpsGameModeAssetDocument*>(GetDocument());
  const plDocumentObject* pMode = pDoc->GetModeObject();
  if (pMode == nullptr)
    return objects;

  const plInt32 iCount = pMode->GetTypeAccessor().GetCount("Difficulties");
  for (plInt32 i = 0; i < iCount; ++i)
  {
    const plVariant guid = pMode->GetTypeAccessor().GetValue("Difficulties", i);
    if (const plDocumentObject* pObject = guid.IsA<plUuid>() ? GetDocument()->GetObjectManager()->GetObject(guid.Get<plUuid>()) : nullptr)
      objects.PushBack(pObject);
  }

  return objects;
}

plDynamicArray<plFpsDifficulty> plFpsGameModeView::GetShownDifficulties(bool bSetHere) const
{
  plDynamicArray<plFpsDifficulty> table;

  // a table that follows the base shows the base's
  if (!bSetHere && m_pBase != nullptr)
  {
    table = m_pBase->m_Difficulties;
    return table;
  }

  for (const plDocumentObject* pObject : GetDifficultyObjects())
    plFpsToolView::ReadDocumentObject(pObject, plGetStaticRTTI<plFpsDifficulty>(), &table.ExpandAndGetRef());

  return table;
}

namespace
{
  /// Writes every property of a difficulty to its document object.
  void WriteDifficulty(plObjectAccessorBase* pAccessor, const plDocumentObject* pObject, const plFpsDifficulty& d)
  {
    plHybridArray<const plAbstractProperty*, 16> properties;
    plGetStaticRTTI<plFpsDifficulty>()->GetAllProperties(properties);

    for (const plAbstractProperty* pProp : properties)
    {
      if (pProp->GetCategory() != plPropertyCategory::Member)
        continue;

      plVariant value = plReflectionUtils::GetMemberPropertyValue(static_cast<const plAbstractMemberProperty*>(pProp), &d);
      const plVariant current = pObject->GetTypeAccessor().GetValue(pProp->GetPropertyName());
      if (current.IsValid() && current.GetType() != value.GetType() && value.CanConvertTo(current.GetType()))
        value = value.ConvertTo(current.GetType());

      pAccessor->SetValueByName(pObject, pProp->GetPropertyName(), value).LogFailure();
    }
  }

  /// Three difficulties to start from: a forgiving one, the mode as tuned, and a hard one.
  plDynamicArray<plFpsDifficulty> MakePresets()
  {
    plDynamicArray<plFpsDifficulty> presets;

    plFpsDifficulty& easy = presets.ExpandAndGetRef();
    easy.m_sName = "Easy";
    easy.m_fPlayerDamageScale = 0.5f;
    easy.m_fEnemyAimErrorScale = 1.6f;
    easy.m_fEnemyReactionScale = 1.4f;
    easy.m_fWaveSizeScale = 0.75f;
    easy.m_fRegenScale = 1.5f;

    plFpsDifficulty& normal = presets.ExpandAndGetRef();
    normal.m_sName = "Normal";

    plFpsDifficulty& hard = presets.ExpandAndGetRef();
    hard.m_sName = "Hard";
    hard.m_fPlayerDamageScale = 1.5f;
    hard.m_fEnemyAimErrorScale = 0.6f;
    hard.m_fEnemyReactionScale = 0.7f;
    hard.m_fEnemyAimLagScale = 0.7f;
    hard.m_fWaveSizeScale = 1.25f;
    hard.m_fMaxAliveScale = 1.25f;
    hard.m_fRegenScale = 0.5f;
    hard.m_fRespawnDelayScale = 1.5f;

    return presets;
  }
} // namespace

void plFpsGameModeView::MakeDifficultiesOwn(plObjectAccessorBase* pAccessor)
{
  auto* pDoc = static_cast<plFpsGameModeAssetDocument*>(GetDocument());
  plDynamicArray<plString> overrides;
  pDoc->ComputeOverrides(overrides);
  if (Contains(overrides, "Difficulties"))
    return;

  // the document's own (stale) entries go; the base's come in
  const plDocumentObject* pMode = pDoc->GetModeObject();
  for (const plDocumentObject* pObject : GetDifficultyObjects())
    pAccessor->RemoveObject(pObject).LogFailure();

  if (m_pBase != nullptr)
  {
    for (plUInt32 i = 0; i < m_pBase->m_Difficulties.GetCount(); ++i)
    {
      plUuid guid = plUuid::MakeUuid();
      if (pAccessor->AddObjectByName(pMode, "Difficulties", (plInt32)i, plGetStaticRTTI<plFpsDifficulty>(), guid).Succeeded())
        WriteDifficulty(pAccessor, GetDocument()->GetObjectManager()->GetObject(guid), m_pBase->m_Difficulties[i]);
    }
  }

  pDoc->SetDifficultiesSetHere(true);
}

void plFpsGameModeView::SetDifficultyValue(plUInt32 uiColumn, plStringView sProperty, const plVariant& value)
{
  if (GetDocument()->IsReadOnly())
    return;

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction(Fmt("Set Difficulty {}", Spaced(sProperty)));
  MakeDifficultiesOwn(pAccessor);

  const auto objects = GetDifficultyObjects();
  if (uiColumn < objects.GetCount())
  {
    plVariant converted = value;
    const plVariant current = objects[uiColumn]->GetTypeAccessor().GetValue(sProperty);
    if (current.IsValid() && current.GetType() != value.GetType() && value.CanConvertTo(current.GetType()))
      converted = value.ConvertTo(current.GetType());

    pAccessor->SetValueByName(objects[uiColumn], sProperty, converted).LogFailure();
  }

  pAccessor->FinishTransaction();
}

void plFpsGameModeView::AddDifficulty(bool bPresets)
{
  auto* pDoc = static_cast<plFpsGameModeAssetDocument*>(GetDocument());
  const plDocumentObject* pMode = pDoc->GetModeObject();
  if (pMode == nullptr || GetDocument()->IsReadOnly())
    return;

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction(bPresets ? "Add Easy, Normal, Hard" : "Add Difficulty");
  MakeDifficultiesOwn(pAccessor);

  plDynamicArray<plFpsDifficulty> added;
  if (bPresets)
  {
    added = MakePresets();
  }
  else
  {
    // a copy of the last one, under a new name
    const plDynamicArray<plFpsDifficulty> shown = GetShownDifficulties(true);
    plFpsDifficulty& d = added.ExpandAndGetRef();
    if (!shown.IsEmpty())
      d = shown.PeekBack();
    d.m_sName = Fmt("Difficulty {}", shown.GetCount() + 1);
  }

  for (const plFpsDifficulty& d : added)
  {
    plUuid guid = plUuid::MakeUuid();
    const plInt32 iIndex = pMode->GetTypeAccessor().GetCount("Difficulties");
    if (pAccessor->AddObjectByName(pMode, "Difficulties", iIndex, plGetStaticRTTI<plFpsDifficulty>(), guid).Succeeded())
      WriteDifficulty(pAccessor, GetDocument()->GetObjectManager()->GetObject(guid), d);
  }

  // presets start at Normal
  if (bPresets && pMode->GetTypeAccessor().GetValue("DefaultDifficulty").ConvertTo<plString>().IsEmpty())
    pAccessor->SetValueByName(pMode, "DefaultDifficulty", plString("Normal")).LogFailure();

  pAccessor->FinishTransaction();
}

void plFpsGameModeView::RemoveDifficulty(plUInt32 uiColumn)
{
  if (GetDocument()->IsReadOnly())
    return;

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction("Remove Difficulty");
  MakeDifficultiesOwn(pAccessor);

  const auto objects = GetDifficultyObjects();
  if (uiColumn < objects.GetCount())
    pAccessor->RemoveObject(objects[uiColumn]).LogFailure();

  pAccessor->FinishTransaction();
}

void plFpsGameModeView::InheritDifficulties()
{
  auto* pDoc = static_cast<plFpsGameModeAssetDocument*>(GetDocument());
  if (GetDocument()->IsReadOnly() || pDoc->GetBasedOn().IsEmpty())
    return;

  // the own table goes; the base's applies again
  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction("Inherit Difficulties");
  for (const plDocumentObject* pObject : GetDifficultyObjects())
    pAccessor->RemoveObject(pObject).LogFailure();
  pDoc->SetDifficultiesSetHere(false);
  pAccessor->FinishTransaction();
}

void plFpsGameModeView::BuildDifficulties(plUiElement* pBody, float fW, bool bSetHere, bool bReadOnly)
{
  using namespace plEditorUi;

  const auto* pDoc = static_cast<const plFpsGameModeAssetDocument*>(GetDocument());
  const plDocumentObject* pMode = pDoc->GetModeObject();
  const plDynamicArray<plFpsDifficulty> table = GetShownDifficulties(bSetHere);
  const plString sDefault = pMode->GetTypeAccessor().GetValue("DefaultDifficulty").ConvertTo<plString>();
  const bool bHasBase = !pDoc->GetBasedOn().IsEmpty() && m_pBase != nullptr;

  // the header: where the table comes from, Inherit, Add
  {
    plUiPanel* pHead = BodyRow(pBody, 34.0f);
    SectionHeader(pHead, plRectFloat(0.0f, 4.0f, fW, s_fHeaderHeight), "Difficulty");

    const plString sWhere = bHasBase ? (bSetHere ? plString(Fmt("set here \xC2\xB7 {} has {}", m_sBaseName, m_pBase->m_Difficulties.GetCount())) : plString(Fmt("from {} \xC2\xB7 edit a value to set it here", m_sBaseName))) : plString("set here");
    AddLabel(pHead, plRectFloat(110.0f, 4.0f, fW - 360.0f, s_fHeaderHeight), sWhere, bSetHere ? GameplayColor() : Dimmed(Muted()), s_uiSmall);

    float x = fW - s_fPad;
    if (!bReadOnly)
    {
      const float fAdd = ButtonWidth("+ Difficulty");
      x -= fAdd;
      AddTextButton(pHead, plRectFloat(x, 6.0f, fAdd, 22.0f), "GameMode.Difficulty.Add", "+ Difficulty", "Adds a difficulty (a copy of the last)", [this]()
        { Defer([this]() { AddDifficulty(false); }); });
      x -= 6.0f;

      if (bHasBase && bSetHere)
      {
        x -= 64.0f;
        AddTextButton(pHead, plRectFloat(x, 6.0f, 64.0f, 22.0f), "GameMode.Difficulty.Inherit", "Inherit", Fmt("Take {}'s table again", m_sBaseName), [this]()
          { Defer([this]() { InheritDifficulties(); }); });
      }
    }
  }

  if (table.IsEmpty())
  {
    plUiPanel* pRow = BodyRow(pBody, 44.0f);
    AddLabel(pRow, plRectFloat(s_fPad, 4.0f, fW * 0.6f, 32.0f), "No difficulties: the mode plays as tuned. The menu offers none.", Muted(), s_uiSmall);
    if (!bReadOnly)
    {
      const float fPreset = ButtonWidth("Add Easy, Normal, Hard");
      AddTextButton(pRow, plRectFloat(fW - s_fPad - fPreset, 8.0f, fPreset, 24.0f), "GameMode.Difficulty.Presets", "Add Easy, Normal, Hard", "Three difficulties to start from; Normal plays as tuned", [this]()
        { Defer([this]() { AddDifficulty(true); }); },
        true);
    }
    return;
  }

  // one column per difficulty
  const float fLabel = 170.0f;
  const float fColumn = plMath::Clamp((fW - fLabel - 2.0f * s_fPad) / plMath::Max<float>(1.0f, (float)table.GetCount()), 96.0f, 150.0f);
  const float fX0 = s_fPad + fLabel;

  // names, default, remove
  {
    plUiPanel* pRow = BodyRow(pBody, 34.0f);
    AddLabel(pRow, plRectFloat(s_fPad, 5.0f, fLabel - 8.0f, 24.0f), "Name", Muted(), s_uiNormal);

    for (plUInt32 c = 0; c < table.GetCount(); ++c)
    {
      const float x = fX0 + c * fColumn;
      const bool bIsDefault = table[c].m_sName.IsEqual_NoCase(sDefault) || (sDefault.IsEmpty() && c == 0);

      if (bReadOnly)
      {
        AddLabel(pRow, plRectFloat(x, 5.0f, fColumn - 8.0f, 24.0f), table[c].m_sName, bIsDefault ? GameplayColor() : Foreground(), s_uiNormal);
        continue;
      }

      AddTextField(pRow, plRectFloat(x, 5.0f, fColumn - 34.0f, 24.0f), Fmt("GameMode.Difficulty.{}.Name", c), table[c].m_sName, "name", "The name the menu shows and the session keeps", [this, c](const plString& sText)
        { SetDifficultyValue(c, "Name", sText); });

      AddTextButton(pRow, plRectFloat(x + fColumn - 30.0f, 5.0f, 22.0f, 24.0f), Fmt("GameMode.Difficulty.{}.Remove", c), "\xC3\x97", "Removes this difficulty", [this, c]()
        { Defer([this, c]() { RemoveDifficulty(c); }); });
    }
  }
  {
    plUiPanel* pRow = BodyRow(pBody, 30.0f);
    AddLabel(pRow, plRectFloat(s_fPad, 3.0f, fLabel - 8.0f, 24.0f), "Default", Muted(), s_uiNormal);

    for (plUInt32 c = 0; c < table.GetCount(); ++c)
    {
      const bool bIsDefault = table[c].m_sName.IsEqual_NoCase(sDefault) || (sDefault.IsEmpty() && c == 0);
      const plString sName = table[c].m_sName;
      AddCheckBox(pRow, plRectFloat(fX0 + c * fColumn, 3.0f, CheckBoxWidth("default"), 24.0f), Fmt("GameMode.Difficulty.{}.Default", c), "default", bIsDefault, "The difficulty a player gets who chose one this mode does not have", [this, sName, bReadOnly]()
        {
          if (!bReadOnly)
            SetModeValue("DefaultDifficulty", sName); });
    }
  }

  // the settings, grouped as the difficulty type groups them
  plHybridArray<const plAbstractProperty*, 16> properties;
  plGetStaticRTTI<plFpsDifficulty>()->GetAllProperties(properties);

  plString sGroup;
  for (const plAbstractProperty* pAbstract : properties)
  {
    if (pAbstract->GetCategory() != plPropertyCategory::Member || plStringView(pAbstract->GetPropertyName()) == "Name")
      continue;

    const auto* pProp = static_cast<const plAbstractMemberProperty*>(pAbstract);
    const plString sThisGroup = GroupOf(pProp);
    if (sThisGroup != sGroup)
    {
      sGroup = sThisGroup;
      plUiPanel* pGroupRow = BodyRow(pBody, 24.0f);
      AddLabel(pGroupRow, plRectFloat(s_fPad, 4.0f, fW - 2.0f * s_fPad, 18.0f), sGroup.GetView(), Dimmed(Muted()), s_uiTiny);
    }

    plUiPanel* pRow = BodyRow(pBody, 30.0f);
    const plString sName = pProp->GetPropertyName();

    // "Enemy Aim Error Scale" reads "Enemy aim error ×"
    plStringBuilder sLabel = Spaced(sName);
    if (sLabel.EndsWith(" Scale"))
    {
      sLabel.Shrink(0, 6);
      sLabel.Append(" \xC3\x97");
    }
    AddLabel(pRow, plRectFloat(s_fPad, 3.0f, fLabel - 8.0f, 24.0f), sLabel, Muted(), s_uiNormal);

    for (plUInt32 c = 0; c < table.GetCount(); ++c)
    {
      const plRectFloat cell(fX0 + c * fColumn, 3.0f, fColumn - 8.0f, 24.0f);
      const plVariant value = plReflectionUtils::GetMemberPropertyValue(pProp, &table[c]);
      const plString sControl = Fmt("GameMode.Difficulty.{}.{}", c, sName);

      if (bReadOnly)
      {
        AddLabel(pRow, cell, value.ConvertTo<plString>(), Foreground(), s_uiNormal, true);
      }
      else if (pProp->GetAttributeByType<plAssetBrowserAttribute>() != nullptr)
      {
        // an AI Profile: the picker; empty means the enemies' own
        const plString sCurrent = value.ConvertTo<plString>();
        const plString sShown = sCurrent.IsEmpty() ? plString("own") : plString(plPathUtils::GetFileName(AbsolutePathOf(sCurrent)));
        const plString sFilter = pProp->GetAttributeByType<plAssetBrowserAttribute>()->GetTypeFilter();
        AddTextButton(pRow, plRectFloat(cell.x, cell.y, cell.width - (sCurrent.IsEmpty() ? 0.0f : 26.0f), cell.height), sControl, sShown, "Pick an AI Profile every enemy uses at this difficulty", [this, c, sName, sCurrent, sFilter]()
          {
            Defer([this, c, sName, sCurrent, sFilter]()
              {
                plUuid current;
                if (auto pAsset = plAssetCurator::GetSingleton()->FindSubAsset(sCurrent); pAsset.isValid())
                  current = pAsset->m_Data.m_Guid;

                plEngineAssetPicker::Result picked;
                if (!plEngineAssetPicker::PickAsset(nullptr, current, sFilter, picked, "Pick an AI Profile") || !picked.m_Guid.IsValid())
                  return;

                plStringBuilder sGuid;
                plConversionUtils::ToString(picked.m_Guid, sGuid);
                SetDifficultyValue(c, sName, plString(sGuid)); }); });

        if (!sCurrent.IsEmpty())
        {
          AddTextButton(pRow, plRectFloat(cell.x + cell.width - 22.0f, cell.y, 22.0f, cell.height), Fmt("{}.Clear", sControl), "\xC3\x97", "The enemies' own tuning again", [this, c, sName]()
            { Defer([this, c, sName]() { SetDifficultyValue(c, sName, plString()); }); });
        }
      }
      else if (value.IsNumber())
      {
        const bool bInteger = !value.IsFloatingPoint();
        AddNumberField(pRow, cell, sControl, value.ConvertTo<double>(), bInteger ? 0 : 2, "", "", bInteger ? "-1: the mode's" : "1 changes nothing", [this, c, sName, bInteger](const plString& sText)
          {
            double f = 0.0;
            if (ParseNumber(sText, f))
              SetDifficultyValue(c, sName, bInteger ? plVariant((plInt32)plMath::Round(f)) : plVariant((float)f));
            Invalidate(); });
      }
    }
  }
}

void plFpsGameModeView::FindUsers()
{
  // a scan of the curator: at most every two seconds, not on every rebuild
  if (m_UsersFound.IsPositive() && plTime::Now() - m_UsersFound < plTime::MakeFromSeconds(2.0))
    return;

  m_UsersFound = plTime::Now();
  m_Levels.Clear();
  m_Children.Clear();

  plStringBuilder sGuid;
  plConversionUtils::ToString(GetDocument()->GetGuid(), sGuid);

  plDynamicArray<plUuid> modes;
  {
    auto assets = plAssetCurator::GetSingleton()->GetKnownAssets();
    for (auto it = assets->GetIterator(); it.IsValid(); ++it)
    {
      const plAssetInfo* pInfo = it.Value();
      if (pInfo->m_pDocumentTypeDescriptor == nullptr || it.Key() == GetDocument()->GetGuid())
        continue;

      const plStringView sType = pInfo->m_pDocumentTypeDescriptor->m_sDocumentTypeName;
      if (sType == "FpsGameMode")
      {
        modes.PushBack(it.Key());
      }
      else if (sType == "Scene" && pInfo->m_Info != nullptr && pInfo->m_Info->m_PackageDependencies.Contains(sGuid))
      {
        User& user = m_Levels.ExpandAndGetRef();
        user.m_sName = plPathUtils::GetFileName(pInfo->m_Path.GetAbsolutePath());
        user.m_sPath = pInfo->m_Path.GetAbsolutePath();
        user.m_sHow = "uses it";
      }
    }
  }

  for (const plUuid& guid : modes)
  {
    plStringBuilder s;
    plConversionUtils::ToString(guid, s);

    plFpsGameModeData data;
    if (plFpsToolView::ReadAsset(s, plGetStaticRTTI<plFpsGameModeData>(), &data) && data.m_sBasedOn == sGuid)
    {
      User& user = m_Children.ExpandAndGetRef();
      user.m_sName = plFpsGameModeEditor::GetAssetName(s);
      user.m_sPath = AbsolutePathOf(s);
      user.m_sHow = Fmt("{} values set", data.m_OverriddenProperties.GetCount());
    }
  }
}

void plFpsGameModeView::BuildContent(plUiPanel* pRoot, const plVec2& vSize)
{
  using namespace plEditorUi;

  auto* pDoc = static_cast<plFpsGameModeAssetDocument*>(GetDocument());
  const plDocumentObject* pData = GetDataObject();
  const plDocumentObject* pMode = pDoc->GetModeObject();
  const bool bReadOnly = GetDocument()->IsReadOnly();

  if (pData == nullptr)
  {
    AddEmptyState(pRoot, Icon::Sequence, "No game mode data", "This document has no plFpsGameModeData object.");
    return;
  }

  FindUsers();

  plUiScrollView* pBody = ScrollBody(pRoot, plRectFloat(0.0f, 0.0f, vSize.x, vSize.y), "GameMode.Body");
  const float fW = vSize.x - ScrollbarGutter;
  const float fLabel = 104.0f;
  const float fX = s_fPad + fLabel;
  const float fField = plMath::Max(120.0f, fW - fX - s_fPad);

  plDynamicArray<plString> overrides;
  pDoc->ComputeOverrides(overrides);

  plStringBuilder sGuid;
  plConversionUtils::ToString(GetDocument()->GetGuid(), sGuid);

  // the header: name, description, Based On, class
  {
    const float fHeight = (bReadOnly ? 30.0f : 0.0f) + 4.0f * 32.0f + 14.0f;
    plUiPanel* pHead = BodyRow(pBody, fHeight, Surface());
    float y = 8.0f;

    if (bReadOnly)
    {
      AddLabel(pHead, plRectFloat(s_fPad, y, fW - 2.0f * s_fPad, 22.0f), "A package mode: read-only. Base a project mode on it (Based On) to change values.", HoldColor(), s_uiSmall);
      y += 30.0f;
    }

    auto label = [&](plStringView sText)
    { AddLabel(pHead, plRectFloat(s_fPad, y, fLabel - 8.0f, 24.0f), sText, Muted(), s_uiNormal); };

    label("Display name");
    AddTextField(pHead, plRectFloat(fX, y, fField, 24.0f), "GameMode.Name", pData->GetTypeAccessor().GetValue("DisplayName").ConvertTo<plString>(), "made from the class name", "What menus and the HUD call the mode", [this](const plString& sText)
      { SetDataProperty("DisplayName", sText, "Set Display Name"); },
      !bReadOnly);
    y += 32.0f;

    label("Description");
    AddTextField(pHead, plRectFloat(fX, y, fField, 24.0f), "GameMode.Description", pData->GetTypeAccessor().GetValue("Description").ConvertTo<plString>(), "one or two sentences for the Play menu", "Shown on the Play screen", [this](const plString& sText)
      { SetDataProperty("Description", sText, "Set Description"); },
      !bReadOnly);
    y += 32.0f;

    // Based On: the chain, each base a link, then the picker
    label("Based on");
    {
      float x = fX;
      const float fCenter = y;

      const plString sSelf = GetDocumentName();
      const float fSelf = TextWidth(sSelf) + 16.0f;
      auto* pSelfPlate = plEditorUi::Panel(pHead);
      Place(pSelfPlate, plRectFloat(x, fCenter, fSelf, 24.0f));
      pSelfPlate->m_Color = WithAlpha(GameplayColor(), 40);
      pSelfPlate->m_vCornerRadius = plVec4(4.0f);
      AddLabel(pHead, plRectFloat(x + 8.0f, fCenter, fSelf, 24.0f), sSelf, GameplayColor(), s_uiNormal);
      x += fSelf + 6.0f;

      plString sBase = pDoc->GetBasedOn();
      for (plUInt32 uiDepth = 0; !sBase.IsEmpty() && uiDepth < 8; ++uiDepth)
      {
        AddLabel(pHead, plRectFloat(x, fCenter, 14.0f, 24.0f), "\xE2\x86\x90", Muted(), s_uiNormal);
        x += 16.0f;

        const plString sName = plFpsGameModeEditor::GetAssetName(sBase);
        const plString sOpen = sBase;
        const float fButton = ButtonWidth(sName);
        AddTextButton(pHead, plRectFloat(x, fCenter, fButton, 24.0f), Fmt("GameMode.Chain.{}", uiDepth), sName, "Opens this base", [sOpen]()
          { OpenAsset(sOpen); });
        x += fButton + 6.0f;

        plFpsGameModeData data;
        if (!plFpsToolView::ReadAsset(sBase, plGetStaticRTTI<plFpsGameModeData>(), &data))
          break;
        sBase = data.m_sBasedOn;
      }

      if (pMode != nullptr)
      {
        AddLabel(pHead, plRectFloat(x, fCenter, 14.0f, 24.0f), "\xE2\x86\x90", Muted(), s_uiNormal);
        x += 16.0f;
        const plString sClass = Fmt("{} class", plFpsGameModes::MakeDisplayName(pMode->GetType()));
        AddLabel(pHead, plRectFloat(x, fCenter, TextWidth(sClass) + 4.0f, 24.0f), sClass, Muted(), s_uiNormal);
        x += TextWidth(sClass) + 16.0f;
      }

      if (!bReadOnly)
      {
        // the bases to choose from: every other mode that is not built on this one
        plDynamicArray<plFpsGameModeEditor::ModeAsset> assets;
        plFpsGameModeEditor::FindModeAssets(assets);

        plDynamicArray<plString> choices;
        plDynamicArray<plString> values;
        choices.PushBack("No base");
        values.PushBack(plString());
        plUInt32 uiCurrent = 0;

        for (const auto& asset : assets)
        {
          if (asset.m_sGuid == sGuid)
            continue;

          bool bDescendant = false;
          for (const User& child : m_Children)
            bDescendant |= child.m_sPath == AbsolutePathOf(asset.m_sGuid);
          if (bDescendant)
            continue;

          if (asset.m_sGuid == pDoc->GetBasedOn())
            uiCurrent = choices.GetCount();

          choices.PushBack(asset.m_sName);
          values.PushBack(asset.m_sGuid);
        }

        const float fSelect = plMath::Min(220.0f, SelectWidth(choices));
        AddSelect(pHead, plRectFloat(plMath::Max(x, fW - s_fPad - fSelect), fCenter, fSelect, 24.0f), "GameMode.BasedOn", choices, uiCurrent, "The mode this one builds on", [this, values](plUInt32 uiPick)
          {
            if (uiPick < values.GetCount())
              Defer([this, sValue = values[uiPick]]() { SetBasedOn(sValue); }); });
      }
    }
    y += 32.0f;

    // the class: built-in modes and the project's own
    label("Class");
    {
      plSet<const plRTTI*> types;
      plReflectionUtils::GatherTypesDerivedFromClass(plGetStaticRTTI<plFpsGameMode>(), types);

      plDynamicArray<const plRTTI*> classes;
      for (const plRTTI* pType : types)
      {
        if (pType->GetAllocator()->CanAllocate())
          classes.PushBack(pType);
      }
      classes.Sort([](const plRTTI* a, const plRTTI* b)
        { return plFpsGameModes::MakeDisplayName(a).Compare(plFpsGameModes::MakeDisplayName(b)) < 0; });

      plDynamicArray<plString> choices;
      plUInt32 uiCurrent = 0;
      if (pMode == nullptr)
        choices.PushBack("Pick a class");

      for (const plRTTI* pType : classes)
      {
        if (pMode != nullptr && pType == pMode->GetType())
          uiCurrent = choices.GetCount();
        choices.PushBack(Fmt("{} Mode", plFpsGameModes::MakeDisplayName(pType)));
      }

      if (bReadOnly)
      {
        AddLabel(pHead, plRectFloat(fX, y, fField, 24.0f), uiCurrent < choices.GetCount() ? choices[uiCurrent].GetView() : plStringView(), Foreground(), s_uiNormal);
      }
      else
      {
        const bool bNoMode = pMode == nullptr;
        AddSelect(pHead, plRectFloat(fX, y, plMath::Min(fField, 260.0f), 24.0f), "GameMode.Class", choices, uiCurrent, "The mode's behaviour: a built-in mode or one of the project's (C++ or script)", [this, classes, bNoMode](plUInt32 uiPick)
          {
            const plUInt32 uiIndex = bNoMode ? uiPick - 1 : uiPick;
            if ((!bNoMode || uiPick > 0) && uiIndex < classes.GetCount())
              Defer([this, pType = classes[uiIndex]]() { SetModeClass(pType); }); });
      }
    }
  }

  if (pMode == nullptr)
  {
    plUiPanel* pRow = BodyRow(pBody, 60.0f);
    AddLabel(pRow, plRectFloat(s_fPad, 16.0f, fW - 2.0f * s_fPad, 24.0f), "Pick a class above: its values appear here.", Muted(), s_uiNormal);
    return;
  }

  plDynamicArray<const plAbstractMemberProperty*> properties;
  {
    // grouped, each group once, in the order its first property comes (the Prefabs of a class and of its base
    // together)
    plDynamicArray<const plAbstractMemberProperty*> all;
    GetModeProperties(pMode->GetType(), all);

    plDynamicArray<plString> groups;
    for (const plAbstractMemberProperty* pProp : all)
    {
      const plString sGroup = GroupOf(pProp);
      if (!groups.Contains(sGroup))
        groups.PushBack(sGroup);
    }

    for (const plString& sGroup : groups)
    {
      for (const plAbstractMemberProperty* pProp : all)
      {
        if (GroupOf(pProp) == sGroup)
          properties.PushBack(pProp);
      }
    }
  }

  // the tools: the filter, what the dots mean, Play As
  {
    plUiPanel* pTools = BodyRow(pBody, 40.0f);
    float x = s_fPad;

    const plString sAll = Fmt("All values ({})", properties.GetCount());
    const plString sSet = Fmt("Set here ({})", overrides.GetCount());
    AddTab(pTools, plRectFloat(x, 6.0f, TabWidth(sAll), 28.0f), "GameMode.Filter.All", sAll, !m_bSetHereOnly, [this]()
      { m_bSetHereOnly = false; Invalidate(); });
    x += TabWidth(sAll);
    AddTab(pTools, plRectFloat(x, 6.0f, TabWidth(sSet), 28.0f), "GameMode.Filter.Set", sSet, m_bSetHereOnly, [this]()
      { m_bSetHereOnly = true; Invalidate(); });
    x += TabWidth(sSet) + 14.0f;

    const bool bPlayingAs = plFpsGameModeEditor::GetPlayAs() == sGuid;
    const plString sPlayAs = bPlayingAs ? plString("Playing every level as this mode") : plString("Play As this mode");
    const float fPlayAs = ButtonWidth(sPlayAs);
    AddTextButton(pTools, plRectFloat(fW - s_fPad - fPlayAs, 8.0f, fPlayAs, 24.0f), "GameMode.PlayAs", sPlayAs, "Play As: the editor's play mode runs this mode in any level, whatever the level asks for", [this, bPlayingAs, sGuid]()
      {
        plFpsGameModeEditor::SetPlayAs(bPlayingAs ? plStringView() : sGuid.GetView());
        Invalidate(); },
      false, true, bPlayingAs);

    const plString sHint = pDoc->GetBasedOn().IsEmpty() ? plString("No base: every value is set here.") : plString(Fmt("Values without a dot follow {}, also when it changes. Type a value to set it here.", m_sBaseName));
    AddLabel(pTools, plRectFloat(x, 8.0f, plMath::Max(40.0f, fW - s_fPad - fPlayAs - 10.0f - x), 24.0f), sHint, Muted(), s_uiSmall);
  }

  // the values, by group
  {
    const float fName = plMath::Clamp(fW * 0.26f, 110.0f, 200.0f);
    const float fEdit = plMath::Clamp(fW * 0.24f, 110.0f, 220.0f);
    const float fNameX = s_fPad + 14.0f;
    const float fEditX = fNameX + fName;
    const float fSourceX = fEditX + fEdit + 12.0f;
    const float fInherit = 64.0f;
    const float fSource = plMath::Max(40.0f, fW - s_fPad - fInherit - 8.0f - fSourceX);

    plString sGroup;
    bool bAny = false;

    for (const plAbstractMemberProperty* pProp : properties)
    {
      const plString sName = pProp->GetPropertyName();

      // shown in the difficulty table
      if (sName == "DefaultDifficulty")
        continue;

      const bool bSetHere = Contains(overrides, sName);
      if (m_bSetHereOnly && !bSetHere)
        continue;

      bAny = true;

      const plString sThisGroup = GroupOf(pProp);
      if (sThisGroup != sGroup)
      {
        sGroup = sThisGroup;
        plUiPanel* pGroupRow = BodyRow(pBody, 30.0f);
        SectionHeader(pGroupRow, plRectFloat(0.0f, 4.0f, fW, s_fHeaderHeight), sGroup);
      }

      plUiPanel* pRow = BodyRow(pBody, 30.0f);
      const plVariant value = pMode->GetTypeAccessor().GetValue(sName);

      if (bSetHere)
      {
        auto* pDot = plEditorUi::Panel(pRow);
        Place(pDot, plRectFloat(s_fPad, 12.0f, 7.0f, 7.0f));
        pDot->m_Color = GameplayColor();
        pDot->m_vCornerRadius = plVec4(3.5f);
      }

      AddLabel(pRow, plRectFloat(fNameX, 3.0f, fName - 6.0f, 24.0f), Spaced(sName), bSetHere ? Foreground() : Muted(), s_uiNormal);

      const plRectFloat edit(fEditX, 3.0f, fEdit, 24.0f);
      const plString sControl = Fmt("GameMode.Value.{}", sName);
      const plString sTip = bSetHere ? plString("Set here") : plString(Fmt("Follows {}: type a value to set it here", m_sBaseName.IsEmpty() ? plStringView("the class") : m_sBaseName.GetView()));

      const plAssetBrowserAttribute* pAssetAttribute = pProp->GetAttributeByType<plAssetBrowserAttribute>();

      if (bReadOnly)
      {
        const plString sShown = pAssetAttribute != nullptr ? (value.ConvertTo<plString>().IsEmpty() ? plString("None") : plString(plPathUtils::GetFileName(AbsolutePathOf(value.ConvertTo<plString>())))) : FormatValue(pProp, value);
        AddLabel(pRow, edit, sShown, bSetHere ? Foreground() : Muted(), s_uiNormal, pAssetAttribute == nullptr);
      }
      else if (pAssetAttribute != nullptr)
      {
        // an asset (a prefab): the field shows it and opens the editor's asset picker (search, folders, thumbnails);
        // the buttons beside it clear it and open it
        const plString sCurrent = value.ConvertTo<plString>();
        const plString sFilter = pAssetAttribute->GetTypeFilter();
        const float fButton = 24.0f;
        const float fButtons = sCurrent.IsEmpty() ? 0.0f : 2.0f * (fButton + 4.0f);
        const plRectFloat field(fEditX, 3.0f, plMath::Max(40.0f, fEdit - fButtons), 24.0f);

        auto* pField = plEditorUi::Panel(pRow);
        Place(pField, field);
        pField->m_Color = Raised();
        pField->m_vCornerRadius = plVec4(3.0f);
        pField->m_fBorderWidth = 1.0f;
        pField->m_BorderColor = Border();

        plString sShown = "None";
        if (!sCurrent.IsEmpty())
        {
          const plString sPath = AbsolutePathOf(sCurrent);
          sShown = sPath.IsEmpty() ? plString(Fmt("missing: {}", sCurrent)) : plString(plPathUtils::GetFileName(sPath));
        }

        plUiText* pText = AddLabel(pField, plRectFloat(6.0f, 0.0f, plMath::Max(field.width - 28.0f, 4.0f), field.height), sShown, sCurrent.IsEmpty() ? Dim() : Foreground(), s_uiNormal);
        pText->m_Overflow = plUiTextOverflow::Ellipsis;

        plUiImage* pIcon = SvgImage(pField, IconPath(Icon::Folder));
        Place(pIcon, plRectFloat(field.width - 19.0f, field.height * 0.5f - 6.5f, 13.0f, 13.0f));
        pIcon->m_Color = Muted();

        AddClickArea(pRow, field, sControl, "Pick the prefab in the asset browser", [this, sName, sCurrent, sFilter]()
          {
            // the picker is modal: it opens after this click is handled
            Defer([this, sName, sCurrent, sFilter]()
              {
                plUuid current;
                if (auto pAsset = plAssetCurator::GetSingleton()->FindSubAsset(sCurrent); pAsset.isValid())
                  current = pAsset->m_Data.m_Guid;

                plEngineAssetPicker::Result picked;
                if (!plEngineAssetPicker::PickAsset(nullptr, current, sFilter, picked, Fmt("Pick {}", Spaced(sName))) || !picked.m_Guid.IsValid())
                  return;

                plStringBuilder sGuid;
                plConversionUtils::ToString(picked.m_Guid, sGuid);
                SetModeValue(sName, plString(sGuid)); }); });

        if (!sCurrent.IsEmpty())
        {
          float x = field.x + field.width + 4.0f;
          AddTextButton(pRow, plRectFloat(x, 3.0f, fButton, 24.0f), Fmt("{}.Clear", sControl), "\xC3\x97", "Clears it (None)", [this, sName]()
            { Defer([this, sName]() { SetModeValue(sName, plString()); }); });
          x += fButton + 4.0f;
          AddTextButton(pRow, plRectFloat(x, 3.0f, fButton, 24.0f), Fmt("{}.Open", sControl), "\xE2\x86\x97", "Opens the prefab", [sCurrent]()
            { OpenAsset(sCurrent); });
        }
      }
      else if (value.IsA<bool>())
      {
        const bool bValue = value.Get<bool>();
        AddCheckBox(pRow, plRectFloat(fEditX, 3.0f, CheckBoxWidth(bValue ? "on" : "off"), 24.0f), sControl, bValue ? "on" : "off", bValue, sTip, [this, sName, bValue]()
          { SetModeValue(sName, !bValue); });
      }
      else if (pProp->GetFlags().IsAnySet(plPropertyFlags::IsEnum | plPropertyFlags::Bitflags))
      {
        plDynamicArray<plReflectionUtils::EnumKeyValuePair> entries;
        plReflectionUtils::GetEnumKeysAndValues(pProp->GetSpecificType(), entries);

        plDynamicArray<plString> choices;
        plDynamicArray<plInt64> values;
        plUInt32 uiCurrent = 0;
        for (const auto& entry : entries)
        {
          if (entry.m_iValue == value.ConvertTo<plInt64>())
            uiCurrent = choices.GetCount();
          choices.PushBack(Spaced(ShortEnumName(entry.m_sKey)));
          values.PushBack(entry.m_iValue);
        }

        AddSelect(pRow, edit, sControl, choices, uiCurrent, sTip, [this, sName, values](plUInt32 uiPick)
          {
            if (uiPick < values.GetCount())
              SetModeValue(sName, values[uiPick]); });
      }
      else if (value.IsA<plTime>())
      {
        AddNumberField(pRow, edit, sControl, value.Get<plTime>().GetSeconds(), 2, "", "s", sTip, [this, sName](const plString& sText)
          {
            double f = 0.0;
            if (ParseNumber(sText, f))
              SetModeValue(sName, plTime::MakeFromSeconds(plMath::Max(0.0, f)));
            Invalidate(); });
      }
      else if (value.IsNumber())
      {
        const bool bInteger = !value.IsFloatingPoint();
        AddNumberField(pRow, edit, sControl, value.ConvertTo<double>(), bInteger ? 0 : 2, "", "", sTip, [this, sName, bInteger](const plString& sText)
          {
            double f = 0.0;
            if (ParseNumber(sText, f))
              SetModeValue(sName, bInteger ? plVariant((plInt64)plMath::Round(f)) : plVariant(f));
            Invalidate(); });
      }
      else
      {
        AddTextField(pRow, edit, sControl, value.ConvertTo<plString>(), "", sTip, [this, sName](const plString& sText)
          { SetModeValue(sName, sText); });
      }

      // where it comes from
      const plAbstractMemberProperty* pBaseProp = m_pBase ? plReflectionUtils::GetMemberProperty(m_pBase->GetDynamicRTTI(), sName) : nullptr;
      plString sSource;
      if (pDoc->GetBasedOn().IsEmpty() || m_pBase == nullptr)
        sSource = "set here";
      else if (bSetHere)
        sSource = pBaseProp != nullptr ? plString(Fmt("set here \xC2\xB7 {} has {}", m_sBaseName, FormatValue(pProp, plReflectionUtils::GetMemberPropertyValue(pBaseProp, m_pBase.Borrow())))) : plString("set here (only this class has it)");
      else
        sSource = Fmt("from {}", m_sBaseName);

      AddLabel(pRow, plRectFloat(fSourceX, 3.0f, fSource, 24.0f), sSource, bSetHere ? GameplayColor() : Dimmed(Muted()), s_uiSmall);

      if (bSetHere && pBaseProp != nullptr && !bReadOnly)
      {
        AddTextButton(pRow, plRectFloat(fW - s_fPad - fInherit, 4.0f, fInherit, 22.0f), Fmt("GameMode.Inherit.{}", sName), "Inherit", Fmt("Take {}'s value again", m_sBaseName), [this, sName]()
          { Defer([this, sName]() { ResetProperty(sName); }); });
      }
    }

    if (!bAny && !(m_bSetHereOnly && Contains(overrides, "Difficulties")))
    {
      plUiPanel* pRow = BodyRow(pBody, 44.0f);
      AddLabel(pRow, plRectFloat(s_fPad, 10.0f, fW - 2.0f * s_fPad, 24.0f), Fmt("Nothing is set here: every value follows {}.", m_sBaseName), Muted(), s_uiNormal);
    }
  }

  // the difficulties: a table, set here or inherited as a whole
  if (!m_bSetHereOnly || Contains(overrides, "Difficulties"))
    BuildDifficulties(pBody, fW, Contains(overrides, "Difficulties"), bReadOnly);

  // who uses it, and what builds on it
  {
    const plUInt32 uiLines = plMath::Max<plUInt32>(1, plMath::Max(m_Levels.GetCount(), m_Children.GetCount()));
    plUiPanel* pFoot = BodyRow(pBody, 46.0f + uiLines * 26.0f, Surface());
    const float fHalf = (fW - 3.0f * s_fPad) * 0.5f;

    auto column = [&](float x, plStringView sTitle, const plDynamicArray<User>& users, plStringView sEmpty)
    {
      AddLabel(pFoot, plRectFloat(x, 10.0f, fHalf, 20.0f), sTitle, Muted(), s_uiTiny);
      float y = 32.0f;
      if (users.IsEmpty())
      {
        AddLabel(pFoot, plRectFloat(x, y, fHalf, 22.0f), sEmpty, Dimmed(Muted()), s_uiSmall);
        return;
      }

      for (plUInt32 i = 0; i < users.GetCount(); ++i)
      {
        const plString sPath = users[i].m_sPath;
        const float fButton = plMath::Min(fHalf * 0.6f, ButtonWidth(users[i].m_sName));
        AddTextButton(pFoot, plRectFloat(x, y, fButton, 22.0f), Fmt("GameMode.User.{}.{}", sTitle, i), users[i].m_sName, "Opens it", [sPath]()
          { plEditorApp::GetSingleton()->OpenDocumentQueued(sPath); });
        AddLabel(pFoot, plRectFloat(x + fButton + 8.0f, y, fHalf - fButton - 8.0f, 22.0f), users[i].m_sHow, Muted(), s_uiSmall);
        y += 26.0f;
      }
    };

    column(s_fPad, "LEVELS THAT USE IT", m_Levels, "No level lists it yet: add it to an FPS Level's Supported Modes.");
    column(2.0f * s_fPad + fHalf, "MODES BUILT ON IT", m_Children, "None. A change here reaches every mode built on it.");
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsPlaylistView

namespace
{
  /// How many entries the Play screen of a menu document shows (FpsSample's has four slots).
  constexpr plUInt32 s_uiPlaySlots = 4;
} // namespace

plFpsPlaylistView::plFpsPlaylistView(plDocument* pDocument)
  : plFpsToolView("FpsPlaylistView", pDocument)
{
}

plFpsPlaylistView::~plFpsPlaylistView() = default;

void plFpsPlaylistView::Refresh() {}

void plFpsPlaylistView::OnDataChanged()
{
  // the maps and modes to choose from: a curator scan, at most every two seconds
  if (!m_ChoicesFound.IsPositive() || plTime::Now() - m_ChoicesFound > plTime::MakeFromSeconds(2.0))
  {
    m_ChoicesFound = plTime::Now();
    m_Scenes.Clear();
    m_Modes.Clear();

    auto assets = plAssetCurator::GetSingleton()->GetKnownAssets();
    for (auto it = assets->GetIterator(); it.IsValid(); ++it)
    {
      const plAssetInfo* pInfo = it.Value();
      if (pInfo->m_pDocumentTypeDescriptor == nullptr || pInfo->m_pDocumentTypeDescriptor->m_sDocumentTypeName != "Scene")
        continue;

      // the menu loads a scene by its path in the data directory ("Scenes/Range.plScene")
      Choice& c = m_Scenes.ExpandAndGetRef();
      c.m_sValue = pInfo->m_Path.GetDataDirRelativePath();
      c.m_sLabel = plPathUtils::GetFileName(pInfo->m_Path.GetAbsolutePath());
    }

    m_Scenes.Sort([](const Choice& a, const Choice& b)
      { return a.m_sLabel.Compare(b.m_sLabel) < 0; });

    plDynamicArray<plFpsGameModeEditor::ModeAsset> modes;
    plFpsGameModeEditor::FindModeAssets(modes);
    for (const auto& mode : modes)
    {
      Choice& c = m_Modes.ExpandAndGetRef();
      c.m_sValue = mode.m_sGuid;
      c.m_sLabel = mode.m_sClass.IsEmpty() || mode.m_sClass == mode.m_sName ? mode.m_sName : plString(Fmt("{} \xC2\xB7 {}", mode.m_sName, mode.m_sClass));
    }
  }

  const plUInt32 uiCount = GetEntryCount();
  if (uiCount > 0 && m_uiSelected >= uiCount)
    m_uiSelected = uiCount - 1;

  Invalidate();
}

plUInt32 plFpsPlaylistView::GetEntryCount() const
{
  const plDocumentObject* pData = GetDataObject();
  return pData ? (plUInt32)pData->GetTypeAccessor().GetCount("Entries") : 0;
}

const plDocumentObject* plFpsPlaylistView::GetEntry(plUInt32 uiIndex) const
{
  const plDocumentObject* pData = GetDataObject();
  if (pData == nullptr || uiIndex >= GetEntryCount())
    return nullptr;

  const plVariant guid = pData->GetTypeAccessor().GetValue("Entries", uiIndex);
  return guid.IsA<plUuid>() ? GetDocument()->GetObjectManager()->GetObject(guid.Get<plUuid>()) : nullptr;
}

void plFpsPlaylistView::SetEntryValue(plUInt32 uiIndex, plStringView sProperty, const plVariant& value, plStringView sUndo)
{
  const plDocumentObject* pEntry = GetEntry(uiIndex);
  if (pEntry == nullptr || GetDocument()->IsReadOnly())
    return;

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction(sUndo);
  if (pAccessor->SetValueByName(pEntry, sProperty, value).Failed())
    pAccessor->CancelTransaction();
  else
    pAccessor->FinishTransaction();
}

void plFpsPlaylistView::SetFact(plUInt32 uiIndex, plUInt32 uiFact, const plString& sText)
{
  const plDocumentObject* pEntry = GetEntry(uiIndex);
  if (pEntry == nullptr || GetDocument()->IsReadOnly())
    return;

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction("Set Fact");

  // the lines before it exist (empty), so line 3 can be set first
  plInt32 iCount = pEntry->GetTypeAccessor().GetCount("Facts");
  while (iCount <= (plInt32)uiFact)
  {
    pAccessor->InsertValueByName(pEntry, "Facts", plString(), iCount).LogFailure();
    ++iCount;
  }

  pAccessor->SetValueByName(pEntry, "Facts", sText, uiFact).LogFailure();

  // trailing empty lines go
  for (plInt32 i = pEntry->GetTypeAccessor().GetCount("Facts") - 1; i >= 0; --i)
  {
    if (!pEntry->GetTypeAccessor().GetValue("Facts", i).ConvertTo<plString>().IsEmpty())
      break;
    pAccessor->RemoveValueByName(pEntry, "Facts", i).LogFailure();
  }

  pAccessor->FinishTransaction();
}

void plFpsPlaylistView::AddEntry(bool bDuplicate)
{
  const plDocumentObject* pData = GetDataObject();
  if (pData == nullptr || GetDocument()->IsReadOnly())
    return;

  const plDocumentObject* pSource = bDuplicate ? GetEntry(m_uiSelected) : nullptr;
  if (bDuplicate && pSource == nullptr)
    return;

  const plUInt32 uiIndex = GetEntryCount() == 0 ? 0 : (bDuplicate ? m_uiSelected + 1 : GetEntryCount());

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction(bDuplicate ? "Duplicate Entry" : "Add Entry");

  plUuid guid = plUuid::MakeUuid();
  if (pAccessor->AddObjectByName(pData, "Entries", (plInt32)uiIndex, plGetStaticRTTI<plFpsMenuMode>(), guid).Failed())
  {
    pAccessor->CancelTransaction();
    return;
  }

  const plDocumentObject* pNew = GetDocument()->GetObjectManager()->GetObject(guid);
  if (pNew != nullptr && pSource != nullptr)
  {
    for (const char* szProperty : {"Description", "Scene", "GameMode", "LevelName", "Available", "LockedText"})
      pAccessor->SetValueByName(pNew, szProperty, pSource->GetTypeAccessor().GetValue(szProperty)).LogFailure();

    pAccessor->SetValueByName(pNew, "Name", Fmt("{} COPY", pSource->GetTypeAccessor().GetValue("Name").ConvertTo<plString>())).LogFailure();

    const plInt32 iFacts = pSource->GetTypeAccessor().GetCount("Facts");
    for (plInt32 i = 0; i < iFacts; ++i)
      pAccessor->InsertValueByName(pNew, "Facts", pSource->GetTypeAccessor().GetValue("Facts", i), i).LogFailure();
  }
  else if (pNew != nullptr)
  {
    // a new entry starts locked: it is shown, not played, until it has a map
    pAccessor->SetValueByName(pNew, "Name", plString("NEW ENTRY")).LogFailure();
    pAccessor->SetValueByName(pNew, "Available", false).LogFailure();
  }

  pAccessor->FinishTransaction();
  m_uiSelected = uiIndex;
}

void plFpsPlaylistView::RemoveEntry()
{
  const plDocumentObject* pEntry = GetEntry(m_uiSelected);
  if (pEntry == nullptr || GetDocument()->IsReadOnly())
    return;

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction("Remove Entry");
  pAccessor->RemoveObject(pEntry).LogFailure();
  pAccessor->FinishTransaction();

  if (m_uiSelected > 0)
    --m_uiSelected;
}

void plFpsPlaylistView::MoveEntry(plUInt32 uiIndex, plInt32 iDelta)
{
  // moving down is moving the next entry up
  if (iDelta > 0)
  {
    if (uiIndex + 1 >= GetEntryCount())
      return;

    MoveEntry(uiIndex + 1, -1);
    m_uiSelected = uiIndex + 1;
    return;
  }

  const plDocumentObject* pEntry = GetEntry(uiIndex);
  const plDocumentObject* pData = GetDataObject();
  if (pEntry == nullptr || pData == nullptr || uiIndex == 0 || GetDocument()->IsReadOnly())
    return;

  plObjectAccessorBase* pAccessor = GetDocument()->GetObjectAccessor();
  pAccessor->StartTransaction("Move Entry");
  pAccessor->MoveObjectByName(pEntry, pData, "Entries", (plInt32)uiIndex - 1).LogFailure();
  pAccessor->FinishTransaction();
  m_uiSelected = uiIndex - 1;
}

void plFpsPlaylistView::Warnings(const plDocumentObject* pEntry, plDynamicArray<plString>& out_warnings) const
{
  const plIReflectedTypeAccessor& a = pEntry->GetTypeAccessor();
  const bool bReady = a.GetValue("Available").ConvertTo<bool>();
  const plString sScene = a.GetValue("Scene").ConvertTo<plString>();
  const plString sMode = a.GetValue("GameMode").ConvertTo<plString>();

  if (bReady && sScene.IsEmpty())
    out_warnings.PushBack("A ready entry needs a map.");

  if (!sMode.IsEmpty() && !plAssetCurator::GetSingleton()->FindSubAsset(sMode).isValid())
    out_warnings.PushBack("The mode asset is missing.");

  if (!bReady && a.GetValue("LockedText").ConvertTo<plString>().IsEmpty())
    out_warnings.PushBack("A locked entry should say why (Locked text).");
}

void plFpsPlaylistView::BuildContent(plUiPanel* pRoot, const plVec2& vSize)
{
  using namespace plEditorUi;

  const plDocumentObject* pData = GetDataObject();
  if (pData == nullptr)
  {
    AddEmptyState(pRoot, Icon::Sequence, "No playlist data", "This document has no plFpsPlaylistData object.");
    return;
  }

  const bool bReadOnly = GetDocument()->IsReadOnly();
  const plUInt32 uiCount = GetEntryCount();

  const float fList = plMath::Clamp(vSize.x * 0.3f, 240.0f, 340.0f);
  const bool bPreview = vSize.x - fList > 640.0f;
  const float fPreview = bPreview ? 280.0f : 0.0f;
  const float fForm = vSize.x - fList - fPreview;

  // the column behind the list and the preview
  {
    auto* pListBack = plEditorUi::Panel(pRoot);
    Place(pListBack, plRectFloat(0.0f, 0.0f, fList, vSize.y));
    pListBack->m_Color = Surface();

    auto* pLine = plEditorUi::Panel(pRoot);
    Place(pLine, plRectFloat(fList - 1.0f, 0.0f, 1.0f, vSize.y));
    pLine->m_Color = Line();

    if (bPreview)
    {
      auto* pPreviewBack = plEditorUi::Panel(pRoot);
      Place(pPreviewBack, plRectFloat(vSize.x - fPreview, 0.0f, fPreview, vSize.y));
      pPreviewBack->m_Color = Surface();

      auto* pLine2 = plEditorUi::Panel(pRoot);
      Place(pLine2, plRectFloat(vSize.x - fPreview, 0.0f, 1.0f, vSize.y));
      pLine2->m_Color = Line();
    }
  }

  // the list: header, cards, buttons
  {
    const float fFooter = 40.0f;
    SectionHeader(pRoot, plRectFloat(0.0f, 0.0f, fList - 1.0f, s_fHeaderHeight), Fmt("Entries \xC2\xB7 {}", uiCount));

    const bool bLoop = pData->GetTypeAccessor().GetValue("Loop").ConvertTo<bool>();
    const float fLoop = CheckBoxWidth("Loop");
    AddCheckBox(pRoot, plRectFloat(fList - 1.0f - fLoop - 8.0f, 1.0f, fLoop, s_fHeaderHeight - 2.0f), "Playlist.Loop", "Loop", bLoop, "After the last entry, Next starts again with the first", [this, bLoop]()
      { SetDataProperty("Loop", !bLoop, "Set Loop"); });

    plUiScrollView* pCards = ScrollBody(pRoot, plRectFloat(0.0f, s_fHeaderHeight, fList - 1.0f, vSize.y - s_fHeaderHeight - fFooter), "Playlist.Cards");
    const float fCardW = fList - 1.0f - ScrollbarGutter;

    if (uiCount > s_uiPlaySlots)
    {
      plUiPanel* pNote = BodyRow(pCards, 34.0f);
      AddLabel(pNote, plRectFloat(s_fPad, 4.0f, fCardW - 2.0f * s_fPad, 26.0f), Fmt("{} entries: check the Play screen has a slot for each (FpsSample's has {}).", uiCount, s_uiPlaySlots), HoldColor(), s_uiSmall);
    }

    for (plUInt32 i = 0; i < uiCount; ++i)
    {
      const plDocumentObject* pEntry = GetEntry(i);
      if (pEntry == nullptr)
        continue;

      const plIReflectedTypeAccessor& a = pEntry->GetTypeAccessor();
      const bool bSelected = i == m_uiSelected;
      const bool bReady = a.GetValue("Available").ConvertTo<bool>();
      const plString sScene = a.GetValue("Scene").ConvertTo<plString>();
      const plString sMode = a.GetValue("GameMode").ConvertTo<plString>();

      plDynamicArray<plString> warnings;
      Warnings(pEntry, warnings);

      plUiPanel* pRow = BodyRow(pCards, 58.0f);
      auto* pCard = plEditorUi::Panel(pRow);
      Place(pCard, plRectFloat(8.0f, 4.0f, fCardW - 12.0f, 50.0f));
      pCard->m_Color = bSelected ? WithAlpha(Accent(), 40) : Field();
      pCard->m_vCornerRadius = plVec4(5.0f);

      // the whole card selects; the arrows on top of it move
      AddClickArea(pRow, plRectFloat(8.0f, 4.0f, fCardW - 12.0f, 50.0f), Fmt("Playlist.Card.{}", i), "Select", [this, i]()
        {
          m_uiSelected = i;
          Invalidate(); });

      AddLabel(pRow, plRectFloat(16.0f, 4.0f, 20.0f, 50.0f), Fmt("{}", i + 1), Muted(), s_uiNormal, true);

      const float fTextW = fCardW - 12.0f - 40.0f - 110.0f;
      AddLabel(pRow, plRectFloat(40.0f, 8.0f, fTextW, 20.0f), a.GetValue("Name").ConvertTo<plString>(), bReady ? Foreground() : Muted(), s_uiNormal);

      plStringBuilder sMeta;
      sMeta = sScene.IsEmpty() ? plStringView("no map") : plPathUtils::GetFileName(sScene);
      sMeta.Append(" \xC2\xB7 ", sMode.IsEmpty() ? plString("level's mode") : plFpsGameModeEditor::GetAssetName(sMode));
      AddLabel(pRow, plRectFloat(40.0f, 28.0f, fTextW, 20.0f), sMeta, Muted(), s_uiSmall);

      const float fRight = fCardW - 4.0f;
      const plString sState = !warnings.IsEmpty() ? plString(Fmt("! {}", bReady ? "Ready" : "Locked")) : plString(bReady ? "Ready" : "Locked");
      AddLabel(pRow, plRectFloat(fRight - 104.0f, 8.0f, 60.0f, 20.0f), sState, !warnings.IsEmpty() ? HoldColor() : (bReady ? GoodColor() : Muted()), s_uiSmall);

      if (!bReadOnly)
      {
        AddTextButton(pRow, plRectFloat(fRight - 40.0f, 8.0f, 26.0f, 20.0f), Fmt("Playlist.Up.{}", i), "\xE2\x96\xB2", "Move up", [this, i]()
          { Defer([this, i]() { MoveEntry(i, -1); }); },
          false, i > 0);
        AddTextButton(pRow, plRectFloat(fRight - 40.0f, 30.0f, 26.0f, 20.0f), Fmt("Playlist.Down.{}", i), "\xE2\x96\xBC", "Move down", [this, i]()
          { Defer([this, i]() { MoveEntry(i, 1); }); },
          false, i + 1 < uiCount);
      }
    }

    if (uiCount == 0)
    {
      plUiPanel* pRow = BodyRow(pCards, 50.0f);
      AddLabel(pRow, plRectFloat(s_fPad, 12.0f, fCardW - 2.0f * s_fPad, 24.0f), "No entries yet: Add one.", Muted(), s_uiNormal);
    }

    BarStrip(pRoot, plRectFloat(0.0f, vSize.y - fFooter, fList - 1.0f, fFooter));
    float x = s_fPad;
    for (plUInt32 uiButton = 0; uiButton < 3 && !bReadOnly; ++uiButton)
    {
      const char* szLabel = uiButton == 0 ? "+ Add entry" : (uiButton == 1 ? "Duplicate" : "Remove");
      const float fButton = ButtonWidth(szLabel);
      AddTextButton(pRoot, plRectFloat(x, vSize.y - fFooter + 8.0f, fButton, 24.0f), Fmt("Playlist.Action.{}", uiButton), szLabel, uiButton == 0 ? "Adds an entry at the end" : (uiButton == 1 ? "Adds a copy of the selected entry after it" : "Removes the selected entry"), [this, uiButton]()
        { Defer([this, uiButton]()
            {
              if (uiButton == 0)
                AddEntry(false);
              else if (uiButton == 1)
                AddEntry(true);
              else
                RemoveEntry(); }); },
        uiButton == 0, uiButton == 0 || uiCount > 0);
      x += fButton + 6.0f;
    }
  }

  const plDocumentObject* pEntry = GetEntry(m_uiSelected);
  if (pEntry == nullptr)
    return;

  const plIReflectedTypeAccessor& a = pEntry->GetTypeAccessor();
  const plUInt32 uiSel = m_uiSelected;
  const bool bReady = a.GetValue("Available").ConvertTo<bool>();
  const plString sMode = a.GetValue("GameMode").ConvertTo<plString>();

  // the form of the selected entry
  {
    plUiScrollView* pForm = ScrollBody(pRoot, plRectFloat(fList, 0.0f, fForm, vSize.y), "Playlist.Form");
    const float fW = fForm - ScrollbarGutter;
    const float fLabel = 104.0f;
    const float fX = s_fPad + fLabel;
    const float fField = plMath::Max(120.0f, fW - fX - s_fPad);

    auto section = [&](plStringView sTitle)
    {
      plUiPanel* pRow = BodyRow(pForm, 32.0f);
      SectionHeader(pRow, plRectFloat(0.0f, 4.0f, fW, s_fHeaderHeight), sTitle);
    };

    auto fieldRow = [&](plStringView sLabel, float fHeight = 32.0f) -> plUiPanel*
    {
      plUiPanel* pRow = BodyRow(pForm, fHeight);
      AddLabel(pRow, plRectFloat(s_fPad, 4.0f, fLabel - 8.0f, 24.0f), sLabel, Muted(), s_uiNormal);
      return pRow;
    };

    auto textRow = [&](plStringView sLabel, const char* szProperty, plStringView sPlaceholder, plStringView sTooltip)
    {
      plUiPanel* pRow = fieldRow(sLabel);
      const plString sProp = szProperty;
      AddTextField(pRow, plRectFloat(fX, 4.0f, fField, 24.0f), Fmt("Playlist.{}", szProperty), a.GetValue(szProperty).ConvertTo<plString>(), sPlaceholder, sTooltip, [this, uiSel, sProp](const plString& sText)
        { SetEntryValue(uiSel, sProp, sText, Fmt("Set {}", sProp)); },
        !bReadOnly);
    };

    section(Fmt("Entry {}", uiSel + 1));
    textRow("Name", "Name", "", "The entry's title on the Play screen");
    textRow("Description", "Description", "a line under the title", "Shown when the entry is selected");

    section("What it starts");
    {
      plUiPanel* pRow = fieldRow("Map");
      const plString sScene = a.GetValue("Scene").ConvertTo<plString>();

      plDynamicArray<plString> choices;
      choices.PushBack("No map");
      plUInt32 uiCurrent = 0;
      for (const Choice& c : m_Scenes)
      {
        if (c.m_sValue == sScene)
          uiCurrent = choices.GetCount();
        choices.PushBack(c.m_sLabel);
      }

      // a path the curator does not know (a scene in a package not mounted) stays listed
      if (uiCurrent == 0 && !sScene.IsEmpty())
      {
        uiCurrent = choices.GetCount();
        choices.PushBack(sScene);
      }

      const plString sKeep = sScene;
      AddSelect(pRow, plRectFloat(fX, 4.0f, plMath::Min(fField, 280.0f), 24.0f), "Playlist.Scene", choices, uiCurrent, "The level the entry loads", [this, uiSel, sKeep](plUInt32 uiPick)
        {
          plString sValue;
          if (uiPick > 0 && uiPick - 1 < m_Scenes.GetCount())
            sValue = m_Scenes[uiPick - 1].m_sValue;
          else if (uiPick > 0)
            sValue = sKeep;
          Defer([this, uiSel, sValue]() { SetEntryValue(uiSel, "Scene", sValue, "Set Map"); }); });
    }
    {
      plUiPanel* pRow = fieldRow("Mode");

      plDynamicArray<plString> choices;
      choices.PushBack("The level's own mode");
      plUInt32 uiCurrent = 0;
      for (const Choice& c : m_Modes)
      {
        if (c.m_sValue == sMode)
          uiCurrent = choices.GetCount();
        choices.PushBack(c.m_sLabel);
      }

      AddSelect(pRow, plRectFloat(fX, 4.0f, plMath::Min(fField, 320.0f), 24.0f), "Playlist.Mode", choices, uiCurrent, "The Game Mode asset the session runs in the map", [this, uiSel](plUInt32 uiPick)
        {
          const plString sValue = (uiPick > 0 && uiPick - 1 < m_Modes.GetCount()) ? m_Modes[uiPick - 1].m_sValue : plString();
          Defer([this, uiSel, sValue]() { SetEntryValue(uiSel, "GameMode", sValue, "Set Mode"); }); });
    }
    {
      // the mode explained: class, base and the values a player notices
      plUiPanel* pRow = BodyRow(pForm, 76.0f);
      auto* pCard = plEditorUi::Panel(pRow);
      Place(pCard, plRectFloat(fX, 2.0f, fField, 68.0f));
      pCard->m_Color = Field();
      pCard->m_vCornerRadius = plVec4(5.0f);

      plString sName;
      plUniquePtr<plFpsGameMode> pMode = sMode.IsEmpty() ? plUniquePtr<plFpsGameMode>() : plFpsGameModeEditor::CreateEffectiveMode(sMode, &sName);
      if (pMode == nullptr)
      {
        AddLabel(pRow, plRectFloat(fX + 10.0f, 8.0f, fField - 20.0f, 56.0f), sMode.IsEmpty() ? plStringView("The map's FPS Level decides (its Game Mode Override).") : plStringView("The mode asset could not be read."), Muted(), s_uiSmall);
      }
      else
      {
        plFpsGameModeData data;
        plFpsToolView::ReadAsset(sMode, plGetStaticRTTI<plFpsGameModeData>(), &data);

        plStringBuilder sTitle = Fmt("{} Mode", plFpsGameModes::MakeDisplayName(pMode->GetDynamicRTTI()));
        if (!data.m_sBasedOn.IsEmpty())
          sTitle.AppendFormat("  \xC2\xB7  Based On {}", plFpsGameModeEditor::GetAssetName(data.m_sBasedOn));
        AddLabel(pRow, plRectFloat(fX + 10.0f, 6.0f, fField - 90.0f, 20.0f), sTitle, GameplayColor(), s_uiSmall);

        // the values that change how it plays
        plStringBuilder sFacts;
        for (const char* szProperty : {"Lives", "MaxAlive", "WaveDelay", "ScoreLimit", "TimeLimit", "Warmup"})
        {
          const auto* pProp = plReflectionUtils::GetMemberProperty(pMode->GetDynamicRTTI(), szProperty);
          if (pProp == nullptr)
            continue;
          sFacts.AppendWithSeparator("  \xC2\xB7  ", Fmt("{} {}", Spaced(szProperty), FormatValue(pProp, plReflectionUtils::GetMemberPropertyValue(pProp, pMode.Borrow()))));
        }
        AddLabel(pRow, plRectFloat(fX + 10.0f, 26.0f, fField - 20.0f, 20.0f), sFacts, Muted(), s_uiSmall);

        const plString sOpen = sMode;
        AddTextButton(pRow, plRectFloat(fX + fField - 74.0f, 42.0f, 64.0f, 22.0f), "Playlist.OpenMode", "Open", "Opens the mode in the Game Mode editor", [sOpen]()
          { OpenAsset(sOpen); });
      }
    }
    textRow("Loading title", "LevelName", "from the map's file name", "Shown on the loading screen");

    section("Availability");
    {
      plUiPanel* pRow = fieldRow("State");
      AddTab(pRow, plRectFloat(fX, 2.0f, TabWidth("Ready"), 28.0f), "Playlist.Ready", "Ready", bReady, [this, uiSel]()
        { Defer([this, uiSel]() { SetEntryValue(uiSel, "Available", true, "Make Entry Ready"); }); });
      AddTab(pRow, plRectFloat(fX + TabWidth("Ready"), 2.0f, TabWidth("Locked"), 28.0f), "Playlist.Locked", "Locked", !bReady, [this, uiSel]()
        { Defer([this, uiSel]() { SetEntryValue(uiSel, "Available", false, "Lock Entry"); }); });
    }
    if (!bReady)
      textRow("Locked text", "LockedText", "why it cannot be played yet", "Shown instead of the description while it is locked");

    section("Facts \xC2\xB7 up to 3 lines");
    for (plUInt32 f = 0; f < 3; ++f)
    {
      plUiPanel* pRow = fieldRow(Fmt("Line {}", f + 1));
      const plString sFact = (plInt32)f < a.GetCount("Facts") ? a.GetValue("Facts", f).ConvertTo<plString>() : plString();
      AddTextField(pRow, plRectFloat(fX, 4.0f, fField, 24.0f), Fmt("Playlist.Fact.{}", f), sFact, "Label: value", "A line under the description on the Play screen", [this, uiSel, f](const plString& sText)
        { SetFact(uiSel, f, sText); },
        !bReadOnly);
    }

    plDynamicArray<plString> warnings;
    Warnings(pEntry, warnings);
    for (const plString& sWarning : warnings)
    {
      plUiPanel* pRow = BodyRow(pForm, 24.0f);
      AddLabel(pRow, plRectFloat(s_fPad, 2.0f, fW - 2.0f * s_fPad, 20.0f), Fmt("\xE2\x9A\xA0 {}", sWarning), HoldColor(), s_uiSmall);
    }
  }

  // the Play screen as the player sees it
  if (bPreview)
  {
    const float x0 = vSize.x - fPreview + s_fPad;
    const float fW = fPreview - 2.0f * s_fPad;
    SectionHeader(pRoot, plRectFloat(vSize.x - fPreview + 1.0f, 0.0f, fPreview - 1.0f, s_fHeaderHeight), "On the Play screen");

    float y = s_fHeaderHeight + 10.0f;
    const plUInt32 uiShown = plMath::Min(uiCount, s_uiPlaySlots);
    const float fScreenH = 40.0f + uiShown * 30.0f + 110.0f;

    auto* pScreen = plEditorUi::Panel(pRoot);
    Place(pScreen, plRectFloat(x0, y, fW, fScreenH));
    pScreen->m_Color = plColorGammaUB(12, 14, 17);
    pScreen->m_vCornerRadius = plVec4(6.0f);

    AddLabel(pRoot, plRectFloat(x0 + 12.0f, y + 8.0f, fW - 24.0f, 22.0f), "PLAY", Foreground(), s_uiSmall);
    y += 36.0f;

    for (plUInt32 i = 0; i < uiShown; ++i)
    {
      const plDocumentObject* pShown = GetEntry(i);
      if (pShown == nullptr)
        continue;

      const bool bShownReady = pShown->GetTypeAccessor().GetValue("Available").ConvertTo<bool>();
      auto* pSlot = plEditorUi::Panel(pRoot);
      Place(pSlot, plRectFloat(x0 + 10.0f, y, fW - 20.0f, 26.0f));
      pSlot->m_Color = i == m_uiSelected ? WithAlpha(GoodColor(), 40) : plColorGammaUB(255, 255, 255, 10);
      pSlot->m_vCornerRadius = plVec4(3.0f);

      AddLabel(pRoot, plRectFloat(x0 + 18.0f, y + 1.0f, fW - 100.0f, 24.0f), pShown->GetTypeAccessor().GetValue("Name").ConvertTo<plString>(), Foreground(), s_uiSmall);
      AddLabel(pRoot, plRectFloat(x0 + fW - 80.0f, y + 1.0f, 64.0f, 24.0f), bShownReady ? "READY" : "PLANNED", bShownReady ? GoodColor() : Muted(), s_uiTiny);
      y += 30.0f;
    }

    y += 6.0f;
    const plString sLine = bReady ? a.GetValue("Description").ConvertTo<plString>() : a.GetValue("LockedText").ConvertTo<plString>();
    AddLabel(pRoot, plRectFloat(x0 + 12.0f, y, fW - 24.0f, 36.0f), sLine.IsEmpty() ? plStringView(bReady ? "(no description)" : "(no locked text)") : sLine.GetView(), Muted(), s_uiSmall);
    y += 38.0f;

    for (plInt32 f = 0; f < plMath::Min(3, a.GetCount("Facts")); ++f)
    {
      AddLabel(pRoot, plRectFloat(x0 + 12.0f, y, fW - 24.0f, 20.0f), a.GetValue("Facts", f).ConvertTo<plString>(), Dimmed(Muted()), s_uiTiny);
      y += 20.0f;
    }

    AddLabel(pRoot, plRectFloat(x0, s_fHeaderHeight + 18.0f + fScreenH, fW, 36.0f), m_uiSelected >= s_uiPlaySlots ? plStringView("This entry is past the Play screen's slots: it is not shown.") : plStringView("The selected entry, as the player sees it."), Muted(), s_uiTiny);
  }
}

//////////////////////////////////////////////////////////////////////////
// windows

plFpsGameModeAssetDocumentWindow::plFpsGameModeAssetDocumentWindow(plDocument* pDocument)
  : plDocumentWindow(pDocument)
{
  SetMenuBarActions("FpsGameModeAssetMenuBar");
  SetToolBarActions("FpsGameModeAssetToolBar");

  // the mode view edits everything: no property grid listing the same values a second time
  AddRow<plFpsAssetTitleRow>({"FpsGameModeTitleRow", "Game Mode"}, plFpsAssetTitleRow::Height, pDocument, "Game Mode", GameplayColor());
  AddPanel<plFpsGameModeView>({ViewPanelId, "Game Mode"}, pDocument);

  if (const plDocumentObject* pData = plFpsToolView::FindDataObject(pDocument))
    pDocument->GetSelectionManager()->SetSelection(pData);
}

plFpsGameModeAssetDocumentWindow::~plFpsGameModeAssetDocumentWindow()
{
  DestroyPanels();
}

plFpsPlaylistAssetDocumentWindow::plFpsPlaylistAssetDocumentWindow(plDocument* pDocument, plStringView sKind)
  : plDocumentWindow(pDocument)
{
  SetMenuBarActions("FpsPlaylistAssetMenuBar");
  SetToolBarActions("FpsPlaylistAssetToolBar");

  AddRow<plFpsAssetTitleRow>({"FpsPlaylistTitleRow", sKind}, plFpsAssetTitleRow::Height, pDocument, sKind, GameplayColor());

  // a playlist has its own editor; the shared-settings assets are a short list of values the grid shows well
  if (pDocument->GetDynamicRTTI()->IsDerivedFrom<plFpsPlaylistAssetDocument>())
    AddPanel<plFpsPlaylistView>({"FpsPlaylistViewDockWidget", "Playlist"}, pDocument);
  else
    AddPropertiesPanel({PropertiesPanelId, "Properties", plEditorUiDockRole::Center});

  if (const plDocumentObject* pData = plFpsToolView::FindDataObject(pDocument))
    pDocument->GetSelectionManager()->SetSelection(pData);
}

plFpsPlaylistAssetDocumentWindow::~plFpsPlaylistAssetDocumentWindow()
{
  DestroyPanels();
}
