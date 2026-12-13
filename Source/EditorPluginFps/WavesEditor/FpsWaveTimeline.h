#pragma once

#include <Foundation/Containers/DynamicArray.h>
#include <Foundation/Math/Transform.h>
#include <Foundation/Math/Vec2.h>
#include <Foundation/Math/Vec3.h>
#include <Foundation/Strings/String.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>

// The maths of the Waves editor, without UI: the wave timeline simulation and the spawn point distance check.
// Plain functions, so the FpsTest program checks them too.

/// \brief What the wave simulation needs from a plFpsGameModeComponent, plus the stand-in for combat.
struct plFpsWaveTimelineSettings
{
  plFpsGameRules::Enum m_Rules = plFpsGameRules::Waves;
  plDynamicArray<plFpsWave> m_Waves;
  double m_fWaveDelay = 5.0;
  double m_fSpawnInterval = 0.75;
  plUInt32 m_uiMaxAlive = 8;
  double m_fTimeLimit = 0.0; ///< zero: none

  /// How many spawn points allow enemies (Use Enemies or Both). Without one the runtime spawns nothing.
  plUInt32 m_uiEnemySpawnPoints = 1;

  /// The player kills the oldest enemy alive every this many seconds. Zero or less: nobody dies.
  double m_fKillInterval = 1.2;

  /// The simulation steps like game updates of this length, and gives up after m_fMaxDuration.
  double m_fStep = 0.05;
  double m_fMaxDuration = 900.0;
};

/// \brief The simulated match: every enemy, every wave, the spawns MaxAlive held back and the HUD objective line.
struct plFpsWaveTimeline
{
  struct Enemy
  {
    plUInt32 m_uiWave = 0;       ///< 0-based
    double m_fSpawn = 0.0;
    double m_fDeath = -1.0;      ///< negative: alive when the simulation ended
    plUInt32 m_uiSpawnPoint = 0; ///< index into the spawn points that allow enemies, round robin
  };

  struct Wave
  {
    double m_fDelayStart = -1.0; ///< when the countdown to this wave began (negative: never)
    double m_fStart = -1.0;      ///< when it started (negative: never)
    double m_fEnd = -1.0;        ///< when it was cleared (negative: never)
  };

  /// A time span when a spawn was due but MaxAlive enemies were alive.
  struct Held
  {
    plUInt32 m_uiWave = 0;
    double m_fStart = 0.0;
    double m_fEnd = 0.0;
  };

  /// One per simulation step.
  struct Sample
  {
    double m_fTime = 0.0;
    plUInt32 m_uiAlive = 0;
  };

  /// The objective line from this time on, as plFpsGameModeComponent::GetObjectiveText would show it.
  struct Objective
  {
    double m_fTime = 0.0;
    plString m_sText;
  };

  plDynamicArray<Enemy> m_Enemies;
  plDynamicArray<Wave> m_Waves;
  plDynamicArray<Held> m_Held;
  plDynamicArray<Sample> m_Samples;
  plDynamicArray<Objective> m_Objectives;

  double m_fEnd = 0.0;          ///< the time of the last step
  plUInt32 m_uiPeakAlive = 0;
  bool m_bMatchOver = false;    ///< the match ended (all waves cleared, or the time limit)
  plString m_sResult;           ///< why it ended
  bool m_bCutOff = false;       ///< the simulation stopped at m_fMaxDuration before the match ended
  bool m_bWavesUnused = false;  ///< the rules are not Waves, or there are no waves
  bool m_bNoEnemySpawnPoint = false;

  /// The objective line at a time.
  plStringView GetObjectiveAt(double fTime) const;

  /// Enemies alive at a time.
  plUInt32 GetAliveAt(double fTime) const;

  /// The seconds MaxAlive held spawns back, summed.
  double GetHeldSeconds() const;
};

