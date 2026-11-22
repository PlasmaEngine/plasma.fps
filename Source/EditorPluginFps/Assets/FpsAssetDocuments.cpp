#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorPluginFps/Assets/FpsAssetDocuments.h>
#include <EditorPluginFps/Assets/FpsAssetWindows.h>
#include <EditorPluginFps/GameModes/FpsGameModeEditor.h>
#include <Foundation/Serialization/AbstractObjectGraph.h>
#include <Foundation/Serialization/BinarySerializer.h>
#include <FpsPlugin/Character/FpsMovementProfile.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>
#include <ToolsFoundation/Serialization/DocumentObjectConverter.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsDataAssetDocument, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsWeaponAssetDocument, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsMovementProfileAssetDocument, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsAssetDocumentManager, 1, plRTTIDefaultAllocator<plFpsAssetDocumentManager>)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsAiProfileAssetDocument, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsHealthProfileAssetDocument, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsLocomotionSetAssetDocument, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsControlsAssetDocument, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

#define PL_FPS_DEFINE_PROFILE_DOCUMENT(NAME, DATA)                                                                                             \
  NAME::NAME(plStringView sDocumentPath)                                                                                                       \
    : plFpsDataAssetDocument(sDocumentPath, PL_DEFAULT_NEW(plSimpleDocumentObjectManager<DATA>), plGetStaticRTTI<DATA>())                    \
  {                                                                                                                                            \
  }

PL_FPS_DEFINE_PROFILE_DOCUMENT(plFpsAiProfileAssetDocument, plFpsAiProfile)
PL_FPS_DEFINE_PROFILE_DOCUMENT(plFpsHealthProfileAssetDocument, plFpsHealthProfile)
PL_FPS_DEFINE_PROFILE_DOCUMENT(plFpsLocomotionSetAssetDocument, plFpsLocomotionSet)
PL_FPS_DEFINE_PROFILE_DOCUMENT(plFpsControlsAssetDocument, plFpsControls)

//////////////////////////////////////////////////////////////////////////
// documents

plFpsDataAssetDocument::plFpsDataAssetDocument(plStringView sDocumentPath, plDocumentObjectManager* pObjectManager, const plRTTI* pDataType)
  : plAssetDocument(sDocumentPath, pObjectManager, plAssetDocEngineConnection::None)
  , m_pDataType(pDataType)
{
}

plDocumentObject* plFpsDataAssetDocument::GetDataObject()
{
  auto& children = GetObjectManager()->GetRootObject()->GetChildren();
  return children.IsEmpty() ? nullptr : children[0];
}

void plFpsDataAssetDocument::InitializeAfterLoading(bool bFirstTimeCreation)
{
  // a new document gets its data object with the type's defaults
  plDocumentObject* pRoot = GetObjectManager()->GetRootObject();
  if (pRoot->GetChildren().IsEmpty())
  {
    plDocumentObject* pObject = GetObjectManager()->CreateObject(m_pDataType);
    GetObjectManager()->AddObject(pObject, pRoot, "Children", 0);
  }

  plAssetDocument::InitializeAfterLoading(bFirstTimeCreation);
}

plTransformStatus plFpsDataAssetDocument::InternalTransformAsset(plStreamWriter& stream, plStringView sOutputTag, const plPlatformProfile* pAssetProfile, const plAssetFileHeader& AssetHeader, plBitflags<plTransformFlags> transformFlags)
{
  plDocumentObject* pData = GetDataObject();
  if (pData == nullptr || pData->GetType() != m_pDataType)
    return plStatus(plFmt("The document has no {} object.", m_pDataType->GetTypeName()));

  // the output a Custom Data asset writes: plCustomDataResource reads the node named "root"
  plAbstractObjectGraph graph;
  plDocumentObjectConverterWriter writer(&graph, GetObjectManager());
  if (plAbstractObjectNode* pNode = writer.AddObjectToGraph(pData, "root"))
    PatchDataNode(graph, *pNode);

  plAbstractGraphBinarySerializer::Write(stream, &graph);
  return plStatus(PL_SUCCESS);
}

void plFpsDataAssetDocument::AttachMetaDataBeforeSaving(plAbstractObjectGraph& graph) const
{
  SUPER::AttachMetaDataBeforeSaving(graph);

  const plDocumentObject* pData = const_cast<plFpsDataAssetDocument*>(this)->GetDataObject();
  if (pData == nullptr)
    return;

  if (plAbstractObjectNode* pNode = graph.GetNode(pData->GetGuid()))
    PatchDataNode(graph, *pNode);
}

plFpsWeaponAssetDocument::plFpsWeaponAssetDocument(plStringView sDocumentPath)
  : plFpsDataAssetDocument(sDocumentPath, PL_DEFAULT_NEW(plSimpleDocumentObjectManager<plFpsWeaponData>), plGetStaticRTTI<plFpsWeaponData>())
{
}

