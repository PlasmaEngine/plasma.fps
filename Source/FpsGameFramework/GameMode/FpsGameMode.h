#pragma once

#include <Core/Prefabs/PrefabResource.h>
#include <Core/World/World.h>
#include <Foundation/Math/Random.h>
#include <Foundation/Reflection/Reflection.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>
#include <FpsPlugin/Core/FpsTypes.h>

struct plFpsGameEvent;
class plFpsActorComponent;
class plFpsSpawnPointComponent;
class plFpsWorldModule;
class plFpsGameWorldModule;

/// \brief One enemy squad group within a wave.
struct PL_FPSGAME_DLL plFpsWaveGroup
{
  plString m_sEnemyPrefab;
  plUInt32 m_uiCount = 5;
  plTime m_SpawnDelay;
  plUInt32 m_uiMaxConcurrent = 0; ///< 0 = share the mode's MaxAlive budget
  bool m_bBoss = false;

  bool operator==(const plFpsWaveGroup& rhs) const
  {
    return m_sEnemyPrefab == rhs.m_sEnemyPrefab && m_uiCount == rhs.m_uiCount &&
           m_SpawnDelay == rhs.m_SpawnDelay && m_uiMaxConcurrent == rhs.m_uiMaxConcurrent && m_bBoss == rhs.m_bBoss;
  }
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGAME_DLL, plFpsWaveGroup);

/// \brief One wave: supports either legacy single-prefab (m_sEnemyPrefab / m_uiCount) or multi-squad m_Groups,
/// plus optional intermission hooks when the wave clears.
struct PL_FPSGAME_DLL plFpsWave
{
  plString m_sEnemyPrefab;
  plUInt32 m_uiCount = 5;

  /// Optional multi-enemy squad groups. When non-empty, supersedes the legacy single m_sEnemyPrefab / m_uiCount fields.
  plDynamicArray<plFpsWaveGroup> m_Groups;

  /// Optional event name published in WaveCleared::m_sText on wave completion (e.g. door unlock / script trigger).
  plString m_sIntermissionEvent;

  /// Optional prefab spawned on wave completion (e.g. resupply crate / ammo drop).
  plString m_sIntermissionPrefab;

  /// \brief Populates \a out_Groups with m_Groups if authored, else a single synthesized group from legacy fields.
  void GetEffectiveGroups(plHybridArray<plFpsWaveGroup, 4>& out_Groups) const;

  /// \brief Total enemy count across all groups (or legacy m_uiCount).
  plUInt32 GetTotalCount() const;

  bool operator==(const plFpsWave& rhs) const
  {
    return m_sEnemyPrefab == rhs.m_sEnemyPrefab && m_uiCount == rhs.m_uiCount &&
           m_Groups == rhs.m_Groups && m_sIntermissionEvent == rhs.m_sIntermissionEvent &&
           m_sIntermissionPrefab == rhs.m_sIntermissionPrefab;
  }
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGAME_DLL, plFpsWave);

/// \brief Who may spawn at a spawn point.
struct PL_FPSGAME_DLL plFpsSpawnUse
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

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGAME_DLL, plFpsSpawnUse);

/// \brief One difficulty level of a game mode (Easy, Normal, Hard ...): how hard the mode plays at it.
///
/// The player picks a difficulty (by name) in the menu; the session keeps it from level to level, and each mode uses
/// its own entry of that name (or its Default Difficulty when it has none). Scales of 1 change nothing.
struct PL_FPSGAME_DLL plFpsDifficulty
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

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGAME_DLL, plFpsDifficulty);

/// \brief The phases of a match. Modes without a match (the menu) stay at None.
struct PL_FPSGAME_DLL plFpsMatchPhase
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

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGAME_DLL, plFpsMatchPhase);

