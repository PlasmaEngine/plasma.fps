#include <FpsPlugin/FpsPCH.h>

#include <Foundation/Serialization/AbstractObjectGraph.h>
#include <FpsPlugin/Tools/FpsAssetMigration.h>

plStringView plFpsAssetMigration::GetAssetTypeFor(plStringView sCustomDataType)
{
  if (sCustomDataType == "plFpsWeaponData")
    return "FpsWeapon";

  if (sCustomDataType == "plFpsMovementProfile")
    return "FpsMovementProfile";

  return {};
}

plStringView plFpsAssetMigration::GetFileExtensionFor(plStringView sAssetType)
{
  if (sAssetType == "FpsWeapon")
    return "plFpsWeaponAsset";

  if (sAssetType == "FpsMovementProfile")
    return "plFpsMovementProfileAsset";

  return {};
}

plStatus plFpsAssetMigration::ConvertCustomDataDocument(plAbstractObjectGraph& inout_header, plAbstractObjectGraph& inout_objects, plString& out_sAssetType)
{
  // the properties object and the data object its Type property points to
  plAbstractObjectNode* pProperties = nullptr;
  for (auto it = inout_objects.GetAllNodes().GetIterator(); it.IsValid(); ++it)
  {
    if (it.Value()->GetType() == "plCustomDataAssetProperties")
    {
      pProperties = it.Value();
      break;
    }
  }

  if (pProperties == nullptr)
    return plStatus("The document is not a Custom Data document.");

  const plAbstractObjectNode::Property* pType = pProperties->FindProperty("Type");
  if (pType == nullptr || !pType->m_Value.IsA<plUuid>())
    return plStatus("The Custom Data document has no data object.");

  const plUuid dataGuid = pType->m_Value.Get<plUuid>();
  const plAbstractObjectNode* pData = inout_objects.GetNode(dataGuid);
  if (pData == nullptr)
    return plStatus("The Custom Data document's data object is missing.");

  const plStringView sAssetType = GetAssetTypeFor(pData->GetType());
  if (sAssetType.IsEmpty())
    return plStatus(plFmt("Custom Data of type '{}' has no FPS asset type.", pData->GetType()));

  plAbstractObjectNode* pRoot = inout_objects.GetNodeByName("ObjectTree");
  if (pRoot == nullptr)
    return plStatus("The document has no object tree.");

  plAbstractObjectNode* pInfo = nullptr;
  for (auto it = inout_header.GetAllNodes().GetIterator(); it.IsValid(); ++it)
  {
    if (it.Value()->FindProperty("AssetType") != nullptr)
    {
      pInfo = it.Value();
      break;
    }
  }

  if (pInfo == nullptr)
    return plStatus("The document header has no asset type.");

  // the data object becomes the document's only top-level object
  plVariantArray children;
  children.PushBack(dataGuid);
  pRoot->ChangeProperty("Children", children);
  inout_objects.RemoveNode(pProperties->GetGuid());

  pInfo->ChangeProperty("AssetType", plString(sAssetType));

  out_sAssetType = sAssetType;
  return plStatus(PL_SUCCESS);
}
