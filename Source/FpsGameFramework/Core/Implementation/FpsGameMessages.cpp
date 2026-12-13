#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Core/FpsGameMessages.h>

// clang-format off
PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsAiTargetSpotted);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsAiTargetSpotted, 1, plRTTIDefaultAllocator<plMsgFpsAiTargetSpotted>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Target", m_hTarget),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsAiTargetLost);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsAiTargetLost, 1, plRTTIDefaultAllocator<plMsgFpsAiTargetLost>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Target", m_hTarget),
    PL_MEMBER_PROPERTY("LastKnownPosition", m_vLastKnownPosition),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsAiHeardNoise);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsAiHeardNoise, 1, plRTTIDefaultAllocator<plMsgFpsAiHeardNoise>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Position", m_vPosition),
    PL_MEMBER_PROPERTY("Source", m_hSource),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsAiArrived);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsAiArrived, 1, plRTTIDefaultAllocator<plMsgFpsAiArrived>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Goal", m_vGoal),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsAiPathFailed);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsAiPathFailed, 1, plRTTIDefaultAllocator<plMsgFpsAiPathFailed>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Goal", m_vGoal),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsAiBurstFinished);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsAiBurstFinished, 1, plRTTIDefaultAllocator<plMsgFpsAiBurstFinished>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Shots", m_uiShots),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsAiCoverFound);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsAiCoverFound, 1, plRTTIDefaultAllocator<plMsgFpsAiCoverFound>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Position", m_vPosition),
    PL_MEMBER_PROPERTY("HighCover", m_bHighCover),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsAiCoverLost);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsAiCoverLost, 1, plRTTIDefaultAllocator<plMsgFpsAiCoverLost>)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsAiSleepChanged);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsAiSleepChanged, 1, plRTTIDefaultAllocator<plMsgFpsAiSleepChanged>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Asleep", m_bAsleep),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsObjectiveStarted);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsObjectiveStarted, 1, plRTTIDefaultAllocator<plMsgFpsObjectiveStarted>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Title", m_sTitle),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsObjectiveFinished);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsObjectiveFinished, 1, plRTTIDefaultAllocator<plMsgFpsObjectiveFinished>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Title", m_sTitle),
    PL_MEMBER_PROPERTY("Index", m_iIndex),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsMissionFinished);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsMissionFinished, 1, plRTTIDefaultAllocator<plMsgFpsMissionFinished>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Completed", m_bCompleted),
    PL_MEMBER_PROPERTY("Reason", m_sReason),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsZoneCaptured);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsZoneCaptured, 1, plRTTIDefaultAllocator<plMsgFpsZoneCaptured>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Zone", m_sZone),
    PL_MEMBER_PROPERTY("Team", m_uiTeam),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsZoneContested);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsZoneContested, 1, plRTTIDefaultAllocator<plMsgFpsZoneContested>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Zone", m_sZone),
    PL_MEMBER_PROPERTY("Contested", m_bContested),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsCarryStateChanged);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsCarryStateChanged, 1, plRTTIDefaultAllocator<plMsgFpsCarryStateChanged>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Objective", m_sObjective),
    PL_MEMBER_PROPERTY("State", m_uiState),
    PL_MEMBER_PROPERTY("Carrier", m_hCarrier),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsMatchStarted);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsMatchStarted, 1, plRTTIDefaultAllocator<plMsgFpsMatchStarted>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Mode", m_sMode),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsMatchEnded);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsMatchEnded, 1, plRTTIDefaultAllocator<plMsgFpsMatchEnded>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("PlayersWon", m_bPlayersWon),
    PL_MEMBER_PROPERTY("Reason", m_sReason),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsWaveCleared);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsWaveCleared, 1, plRTTIDefaultAllocator<plMsgFpsWaveCleared>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Wave", m_iWave),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_IMPLEMENT_MESSAGE_TYPE(plMsgFpsEnemySpawned);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plMsgFpsEnemySpawned, 1, plRTTIDefaultAllocator<plMsgFpsEnemySpawned>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Enemy", m_hEnemy),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on
