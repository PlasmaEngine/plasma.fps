#pragma once

#include <Core/World/World.h>
#include <Foundation/Containers/HybridArray.h>
#include <Foundation/Threading/Mutex.h>
#include <Foundation/Types/UniquePtr.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>

struct plFpsGameEvent;

/// \brief What the session keeps about a player from level to level.
struct PL_FPSGAME_DLL plFpsSessionPlayer
{
  plUInt8 m_uiPlayerIndex = 0;

  /// The name menus may show. Empty until the game sets one.
  plString m_sName;

  /// The team the player asked for in team modes. -1: no preference (auto balance decides).
  plInt32 m_iPreferredTeam = -1;

  plInt32 m_iCareerKills = 0;
  plInt32 m_iCareerScore = 0;
  plUInt32 m_uiMatchesPlayed = 0;
  plUInt32 m_uiMatchesWon = 0;
};

/// \brief Why the session runs the mode it runs.
struct PL_FPSGAME_DLL plFpsModeSource
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    None,            ///< No mode: the level has no level component, or none of its sources named a mode.
    PlayAs,          ///< The editor's Play As (cvar Fps.PlayAs).
    Travel,          ///< The mode the session travelled to the level with.
    SetMode,         ///< Switched in the level with SetMode.
    LevelOverride,   ///< The level's Game Mode Override.
    LevelSupported,  ///< The first of the level's Supported Modes.
    ProjectDefault,  ///< The project's Default Mode (RuntimeConfigs/FpsGame.ddl).
    LevelComponent,  ///< Made from a deprecated plFpsGameModeComponent in the level.

    Default = None
  };

  static plStringView GetName(Enum source);
};

/// \brief The game session: it outlives levels, owns the running game mode and carries the players from level to level.
///
/// A level joins the session when its plFpsLevelComponent starts. The session then picks the mode (see
/// plFpsLevelComponent for the order), lets it enter the level's world, updates it with the world and lets it leave
/// when the level goes. Travel, SetMode, ReturnToMenu and Restart move the game on.
///
/// The next level may start while the previous one still exists, for example behind a loading screen. The previous
/// mode then ends at once, and leaves its world as soon as that world is updated or destroyed.
///
/// The session publishes its state on the global blackboard "FpsSession" (Session_Mode, Session_Phase,
/// Session_Level, Session_PlayerName, Session_CareerKills, Session_Matches) for menus and the HUD.
class PL_FPSGAME_DLL plFpsGameSession
{
  PL_DISALLOW_COPY_AND_ASSIGN(plFpsGameSession);

public:
  static plFpsGameSession& Get();

  //////////////////////////////////////////////////////////////////////////
  // levels

  /// \brief A level starts in \a pWorld. \a pInlineMode, when given, is a mode made in code for this level (it is
  /// used when neither Play As nor a travel named a mode).
  void JoinLevel(plWorld* pWorld, plGameObjectHandle hLevelObject, plStringView sScene, plStringView sOverride, plArrayPtr<const plString> supportedModes, plUniquePtr<plFpsGameMode>&& pInlineMode = {});

  /// \brief The level in \a pWorld ends.
  void LeaveLevel(plWorld* pWorld);

  /// \brief Called by the FPS world module once per update of \a pWorld.
  void UpdateWorld(plWorld* pWorld);

  /// \brief Called by the FPS world module for every game event of \a pWorld.
  void OnGameEvent(plWorld* pWorld, const plFpsGameEvent& e);

  /// \brief The mode running in \a pWorld, or nullptr.
  plFpsGameMode* GetMode(const plWorld* pWorld) const;

  /// \brief The running mode, whichever world it is in, or nullptr.
  plFpsGameMode* GetActiveMode() const { return m_pMode.Borrow(); }

  /// \brief The Game Mode asset of the running mode (empty for a mode made in code).
  plStringView GetActiveModeAsset() const { return m_sModeAsset; }
  plFpsModeSource::Enum GetActiveModeSource() const { return m_ModeSource; }

  /// \brief The scene the session is in (as it travelled there; empty for the first scene of an editor session).
  plStringView GetCurrentScene() const { return m_sScene; }

  //////////////////////////////////////////////////////////////////////////
  // moving on

  /// \brief Loads \a sScene behind a loading screen and runs \a sGameMode there (empty: the level decides).
  plResult Travel(plStringView sScene, plStringView sGameMode, plStringView sLoadingScreen = {});

  /// \brief Switches the current level to \a sGameMode without reloading it.
  plResult SetMode(plStringView sGameMode);

  /// \brief Travels to the menu scene (RuntimeConfigs/FpsGame.ddl Menu Scene, else Startup.ddl's Menu Scene).
  plResult ReturnToMenu(plStringView sLoadingScreen = {});

