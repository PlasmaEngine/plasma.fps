#pragma once

#include <Core/World/World.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsLevelComponent.h>

class plFpsActorComponent;

/// \brief The kind of match the deprecated game mode component runs.
struct PL_FPSGAME_DLL plFpsGameRules
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    SinglePlayer,   ///< plFpsSinglePlayerMode
    Waves,          ///< plFpsWavesMode
    Deathmatch,     ///< plFpsDeathmatchMode
    TeamDeathmatch, ///< plFpsTeamDeathmatchMode

    Default = SinglePlayer
  };
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGAME_DLL, plFpsGameRules);

using plFpsGameModeComponentManager = plComponentManager<class plFpsGameModeComponent, plBlockStorageType::Compact>;

/// \brief Deprecated: use a plFpsLevelComponent with a Game Mode asset, and a plFpsWaveSpawnerComponent for waves.
///
/// Kept so levels made with it still play the same: when the level starts it makes the built-in mode its Rules name,
/// with its settings and waves, and the session runs that mode for the level (unless Play As or a travel named
/// another). The functions below read the running mode.
class PL_FPSGAME_DLL plFpsGameModeComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsGameModeComponent, plComponent, plFpsGameModeComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsGameModeComponent

public:
  plFpsGameModeComponent();
  ~plFpsGameModeComponent();

  plEnum<plFpsGameRules> m_Rules; // [ property ]

  plTime m_RespawnDelay = plTime::MakeFromSeconds(3.0); // [ property ]
  plUInt32 m_uiLives = 0;                               // [ property ]
  plEnum<plFpsSpawnSelection> m_SpawnSelection;         // [ property ]
  bool m_bSpawnPlayersAtStart = true;                   // [ property ]
  bool m_bFriendlyFire = false;                         // [ property ]
  plInt32 m_iKillScore = 100;                           // [ property ]
  plInt32 m_iHeadshotBonus = 50;                        // [ property ]
  plUInt32 m_uiScoreLimit = 20;                         // [ property ]
  plTime m_TimeLimit;                                   // [ property ]

  plDynamicArray<plFpsWave> m_Waves;                      // [ property ]
  plTime m_WaveDelay = plTime::MakeFromSeconds(5.0);      // [ property ]
  plTime m_SpawnInterval = plTime::MakeFromSeconds(0.75); // [ property ]
  plUInt32 m_uiMaxAlive = 8;                              // [ property ]
  plUInt16 m_uiEnemyTeam = 1;                             // [ property ]

  /// \brief The built-in mode these settings describe, not entered anywhere. The level runs one like it.
  plUniquePtr<plFpsGameMode> CreateMode() const;

  /// \brief The mode the session runs in this component's world, or nullptr.
  plFpsGameMode* GetRunningMode() const;

  plString GetObjectiveText() const; // [ scriptable ]
  bool IsMatchOver() const;          // [ scriptable ]
  plInt32 GetCurrentWave() const;    // [ scriptable ]
  plUInt32 GetEnemiesAlive() const;  // [ scriptable ]
  bool HavePlayersWon() const;       // [ scriptable ]

private:
  bool m_bJoined = false;
};
