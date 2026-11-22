#pragma once

#include <EditorPluginFps/EditorPluginFpsDLL.h>
#include <Foundation/Types/Status.h>
#include <GuiFoundation/Action/BaseActions.h>

/// \brief Converts the project's Custom Data weapons and movement profiles into FPS Weapon and FPS Movement Profile
/// assets, keeping their GUIDs and values (see plFpsAssetMigration).
///
/// Each converted file is written next to the old one with the new extension, the old file is deleted, and the new
/// asset is transformed, so prefabs and scenes that reference the GUID keep working. Documents that are open are
/// skipped (the log names them).
namespace plFpsAssetConversion
{
  struct Result
  {
    plUInt32 m_uiConverted = 0;
    plUInt32 m_uiSkipped = 0;
    plUInt32 m_uiFailed = 0;
  };

  Result ConvertProject();

  /// Registers the "Fps.ConvertCustomDataAssets" action (global scope) and maps it into the Custom Data asset's menu
  /// bar under Tools.
  void RegisterAction();
  void UnregisterAction();
} // namespace plFpsAssetConversion

/// \brief The action that runs plFpsAssetConversion::ConvertProject.
class plFpsConvertAssetsAction : public plButtonAction
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsConvertAssetsAction, plButtonAction);

public:
  plFpsConvertAssetsAction(const plActionContext& context, const char* szName);

  virtual void Execute(const plVariant& value) override;
};