  /// \brief Loads the current level again with the current mode.
  plResult Restart(plStringView sLoadingScreen = {});

  /// \brief Travels to entry \a iEntry of the Playlist asset \a sPlaylist and remembers the position for TravelToNext.
  plResult TravelToPlaylistEntry(plStringView sPlaylist, plInt32 iEntry, plStringView sLoadingScreen = {});

  /// \brief Travels to the next available entry of the playlist the session plays (after the last: the first, if it
  /// loops). Fails without a playlist.
  plResult TravelToNext(plStringView sLoadingScreen = {});

  plStringView GetPlaylist() const { return m_sPlaylist; }

  //////////////////////////////////////////////////////////////////////////
  // difficulty

  /// \brief The difficulty the player chose, by name ("Hard"); every mode uses its own entry of that name. Empty: each
  /// mode's default. Changing it applies to the running mode at once.
  void SetDifficulty(plStringView sName);
  plStringView GetDifficulty() const { return m_sDifficulty; }
  plInt32 GetPlaylistEntry() const { return m_iPlaylistEntry; }

  //////////////////////////////////////////////////////////////////////////
  // players

  /// \brief The session's record of a player, created on first use.
  plFpsSessionPlayer& GetPlayer(plUInt8 uiPlayerIndex);
  const plDynamicArray<plFpsSessionPlayer>& GetPlayers() const { return m_Players; }

  //////////////////////////////////////////////////////////////////////////
  // project settings

  /// \brief RuntimeConfigs/FpsGame.ddl, read once per session start (Reset reads it again).
  struct Config
  {
    plString m_sDefaultMode;
    plString m_sMenuScene;
  };

  const Config& GetConfig();

  /// \brief Forgets everything: players, mode, pending travel. Tests and a new editor play session use it.
  void Reset();

  /// \brief Deletes the session (the engine shuts down). The next Get() makes a new one.
  static void Shutdown();

  /// Use Get(); public only for the allocator.
  plFpsGameSession();
  ~plFpsGameSession();

private:
  static plFpsGameSession* s_pSession;

  friend class plFpsLevelComponent;

  void StartMode(plUniquePtr<plFpsGameMode>&& pMode, plStringView sAsset, plFpsModeSource::Enum source);
  void StopMode();
  void Publish();

  /// \brief Takes the running mode out of the session without touching the world it runs in.
  void RetireMode();

  /// \brief Lets the retired modes of \a pWorld leave it. The caller is allowed to write to that world.
  void LeaveRetiredModes(plWorld* pWorld);

  plWorld* m_pWorld = nullptr;
  plGameObjectHandle m_hLevelObject;
  plString m_sScene;
  plString m_sLevelSupported;

  plUniquePtr<plFpsGameMode> m_pMode;
  plString m_sModeAsset;
  plFpsModeSource::Enum m_ModeSource = plFpsModeSource::None;

  plString m_sPendingScene;
  plString m_sPendingMode;
  bool m_bTravelPending = false;

  plDynamicArray<plFpsSessionPlayer> m_Players;

  plString m_sPlaylist;
  plInt32 m_iPlaylistEntry = -1;

  plString m_sDifficulty;

  Config m_Config;
  bool m_bConfigLoaded = false;

  /// A mode whose level was replaced by the next one. Only the update of its own world may let it leave.
  struct RetiredMode
  {
    plWorld* m_pWorld = nullptr;
    plUniquePtr<plFpsGameMode> m_pMode;
  };

  // New members go to the end: the getters above are inline, so code built against an older header knows the order.

  /// Guards the change from one world to the next: m_pWorld with m_pMode, and m_RetiredModes. Worlds are updated by
  /// different threads at the same time. Nothing else is locked and no game mode runs while it is held.
  mutable plMutex m_WorldChangeMutex;
  plHybridArray<RetiredMode, 1> m_RetiredModes;
};

/// \brief Game Mode assets: building the mode instance an asset describes.
namespace plFpsGameModes
{
  /// \brief The mode the Game Mode asset \a sAsset describes, its Based On chain applied. nullptr when the asset is
  /// missing or has no mode. \a out_pDisplayName receives the asset's Display Name (or the nearest base's).
  PL_FPSGAME_DLL plUniquePtr<plFpsGameMode> CreateMode(plStringView sAsset, plString* out_pDisplayName = nullptr);

  /// \brief The name to show for a mode type: "plFpsTeamDeathmatchMode" is "Team Deathmatch".
  PL_FPSGAME_DLL plString MakeDisplayName(const plRTTI* pModeType);
} // namespace plFpsGameModes
