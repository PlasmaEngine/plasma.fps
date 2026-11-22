#pragma once

#include <Core/Prefabs/PrefabResource.h>
#include <Core/World/World.h>
#include <Foundation/Math/Random.h>
#include <Foundation/Reflection/Reflection.h>
#include <FpsPlugin/Core/FpsTypes.h>

struct plFpsGameEvent;
class plFpsPlayerComponent;
class plFpsSpawnPointComponent;
class plFpsWorldModule;

/// \brief One wave: how many of which enemy prefab.
struct PL_FPS_DLL plFpsWave
{
  plString m_sEnemyPrefab;
  plUInt32 m_uiCount = 5;

  bool operator==(const plFpsWave& rhs) const { return m_sEnemyPrefab == rhs.m_sEnemyPrefab && m_uiCount == rhs.m_uiCount; }
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsWave);

/// \brief Who may spawn at a spawn point.
struct PL_FPS_DLL plFpsSpawnUse
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    Players,
    Enemies,
    Both,

    Default = Players
  };
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsSpawnUse);

/// \brief One difficulty level of a game mode (Easy, Normal, Hard ...): how hard the mode plays at it.
///
/// The player picks a difficulty (by name) in the menu; the session keeps it from level to level, and each mode uses
/// its own entry of that name (or its Default Difficulty when it has none). Scales of 1 change nothing.
struct PL_FPS_DLL plFpsDifficulty
{
  plString m_sName = "Normal";

  // damage
  float m_fPlayerDamageScale = 1.0f; ///< damage players take
  float m_fEnemyDamageScale = 1.0f;  ///< damage everything else takes (enemy toughness)

  // enemy AI skill
  float m_fEnemyAimErrorScale = 1.0f;
  float m_fEnemyReactionScale = 1.0f;
  float m_fEnemyAimLagScale = 1.0f;
  plString m_sEnemyAiProfile; ///< an AI Profile every enemy uses at this difficulty, before the scales; empty: their own

  // encounter size
  float m_fWaveSizeScale = 1.0f; ///< enemies per wave
  float m_fMaxAliveScale = 1.0f; ///< enemies alive at once

  // player rules
  plInt32 m_iLives = -1;              ///< respawns per player; -1: the mode's Lives
  float m_fRegenScale = 1.0f;         ///< the players' health regeneration
  float m_fRespawnDelayScale = 1.0f;  ///< the mode's Respawn Delay

  bool operator==(const plFpsDifficulty& rhs) const;
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsDifficulty);

/// \brief The phases of a match. Modes without a match (the menu) stay at None.
struct PL_FPS_DLL plFpsMatchPhase
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    None,       ///< No match: the menu, or a mode that has not entered a level yet.
    Warmup,     ///< Players play, but kills do not score. Ends after Warmup.
    InProgress, ///< The match runs.
    PostMatch,  ///< The match is over; the result screen shows until the session travels on.

    Default = None
  };
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsMatchPhase);

/// \brief How a game is played: spawning, damage rules, score, and when it ends.
///
/// A mode is not a component. It belongs to the game session (plFpsGameSession), which keeps it while the level it
/// runs in is loaded and replaces it when the session travels or switches mode. Its settings come from a Game Mode
/// asset (plFpsGameModeData), which may be Based On another one.
///
/// Projects make their own modes by deriving from this class or one of the built-in ones (plFpsDeathmatchMode ...),
/// in C++ or script. Every reflected type derived from plFpsGameMode is offered as a Game Mode asset's class.
class PL_FPS_DLL plFpsGameMode : public plReflectedClass
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGameMode, plReflectedClass);