/// \brief How a game is played: spawning, damage rules, score, and when it ends.
///
/// A mode is not a component. It belongs to the game session (plFpsGameSession), which keeps it while the level it
/// runs in is loaded and replaces it when the session travels or switches mode. Its settings come from a Game Mode
/// asset (plFpsGameModeData), which may be Based On another one.
///
/// Projects make their own modes by deriving from this class or one of the built-in ones (plFpsDeathmatchMode ...) in
/// C++; every reflected type derived from plFpsGameMode is offered as a Game Mode asset's class. Scripts change the
/// rules of any mode through a plFpsRulesComponent in the level, or write a whole mode on plFpsScriptedRulesMode.
class PL_FPSGAME_DLL plFpsGameMode : public plReflectedClass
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

  /// Minimum preferred distance from living enemies when picking a spawn point (0 = disabled).
  float m_fMinSpawnEnemyDistance = 0.0f; // [ property ]

  /// Avoid spawn points that currently have clear physics line-of-sight to a living enemy.
  bool m_bAvoidSpawnInEnemySight = true; // [ property ]

  /// Physics collision layer used for spawn line-of-sight checks.
  plUInt8 m_uiSpawnSightCollisionLayer = 0; // [ property ]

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

  /// \brief Applies the difficulty to an enemy spawned under \a pRoot: its ready-made brain, or the gunner a script
  /// brain drives.
  void ApplyDifficultyToEnemy(plGameObject* pRoot) const;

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

  /// \brief The line the HUD and menus show: the one a script set (SetObjectiveTextOverride), else GetObjectiveText.
  plString GetDisplayedObjectiveText() const;

  /// \brief Shows \a sText instead of the mode's own line. Empty: the mode's line again.
  void SetObjectiveTextOverride(plStringView sText) { m_sObjectiveTextOverride = sText; }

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

  /// \brief How many teams the mode plays with: team ids 0 to GetTeamCount() - 1. One for modes without teams.
  virtual plUInt16 GetTeamCount() const { return 1; }

  /// \brief Where the AI \a pAi should go while it has no target (a zone to capture, an enemy to hunt). False: the AI
  /// keeps to itself, as hand placed encounters do. Default: false.
  virtual bool GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const;

  /// \brief Where the AI \a pAi goes while it has no target: the goal a rules script set for its team
  /// (plFpsRulesComponent::SetAiGoal), else the mode's (GetAiGoal). What the AI asks.
  bool QueryAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const;

  /// \brief Whether \a pInstigator may damage \a pVictim. Default: yes.
  virtual bool CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const;

  /// \brief Puts a player at a spawn point and restores health and inventory.
  virtual void RespawnPlayer(plFpsActorComponent* pPlayer);

protected:
  /// \brief Whether RespawnPlayer puts the start loadout back. Default: yes.
  virtual bool ResetsInventoryOnRespawn() const { return true; }

public:

  /// \brief Picks a spawn point for \a use and team, by Spawn Selection, avoiding occupied points, points closer
  /// than m_fMinSpawnEnemyDistance, and (when enabled) points visible to a living enemy.
  const plFpsSpawnPointComponent* PickSpawnPoint(plFpsSpawnUse::Enum use, plUInt16 uiTeam, bool bTeamMatters, const plGameObject* pSpawning = nullptr);

  /// \brief Spawns the enemy \a hPrefab at a spawn point for enemies, on team \a uiTeam, at the running difficulty, and
  /// adds its root objects to \a out_roots. False when the level has no spawn point for enemies.
  bool SpawnEnemy(const plPrefabResourceHandle& hPrefab, plUInt16 uiTeam, plDynamicArray<plGameObject*>& out_roots);

  /// \brief Returns true when \a vSpawnPos respects m_fMinSpawnEnemyDistance and m_bAvoidSpawnInEnemySight.
  bool IsSpawnPointSafe(const plVec3& vSpawnPos, plUInt16 uiTeam, bool bTeamMatters, const plGameObject* pSpawning = nullptr) const;

protected:
  virtual void OnEnter() {}
  virtual void OnLeave() {}

  /// \brief The first update in a level: the players have registered by now. Default: spawns them (Spawn Players).
  virtual void OnStart();

  virtual void OnUpdate() {}
  virtual void OnGameEvent(const plFpsGameEvent& e) { PL_IGNORE_UNUSED(e); }

  plFpsWorldModule* GetModule() const;
  plFpsGameWorldModule* GetGameModule() const;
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

  /// What the world module asks: no damage while a rules script turned it off, else CanDamage.
  bool CanDamageWithRules(const plGameObject* pVictim, const plGameObject* pInstigator) const;

  plString m_sObjectiveTextOverride;
  plWorld* m_pWorld = nullptr;
  bool m_bSubscribed = false;
  bool m_bStarted = false;
  plUInt32 m_uiSpawnIndex = 0;
};

