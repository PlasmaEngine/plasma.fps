#pragma once

#include <Core/Utils/Blackboard.h>
#include <Core/World/World.h>
#include <Foundation/Containers/Map.h>
#include <Foundation/Types/SharedPtr.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>
#include <FpsGameFramework/GameMode/FpsPlaylist.h>
#include <FpsGameFramework/Menu/FpsMenuFlow.h>
#include <FpsGameFramework/Menu/FpsMenuNavigation.h>
#include <FpsGameFramework/Menu/FpsRebindController.h>
#include <FpsGameFramework/Menu/FpsSettingsController.h>
#include <FpsGameFramework/Menu/FpsSettingsModel.h>

struct plMsgUiEvent;
struct plFpsGameEvent;
class plUiCanvasComponent;
class plGameState;


/// \brief The UI document a menu screen is drawn with.
struct PL_FPSGAME_DLL plFpsMenuScreen
{
  /// The screen's name, as Menu_Open_<Name> opens it. A page of the settings screen is "Settings.<Page>"
  /// ("Settings.Display"); "Settings" alone is used for pages without a document of their own.
  plString m_sName;
  plString m_sDocument;

  bool operator==(const plFpsMenuScreen& rhs) const { return m_sName == rhs.m_sName && m_sDocument == rhs.m_sDocument; }
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGAME_DLL, plFpsMenuScreen);

using plFpsMenuComponentManager = plComponentManagerSimple<class plFpsMenuComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Runs a game's menus: which screen is up, what its buttons do, the settings screen and the match result.
///
/// Put it on the object of a UI canvas (plUiCanvasComponent). It needs no project code: every screen is a UI
/// document (Screens), the component puts the document of the open screen on the canvas, the document shows the
/// entries this component writes, and its buttons raise the events this component acts on. One document per screen
/// keeps a menu cheap: a canvas pays for every element of its document, shown or not.
///
/// Entries it writes (bind to them in the document):
///  - Menu_Screen, Menu_Dialog: the open screen and the dialog over it (empty for none). Menu_Tab: the settings page.
///  - Menu_Pad: true while a gamepad is the device in use. Menu_Focus: the settings row under the pointer or focus.
///  - Menu_Mode0_Name / _Line / _Tag / _Ready / _Locked / _Shown / _Selected (and Mode1 ...), Menu_ModeReady,
///    Menu_ModeLocked, Menu_ModeNeeds, Menu_ModeFact1Label / Menu_ModeFact1Value (to 3).
///  - Set_<Row>: a settings row's value as text. Set_<Row>_Off: it cannot be changed now. Set_<Row>_N: a slider's
///    position, 0 to 1 (the slider writes it back). Set_<Row>_On: a toggle's state. Set_Dirty, Set_Clean, Set_State,
///    Set_FocusWhy, Set_Countdown. Rows are those of plFpsSettingsModel.
///  - Bind0_Shown / _Label / _Key / _Pad / _KeyLocked / _PadLocked / _KeyListen / _PadListen (and Bind1 ... up to
///    20): the actions whose key or button can be changed.
///  - Match_Over, Match_Won, Match_Lost, Match_Title, Match_Reason, Match_Place, Match_Score, Match_Kills,
///    Match_Deaths, Match_Wave, Match_WaveState, Match_HasWaves, Match_Objective.
///  - Menu_Toast, Menu_ToastOn: a short notice. Menu_Version.
///  - Menu_LoadingTitle, on the engine's "Loading" board (the one a loading screen's document is bound to): the name
///    of the level that is loading.
///
/// Events it acts on (give them to buttons as Click Event; the canvas' Cancel Event should be Menu_Back):
///  - Menu_Open_<Screen>, Menu_Ask_<Dialog>, Menu_Back, Menu_Close
///  - Menu_Difficulty_Next / Menu_Difficulty_Previous: the selected entry's mode's difficulties (published as
///    Menu_Difficulty, Menu_Difficulties, Menu_HasDifficulty); the session keeps the choice.
///  - Menu_Mode_<index> (selects it and starts it when it is available), Menu_Start, Menu_Next (the next playlist
///    entry), Menu_Restart, Menu_MainMenu, Menu_Quit
///  - Menu_Tab_<Page>, Set_<Row>_Inc, Set_<Row>_Dec, Set_<Row>_Press, Set_Apply, Set_Keep, Set_Revert,
///    Set_Discard, Set_ResetPage, Bind_Key_<index>, Bind_Pad_<index>
///
/// In a level it opens the Result Screen when the match ends. While the engine's pause menu is up, the FPS world
/// module puts one of these on the pause canvas, so the pause document can show the settings screen and the match.
class PL_FPSGAME_DLL plFpsMenuComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsMenuComponent, plComponent, plFpsMenuComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsMenuComponent

