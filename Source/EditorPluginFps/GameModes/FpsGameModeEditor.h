#pragma once

#include <EditorPluginFps/AssetEditors/FpsToolView.h>
#include <EditorPluginFps/Assets/FpsAssetDocuments.h>
#include <Foundation/Containers/HashTable.h>
#include <Foundation/Types/UniquePtr.h>
#include <Foundation/Types/Uuid.h>
#include <GuiFoundation/DocumentWindow/DocumentWindow.h>

class plFpsGameMode;
class plFpsGameModeData;

/// \brief An FPS Game Mode asset (.plFpsGameModeAsset): one plFpsGameModeData, loaded at runtime as
/// plFpsGameModeDataResource.
///
/// With Based On, the document keeps every mode property, but only those whose value differs from the base count as
/// set here: they are written as Overridden Properties when the document is saved and transformed, and the property
/// grid shows the others as inherited (the base's value is their default, Revert takes it). When the document loads,
/// the properties it does not override take the base's current values, so edits to a base reach it.
class PL_EDITORPLUGINFPS_DLL plFpsGameModeAssetDocument : public plFpsDataAssetDocument
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGameModeAssetDocument, plFpsDataAssetDocument);

public:
  plFpsGameModeAssetDocument(plStringView sDocumentPath);

  /// The mode object (the data object's Mode), or nullptr while it has none.
  const plDocumentObject* GetModeObject() const;

  /// The Based On asset (a GUID string), empty when there is none.
  plString GetBasedOn() const;

  /// The mode properties set in this asset: with a base those whose value differs from it, without one all of them.
  void ComputeOverrides(plDynamicArray<plString>& out_properties) const;

  /// Copies the base's current values into the mode properties this asset does not override.
  void SyncWithBase();

  /// \brief After the editor changed Based On or the class itself: \a overrides are the properties set here, and the
  /// current base's values are what the rest follow.
  void RememberOverrides(const plDynamicArray<plString>& overrides);

  /// \brief The difficulty table counts as set here from now on (the editor copied it from the base to change it),
  /// or follows the base again.
  void SetDifficultiesSetHere(bool bSetHere);

protected:
  virtual void InitializeAfterLoading(bool bFirstTimeCreation) override;
  virtual void PatchDataNode(plAbstractObjectGraph& ref_graph, plAbstractObjectNode& ref_dataNode) const override;

private:
  /// The base's values at the last sync: a property still at that value did not change here.
  plHashTable<plString, plVariant> m_SyncedBase;
  plDynamicArray<plString> m_LoadedOverrides;
};

/// \brief An FPS Playlist asset (.plFpsPlaylistAsset): one plFpsPlaylistData.
class PL_EDITORPLUGINFPS_DLL plFpsPlaylistAssetDocument : public plFpsDataAssetDocument
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsPlaylistAssetDocument, plFpsDataAssetDocument);

public:
  plFpsPlaylistAssetDocument(plStringView sDocumentPath);
};

/// \brief Game modes in the editor: effective modes of assets, the list of mode assets, Play As, and the Based On
/// defaults of the property grid.
namespace plFpsGameModeEditor
{
  /// \brief The mode a Game Mode asset describes with its Based On chain applied, read from the open documents or the
  /// files (the editor does not load runtime resources). nullptr when the asset or its mode is missing.
  plUniquePtr<plFpsGameMode> CreateEffectiveMode(plStringView sAsset, plString* out_pDisplayName = nullptr, plUInt32 uiDepth = 0);

  struct ModeAsset
  {
    plUuid m_Guid;
    plString m_sGuid; ///< as a reference string
    plString m_sName; ///< the Display Name, or the file name
    plString m_sClass;
    bool m_bInPackage = false;
  };

  /// \brief Every Game Mode asset the curator knows, sorted by name.
  void FindModeAssets(plDynamicArray<ModeAsset>& out_assets);

  /// \brief The name to show for a mode asset reference: its Display Name, its file name, or "None".
  plString GetAssetName(plStringView sAsset);

  /// \brief The Game Mode asset every level runs in the editor's play mode (cvar Fps.PlayAs of the engine process).
  plStringView GetPlayAs();
  void SetPlayAs(plStringView sAsset);

  void Register();
  void Unregister();
} // namespace plFpsGameModeEditor

