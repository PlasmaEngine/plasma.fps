#pragma once

#include <EditorPluginFps/WavesEditor/FpsEngineUiPanel.h>
#include <EditorPluginFps/WavesEditor/FpsWaveTimeline.h>
#include <Foundation/Types/Uuid.h>
#include <GuiFoundation/UIServices/UIServices.h>
#include <ToolsFoundation/Document/DocumentManager.h>

class plDocument;
class plDocumentObject;
class plGameObjectDocument;
struct plDocumentObjectPropertyEvent;
struct plDocumentObjectStructureEvent;
struct plSelectionManagerEvent;

/// \brief The Waves application panel ("Panel.FpsWaves"): registered with plEditorUiApplicationPanels while the editor
/// plugin is loaded. It docks in the centre, as a tab beside the scene, and opens from the Edit Waves button that the
/// properties show for a selected game mode, from the Panels menu and with the action "Fps.Panel.Waves".
namespace plFpsWavesPanel
{
  void Register();
  void Unregister();

  /// Opens the panel (or brings it to the front) for the active scene.
  void Open();
} // namespace plFpsWavesPanel

/// \brief The Waves editor (mockup 4 of the FPS editor tools): the plFpsGameModeComponent of the active scene
/// document, the level from above with its spawn points, the HUD objective line, a timeline of the match the waves
/// make and the game mode's properties.
///
/// It follows the scene of the engine shell's active tab (other tabs leave it on the last scene) and shows the game
/// mode of the selected object, or the scene's first game mode while none is selected. The map draws the scene's grey
/// boxes from above (X right, Y up), scaled so the level fills it, with about ten grid squares across, and every
/// plFpsSpawnPointComponent with its facing; dragging one moves its object with an undoable command. The panel beside
/// the map previews the HUD objective line and edits the selected spawn point's Use and Team, warning when it is
/// within plFpsSpawnCheck::DefaultMinDistance of the other side. The properties column edits the game mode, each change
/// one undo step. The timeline is plFpsWaveSimulation's run of the match with a constant kill rate; Simulate plays it
/// back with the HUD line and the enemies walking in on the map.
class plFpsWavesView : public plFpsEngineUiPanel
{
public:
  plFpsWavesView();
  ~plFpsWavesView();

protected:
  virtual void BuildContent(plUiPanel* pRoot, const plVec2& vSize) override;
  virtual void OnViewPointer(const plEditorUiPointerEvent& e) override;
  virtual void OnViewUpdate() override;

private:
  struct SpawnPoint
  {
    plUuid m_Object;    ///< the game object
    plUuid m_Component; ///< its plFpsSpawnPointComponent
    plString m_sName;
    plVec3 m_vPosition = plVec3::MakeZero();
    plVec3 m_vForward = plVec3::MakeAxisX();
    plFpsSpawnUse::Enum m_Use = plFpsSpawnUse::Players;
    plUInt16 m_uiTeam = 0;
  };

  // the scene document the panel follows
  void AttachDocument(const plGameObjectDocument* pDocument);
  void DetachDocument();
  void OnTick(const plEditorUiServices::TickEvent& e);
  void OnDocumentManagerEvent(const plDocumentManager::Event& e);
  void OnSelectionEvent(const plSelectionManagerEvent& e);
  void OnPropertyEvent(const plDocumentObjectPropertyEvent& e);
  void OnStructureEvent(const plDocumentObjectStructureEvent& e);

  // the model: the game mode component, the spawn points and the level, read from the document
  void ReadModel();
  void ReadLevel();
  const plDocumentObject* FindGameModeComponent(bool& out_bSelected) const;
  const plDocumentObject* GetGameModeComponent() const;
  plString MakeSignature() const;
  void Resimulate();
  plVariant GetModeValue(plStringView sProperty) const;
  double GetModeNumber(plStringView sProperty) const;