public:
  plFpsGameMode();
  ~plFpsGameMode();

  //////////////////////////////////////////////////////////////////////////
  // properties

  /// The player the mode brings: spawned at a player spawn point when the level has no player of its own. Empty: the
  /// level's players only.
  plString m_sPlayerPrefab; // [ property ]

  /// Put the level's players at spawn points when the mode starts (otherwise they start where they were placed).
  bool m_bSpawnPlayers = true; // [ property ]

  plEnum<plFpsSpawnSelection> m_SpawnSelection; // [ property ]

  /// The difficulty levels the mode offers. Empty: one neutral difficulty.
  plDynamicArray<plFpsDifficulty> m_Difficulties; // [ property ]

  /// The difficulty used when the session's is not one of the mode's. Empty: the first.
  plString m_sDefaultDifficulty; // [ property ]

  /// \brief The difficulty the mode runs at (resolved when it enters a level).
  const plFpsDifficulty& GetDifficulty() const { return m_ActiveDifficulty; }

  /// \brief The mode's difficulty called \a sName, else its default, else the first, else a neutral one.
  plFpsDifficulty FindDifficulty(plStringView sName) const;

  /// \brief The scale for damage \a pVictim takes at this difficulty (players or everything else).
  float GetDamageScale(const plGameObject* pVictim) const;

  /// \brief Switches to the difficulty called \a sName (see FindDifficulty) while the mode runs: the level's AIs and
  /// players take it at once.
  void ChangeDifficulty(plStringView sName);

  /// \brief Applies the difficulty's AI settings to an AI shooter (once per AI). The mode calls it for the AIs of the
  /// level when it starts, and AIs that spawn later call it themselves.
  void ApplyDifficultyToAi(class plFpsAiShooterComponent* pAi) const;

  //////////////////////////////////////////////////////////////////////////
  // the session drives these

  /// \brief Starts running in \a pWorld: listens to its game events and decides its damage rules.
  void Enter(plWorld* pWorld);

  /// \brief Stops running. The world may already be shutting down.
  void Leave();

  /// \brief Once per world update while the mode runs.
  void Update();

  plWorld* GetWorld() const { return m_pWorld; }
  bool IsRunning() const { return m_pWorld != nullptr; }

  /// The name the HUD and menus show: the Game Mode asset's Display Name, or the class name without "plFps".
  plString m_sDisplayName;

  /// The Game Mode asset this mode was made from. Empty for a mode made in code (the deprecated game mode component).
  plString m_sAsset;

  //////////////////////////////////////////////////////////////////////////
  // what the HUD, the menus and scripts read

  /// \brief One line for the HUD: the wave and enemies left, the score race, a warmup countdown or the result.
  virtual plString GetObjectiveText() const;

  virtual plFpsMatchPhase::Enum GetPhase() const { return plFpsMatchPhase::None; }
  virtual bool IsMatchOver() const { return false; }

  /// \brief Whether the match ended in favour of the players.
  virtual bool HavePlayersWon() const { return false; }

  /// \brief Why the match ended ("All waves cleared", "Out of lives"), empty while it runs.
  virtual const plString& GetResultText() const;

  virtual plUInt32 GetWaveCount() const { return 0; }
  virtual plInt32 GetCurrentWave() const { return 0; }
  virtual plUInt32 GetEnemiesAlive() const { return 0; }
  virtual plUInt32 GetEnemiesLeft() const { return 0; }

  /// \brief Whether players are on teams that matter (the spawn points' Team, friendly fire).
  virtual bool UsesTeams() const { return false; }

  /// \brief Whether \a pInstigator may damage \a pVictim. Default: yes.
  virtual bool CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const;

  /// \brief Puts a player at a spawn point and restores health and inventory.
  virtual void RespawnPlayer(plFpsPlayerComponent* pPlayer);

  /// \brief Picks a spawn point for \a use and team, by Spawn Selection, avoiding points someone stands on. Returns
  /// nullptr when there is none. \a pSpawning is the character to place: it is not its own enemy.
  const plFpsSpawnPointComponent* PickSpawnPoint(plFpsSpawnUse::Enum use, plUInt16 uiTeam, bool bTeamMatters, const plGameObject* pSpawning = nullptr);

