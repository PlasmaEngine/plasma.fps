#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/GameMode/FpsGameMode.h>

using plFpsSpawnPointComponentManager = plComponentManager<class plFpsSpawnPointComponent, plBlockStorageType::Compact>;

/// \brief Where players (re)spawn and where wave enemies appear. The object's X axis is the facing direction.
class PL_FPS_DLL plFpsSpawnPointComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsSpawnPointComponent, plComponent, plFpsSpawnPointComponentManager);

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  plFpsSpawnPointComponent();
  ~plFpsSpawnPointComponent();

  plEnum<plFpsSpawnUse> m_Use; // [ property ]

  /// For team modes: only players of this team spawn here. Ignored otherwise.
  plUInt16 m_uiTeam = 0; // [ property ]

  /// Game Mode assets this point is used by. Empty: every mode. One level can so keep spawn sets for several modes.
  plDynamicArray<plString> m_Modes; // [ property ]

  /// \brief Whether the mode made from the Game Mode asset \a sModeAsset uses this point (a mode made in code uses all).
  bool IsUsedBy(plStringView sModeAsset) const;
};

using plFpsLevelComponentManager = plComponentManager<class plFpsLevelComponent, plBlockStorageType::Compact>;

/// \brief Makes a scene an FPS level: which game modes it supports and which one it runs by default.
///
/// When the level starts, it joins the game session (plFpsGameSession), which picks the mode to run:
///   1. the editor's Play As (cvar Fps.PlayAs),
///   2. the mode the session travelled here with (plFpsGameSession::Travel),
///   3. Game Mode Override,
///   4. the first of Supported Modes,
///   5. the project's Default Mode (RuntimeConfigs/FpsGame.ddl).
///
/// Rules live in the Game Mode assets, level data lives in the level: spawn points, a Wave Spawner, objectives.
/// Scripts on this object receive every FPS game event as plMsgFpsGameEvent and can use the session through the
/// functions below.
class PL_FPS_DLL plFpsLevelComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsLevelComponent, plComponent, plFpsLevelComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsLevelComponent

public:
  plFpsLevelComponent();
  ~plFpsLevelComponent();

  /// The mode this level runs when the session did not bring one. Empty: the first Supported Mode.
  plString m_sGameModeOverride; // [ property ]

  /// The modes this level can be played with: the menu offers them, and the editor warns about others.
  plDynamicArray<plString> m_SupportedModes; // [ property ]

  /// The name menus and loading screens show. Empty: made from the scene's file name.
  plString m_sLevelName; // [ property ]

  /// \brief Loads \a sScene and runs \a sGameMode there (a Game Mode asset; empty: the level decides).
  bool Travel(plStringView sScene, plStringView sGameMode); // [ scriptable ]

  /// \brief Switches this level to another mode without reloading it.
  bool SetMode(plStringView sGameMode); // [ scriptable ]

  /// \brief Travels to the project's menu scene.
  bool ReturnToMenu(); // [ scriptable ]

  /// \brief Loads this level again with the same mode.
  bool Restart(); // [ scriptable ]

  /// \brief The running mode's display name, empty when there is none.
  plString GetModeName() const; // [ scriptable ]

  plString GetObjectiveText() const; // [ scriptable ]
  bool IsMatchOver() const;          // [ scriptable ]
  bool HavePlayersWon() const;       // [ scriptable ]

  /// \brief The running mode's match phase as a number (plFpsMatchPhase: 0 none, 1 warmup, 2 in progress, 3 post match).
  plInt32 GetPhase() const; // [ scriptable ]

  /// \brief Ends the running match: a script's own win or loss condition (an objective reached, a timer). False when
  /// the mode has no match or it is over already.
  bool EndMatch(bool bPlayersWon, plStringView sReason); // [ scriptable ]

  /// \brief Chooses the difficulty by name ("Hard"); kept by the session for the levels after this one too.
  void SetDifficulty(plStringView sName); // [ scriptable ]

  /// \brief The difficulty the running mode plays at, empty without a mode.
  plString GetDifficulty() const; // [ scriptable ]

  /// \brief The first active level component of \a pWorld, or nullptr.
  static plFpsLevelComponent* FindInWorld(plWorld* pWorld);

private:
  bool m_bJoined = false;
};

using plFpsWaveSpawnerComponentManager = plComponentManager<class plFpsWaveSpawnerComponent, plBlockStorageType::Compact>;

/// \brief The level's waves: which enemies and how many, for modes that play waves (plFpsWavesMode).
///
/// How fast they come, how many may be alive and what team they are on are rules of the mode.
class PL_FPS_DLL plFpsWaveSpawnerComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsWaveSpawnerComponent, plComponent, plFpsWaveSpawnerComponentManager);

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  plFpsWaveSpawnerComponent();
  ~plFpsWaveSpawnerComponent();

  plDynamicArray<plFpsWave> m_Waves; // [ property ]

  /// \brief The first active wave spawner of \a pWorld, or nullptr.
  static const plFpsWaveSpawnerComponent* FindInWorld(const plWorld* pWorld);
};