/// \brief The base of every mode with a match: phases, respawning, lives, kill score, a time limit and the result.
class PL_FPSGAME_DLL plFpsMatchMode : public plFpsGameMode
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

  /// The AI the mode brings to fill the teams (or the match, in modes without teams). Empty: no bots.
  plString m_sBotPrefab; // [ property ]

  /// Combatants per team, players included: bots fill the places players leave empty. Zero: no bots.
  plUInt32 m_uiBotTeamSize = 0; // [ property ]

  virtual plString GetObjectiveText() const override;
  virtual bool GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const override;

  /// \brief Friendly Fire, or what a rules script set instead.
  bool IsFriendlyFireOn() const;

  /// \brief The time the running match has left. Negative: no time limit.
  plTime GetTimeLeft() const;

  /// \brief The match ends \a limit after it started. Zero: no limit.
  void SetTimeLimit(plTime limit) { m_TimeLimit = limit; }

  /// \brief Adds \a iPoints (may be negative) to the score of the actor \a pObject belongs to.
  void AddScore(const plGameObject* pObject, plInt32 iPoints);

  /// \brief Whether \a pObject (or the object it belongs to) is one of the mode's bots.
  bool IsBot(const plGameObject* pObject) const;

  /// \brief The bots playing for team \a uiTeam, alive or waiting to respawn.
  plUInt32 GetBotCount(plUInt16 uiTeam) const;

  /// \brief The bots of team \a uiTeam that are alive.
  plUInt32 GetLivingBotCount(plUInt16 uiTeam) const;

  /// \brief Kills scored in this match by the bots playing for team \a uiTeam.
  plInt32 GetBotKills(plUInt16 uiTeam) const;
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

  /// \brief Spawns the players (see plFpsGameMode::OnStart), then the bots.
  virtual void OnStart() override;
  virtual void OnUpdate() override;
  virtual void OnGameEvent(const plFpsGameEvent& e) override;

  /// \brief Called when the warmup ends (or at once without one).
  virtual void OnMatchStarted() {}

  /// \brief Called while the match runs, after respawns and the time limit.
  virtual void UpdateMatch() {}

  /// \brief Called after every death in the running match: end it when someone has won.
  virtual void CheckEnd() {}

  /// \brief Whether dead bots come back after the respawn delay. Elimination brings them back with the next round.
  virtual bool RespawnsBots() const { return true; }

  /// \brief Whether a kill gives the killer Kill Score (and Headshot Bonus). Kills are counted either way.
  virtual bool ScoresKills() const { return true; }

  void SetPhase(plFpsMatchPhase::Enum phase);

  /// \brief Puts the players on \a uiTeams teams: their preferred team (kept by the session), else the smallest.
  void AutoBalanceTeams(plUInt16 uiTeams);

  /// \brief Fills every team up to Bot Team Size with bots, at that team's spawn points.
  void SpawnBots();

  /// \brief Removes every bot and spawns the teams' bots again (a new round).
  void RespawnAllBots();

  /// \brief The nearest living character that is an enemy of \a pAi.
  bool FindNearestEnemy(const plGameObject* pAi, plVec3& out_vPosition) const;

  plTime m_MatchStart;

  struct Bot
  {
    plGameObjectHandle m_hObject;
    plUInt16 m_uiTeam = 0;
    plTime m_DiedAt;
    bool m_bDead = false;
    plInt32 m_iKills = 0;
  };

  /// The bots the mode spawned, alive or waiting to respawn.
  plDynamicArray<Bot> m_Bots;

private:
  struct PendingRespawn
  {
    plComponentHandle m_hPlayer;
    plTime m_Time;
  };

  bool IsWaitingToRespawn(const plFpsActorComponent* pPlayer) const;
  bool SpawnBot(Bot& inout_bot);
  bool IsBotAlive(const Bot& bot) const;
  void UpdateBots(plTime now);

  /// The team a bot plays for: its team, or in modes without teams one of its own so every bot fights every other.
  plUInt16 GetBotSpawnTeam(plUInt32 uiBotIndex, plUInt16 uiTeam) const;

  plHashTable<plUInt32, plInt32> m_BotKillsPerTeam;

  plFpsMatchPhase::Enum m_Phase = plFpsMatchPhase::None;
  plTime m_PhaseStart;
  plDynamicArray<PendingRespawn> m_PendingRespawns;
  plHashTable<plComponentHandle, plUInt32> m_LivesUsed;
  bool m_bPlayersWon = false;
  plString m_sResult;
};

/// \brief A single player campaign level: respawn, no score limit.
class PL_FPSGAME_DLL plFpsSinglePlayerMode : public plFpsMatchMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsSinglePlayerMode, plFpsMatchMode);

public:
  plFpsSinglePlayerMode();
  ~plFpsSinglePlayerMode();

  /// Respawn with the weapons, ammo and items the player had (a checkpoint), instead of the start loadout.
  bool m_bKeepInventory = true; // [ property ]

  /// \brief The players fight everyone else, whatever the team ids say: hand-placed encounters keep team 0. Players
  /// do not hurt players and AI do not hurt AI, unless Friendly Fire is on.
  virtual bool CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const override;
  virtual bool IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const override;