protected:
  virtual void OnEnter() {}
  virtual void OnLeave() {}

  /// \brief The first update in a level: the players have registered by now. Default: spawns them (Spawn Players).
  virtual void OnStart();

  virtual void OnUpdate() {}
  virtual void OnGameEvent(const plFpsGameEvent& e) { PL_IGNORE_UNUSED(e); }

  plFpsWorldModule* GetModule() const;
  plTime GetTime() const;

  /// \brief Spawns the prefab asset \a sPrefab at \a transform, waiting for it to load (an unloaded prefab would spawn
  /// nothing). Adds the created root objects to \a out_pRoots when given. False when it could not be loaded.
  bool SpawnPrefab(plStringView sPrefab, const plTransform& transform, plDynamicArray<plGameObjectHandle>* out_pRoots = nullptr, const plUInt16* pTeam = nullptr);

  plRandom m_Random;

  plFpsDifficulty m_ActiveDifficulty;

  /// The level's AIs and players at the active difficulty.
  void ApplyDifficultyToLevel();

private:
  void HandleGameEvent(const plFpsGameEvent& e);

  plWorld* m_pWorld = nullptr;
  bool m_bSubscribed = false;
  bool m_bStarted = false;
  plUInt32 m_uiSpawnIndex = 0;
};

/// \brief The base of every mode with a match: phases, respawning, lives, kill score, a time limit and the result.
class PL_FPS_DLL plFpsMatchMode : public plFpsGameMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsMatchMode, plFpsGameMode);

public:
  plFpsMatchMode();
  ~plFpsMatchMode();

  plTime m_RespawnDelay = plTime::MakeFromSeconds(3.0); // [ property ]

  /// Respawns per player. Zero: unlimited.
  plUInt32 m_uiLives = 0; // [ property ]

  bool m_bFriendlyFire = false; // [ property ]

  plInt32 m_iKillScore = 100;    // [ property ]
  plInt32 m_iHeadshotBonus = 50; // [ property ]

  /// Zero: no time limit.
  plTime m_TimeLimit; // [ property ]

  /// Time before the match starts, in which kills do not score. Zero: the match starts at once.
  plTime m_Warmup; // [ property ]

  virtual plString GetObjectiveText() const override;
  virtual plFpsMatchPhase::Enum GetPhase() const override { return m_Phase; }
  virtual bool IsMatchOver() const override { return m_Phase == plFpsMatchPhase::PostMatch; }
  virtual bool HavePlayersWon() const override { return IsMatchOver() && m_bPlayersWon; }
  virtual const plString& GetResultText() const override { return m_sResult; }
  virtual bool CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const override;

  /// \brief Ends the match. \a hWinner may be invalid (the enemies won, a draw, or all players won together, which
  /// \a bPlayersWon says). The MatchEnded event carries 1 as its value when the players won.
  void EndMatch(plGameObjectHandle hWinner, plStringView sReason, bool bPlayersWon = false);

  /// \brief Whether a kill of \a pVictim by \a pKiller scores: not yourself, not a team mate.
  virtual bool IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const;

protected:
  virtual void OnEnter() override;
  virtual void OnUpdate() override;
  virtual void OnGameEvent(const plFpsGameEvent& e) override;

  /// \brief Called when the warmup ends (or at once without one).
  virtual void OnMatchStarted() {}

  /// \brief Called while the match runs, after respawns and the time limit.
  virtual void UpdateMatch() {}

  /// \brief Called after every death in the running match: end it when someone has won.
  virtual void CheckEnd() {}

  void SetPhase(plFpsMatchPhase::Enum phase);

  plTime m_MatchStart;

private:
  struct PendingRespawn
  {
    plComponentHandle m_hPlayer;
    plTime m_Time;
  };

  bool IsWaitingToRespawn(const plFpsPlayerComponent* pPlayer) const;

  plFpsMatchPhase::Enum m_Phase = plFpsMatchPhase::None;
  plTime m_PhaseStart;
  plDynamicArray<PendingRespawn> m_PendingRespawns;
  plHashTable<plComponentHandle, plUInt32> m_LivesUsed;
  bool m_bPlayersWon = false;
  plString m_sResult;
};

/// \brief A single player campaign level: respawn, no score limit.
class PL_FPS_DLL plFpsSinglePlayerMode : public plFpsMatchMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsSinglePlayerMode, plFpsMatchMode);