plFpsMovementProfileAssetDocument::plFpsMovementProfileAssetDocument(plStringView sDocumentPath)
  : plFpsDataAssetDocument(sDocumentPath, PL_DEFAULT_NEW(plSimpleDocumentObjectManager<plFpsMovementProfile>), plGetStaticRTTI<plFpsMovementProfile>())
{
}

//////////////////////////////////////////////////////////////////////////
// manager

plFpsAssetDocumentManager::plFpsAssetDocumentManager()
{
  plDocumentManager::s_Events.AddEventHandler(plMakeDelegate(&plFpsAssetDocumentManager::OnDocumentManagerEvent, this));

  m_WeaponType.m_sDocumentTypeName = "FpsWeapon";
  m_WeaponType.m_sFileExtension = "plFpsWeaponAsset";
  m_WeaponType.m_sIcon = ":/AssetIcons/FpsWeapon.svg";
  m_WeaponType.m_sAssetCategory = "Gameplay";
  m_WeaponType.m_pDocumentType = plGetStaticRTTI<plFpsWeaponAssetDocument>();
  m_WeaponType.m_pManager = this;
  m_WeaponType.m_CompatibleTypes.PushBack("CompatibleAsset_FpsWeapon");
  m_WeaponType.m_sResourceFileExtension = "plFpsWeapon";
  m_WeaponType.m_AssetDocumentFlags = plAssetDocumentFlags::AutoTransformOnSave;

  m_MovementType.m_sDocumentTypeName = "FpsMovementProfile";
  m_MovementType.m_sFileExtension = "plFpsMovementProfileAsset";
  m_MovementType.m_sIcon = ":/AssetIcons/FpsMovementProfile.svg";
  m_MovementType.m_sAssetCategory = "Gameplay";
  m_MovementType.m_pDocumentType = plGetStaticRTTI<plFpsMovementProfileAssetDocument>();
  m_MovementType.m_pManager = this;
  m_MovementType.m_CompatibleTypes.PushBack("CompatibleAsset_FpsMovementProfile");
  m_MovementType.m_sResourceFileExtension = "plFpsMovementProfile";
  m_MovementType.m_AssetDocumentFlags = plAssetDocumentFlags::AutoTransformOnSave;

  m_GameModeType.m_sDocumentTypeName = "FpsGameMode";
  m_GameModeType.m_sFileExtension = "plFpsGameModeAsset";
  m_GameModeType.m_sIcon = ":/AssetIcons/FpsGameMode.svg";
  m_GameModeType.m_sAssetCategory = "Gameplay";
  m_GameModeType.m_pDocumentType = plGetStaticRTTI<plFpsGameModeAssetDocument>();
  m_GameModeType.m_pManager = this;
  m_GameModeType.m_CompatibleTypes.PushBack("CompatibleAsset_FpsGameMode");
  m_GameModeType.m_sResourceFileExtension = "plFpsGameMode";
  m_GameModeType.m_AssetDocumentFlags = plAssetDocumentFlags::AutoTransformOnSave;

  m_PlaylistType.m_sDocumentTypeName = "FpsPlaylist";
  m_PlaylistType.m_sFileExtension = "plFpsPlaylistAsset";
  m_PlaylistType.m_sIcon = ":/AssetIcons/FpsPlaylist.svg";
  m_PlaylistType.m_sAssetCategory = "Gameplay";
  m_PlaylistType.m_pDocumentType = plGetStaticRTTI<plFpsPlaylistAssetDocument>();
  m_PlaylistType.m_pManager = this;
  m_PlaylistType.m_CompatibleTypes.PushBack("CompatibleAsset_FpsPlaylist");
  m_PlaylistType.m_sResourceFileExtension = "plFpsPlaylist";
  m_PlaylistType.m_AssetDocumentFlags = plAssetDocumentFlags::AutoTransformOnSave;

  InitType(m_AiProfileType, "FpsAiProfile", plGetStaticRTTI<plFpsAiProfileAssetDocument>());
  InitType(m_HealthProfileType, "FpsHealthProfile", plGetStaticRTTI<plFpsHealthProfileAssetDocument>());
  InitType(m_LocomotionSetType, "FpsLocomotionSet", plGetStaticRTTI<plFpsLocomotionSetAssetDocument>());
  InitType(m_ControlsType, "FpsControls", plGetStaticRTTI<plFpsControlsAssetDocument>());
}

void plFpsAssetDocumentManager::InitType(plAssetDocumentTypeDescriptor& ref_type, const char* szName, const plRTTI* pDocumentType)
{
  // "FpsAiProfile": file .plFpsAiProfileAsset, output .plFpsAiProfile, compatible type CompatibleAsset_FpsAiProfile
  plStringBuilder s;

  ref_type.m_sDocumentTypeName = szName;
  s.SetFormat("pl{}Asset", szName);
  ref_type.m_sFileExtension = s;
  s.SetFormat(":/AssetIcons/{}.svg", szName);
  ref_type.m_sIcon = s;
  ref_type.m_sAssetCategory = "Gameplay";
  ref_type.m_pDocumentType = pDocumentType;
  ref_type.m_pManager = this;
  s.SetFormat("CompatibleAsset_{}", szName);
  ref_type.m_CompatibleTypes.PushBack(s);
  s.SetFormat("pl{}", szName);
  ref_type.m_sResourceFileExtension = s;
  ref_type.m_AssetDocumentFlags = plAssetDocumentFlags::AutoTransformOnSave;
}

