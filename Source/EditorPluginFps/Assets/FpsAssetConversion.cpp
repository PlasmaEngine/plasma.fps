#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorFramework/Assets/AssetCurator.h>
#include <EditorPluginFps/Assets/FpsAssetConversion.h>
#include <Foundation/IO/FileSystem/DeferredFileWriter.h>
#include <Foundation/IO/OSFile.h>
#include <Foundation/Serialization/AbstractObjectGraph.h>
#include <Foundation/Serialization/DdlSerializer.h>
#include <FpsPlugin/Tools/FpsAssetMigration.h>
#include <GuiFoundation/Action/ActionManager.h>
#include <GuiFoundation/Action/ActionMapManager.h>
#include <ToolsFoundation/Document/Document.h>
#include <ToolsFoundation/Document/DocumentManager.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsConvertAssetsAction, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

namespace
{
  plActionDescriptorHandle s_hConvertAction;
  constexpr const char* s_szCustomDataMenuBar = "CustomDataAssetMenuBar";
  constexpr const char* s_szMenuPath = "G.Tools.Document";

  /// The type descriptor of the Custom Data properties object is no longer needed once that object is gone.
  void RemoveCustomDataTypeInfo(plAbstractObjectGraph& ref_types)
  {
    plHybridArray<plUuid, 2> remove;
    for (auto it = ref_types.GetAllNodes().GetIterator(); it.IsValid(); ++it)
    {
      const plAbstractObjectNode::Property* pName = it.Value()->FindProperty("TypeName");
      if (pName != nullptr && pName->m_Value.IsA<plString>() && pName->m_Value.Get<plString>() == "plCustomDataAssetProperties")
        remove.PushBack(it.Key());
    }

    for (const plUuid& guid : remove)
      ref_types.RemoveNode(guid);
  }
} // namespace

plFpsAssetConversion::Result plFpsAssetConversion::ConvertProject()
{
  Result result;

  plDynamicArray<plString> candidates;
  {
    auto assets = plAssetCurator::GetSingleton()->GetKnownAssets();
    for (auto it = assets->GetIterator(); it.IsValid(); ++it)
    {
      const plAssetInfo* pInfo = it.Value();
      if (pInfo->m_pDocumentTypeDescriptor != nullptr && pInfo->m_pDocumentTypeDescriptor->m_sDocumentTypeName == "CustomData")
        candidates.PushBack(pInfo->m_Path.GetAbsolutePath());
    }
  }

  plDynamicArray<plUuid> converted;

  for (const plString& sPath : candidates)
  {
    plUniquePtr<plAbstractObjectGraph> pHeader;
    plUniquePtr<plAbstractObjectGraph> pObjects;
    plUniquePtr<plAbstractObjectGraph> pTypes;

    if (plDocument::ReadDocument(sPath, pHeader, pObjects, pTypes).Failed())
    {
      plLog::Error("FPS asset conversion: '{}' could not be read.", sPath);
      ++result.m_uiFailed;
      continue;
    }

    plString sAssetType;
    if (plFpsAssetMigration::ConvertCustomDataDocument(*pHeader, *pObjects, sAssetType).Failed())
      continue; // another Custom Data type

    plUuid documentGuid;
    for (auto it = pHeader->GetAllNodes().GetIterator(); it.IsValid(); ++it)
    {
      if (const plAbstractObjectNode::Property* pId = it.Value()->FindProperty("DocumentID"); pId != nullptr && pId->m_Value.IsA<plUuid>())
        documentGuid = pId->m_Value.Get<plUuid>();
    }

    if (plDocumentManager::GetDocumentByGuid(documentGuid) != nullptr)
    {
      plLog::Warning("FPS asset conversion: '{}' is open; close it and convert again.", sPath);
      ++result.m_uiSkipped;
      continue;
    }

    plStringBuilder sNewPath = sPath;
    sNewPath.ChangeFileExtension(plFpsAssetMigration::GetFileExtensionFor(sAssetType));

    if (plOSFile::ExistsFile(sNewPath))
    {
      plLog::Warning("FPS asset conversion: '{}' already exists, '{}' is left as it is.", sNewPath, sPath);
      ++result.m_uiSkipped;
      continue;
    }

    RemoveCustomDataTypeInfo(*pTypes);

    plDeferredFileWriter file;
    file.SetOutput(sNewPath);
    plAbstractGraphDdlSerializer::WriteDocument(file, pHeader.Borrow(), pObjects.Borrow(), pTypes.Borrow(), false);

    if (file.Close().Failed())
    {
      plLog::Error("FPS asset conversion: '{}' could not be written.", sNewPath);
      ++result.m_uiFailed;
      continue;
    }

    // two files with one GUID would confuse the asset curator: the old one goes at once
    if (plOSFile::DeleteFile(sPath).Failed())
    {
      plLog::Error("FPS asset conversion: '{}' could not be deleted; '{}' is removed again.", sPath, sNewPath);
      plOSFile::DeleteFile(sNewPath).IgnoreResult();
      ++result.m_uiFailed;
      continue;
    }

    plLog::Success("FPS asset conversion: '{}' is now an {} asset ('{}').", sPath, sAssetType, sNewPath);
    converted.PushBack(documentGuid);
    ++result.m_uiConverted;
  }

  if (!converted.IsEmpty())
  {
    plAssetCurator::GetSingleton()->CheckFileSystem();

    for (const plUuid& guid : converted)
    {
      const plTransformStatus status = plAssetCurator::GetSingleton()->TransformAsset(guid, plTransformFlags::TriggeredManually);
      if (status.Failed())
        plLog::Error("FPS asset conversion: transforming a converted asset failed: {}", status.m_sMessage);
    }
  }

  plLog::Info("FPS asset conversion: {} converted, {} skipped, {} failed.", result.m_uiConverted, result.m_uiSkipped, result.m_uiFailed);
  return result;
}

void plFpsAssetConversion::RegisterAction()
{
  s_hConvertAction = plActionManager::RegisterAction(plActionDescriptor(plActionType::Action, plActionScope::Global, "Fps.ConvertCustomDataAssets", "", "", [](const plActionContext& context) -> plAction*
    { return PL_DEFAULT_NEW(plFpsConvertAssetsAction, context, "Fps.ConvertCustomDataAssets"); }));

  if (plActionMap* pMap = plActionMapManager::GetActionMap(s_szCustomDataMenuBar))
    pMap->MapAction(s_hConvertAction, s_szMenuPath, 2.0f);
}

void plFpsAssetConversion::UnregisterAction()
{
  if (plActionMap* pMap = plActionMapManager::GetActionMap(s_szCustomDataMenuBar))
    pMap->UnmapAction(s_hConvertAction, s_szMenuPath).IgnoreResult();

  plActionManager::UnregisterAction(s_hConvertAction);
}

plFpsConvertAssetsAction::plFpsConvertAssetsAction(const plActionContext& context, const char* szName)
  : plButtonAction(context, szName, false, "")
{
}

void plFpsConvertAssetsAction::Execute(const plVariant& value)
{
  PL_IGNORE_UNUSED(value);
  plFpsAssetConversion::ConvertProject();
}
