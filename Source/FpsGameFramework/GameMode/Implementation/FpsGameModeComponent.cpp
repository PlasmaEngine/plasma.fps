#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>

// clang-format off
PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsGameRules, 1)
  PL_ENUM_CONSTANTS(plFpsGameRules::SinglePlayer, plFpsGameRules::Waves, plFpsGameRules::Deathmatch, plFpsGameRules::TeamDeathmatch)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_COMPONENT_TYPE(plFpsGameModeComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ENUM_MEMBER_PROPERTY("Rules", plFpsGameRules, m_Rules),
    PL_MEMBER_PROPERTY("RespawnDelay", m_RespawnDelay)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(3.0)), new plGroupAttribute("Players")),
    PL_MEMBER_PROPERTY("Lives", m_uiLives)->AddAttributes(new plGroupAttribute("Players")),
    PL_ENUM_MEMBER_PROPERTY("SpawnSelection", plFpsSpawnSelection, m_SpawnSelection)->AddAttributes(new plGroupAttribute("Players")),
    PL_MEMBER_PROPERTY("SpawnPlayersAtStart", m_bSpawnPlayersAtStart)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Players")),
    PL_MEMBER_PROPERTY("FriendlyFire", m_bFriendlyFire)->AddAttributes(new plGroupAttribute("Players")),
    PL_MEMBER_PROPERTY("KillScore", m_iKillScore)->AddAttributes(new plDefaultValueAttribute(100), new plGroupAttribute("Score")),
    PL_MEMBER_PROPERTY("HeadshotBonus", m_iHeadshotBonus)->AddAttributes(new plDefaultValueAttribute(50), new plGroupAttribute("Score")),
    PL_MEMBER_PROPERTY("ScoreLimit", m_uiScoreLimit)->AddAttributes(new plDefaultValueAttribute(20), new plGroupAttribute("Score")),
    PL_MEMBER_PROPERTY("TimeLimit", m_TimeLimit)->AddAttributes(new plGroupAttribute("Score")),
    PL_ARRAY_MEMBER_PROPERTY("Waves", m_Waves)->AddAttributes(new plGroupAttribute("Waves")),
    PL_MEMBER_PROPERTY("WaveDelay", m_WaveDelay)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(5.0)), new plGroupAttribute("Waves")),
    PL_MEMBER_PROPERTY("SpawnInterval", m_SpawnInterval)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.75)), new plGroupAttribute("Waves")),
    PL_MEMBER_PROPERTY("MaxAlive", m_uiMaxAlive)->AddAttributes(new plDefaultValueAttribute(8), new plClampValueAttribute(1, 200), new plGroupAttribute("Waves")),
    PL_MEMBER_PROPERTY("EnemyTeam", m_uiEnemyTeam)->AddAttributes(new plDefaultValueAttribute(1), new plGroupAttribute("Waves")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS/Deprecated"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(GetObjectiveText),
    PL_SCRIPT_FUNCTION_PROPERTY(IsMatchOver),
    PL_SCRIPT_FUNCTION_PROPERTY(GetCurrentWave),
    PL_SCRIPT_FUNCTION_PROPERTY(GetEnemiesAlive),
    PL_SCRIPT_FUNCTION_PROPERTY(HavePlayersWon),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsGameModeComponent::plFpsGameModeComponent() = default;
plFpsGameModeComponent::~plFpsGameModeComponent() = default;

void plFpsGameModeComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_Rules;
  s << m_RespawnDelay;
  s << m_uiLives;
  s << m_SpawnSelection;
  s << m_bSpawnPlayersAtStart;
  s << m_bFriendlyFire;
  s << m_iKillScore;
  s << m_iHeadshotBonus;
  s << m_uiScoreLimit;
  s << m_TimeLimit;

  s << m_Waves.GetCount();
  for (const plFpsWave& w : m_Waves)
  {
    s << w.m_sEnemyPrefab;
    s << w.m_uiCount;
  }

  s << m_WaveDelay;
  s << m_SpawnInterval;
  s << m_uiMaxAlive;
  s << m_uiEnemyTeam;
}

void plFpsGameModeComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_Rules;
  s >> m_RespawnDelay;
  s >> m_uiLives;
  s >> m_SpawnSelection;
  s >> m_bSpawnPlayersAtStart;
  s >> m_bFriendlyFire;
  s >> m_iKillScore;
  s >> m_iHeadshotBonus;
  s >> m_uiScoreLimit;
  s >> m_TimeLimit;

  plUInt32 uiCount = 0;
  s >> uiCount;
  m_Waves.SetCount(uiCount);
  for (plFpsWave& w : m_Waves)
  {
    s >> w.m_sEnemyPrefab;
    s >> w.m_uiCount;
  }

  s >> m_WaveDelay;
  s >> m_SpawnInterval;
  s >> m_uiMaxAlive;
  s >> m_uiEnemyTeam;
}