namespace plFpsWaveSimulation
{
  /// \brief Plays the waves of a game mode with a constant kill rate, following the rules of
  /// plFpsGameModeComponent::UpdateWaves: the first wave starts Wave Delay after the match starts, a wave spawns one
  /// enemy per update at most, Spawn Interval apart, and none while Max Alive are alive; a wave ends when everything is
  /// spawned and dead, and the next starts Wave Delay later. A wave without an enemy prefab, or a level without an
  /// enemy spawn point, spawns nothing and clears at once, as at runtime.
  void Simulate(const plFpsWaveTimelineSettings& settings, plFpsWaveTimeline& out_timeline);

  /// \brief The objective line plFpsGameModeComponent::GetObjectiveText shows for a waves match in this state.
  /// iWave is the current wave (0 before the first), bWaiting whether a countdown runs, fSecondsToNext its remaining
  /// time and uiLeft the enemies alive plus those still to spawn.
  plString FormatObjective(plInt32 iWave, plUInt32 uiWaveCount, bool bWaiting, double fSecondsToNext, plUInt32 uiLeft);
} // namespace plFpsWaveSimulation

/// \brief A spawn point for the distance check.
struct plFpsSpawnPointInfo
{
  plVec3 m_vPosition = plVec3::MakeZero();
  plFpsSpawnUse::Enum m_Use = plFpsSpawnUse::Players;
};

/// \brief The spawn point of the other side nearest to one spawn point.
struct plFpsSpawnDistance
{
  plInt32 m_iNearest = -1;  ///< -1: there is no spawn point of the other side
  float m_fDistance = 0.0f; ///< in metres
  bool m_bTooClose = false;
};

namespace plFpsSpawnCheck
{
  /// Enemies spawned closer than this to a player spawn may appear in the player's view.
  inline constexpr float DefaultMinDistance = 15.0f;

  inline bool AllowsPlayers(plFpsSpawnUse::Enum use) { return use != plFpsSpawnUse::Enemies; }
  inline bool AllowsEnemies(plFpsSpawnUse::Enum use) { return use != plFpsSpawnUse::Players; }

  /// \brief For every spawn point, the nearest spawn point of the other side: player spawns look at the points that
  /// allow enemies, enemy spawns at the points that allow players, and Both spawns at every other point. A point is too
  /// close when that distance is below fMinDistance.
  void Compute(plArrayPtr<const plFpsSpawnPointInfo> points, float fMinDistance, plDynamicArray<plFpsSpawnDistance>& out_distances);
} // namespace plFpsSpawnCheck

/// \brief A box of the level seen from above: its four corners in X and Y and its height range.
struct plFpsLevelBox
{
  plVec2 m_vCorners[4];
  float m_fBottom = 0.0f;
  float m_fTop = 0.0f;

  enum class Kind : plUInt8
  {
    Floor,    ///< flat (under 0.6 m high), or its top no higher than 0.3 m above the ground: what the level stands on
    Obstacle, ///< crates, ledges, low cover
    Wall,     ///< 1.8 m and higher above the ground
  };

  /// fGroundZ: the height the players stand at (the spawn points').
  Kind GetKind(float fGroundZ) const;
};

/// \brief The top view of the Waves editor: the level's footprint, its scale and grid.
namespace plFpsLevelMap
{
  /// \brief The footprint of a box shape (a grey box) whose extents from its origin are vNeg (towards -X, -Y, -Z) and
  /// vPos, placed by a global transform with rotation and scale.
  plFpsLevelBox MakeBox(const plTransform& transform, const plVec3& vNeg, const plVec3& vPos);

  /// \brief Metres per grid square so that about uiSquares squares span fExtent metres: a step from 1, 2, 3, 4, 5, 6,
  /// 8, 10, 12, 15, 20, 25, 30, 40, 50, 60, 80, 100 and so on, never below 1 m.
  float ChooseGridStep(float fExtent, plUInt32 uiSquares = 10);

  /// \brief The scale (pixels per metre) that fits the area from vMin to vMax into a rect of vSize pixels, leaving
  /// fMargin pixels on every side. Areas smaller than 10 m count as 10 m.
  float FitScale(const plVec2& vMin, const plVec2& vMax, const plVec2& vSize, float fMargin);

  /// \brief The scale caption: "60 x 40 m · 1 square = 6 m".
  plString FormatScale(const plVec2& vExtent, float fGridStep);
} // namespace plFpsLevelMap
