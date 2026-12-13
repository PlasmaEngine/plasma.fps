#pragma once

#include <Core/Messages/EventMessage.h>
#include <Core/World/Declarations.h>
#include <Foundation/Strings/String.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

// The events of the game framework's blocks. Each is raised on the object of the component that raises it (SendMessage
// to the owner), so a controller script on that object handles it in any language.

//////////////////////////////////////////////////////////////////////////
// AI blocks

/// \brief Raised by plFpsAiSensesComponent when it starts seeing an enemy (a new one, or the old one again).
struct PL_FPSGAME_DLL plMsgFpsAiTargetSpotted : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsAiTargetSpotted, plEventMessage);

  plGameObjectHandle m_hTarget;
};

/// \brief Raised by plFpsAiSensesComponent when the enemy it saw goes out of sight or dies.
struct PL_FPSGAME_DLL plMsgFpsAiTargetLost : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsAiTargetLost, plEventMessage);

  plGameObjectHandle m_hTarget;

  /// Where the target was last seen.
  plVec3 m_vLastKnownPosition = plVec3::MakeZero();
};

/// \brief Raised by plFpsAiSensesComponent when it hears a hostile noise (gunfire within the weapon's loudness, or Alert).
struct PL_FPSGAME_DLL plMsgFpsAiHeardNoise : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsAiHeardNoise, plEventMessage);

  plVec3 m_vPosition = plVec3::MakeZero();

  /// Who made the noise, invalid for Alert.
  plGameObjectHandle m_hSource;
};

/// \brief Raised by plFpsAiMoverComponent when it reaches the goal of MoveTo.
struct PL_FPSGAME_DLL plMsgFpsAiArrived : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsAiArrived, plEventMessage);

  plVec3 m_vGoal = plVec3::MakeZero();
};

/// \brief Raised by plFpsAiMoverComponent when there is no navmesh path to the goal of MoveTo. The mover still walks
/// straight at it, steering round obstacles.
struct PL_FPSGAME_DLL plMsgFpsAiPathFailed : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsAiPathFailed, plEventMessage);

  plVec3 m_vGoal = plVec3::MakeZero();
};

/// \brief Raised by plFpsAiGunnerComponent when a burst is done.
struct PL_FPSGAME_DLL plMsgFpsAiBurstFinished : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsAiBurstFinished, plEventMessage);

  plUInt32 m_uiShots = 0;
};

/// \brief Raised by plFpsAiCoverComponent when it claims a cover point.
struct PL_FPSGAME_DLL plMsgFpsAiCoverFound : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsAiCoverFound, plEventMessage);

  plVec3 m_vPosition = plVec3::MakeZero();

  /// A wall to step out of, rather than a crate or low wall to stand up behind.
  bool m_bHighCover = false;
};

/// \brief Raised by plFpsAiCoverComponent when it gives up its cover point, or loses the claim.
struct PL_FPSGAME_DLL plMsgFpsAiCoverLost : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsAiCoverLost, plEventMessage);
};

/// \brief Sent by plFpsEncounterComponent to each AI under it when the encounter falls asleep or wakes up. The AI
/// blocks stop while asleep; a script brain handles this to stop too.
struct PL_FPSGAME_DLL plMsgFpsAiSleepChanged : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsAiSleepChanged, plEventMessage);

  bool m_bAsleep = false;
};

//////////////////////////////////////////////////////////////////////////
// objectives

/// \brief Raised on the object of a Script objective when the mission makes the objective current.
struct PL_FPSGAME_DLL plMsgFpsObjectiveStarted : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsObjectiveStarted, plEventMessage);

  plString m_sTitle;
};

/// \brief Raised on the object of a Script objective when it is done, and on the mission's object for every objective.
struct PL_FPSGAME_DLL plMsgFpsObjectiveFinished : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsObjectiveFinished, plEventMessage);

  plString m_sTitle;

  /// The objective's place in the mission, from 0.
  plInt32 m_iIndex = 0;
};

/// \brief Raised on the mission's object when the last objective is done, or the mission failed.
struct PL_FPSGAME_DLL plMsgFpsMissionFinished : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsMissionFinished, plEventMessage);

  bool m_bCompleted = false;
  plString m_sReason;
};

/// \brief Raised by plFpsCaptureZoneComponent on its object when a team takes the zone, or it turns neutral.
struct PL_FPSGAME_DLL plMsgFpsZoneCaptured : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsZoneCaptured, plEventMessage);

  plString m_sZone;

  /// The owning team, 65535 when neutral.
  plUInt16 m_uiTeam = 0xFFFFu;
};

/// \brief Raised by plFpsCaptureZoneComponent on its object when it becomes contested, or stops being contested.
struct PL_FPSGAME_DLL plMsgFpsZoneContested : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsZoneContested, plEventMessage);

  plString m_sZone;
  bool m_bContested = false;
};

/// \brief Raised by plFpsCarryObjectiveComponent on its object when it is picked up, dropped, returned or scored.
struct PL_FPSGAME_DLL plMsgFpsCarryStateChanged : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsCarryStateChanged, plEventMessage);

  plString m_sObjective;

  /// plFpsCarryState: 0 at home, 1 carried, 2 dropped.
  plUInt8 m_uiState = 0;
  plGameObjectHandle m_hCarrier;
};

//////////////////////////////////////////////////////////////////////////
// match

/// \brief Raised on every plFpsRulesComponent's object when the match starts (after the warmup, or at once).
struct PL_FPSGAME_DLL plMsgFpsMatchStarted : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsMatchStarted, plEventMessage);

  plString m_sMode;
};

/// \brief Raised on every plFpsRulesComponent's object when the match ends.
struct PL_FPSGAME_DLL plMsgFpsMatchEnded : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsMatchEnded, plEventMessage);

  bool m_bPlayersWon = false;
  plString m_sReason;
};

/// \brief Raised by plFpsWaveSpawnerComponent on its object when every enemy of a wave it started is dead.
struct PL_FPSGAME_DLL plMsgFpsWaveCleared : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsWaveCleared, plEventMessage);

  /// The wave, from 1. Zero for enemies spawned one by one with SpawnEnemy.
  plInt32 m_iWave = 0;
};

/// \brief Raised by plFpsWaveSpawnerComponent on its object for every enemy it spawned.
struct PL_FPSGAME_DLL plMsgFpsEnemySpawned : public plEventMessage
{
  PL_DECLARE_MESSAGE_TYPE(plMsgFpsEnemySpawned, plEventMessage);

  plGameObjectHandle m_hEnemy;
};
