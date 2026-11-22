#pragma once

#include <EditorFramework/Assets/AssetDocument.h>
#include <EditorFramework/Assets/AssetDocumentManager.h>
#include <EditorFramework/Assets/SimpleAssetDocument.h>
#include <EditorPluginFps/EditorPluginFpsDLL.h>

/// \brief A document of one of the package's data assets: its only top-level object is the data object (a reflected
/// plCustomData type such as plFpsWeaponData), edited in the property grid and the window's views.
///
/// The transform writes the data object the way a Custom Data asset does (a binary object graph whose node "root" is
/// the data object), so the runtime loads the output with the type's plCustomDataResource unchanged.
class PL_EDITORPLUGINFPS_DLL plFpsDataAssetDocument : public plAssetDocument
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsDataAssetDocument, plAssetDocument);

public:
  plFpsDataAssetDocument(plStringView sDocumentPath, plDocumentObjectManager* pObjectManager, const plRTTI* pDataType);

  /// The data object (the top-level object).
  plDocumentObject* GetDataObject();

protected:
  virtual void InitializeAfterLoading(bool bFirstTimeCreation) override;
  virtual plTransformStatus InternalTransformAsset(plStreamWriter& stream, plStringView sOutputTag, const plPlatformProfile* pAssetProfile, const plAssetFileHeader& AssetHeader, plBitflags<plTransformFlags> transformFlags) override;
  virtual void AttachMetaDataBeforeSaving(plAbstractObjectGraph& graph) const override;

  /// Changes the data object's node before it is saved and before it is transformed. Default: nothing.
  virtual void PatchDataNode(plAbstractObjectGraph& ref_graph, plAbstractObjectNode& ref_dataNode) const {}

private:
  const plRTTI* m_pDataType = nullptr;
};

/// \brief An FPS Weapon asset (.plFpsWeaponAsset): one plFpsWeaponData, loaded at runtime as plFpsWeaponDataResource.
class PL_EDITORPLUGINFPS_DLL plFpsWeaponAssetDocument : public plFpsDataAssetDocument
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsWeaponAssetDocument, plFpsDataAssetDocument);

public:
  plFpsWeaponAssetDocument(plStringView sDocumentPath);
};

/// \brief An FPS Movement Profile asset (.plFpsMovementProfileAsset): one plFpsMovementProfile, loaded at runtime as
/// plFpsMovementProfileResource.
class PL_EDITORPLUGINFPS_DLL plFpsMovementProfileAssetDocument : public plFpsDataAssetDocument
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsMovementProfileAssetDocument, plFpsDataAssetDocument);

public:
  plFpsMovementProfileAssetDocument(plStringView sDocumentPath);
};

/// \brief The shared-settings assets (AI Profile, Health Profile, Locomotion Set, Controls): one data object each, edited
/// in the property grid.
#define PL_FPS_DECLARE_PROFILE_DOCUMENT(NAME)                                \
  class PL_EDITORPLUGINFPS_DLL NAME : public plFpsDataAssetDocument          \
  {                                                                          \
    PL_ADD_DYNAMIC_REFLECTION(NAME, plFpsDataAssetDocument);                 \
                                                                             \
  public:                                                                    \
    NAME(plStringView sDocumentPath);                                        \
  }

PL_FPS_DECLARE_PROFILE_DOCUMENT(plFpsAiProfileAssetDocument);
PL_FPS_DECLARE_PROFILE_DOCUMENT(plFpsHealthProfileAssetDocument);
PL_FPS_DECLARE_PROFILE_DOCUMENT(plFpsLocomotionSetAssetDocument);
PL_FPS_DECLARE_PROFILE_DOCUMENT(plFpsControlsAssetDocument);

/// \brief The document manager of both FPS asset types ("FpsWeapon" and "FpsMovementProfile", category Gameplay).
/// Opens their document windows.
class PL_EDITORPLUGINFPS_DLL plFpsAssetDocumentManager : public plAssetDocumentManager
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsAssetDocumentManager, plAssetDocumentManager);

public:
  plFpsAssetDocumentManager();
  ~plFpsAssetDocumentManager();

  virtual OutputReliability GetAssetTypeOutputReliability() const override
  {
    // the data types live in a plugin that may have changed, so the outputs may need a new transform
    return plAssetDocumentManager::OutputReliability::Unknown;
  }

private:
  void OnDocumentManagerEvent(const plDocumentManager::Event& e);

  virtual void InternalCreateDocument(plStringView sDocumentTypeName, plStringView sPath, bool bCreateNewDocument, plDocument*& out_pDocument, const plDocumentObject* pOpenContext) override;
  virtual void InternalGetSupportedDocumentTypes(plDynamicArray<const plDocumentTypeDescriptor*>& inout_DocumentTypes) const override;

  virtual bool GeneratesProfileSpecificAssets() const override { return false; }

  plAssetDocumentTypeDescriptor m_WeaponType;
  plAssetDocumentTypeDescriptor m_MovementType;
  plAssetDocumentTypeDescriptor m_GameModeType;
  plAssetDocumentTypeDescriptor m_PlaylistType;
  plAssetDocumentTypeDescriptor m_AiProfileType;
  plAssetDocumentTypeDescriptor m_HealthProfileType;
  plAssetDocumentTypeDescriptor m_LocomotionSetType;
  plAssetDocumentTypeDescriptor m_ControlsType;

  void InitType(plAssetDocumentTypeDescriptor& ref_type, const char* szName, const plRTTI* pDocumentType);
};