protected:
  virtual bool ResetsInventoryOnRespawn() const override { return !m_bKeepInventory; }
};

/// \brief Survive waves of enemies. The waves themselves are level data: the level's plFpsWaveSpawnerComponent.
class PL_FPSGAME_DLL plFpsWavesMode : public plFpsMatchMode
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

  /// \brief Wave enemies (Enemy Team) and the mode's bots hunt the nearest enemy, so a wave comes to the players.
  virtual bool GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const override;

protected:
  virtual void OnEnter() override;
  virtual void UpdateMatch() override;

private:
  const plFpsWave* GetWave(plInt32 iWave) const;
  void StartWave(plInt32 iWave);
  bool TrySpawnNextEnemy(plTime now);
  plUInt32 GetGroupAliveCount(plUInt32 uiGroupIndex) const;
  void TriggerIntermission(const plFpsWave& wave);

  struct GroupRuntime
  {
    plPrefabResourceHandle m_hPrefab;
    plUInt32 m_uiRemaining = 0;
    plUInt32 m_uiMaxConcurrent = 0;
    plTime m_ReadyTime;
    bool m_bBoss = false;
  };

  plDynamicArray<plFpsWave> m_Waves;
  plInt32 m_iWave = 0;
  plUInt32 m_uiToSpawn = 0;
  plTime m_NextSpawn;
  plTime m_NextWaveStart;
  bool m_bWaitingForWave = false;
  plDynamicArray<GroupRuntime> m_ActiveGroups;
  plUInt32 m_uiNextGroupCursor = 0;

  /// A spawned enemy and its health component (found once, when it spawns).
  struct Enemy
  {
    plGameObjectHandle m_hObject;
    plComponentHandle m_hHealth;
    plUInt32 m_uiGroupIndex = 0;
  };

  /// Whether \a enemy is still in the fight: its object exists and its health (if it has one) is not dead.
  bool IsEnemyAlive(const Enemy& enemy) const;

  plDynamicArray<Enemy> m_Enemies;
};

/// \brief Every player for themselves: first to Score Limit kills wins.
class PL_FPSGAME_DLL plFpsDeathmatchMode : public plFpsMatchMode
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
class PL_FPSGAME_DLL plFpsTeamDeathmatchMode : public plFpsDeathmatchMode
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
  virtual plUInt16 GetTeamCount() const override { return m_uiTeams; }
  virtual bool CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const override;
  virtual bool IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const override;

protected:
  virtual void OnStart() override;
  virtual void CheckEnd() override;
};

/// \brief Multi-zone Domination mode: teams capture plFpsCaptureZoneComponent objectives to accrue tickets up to ScoreLimit.
class PL_FPSGAME_DLL plFpsDominationMode : public plFpsMatchMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsDominationMode, plFpsMatchMode);

public:
  plFpsDominationMode();
  ~plFpsDominationMode();

  plUInt16 m_uiTeams = 2;              // [ property ]
  bool m_bAutoBalance = true;          // [ property ]
  float m_fScoreLimit = 200.0f;        // [ property ]
  float m_fPointsPerZonePerSecond = 1.0f; // [ property ]

  virtual bool UsesTeams() const override { return true; }
  virtual plUInt16 GetTeamCount() const override { return m_uiTeams; }
  virtual plString GetObjectiveText() const override;

  /// \brief Bots head for the nearest active zone their team does not hold, and hunt when it holds them all.
  virtual bool GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const override;

  float GetTeamScore(plUInt16 uiTeam) const;

protected:
  virtual void OnEnter() override;
  virtual void OnStart() override;
  virtual void UpdateMatch() override;

private:
  plHashTable<plUInt32, float> m_TeamScores;
};

/// \brief King of the Hill mode: a single active plFpsCaptureZoneComponent rotates periodically and awards points to its holder.
class PL_FPSGAME_DLL plFpsKothMode : public plFpsMatchMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsKothMode, plFpsMatchMode);

public:
  plFpsKothMode();
  ~plFpsKothMode();

  plUInt16 m_uiTeams = 2;                                 // [ property ]
  bool m_bAutoBalance = true;                             // [ property ]
  float m_fScoreLimit = 100.0f;                           // [ property ]
  plTime m_HillDuration = plTime::MakeFromSeconds(45.0);  // [ property ]
  bool m_bRandomOrder = false;                            // [ property ]

  virtual bool UsesTeams() const override { return true; }
  virtual plUInt16 GetTeamCount() const override { return m_uiTeams; }
  virtual plString GetObjectiveText() const override;

  /// \brief Bots head for the active hill.
  virtual bool GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const override;

  float GetTeamScore(plUInt16 uiTeam) const;
  plUInt32 GetActiveHillIndex() const { return m_uiActiveHill; }