public:
  plFpsMenuComponent();
  ~plFpsMenuComponent();

  /// The screen that is open when the level starts. Empty: no menu until something opens one (a level).
  plString m_sStartScreen; // [ property ]

  /// The document of every screen this menu can show.
  plDynamicArray<plFpsMenuScreen> m_Screens; // [ property ]

  /// The entries of the Play screen when there is no Playlist.
  plDynamicArray<plFpsMenuMode> m_Modes; // [ property ]

  /// A Playlist asset whose entries the Play screen shows instead of Modes. Starting one of them lets the result
  /// screen's Menu_Next go on with the playlist.
  plString m_sPlaylist; // [ property ]

  /// The level Menu_MainMenu loads. Empty: the project's Menu Scene (Startup and Boot Flow).
  plString m_sMenuScene; // [ property ]

  /// The loading screen profile used when this menu loads a level. Empty: the project's default.
  plString m_sLoadingScreen; // [ property ]

  /// This level's name, shown while it loads again (Restart). A loading screen document shows it through
  /// Menu_LoadingTitle, as it does the name of the level a mode starts and "Main menu".
  plString m_sLevelName; // [ property ]

  /// Opens Result Screen when the match ends.
  bool m_bShowResult = true; // [ property ]
  plString m_sResultScreen = "Result"; // [ property ]
  /// How long the end of the match stays on screen before the result covers it.
  plTime m_ResultDelay = plTime::MakeFromSeconds(2.0); // [ property ]

  /// Shown by the document through Menu_Version.
  plString m_sVersion; // [ property ]

  /// Spawned when the focus moves, when something is chosen and on Back (their sounds).
  plPrefabResourceHandle m_hMoveSound;
  plPrefabResourceHandle m_hSelectSound;
  plPrefabResourceHandle m_hBackSound;

  void SetMoveSoundFile(plStringView sFile) { m_hMoveSound = plFpsUtils::LoadEffectPrefab(sFile); }     // [ property ]
  plStringView GetMoveSoundFile() const { return plFpsUtils::GetResourceId(m_hMoveSound); }               // [ property ]
  void SetSelectSoundFile(plStringView sFile) { m_hSelectSound = plFpsUtils::LoadEffectPrefab(sFile); } // [ property ]
  plStringView GetSelectSoundFile() const { return plFpsUtils::GetResourceId(m_hSelectSound); }           // [ property ]
  void SetBackSoundFile(plStringView sFile) { m_hBackSound = plFpsUtils::LoadEffectPrefab(sFile); }     // [ property ]
  plStringView GetBackSoundFile() const { return plFpsUtils::GetResourceId(m_hBackSound); }               // [ property ]

  void OpenScreen(plStringView sScreen); // [ scriptable ]
  void CloseMenu();                      // [ scriptable ]
  bool IsMenuOpen() const { return m_Flow.IsOpen(); } // [ scriptable ]

  const plFpsMenuFlow& GetFlow() const { return m_Flow; }

  /// \brief Marks this menu as the one the FPS world module put on the engine's pause canvas: the pause menu decides
  /// what is shown, this component adds the settings screen, the match values and the sounds.
  void SetHosted(bool bHosted) { m_bHosted = bHosted; }
  bool IsHosted() const { return m_bHosted; }

  /// \brief "MoveForward" reads "Move forward", "Weapon1" reads "Weapon 1".
  static plString MakeDisplayName(plStringView sActionName);

  const plFpsMenuNavigation& GetNavigation() const { return m_Nav; }
  const plFpsSettingsController& GetSettingsController() const { return m_Settings; }
  const plFpsRebindController& GetRebindController() const { return m_Rebind; }

protected:
  void Update();
  void OnMsgUiEvent(plMsgUiEvent& ref_msg);
  void OnGameEvent(const plFpsGameEvent& e);

private:
  friend class plFpsMenuNavigation;
  friend class plFpsSettingsController;
  friend class plFpsRebindController;

  plUiCanvasComponent* GetCanvas();
  plGameState* GetGameState() const;

  void HandleEvent(plStringView sEvent, plInt32 iItemIndex);
  void RequestOfPauseMenu(const char* szEntry);
  void SelectMode(plInt32 iMode, bool bStartIfSelected);
  void StartSelectedMode();
  void LoadScene(plStringView sScene);
  void SetLoadingTitle(plStringView sLevelName);
  plStringView FindDocument(plStringView sScreen) const;
  void UpdateResult();
  void Toast(plStringView sText);
  void PlaySound(const plPrefabResourceHandle& hPrefab);

  void PublishFlow();
  void PublishModes();
  void PublishMatch();

  plDynamicArray<plString> GetSelectedDifficulties() const;
  plString GetShownDifficulty(const plDynamicArray<plString>& names) const;

  plFpsMenuFlow m_Flow;
  plFpsMenuNavigation m_Nav;
  plFpsSettingsController m_Settings;
  plFpsRebindController m_Rebind;

  plSharedPtr<plBlackboard> m_pBoard;
  plComponentHandle m_hCanvas;
  bool m_bBoardRegistered = false;
  bool m_bHosted = false;
  bool m_bSubscribed = false;
  bool m_bCountedOpen = false;

  plUInt32 m_uiPublishedRevision = plInvalidIndex;
  plInt32 m_iMode = 0;
  bool m_bModesFromPlaylist = false;

  mutable plString m_sDifficultyModeCache;
  mutable plDynamicArray<plString> m_DifficultyCache;
  mutable plString m_sDifficultyDefaultCache;

  bool m_bMatchEnded = false;
  bool m_bMatchWon = false;
  bool m_bResultShown = false;
  plTime m_MatchEndTime;
  plTime m_ToastUntil;
};
