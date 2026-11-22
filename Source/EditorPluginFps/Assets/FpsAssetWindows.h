#pragma once

#include <EditorPluginFps/EditorPluginFpsDLL.h>
#include <EditorUi/Content.h>
#include <GuiFoundation/DocumentWindow/DocumentWindow.h>

class plFpsWeaponEditorView;
class plFpsMovementProfileView;

/// \brief The row across the top of an FPS asset window: the asset kind on its category colour, the file name, its
/// folder and the assets that use it.
class plFpsAssetTitleRow : public plEditorUiContent
{
public:
  plFpsAssetTitleRow(plDocument* pDocument, plStringView sKind, const plColorGammaUB& kindColor);

  /// The row's height in logical units.
  static constexpr float Height = 30.0f;

protected:
  virtual void OnUiUpdate() override;

private:
  void Build();

  plDocument* m_pDocument = nullptr;
  plString m_sKind;
  plColorGammaUB m_KindColor;
  plVec2 m_vBuiltSize = plVec2::MakeZero();
};

/// \brief The window of an FPS Weapon document: the title row, the weapon list with the Test Range, Recoil Pattern,
/// Falloff and Compare views in the middle, and the property grid on the right.
class plFpsWeaponAssetDocumentWindow : public plDocumentWindow
{
public:
  plFpsWeaponAssetDocumentWindow(plDocument* pDocument);
  ~plFpsWeaponAssetDocumentWindow();

  static constexpr const char* ViewPanelId = "FpsWeaponAssetDockWidget";
  static constexpr const char* PropertiesPanelId = "FpsWeaponPropertiesDockWidget";
};

/// \brief The window of an FPS Movement Profile document: the title row, the profile drawn to scale in the middle and
/// the property grid on the right.
class plFpsMovementProfileAssetDocumentWindow : public plDocumentWindow
{
public:
  plFpsMovementProfileAssetDocumentWindow(plDocument* pDocument);
  ~plFpsMovementProfileAssetDocumentWindow();

  static constexpr const char* ViewPanelId = "FpsMovementProfileAssetDockWidget";
  static constexpr const char* PropertiesPanelId = "FpsMovementProfilePropertiesDockWidget";
};

/// \brief The action maps and the default arrangement of the FPS asset windows (OnLoadPlugin / OnUnloadPlugin).
namespace plFpsAssetWindows
{
  void Register();
  void Unregister();
} // namespace plFpsAssetWindows