protected:
  virtual void OnEnter() override;
  virtual void OnStart() override;
  virtual void UpdateMatch() override;

private:
  void ActivateHill(plUInt32 uiIndex);

  plHashTable<plUInt32, float> m_TeamScores;
  plUInt32 m_uiActiveHill = 0;
  plTime m_HillActivatedAt;
  bool m_bHillInitialized = false;
};

/// \brief Round-based no-respawn Elimination mode (with optional Search-and-Destroy / objective round-award hooks).
class PL_FPSGAME_DLL plFpsEliminationMode : public plFpsMatchMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsEliminationMode, plFpsMatchMode);

public:
  plFpsEliminationMode();
  ~plFpsEliminationMode();

  plUInt16 m_uiTeams = 2;                                   // [ property ]
  bool m_bAutoBalance = true;                               // [ property ]
  plUInt32 m_uiRoundsToWin = 3;                             // [ property ]
  plTime m_RoundTimeLimit = plTime::MakeFromSeconds(120.0); // [ property ]
  plTime m_RoundEndDelay = plTime::MakeFromSeconds(3.0);    // [ property ]

  virtual bool UsesTeams() const override { return true; }
  virtual plUInt16 GetTeamCount() const override { return m_uiTeams; }
  virtual plString GetObjectiveText() const override;

  plUInt32 GetCurrentRound() const { return m_uiCurrentRound; }
  plUInt32 GetTeamRoundWins(plUInt16 uiTeam) const;

  /// \brief Awards the active round to \a uiTeam (for elimination or external S&D bomb/objective scripts).
  void AwardRoundToTeam(plUInt16 uiTeam, plStringView sReason);

protected:
  virtual void OnEnter() override;
  virtual void OnStart() override;
  virtual void OnMatchStarted() override;
  virtual void OnGameEvent(const plFpsGameEvent& e) override;
  virtual void UpdateMatch() override;
  virtual void CheckEnd() override;
  virtual bool RespawnsBots() const override { return false; }

private:
  void StartNextRound();

  plHashTable<plUInt32, plUInt32> m_TeamRoundWins;
  plUInt32 m_uiCurrentRound = 0;
  plTime m_RoundStart;
  plTime m_NextRoundAt;
  bool m_bBetweenRounds = false;
};

/// \brief A match whose rules are a script: respawning, lives, bots and the time limit work as in every match, and
/// everything else (how to score, when it ends, the objective line) is the Rules Prefab's. Kill Score and Headshot
/// Bonus are not used: only the script scores.
///
/// When the match starts the mode spawns Rules Prefab at the level's plFpsLevelComponent. Put a plFpsRulesComponent
/// and your rules script on it: the script gets plMsgFpsMatchStarted, every game event through the level component
/// (plMsgFpsGameEvent), and drives the match with the level component's AddScore, SetObjectiveText, SetTimeLimit,
/// RespawnPlayer and EndMatch. Without a script it is a deathmatch without a score limit.
class PL_FPSGAME_DLL plFpsScriptedRulesMode : public plFpsMatchMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsScriptedRulesMode, plFpsMatchMode);

public:
  plFpsScriptedRulesMode();
  ~plFpsScriptedRulesMode();

  /// The prefab with the rules component and the rules script.
  plString m_sRulesPrefab; // [ property ]

  /// One: every player for themselves. More: teams by team id, 0 to Teams - 1.
  plUInt16 m_uiTeams = 1; // [ property ]

  /// Put players on the smallest team when the match starts (players with a preferred team keep it).
  bool m_bAutoBalance = true; // [ property ]

  virtual bool UsesTeams() const override { return m_uiTeams > 1; }
  virtual plUInt16 GetTeamCount() const override { return plMath::Max<plUInt16>(1, m_uiTeams); }
  virtual bool CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const override;
  virtual bool IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const override;

protected:
  virtual void OnStart() override;
  virtual void OnLeave() override;
  virtual bool ScoresKills() const override { return false; }

private:
  plDynamicArray<plGameObjectHandle> m_RulesObjects;
};

/// \brief The menu: no match and, by default, no player spawning. The level's menu shows the screens.
class PL_FPSGAME_DLL plFpsMenuGameMode : public plFpsGameMode
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsMenuGameMode, plFpsGameMode);

public:
  plFpsMenuGameMode();
  ~plFpsMenuGameMode();
};