  // edits, each one undo step
  void SetGameModeValue(plStringView sProperty, const plVariant& value, plStringView sUndoText);
  void SetGameModeNumber(plStringView sProperty, double fValue);
  void SetWaveValue(plUInt32 uiWave, plStringView sProperty, const plVariant& value, plStringView sUndoText);
  void SetSpawnValue(plUInt32 uiSpawn, plStringView sProperty, const plVariant& value, plStringView sUndoText);
  void AddWave();
  void RemoveWave(plUInt32 uiWave);
  void ShowPrefabMenu(plUInt32 uiWave);
  void ShowEnumMenu(plStringView sProperty, const plRTTI* pEnumType);
  void ShowUseMenu();
  void BeginSpawnDrag();
  void DragSpawnTo(const plVec2& vSurface);
  void EndSpawnDrag(bool bCommit);
  void TogglePlaying();

  // the drawings
  void PublishAll();
  void PublishTitle();
  void PublishMap();
  void PublishTimeline();
  void PublishHud();
  void PublishSpawnInfo();
  void PublishStat();
  void FitMap();
  plVec2 WorldToMap(const plVec3& vWorld) const;
  plVec2 MapToWorld(const plVec2& vSurface) const;
  plInt32 PickSpawnPoint(const plVec2& vSurface) const;
  float GetMarkerScale() const;
  double TimelineTimeAt(float fSurfaceX) const;

  void BuildTimelineBar(plUiPanel* pRoot, const plRectFloat& rect);
  void BuildSpawnInfo(plUiPanel* pRoot, const plRectFloat& rect);
  void BuildProperties(plUiPanel* pRoot, const plRectFloat& rect);

  const plGameObjectDocument* m_pDocument = nullptr;

  plUuid m_GameMode; ///< the component object: a Wave Spawner, or a deprecated game mode component
  plString m_sGameModeName;
  bool m_bGameModeSelected = false;

  /// The shown component is an FPS Wave Spawner: the waves are its own, the rules come from the level's mode (read
  /// only here, edited in the Game Mode asset).
  bool m_bSpawnerTarget = false;
  plString m_sModeAsset;
  plString m_sModeName;
  plMap<plString, plVariant> m_ModeValues; ///< the game mode's properties, by name

  plFpsWaveTimelineSettings m_Settings;
  plDynamicArray<SpawnPoint> m_SpawnPoints;
  plDynamicArray<plUInt32> m_EnemySpawnPoints; ///< indices into m_SpawnPoints, in the order the runtime picks them
  plDynamicArray<plFpsSpawnDistance> m_SpawnDistances;
  plDynamicArray<plFpsLevelBox> m_LevelBoxes;
  plFpsWaveTimeline m_Timeline;
  plString m_sSignature; ///< what the document (not the drawings) shows, to rebuild only when it changes
  bool m_bModelDirty = true;

  // the simulation's stand-in for combat and the playback
  double m_fKillInterval = 1.2;
  double m_fSpeed = 4.0;
  bool m_bPlaying = false;
  double m_fPlayhead = 0.0;
  plTime m_PlayStart;

  // layout, in surface units
  plRectFloat m_TitleRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_MapRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_HudRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_SpawnInfoRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_StatRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_TimelineRect = plRectFloat(0, 0, 0, 0);

  // the map: the level's area and its fit
  plVec2 m_vLevelMin = plVec2(-10.0f);
  plVec2 m_vLevelMax = plVec2(10.0f);
  float m_fGroundZ = 0.0f; ///< the height the level's players stand at
  plVec2 m_vMapCenter = plVec2::MakeZero(); ///< world XY at the map's centre
  float m_fMapScale = 4.0f;                 ///< surface units per metre
  float m_fGridStep = 5.0f;                 ///< metres per grid square

  plInt32 m_iSelectedSpawn = -1;
  plInt32 m_iPressedSpawn = -1;
  bool m_bDraggingSpawn = false;
  bool m_bScrubbing = false;
  plVec2 m_vDragGrabOffset = plVec2::MakeZero();
};