plFpsAssetDocumentManager::~plFpsAssetDocumentManager()
{
  plDocumentManager::s_Events.RemoveEventHandler(plMakeDelegate(&plFpsAssetDocumentManager::OnDocumentManagerEvent, this));
}

void plFpsAssetDocumentManager::OnDocumentManagerEvent(const plDocumentManager::Event& e)
{
  if (e.m_Type != plDocumentManager::Event::Type::DocumentWindowRequested)
    return;

  if (e.m_pDocument->GetDynamicRTTI() == plGetStaticRTTI<plFpsWeaponAssetDocument>())
  {
    new plFpsWeaponAssetDocumentWindow(e.m_pDocument); // NOLINT: the window deletes itself when it closes
  }
  else if (e.m_pDocument->GetDynamicRTTI() == plGetStaticRTTI<plFpsMovementProfileAssetDocument>())
  {
    new plFpsMovementProfileAssetDocumentWindow(e.m_pDocument); // NOLINT: the window deletes itself when it closes
  }
  else if (e.m_pDocument->GetDynamicRTTI() == plGetStaticRTTI<plFpsGameModeAssetDocument>())
  {
    new plFpsGameModeAssetDocumentWindow(e.m_pDocument); // NOLINT: the window deletes itself when it closes
  }
  else if (e.m_pDocument->GetDynamicRTTI() == plGetStaticRTTI<plFpsPlaylistAssetDocument>())
  {
    new plFpsPlaylistAssetDocumentWindow(e.m_pDocument, "Playlist"); // NOLINT: the window deletes itself when it closes
  }
  else if (e.m_pDocument->GetDynamicRTTI() == plGetStaticRTTI<plFpsAiProfileAssetDocument>())
  {
    new plFpsPlaylistAssetDocumentWindow(e.m_pDocument, "AI Profile"); // NOLINT
  }
  else if (e.m_pDocument->GetDynamicRTTI() == plGetStaticRTTI<plFpsHealthProfileAssetDocument>())
  {
    new plFpsPlaylistAssetDocumentWindow(e.m_pDocument, "Health Profile"); // NOLINT
  }
  else if (e.m_pDocument->GetDynamicRTTI() == plGetStaticRTTI<plFpsLocomotionSetAssetDocument>())
  {
    new plFpsPlaylistAssetDocumentWindow(e.m_pDocument, "Locomotion Set"); // NOLINT
  }
  else if (e.m_pDocument->GetDynamicRTTI() == plGetStaticRTTI<plFpsControlsAssetDocument>())
  {
    new plFpsPlaylistAssetDocumentWindow(e.m_pDocument, "Controls"); // NOLINT
  }
}

void plFpsAssetDocumentManager::InternalCreateDocument(plStringView sDocumentTypeName, plStringView sPath, bool bCreateNewDocument, plDocument*& out_pDocument, const plDocumentObject* pOpenContext)
{
  if (sDocumentTypeName == "FpsMovementProfile")
    out_pDocument = new plFpsMovementProfileAssetDocument(sPath);
  else if (sDocumentTypeName == "FpsGameMode")
    out_pDocument = new plFpsGameModeAssetDocument(sPath);
  else if (sDocumentTypeName == "FpsPlaylist")
    out_pDocument = new plFpsPlaylistAssetDocument(sPath);
  else if (sDocumentTypeName == "FpsAiProfile")
    out_pDocument = new plFpsAiProfileAssetDocument(sPath);
  else if (sDocumentTypeName == "FpsHealthProfile")
    out_pDocument = new plFpsHealthProfileAssetDocument(sPath);
  else if (sDocumentTypeName == "FpsLocomotionSet")
    out_pDocument = new plFpsLocomotionSetAssetDocument(sPath);
  else if (sDocumentTypeName == "FpsControls")
    out_pDocument = new plFpsControlsAssetDocument(sPath);
  else
    out_pDocument = new plFpsWeaponAssetDocument(sPath);
}

void plFpsAssetDocumentManager::InternalGetSupportedDocumentTypes(plDynamicArray<const plDocumentTypeDescriptor*>& inout_DocumentTypes) const
{
  inout_DocumentTypes.PushBack(&m_WeaponType);
  inout_DocumentTypes.PushBack(&m_MovementType);
  inout_DocumentTypes.PushBack(&m_GameModeType);
  inout_DocumentTypes.PushBack(&m_PlaylistType);
  inout_DocumentTypes.PushBack(&m_AiProfileType);
  inout_DocumentTypes.PushBack(&m_HealthProfileType);
  inout_DocumentTypes.PushBack(&m_LocomotionSetType);
  inout_DocumentTypes.PushBack(&m_ControlsType);
}