/// \brief The editor of a Game Mode document (the whole window, no property grid): name, description, the Based On
/// chain and class in the header; every mode value once, editable in place, with where it comes from (set here, a
/// base, the class) and Inherit for each override; a filter for the values set here; Play As; the levels that use
/// the mode and the modes built on it.
class plFpsGameModeView : public plFpsToolView
{
public:
  plFpsGameModeView(plDocument* pDocument);
  ~plFpsGameModeView();

protected:
  virtual void BuildContent(plUiPanel* pRoot, const plVec2& vSize) override;
  virtual void Refresh() override;
  virtual void OnDataChanged() override;

private:
  void ResetProperty(const plString& sProperty);
  void SetModeValue(const plString& sProperty, const plVariant& value);
  void SetBasedOn(const plString& sAsset);
  void SetModeClass(const plRTTI* pType);
  void FindUsers();

  /// \name The difficulty table: one column per difficulty, one row per setting
  ///@{
  void BuildDifficulties(plUiElement* pBody, float fWidth, bool bSetHere, bool bReadOnly);
  plDynamicArray<const plDocumentObject*> GetDifficultyObjects() const;
  plDynamicArray<struct plFpsDifficulty> GetShownDifficulties(bool bSetHere) const;

  /// Copies the base's table into this asset (in the open transaction) when it still follows the base.
  void MakeDifficultiesOwn(plObjectAccessorBase* pAccessor);
  void SetDifficultyValue(plUInt32 uiColumn, plStringView sProperty, const plVariant& value);
  void AddDifficulty(bool bPresets);
  void RemoveDifficulty(plUInt32 uiColumn);
  void InheritDifficulties();
  ///@}

  plUniquePtr<plFpsGameMode> m_pBase;
  plString m_sBaseName;
  bool m_bSetHereOnly = false;

  struct User
  {
    plString m_sName;
    plString m_sPath;
    plString m_sHow;
  };

  plDynamicArray<User> m_Levels;   ///< scenes that reference this mode
  plDynamicArray<User> m_Children; ///< modes Based On this one
  plTime m_UsersFound;
};

/// \brief The editor of a Playlist document (the whole window, no property grid): the entries as cards to select,
/// reorder, duplicate, lock and remove; the selected entry in a short form; a preview of the Play screen; warnings.
class plFpsPlaylistView : public plFpsToolView
{
public:
  plFpsPlaylistView(plDocument* pDocument);
  ~plFpsPlaylistView();

protected:
  virtual void BuildContent(plUiPanel* pRoot, const plVec2& vSize) override;
  virtual void Refresh() override;
  virtual void OnDataChanged() override;

private:
  const plDocumentObject* GetEntry(plUInt32 uiIndex) const;
  plUInt32 GetEntryCount() const;
  void SetEntryValue(plUInt32 uiIndex, plStringView sProperty, const plVariant& value, plStringView sUndo);
  void SetFact(plUInt32 uiIndex, plUInt32 uiFact, const plString& sText);
  void AddEntry(bool bDuplicate);
  void RemoveEntry();
  void MoveEntry(plUInt32 uiIndex, plInt32 iDelta);
  void Warnings(const plDocumentObject* pEntry, plDynamicArray<plString>& out_warnings) const;

  plUInt32 m_uiSelected = 0;

  struct Choice
  {
    plString m_sValue; ///< what is stored
    plString m_sLabel; ///< what is shown
  };

  plDynamicArray<Choice> m_Scenes;
  plDynamicArray<Choice> m_Modes;
  plTime m_ChoicesFound;
};

/// \brief The window of an FPS Game Mode document: the title row, the mode view and the property grid.
class plFpsGameModeAssetDocumentWindow : public plDocumentWindow
{
public:
  plFpsGameModeAssetDocumentWindow(plDocument* pDocument);
  ~plFpsGameModeAssetDocumentWindow();

  static constexpr const char* ViewPanelId = "FpsGameModeAssetDockWidget";
  static constexpr const char* PropertiesPanelId = "FpsGameModePropertiesDockWidget";
};

/// \brief The window of the FPS assets that are edited in the property grid alone (AI Profile, Health Profile,
/// Locomotion Set, Controls): the title row with \a sKind, and the property grid. A Playlist gets its own view.
class plFpsPlaylistAssetDocumentWindow : public plDocumentWindow
{
public:
  plFpsPlaylistAssetDocumentWindow(plDocument* pDocument, plStringView sKind);
  ~plFpsPlaylistAssetDocumentWindow();

  static constexpr const char* PropertiesPanelId = "FpsPlaylistPropertiesDockWidget";
};