plUniquePtr<plFpsGameMode> plFpsGameModeComponent::CreateMode() const
{
  plUniquePtr<plFpsMatchMode> pMode;

  switch (m_Rules)
  {
    case plFpsGameRules::Waves:
    {
      plUniquePtr<plFpsWavesMode> pWaves = PL_DEFAULT_NEW(plFpsWavesMode);
      pWaves->m_WaveDelay = m_WaveDelay;
      pWaves->m_SpawnInterval = m_SpawnInterval;
      pWaves->m_uiMaxAlive = m_uiMaxAlive;
      pWaves->m_uiEnemyTeam = m_uiEnemyTeam;
      pWaves->m_InlineWaves = m_Waves;
      pWaves->m_bUseInlineWaves = true;
      pMode = std::move(pWaves);
      break;
    }

    case plFpsGameRules::Deathmatch:
    {
      plUniquePtr<plFpsDeathmatchMode> pDm = PL_DEFAULT_NEW(plFpsDeathmatchMode);
      pDm->m_uiScoreLimit = m_uiScoreLimit;
      pMode = std::move(pDm);
      break;
    }

    case plFpsGameRules::TeamDeathmatch:
    {
      plUniquePtr<plFpsTeamDeathmatchMode> pTdm = PL_DEFAULT_NEW(plFpsTeamDeathmatchMode);
      pTdm->m_uiScoreLimit = m_uiScoreLimit;

      // levels made with the component chose their teams by hand
      pTdm->m_bAutoBalance = false;
      pMode = std::move(pTdm);
      break;
    }

    default:
      pMode = PL_DEFAULT_NEW(plFpsSinglePlayerMode);
      break;
  }

  pMode->m_bSpawnPlayers = m_bSpawnPlayersAtStart;
  pMode->m_SpawnSelection = m_SpawnSelection;
  pMode->m_RespawnDelay = m_RespawnDelay;
  pMode->m_uiLives = m_uiLives;
  pMode->m_bFriendlyFire = m_bFriendlyFire;
  pMode->m_iKillScore = m_iKillScore;
  pMode->m_iHeadshotBonus = m_iHeadshotBonus;
  pMode->m_TimeLimit = m_TimeLimit;

  return pMode;
}

void plFpsGameModeComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  // a level component in the same level decides; this one only stands in for it
  if (plFpsLevelComponent::FindInWorld(GetWorld()) != nullptr)
  {
    plLog::Warning("FPS: '{}' has a deprecated game mode component next to a level component; the level component decides.", GetOwner()->GetName());
    return;
  }

  m_bJoined = true;
  plFpsGameSession::Get().JoinLevel(GetWorld(), GetOwner()->GetHandle(), {}, {}, {}, CreateMode());
}

void plFpsGameModeComponent::OnDeactivated()
{
  if (m_bJoined)
  {
    m_bJoined = false;
    plFpsGameSession::Get().LeaveLevel(GetWorld());
  }

  SUPER::OnDeactivated();
}

plFpsGameMode* plFpsGameModeComponent::GetRunningMode() const
{
  return plFpsGameSession::Get().GetMode(GetWorld());
}

plString plFpsGameModeComponent::GetObjectiveText() const
{
  const plFpsGameMode* pMode = GetRunningMode();
  return pMode ? pMode->GetDisplayedObjectiveText() : plString();
}

bool plFpsGameModeComponent::IsMatchOver() const
{
  const plFpsGameMode* pMode = GetRunningMode();
  return pMode != nullptr && pMode->IsMatchOver();
}

plInt32 plFpsGameModeComponent::GetCurrentWave() const
{
  const plFpsGameMode* pMode = GetRunningMode();
  return pMode ? pMode->GetCurrentWave() : 0;
}

plUInt32 plFpsGameModeComponent::GetEnemiesAlive() const
{
  const plFpsGameMode* pMode = GetRunningMode();
  return pMode ? pMode->GetEnemiesAlive() : 0;
}

bool plFpsGameModeComponent::HavePlayersWon() const
{
  const plFpsGameMode* pMode = GetRunningMode();
  return pMode != nullptr && pMode->HavePlayersWon();
}