public:
  plFpsSinglePlayerMode();
  ~plFpsSinglePlayerMode();
};

/// \brief Survive waves of enemies. The waves themselves are level data: the level's plFpsWaveSpawnerComponent.
class PL_FPS_DLL plFpsWavesMode : public plFpsMatchMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsWavesMode, plFpsMatchMode);

public:
  plFpsWavesMode();
  ~plFpsWavesMode();

  /// Time before the first wave and between waves.
  plTime m_WaveDelay = plTime::MakeFromSeconds(5.0);      // [ property ]
  plTime m_SpawnInterval = plTime::MakeFromSeconds(0.75); // [ property ]
  plUInt32 m_uiMaxAlive = 8;                              // [ property ]

  /// Team id given to wave enemies.
  plUInt16 m_uiEnemyTeam = 1; // [ property ]

  /// \brief Waves to use instead of the level's Wave Spawner (the deprecated game mode component sets them).
  plDynamicArray<plFpsWave> m_InlineWaves;
  bool m_bUseInlineWaves = false;

  virtual plString GetObjectiveText() const override;
  virtual plUInt32 GetWaveCount() const override;
  virtual plInt32 GetCurrentWave() const override { return m_iWave; }
  virtual plUInt32 GetEnemiesAlive() const override;
  virtual plUInt32 GetEnemiesLeft() const override { return GetEnemiesAlive() + m_uiToSpawn; }

protected:
  virtual void OnEnter() override;
  virtual void UpdateMatch() override;

private:
  const plFpsWave* GetWave(plInt32 iWave) const;
  void StartWave(plInt32 iWave);
  void SpawnEnemy();

  plDynamicArray<plFpsWave> m_Waves;
  plInt32 m_iWave = 0;
  plUInt32 m_uiToSpawn = 0;
  plTime m_NextSpawn;
  plTime m_NextWaveStart;
  bool m_bWaitingForWave = false;
  /// A spawned enemy and its health component (found once, when it spawns).
  struct Enemy
  {
    plGameObjectHandle m_hObject;
    plComponentHandle m_hHealth;
  };

  /// Whether \a enemy is still in the fight: its object exists and its health (if it has one) is not dead.
  bool IsEnemyAlive(const Enemy& enemy) const;

  plDynamicArray<Enemy> m_Enemies;
  plPrefabResourceHandle m_hWavePrefab;
};

/// \brief Every player for themselves: first to Score Limit kills wins.
class PL_FPS_DLL plFpsDeathmatchMode : public plFpsMatchMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsDeathmatchMode, plFpsMatchMode);

public:
  plFpsDeathmatchMode();
  ~plFpsDeathmatchMode();

  /// Kills to win. Zero: no limit.
  plUInt32 m_uiScoreLimit = 20; // [ property ]

  virtual plString GetObjectiveText() const override;
  virtual bool CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const override;
  virtual bool IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const override;

protected:
  virtual void CheckEnd() override;
};

/// \brief Teams by team id: the first team to Score Limit kills wins.
class PL_FPS_DLL plFpsTeamDeathmatchMode : public plFpsDeathmatchMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsTeamDeathmatchMode, plFpsDeathmatchMode);

public:
  plFpsTeamDeathmatchMode();
  ~plFpsTeamDeathmatchMode();

  /// Number of teams; players get team ids 0 to Teams - 1.
  plUInt16 m_uiTeams = 2; // [ property ]

  /// Put players on the smallest team when the match starts (players with a preferred team in the session keep it).
  bool m_bAutoBalance = true; // [ property ]

  virtual bool UsesTeams() const override { return true; }
  virtual bool CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const override;
  virtual bool IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const override;

protected:
  virtual void OnStart() override;
  virtual void CheckEnd() override;
};

/// \brief The menu: no match and, by default, no player spawning. The level's menu shows the screens.
class PL_FPS_DLL plFpsMenuGameMode : public plFpsGameMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsMenuGameMode, plFpsGameMode);

public:
  plFpsMenuGameMode();
  ~plFpsMenuGameMode();
};
