#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Core/FpsGameWorldModule.h>

#include <Core/Interfaces/PhysicsWorldModule.h>
#include <Core/ResourceManager/ResourceManager.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/GameMode/FpsLevelComponent.h>
#include <FpsGameFramework/GameMode/FpsObjectiveComponents.h>
#include <FpsGameFramework/GameMode/FpsRulesComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>

static plCVarInt cvar_FpsDebugEndMatch("Fps.Debug.EndMatch", 0, plCVarFlags::None, "Scripted tests: ends the running match. 1 = the players win, 2 = they lose. Set back to 0 when it is used.");

// clang-format off
PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsSpawnUse, 1)
  PL_ENUM_CONSTANTS(plFpsSpawnUse::Players, plFpsSpawnUse::Enemies, plFpsSpawnUse::Both)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsMatchPhase, 1)
  PL_ENUM_CONSTANTS(plFpsMatchPhase::None, plFpsMatchPhase::Warmup, plFpsMatchPhase::InProgress, plFpsMatchPhase::PostMatch)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsWaveGroup, plNoBase, 1, plRTTIDefaultAllocator<plFpsWaveGroup>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("EnemyPrefab", m_sEnemyPrefab)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("Count", m_uiCount)->AddAttributes(new plDefaultValueAttribute(5), new plClampValueAttribute(1, 1000)),
    PL_MEMBER_PROPERTY("SpawnDelay", m_SpawnDelay),
    PL_MEMBER_PROPERTY("MaxConcurrent", m_uiMaxConcurrent)->AddAttributes(new plClampValueAttribute(0, 200)),
    PL_MEMBER_PROPERTY("Boss", m_bBoss),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsWave, plNoBase, 2, plRTTIDefaultAllocator<plFpsWave>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("EnemyPrefab", m_sEnemyPrefab)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("Count", m_uiCount)->AddAttributes(new plDefaultValueAttribute(5), new plClampValueAttribute(1, 1000)),
    PL_ARRAY_MEMBER_PROPERTY("Groups", m_Groups),
    PL_MEMBER_PROPERTY("IntermissionEvent", m_sIntermissionEvent)->AddAttributes(new plGroupAttribute("Intermission")),
    PL_MEMBER_PROPERTY("IntermissionPrefab", m_sIntermissionPrefab)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Intermission")),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsDifficulty, plNoBase, 1, plRTTIDefaultAllocator<plFpsDifficulty>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Name", m_sName)->AddAttributes(new plDefaultValueAttribute(plStringView("Normal"))),
    PL_MEMBER_PROPERTY("PlayerDamageScale", m_fPlayerDamageScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Damage")),
    PL_MEMBER_PROPERTY("EnemyDamageScale", m_fEnemyDamageScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Damage")),
    PL_MEMBER_PROPERTY("EnemyAimErrorScale", m_fEnemyAimErrorScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Enemy AI")),
    PL_MEMBER_PROPERTY("EnemyReactionScale", m_fEnemyReactionScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Enemy AI")),
    PL_MEMBER_PROPERTY("EnemyAimLagScale", m_fEnemyAimLagScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Enemy AI")),
    PL_MEMBER_PROPERTY("EnemyAiProfile", m_sEnemyAiProfile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsAiProfile", plDependencyFlags::Package), new plGroupAttribute("Enemy AI")),
    PL_MEMBER_PROPERTY("WaveSizeScale", m_fWaveSizeScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Encounter")),
    PL_MEMBER_PROPERTY("MaxAliveScale", m_fMaxAliveScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Encounter")),
    PL_MEMBER_PROPERTY("Lives", m_iLives)->AddAttributes(new plDefaultValueAttribute(-1), new plClampValueAttribute(-1, 1000), new plGroupAttribute("Player")),
    PL_MEMBER_PROPERTY("RegenScale", m_fRegenScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Player")),
    PL_MEMBER_PROPERTY("RespawnDelayScale", m_fRespawnDelayScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Player")),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGameMode, 1, plRTTIDefaultAllocator<plFpsGameMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Difficulties", m_Difficulties)->AddAttributes(new plGroupAttribute("Difficulty")),
    PL_MEMBER_PROPERTY("DefaultDifficulty", m_sDefaultDifficulty)->AddAttributes(new plGroupAttribute("Difficulty")),
    PL_MEMBER_PROPERTY("PlayerPrefab", m_sPlayerPrefab)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Prefabs")),
    PL_MEMBER_PROPERTY("SpawnPlayers", m_bSpawnPlayers)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Spawning")),
    PL_ENUM_MEMBER_PROPERTY("SpawnSelection", plFpsSpawnSelection, m_SpawnSelection)->AddAttributes(new plGroupAttribute("Spawning")),
    PL_MEMBER_PROPERTY("MinSpawnEnemyDistance", m_fMinSpawnEnemyDistance)->AddAttributes(new plClampValueAttribute(0.0f, 500.0f), new plGroupAttribute("Spawning")),
    PL_MEMBER_PROPERTY("AvoidSpawnInEnemySight", m_bAvoidSpawnInEnemySight)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Spawning")),
    PL_MEMBER_PROPERTY("SpawnSightCollisionLayer", m_uiSpawnSightCollisionLayer)->AddAttributes(new plDynamicEnumAttribute("PhysicsCollisionLayer"), new plGroupAttribute("Spawning")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsMatchMode, 2, plRTTINoAllocator)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("RespawnDelay", m_RespawnDelay)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(3.0)), new plGroupAttribute("Spawning")),
    PL_MEMBER_PROPERTY("Lives", m_uiLives)->AddAttributes(new plGroupAttribute("Spawning")),
    PL_MEMBER_PROPERTY("FriendlyFire", m_bFriendlyFire)->AddAttributes(new plGroupAttribute("Rules")),
    PL_MEMBER_PROPERTY("TimeLimit", m_TimeLimit)->AddAttributes(new plGroupAttribute("Rules")),
    PL_MEMBER_PROPERTY("Warmup", m_Warmup)->AddAttributes(new plGroupAttribute("Rules")),
    PL_MEMBER_PROPERTY("KillScore", m_iKillScore)->AddAttributes(new plDefaultValueAttribute(100), new plGroupAttribute("Score")),
    PL_MEMBER_PROPERTY("HeadshotBonus", m_iHeadshotBonus)->AddAttributes(new plDefaultValueAttribute(50), new plGroupAttribute("Score")),
    PL_MEMBER_PROPERTY("BotPrefab", m_sBotPrefab)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Bots")),
    PL_MEMBER_PROPERTY("BotTeamSize", m_uiBotTeamSize)->AddAttributes(new plClampValueAttribute(0, 32), new plGroupAttribute("Bots")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsSinglePlayerMode, 2, plRTTIDefaultAllocator<plFpsSinglePlayerMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("KeepInventory", m_bKeepInventory)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Spawning")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsWavesMode, 1, plRTTIDefaultAllocator<plFpsWavesMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("WaveDelay", m_WaveDelay)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(5.0)), new plGroupAttribute("Waves")),
    PL_MEMBER_PROPERTY("SpawnInterval", m_SpawnInterval)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.75)), new plGroupAttribute("Waves")),
    PL_MEMBER_PROPERTY("MaxAlive", m_uiMaxAlive)->AddAttributes(new plDefaultValueAttribute(8), new plClampValueAttribute(1, 200), new plGroupAttribute("Waves")),
    PL_MEMBER_PROPERTY("EnemyTeam", m_uiEnemyTeam)->AddAttributes(new plDefaultValueAttribute(1), new plGroupAttribute("Waves")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsDeathmatchMode, 1, plRTTIDefaultAllocator<plFpsDeathmatchMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("ScoreLimit", m_uiScoreLimit)->AddAttributes(new plDefaultValueAttribute(20), new plGroupAttribute("Score")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsTeamDeathmatchMode, 1, plRTTIDefaultAllocator<plFpsTeamDeathmatchMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Teams", m_uiTeams)->AddAttributes(new plDefaultValueAttribute(2), new plClampValueAttribute(2, 16), new plGroupAttribute("Teams")),
    PL_MEMBER_PROPERTY("AutoBalance", m_bAutoBalance)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Teams")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsDominationMode, 1, plRTTIDefaultAllocator<plFpsDominationMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Teams", m_uiTeams)->AddAttributes(new plDefaultValueAttribute(2), new plClampValueAttribute(2, 16), new plGroupAttribute("Teams")),
    PL_MEMBER_PROPERTY("AutoBalance", m_bAutoBalance)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Teams")),
    PL_MEMBER_PROPERTY("ScoreLimit", m_fScoreLimit)->AddAttributes(new plDefaultValueAttribute(200.0f), new plClampValueAttribute(1.0f, 100000.0f), new plGroupAttribute("Objectives")),
    PL_MEMBER_PROPERTY("PointsPerZonePerSecond", m_fPointsPerZonePerSecond)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f), new plGroupAttribute("Objectives")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsKothMode, 1, plRTTIDefaultAllocator<plFpsKothMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Teams", m_uiTeams)->AddAttributes(new plDefaultValueAttribute(2), new plClampValueAttribute(2, 16), new plGroupAttribute("Teams")),
    PL_MEMBER_PROPERTY("AutoBalance", m_bAutoBalance)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Teams")),
    PL_MEMBER_PROPERTY("ScoreLimit", m_fScoreLimit)->AddAttributes(new plDefaultValueAttribute(100.0f), new plClampValueAttribute(1.0f, 100000.0f), new plGroupAttribute("Objectives")),
    PL_MEMBER_PROPERTY("HillDuration", m_HillDuration)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(45.0)), new plGroupAttribute("Objectives")),
    PL_MEMBER_PROPERTY("RandomOrder", m_bRandomOrder)->AddAttributes(new plGroupAttribute("Objectives")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsEliminationMode, 1, plRTTIDefaultAllocator<plFpsEliminationMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Teams", m_uiTeams)->AddAttributes(new plDefaultValueAttribute(2), new plClampValueAttribute(2, 16), new plGroupAttribute("Teams")),
    PL_MEMBER_PROPERTY("AutoBalance", m_bAutoBalance)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Teams")),
    PL_MEMBER_PROPERTY("RoundsToWin", m_uiRoundsToWin)->AddAttributes(new plDefaultValueAttribute(3), new plClampValueAttribute(1, 99), new plGroupAttribute("Rounds")),
    PL_MEMBER_PROPERTY("RoundTimeLimit", m_RoundTimeLimit)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(120.0)), new plGroupAttribute("Rounds")),
    PL_MEMBER_PROPERTY("RoundEndDelay", m_RoundEndDelay)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(3.0)), new plGroupAttribute("Rounds")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsScriptedRulesMode, 1, plRTTIDefaultAllocator<plFpsScriptedRulesMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("RulesPrefab", m_sRulesPrefab)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Rules")),
    PL_MEMBER_PROPERTY("Teams", m_uiTeams)->AddAttributes(new plDefaultValueAttribute(1), new plClampValueAttribute(1, 16), new plGroupAttribute("Teams")),
    PL_MEMBER_PROPERTY("AutoBalance", m_bAutoBalance)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Teams")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsMenuGameMode, 1, plRTTIDefaultAllocator<plFpsMenuGameMode>)
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

namespace
{
  const plGameObject* GetRoot(const plGameObject* pObject)
  {
    while (pObject->GetParent())
      pObject = pObject->GetParent();
    return pObject;
  }

  /// The living characters registered with the world (health components that are not dead).
  template <typename Func>
  void ForEachLiving(plWorld* pWorld, const plFpsWorldModule* pModule, Func cb)
  {
    for (const plComponentHandle& h : pModule->GetHealthComponents())
    {
      const plFpsHealthComponent* pHealth = nullptr;
      if (pWorld->TryGetComponent(h, pHealth) && !pHealth->IsDead())
        cb(pHealth);
    }
  }
} // namespace

//////////////////////////////////////////////////////////////////////////
// plFpsWave

void plFpsWave::GetEffectiveGroups(plHybridArray<plFpsWaveGroup, 4>& out_Groups) const
{
  out_Groups.Clear();
  if (!m_Groups.IsEmpty())
  {
    for (const plFpsWaveGroup& g : m_Groups)
      out_Groups.PushBack(g);
    return;
  }

  if (m_uiCount > 0 || !m_sEnemyPrefab.IsEmpty())
  {
    plFpsWaveGroup& g = out_Groups.ExpandAndGetRef();
    g.m_sEnemyPrefab = m_sEnemyPrefab;
    g.m_uiCount = m_uiCount;
  }
}

plUInt32 plFpsWave::GetTotalCount() const
{
  if (m_Groups.IsEmpty())
    return m_uiCount;

  plUInt32 uiTotal = 0;
  for (const plFpsWaveGroup& g : m_Groups)
    uiTotal += g.m_uiCount;
  return uiTotal;
}

//////////////////////////////////////////////////////////////////////////
// plFpsGameMode

bool plFpsDifficulty::operator==(const plFpsDifficulty& rhs) const
{
  return m_sName == rhs.m_sName && m_fPlayerDamageScale == rhs.m_fPlayerDamageScale && m_fEnemyDamageScale == rhs.m_fEnemyDamageScale &&
         m_fEnemyAimErrorScale == rhs.m_fEnemyAimErrorScale && m_fEnemyReactionScale == rhs.m_fEnemyReactionScale && m_fEnemyAimLagScale == rhs.m_fEnemyAimLagScale &&
         m_sEnemyAiProfile == rhs.m_sEnemyAiProfile && m_fWaveSizeScale == rhs.m_fWaveSizeScale && m_fMaxAliveScale == rhs.m_fMaxAliveScale && m_iLives == rhs.m_iLives &&
         m_fRegenScale == rhs.m_fRegenScale && m_fRespawnDelayScale == rhs.m_fRespawnDelayScale;
}

plFpsGameMode::plFpsGameMode() = default;

plFpsDifficulty plFpsGameMode::FindDifficulty(plStringView sName) const
{
  for (const plFpsDifficulty& d : m_Difficulties)
  {
    if (d.m_sName.IsEqual_NoCase(sName))
      return d;
  }

  for (const plFpsDifficulty& d : m_Difficulties)
  {
    if (d.m_sName.IsEqual_NoCase(m_sDefaultDifficulty))
      return d;
  }

  if (!m_Difficulties.IsEmpty())
    return m_Difficulties[0];

  return plFpsDifficulty();
}

float plFpsGameMode::GetDamageScale(const plGameObject* pVictim) const
{
  if (pVictim == nullptr)
    return 1.0f;

  plGameObject* pObject = const_cast<plGameObject*>(pVictim);
  return plFpsActorComponent::FindPlayerActor(pObject) != nullptr ? m_ActiveDifficulty.m_fPlayerDamageScale : m_ActiveDifficulty.m_fEnemyDamageScale;
}

void plFpsGameMode::ApplyDifficultyToAi(plFpsAiShooterComponent* pAi) const
{
  if (pAi != nullptr)
    pAi->ApplyDifficulty(m_ActiveDifficulty);
}

void plFpsGameMode::ApplyDifficultyToEnemy(plGameObject* pRoot) const
{
  if (pRoot == nullptr)
    return;

  ApplyDifficultyToAi(plFpsUtils::FindComponentInChildren<plFpsAiShooterComponent>(pRoot));

  // an enemy with a script brain: its gunner takes the difficulty (it skips itself under a ready-made brain)
  if (plFpsAiGunnerComponent* pGunner = plFpsUtils::FindComponentInChildren<plFpsAiGunnerComponent>(pRoot))
    pGunner->ApplyDifficulty(m_ActiveDifficulty);
}

plFpsGameMode::~plFpsGameMode() = default;

void plFpsGameMode::Enter(plWorld* pWorld)
{
  PL_ASSERT_DEV(m_pWorld == nullptr, "The game mode already runs in a world.");

  m_pWorld = pWorld;
  m_bStarted = false;
  m_uiSpawnIndex = 0;

  // the difficulty the player chose (kept by the session), as this mode defines it
  m_ActiveDifficulty = FindDifficulty(plFpsGameSession::Get().GetDifficulty());

  // each mode instance spawns differently, and two modes entered in the same frame do not share a sequence
  m_Random.Initialize(static_cast<plUInt64>(plTime::Now().GetNanoseconds()) ^ reinterpret_cast<plUInt64>(this));

  plFpsWorldModule* pModule = GetModule();
  pModule->m_CanDamage = plMakeDelegate(&plFpsGameMode::CanDamageWithRules, this);
  pModule->m_DamageScale = plMakeDelegate(&plFpsGameMode::GetDamageScale, this);
  pModule->m_Events.AddEventHandler(plMakeDelegate(&plFpsGameMode::HandleGameEvent, this));
  m_bSubscribed = true;

  OnEnter();
}

void plFpsGameMode::Leave()
{
  if (m_pWorld == nullptr)
    return;

  OnLeave();

  if (plFpsWorldModule* pModule = m_pWorld->GetModule<plFpsWorldModule>())
  {
    if (m_bSubscribed)
      pModule->m_Events.RemoveEventHandler(plMakeDelegate(&plFpsGameMode::HandleGameEvent, this));

    pModule->m_CanDamage = {};
    pModule->m_DamageScale = {};
  }

  m_bSubscribed = false;
  m_pWorld = nullptr;
}

void plFpsGameMode::Update()
{
  if (m_pWorld == nullptr)
    return;

  if (!m_bStarted)
  {
    // players register when they activate, so a mode starts on its first update rather than when it enters
    m_bStarted = true;
    OnStart();
  }

  OnUpdate();
}

void plFpsGameMode::HandleGameEvent(const plFpsGameEvent& e)
{
  OnGameEvent(e);
}

bool plFpsGameMode::SpawnPrefab(plStringView sPrefab, const plTransform& transform, plDynamicArray<plGameObjectHandle>* out_pRoots, const plUInt16* pTeam)
{
  if (sPrefab.IsEmpty())
    return false;

  plPrefabResourceHandle hPrefab = plResourceManager::LoadResource<plPrefabResource>(sPrefab);
  {
    plResourceLock<plPrefabResource> pRes(hPrefab, plResourceAcquireMode::BlockTillLoaded_NeverFail);
    if (pRes.GetAcquireResult() != plResourceAcquireResult::Final)
    {
      plLog::Warning("FPS game mode '{}': the prefab '{}' could not be loaded.", m_sDisplayName, sPrefab);
      return false;
    }
  }

  plDynamicArray<plGameObject*> roots;
  plPrefabInstantiationOptions options;
  options.m_pCreatedRootObjectsOut = &roots;
  options.m_pOverrideTeamID = pTeam;
  plPrefabResource::InstantiatePrefab(hPrefab, true, *m_pWorld, transform, options);

  if (out_pRoots != nullptr)
  {
    for (plGameObject* pRoot : roots)
      out_pRoots->PushBack(pRoot->GetHandle());
  }

  return true;
}

void plFpsGameMode::ApplyDifficultyToLevel()
{
  // AIs spawned later apply it themselves
  if (auto* pManager = m_pWorld->GetComponentManager<plFpsAiShooterComponentManager>())
  {
    for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
      ApplyDifficultyToAi(it);
  }

  // gunners driven by a script brain (a gunner under the ready-made brain skips itself)
  if (auto* pManager = m_pWorld->GetComponentManager<plFpsAiGunnerComponentManager>())
  {
    for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
      it->ApplyDifficulty(m_ActiveDifficulty);
  }

  for (const plComponentHandle& h : GetModule()->GetPlayers())
  {
    plFpsActorComponent* pPlayer = nullptr;
    if (m_pWorld->TryGetComponent(h, pPlayer) && pPlayer->GetHealth() != nullptr)
      pPlayer->GetHealth()->SetRegenScale(m_ActiveDifficulty.m_fRegenScale);
  }
}

void plFpsGameMode::ChangeDifficulty(plStringView sName)
{
  m_ActiveDifficulty = FindDifficulty(sName);

  if (m_pWorld != nullptr && m_bStarted)
    ApplyDifficultyToLevel();
}

void plFpsGameMode::OnStart()
{
  ApplyDifficultyToLevel();

  // a level without a player of its own gets the mode's, at a player spawn point
  if (!m_sPlayerPrefab.IsEmpty() && GetModule()->GetPlayers().IsEmpty())
  {
    plTransform t = plTransform::MakeIdentity();
    if (const plFpsSpawnPointComponent* pPoint = PickSpawnPoint(plFpsSpawnUse::Players, 0, UsesTeams()))
      t = pPoint->GetOwner()->GetGlobalTransform();

    SpawnPrefab(m_sPlayerPrefab, t);
  }

  if (!m_bSpawnPlayers)
    return;

  for (const plComponentHandle& h : GetModule()->GetPlayers())
  {
    plFpsActorComponent* pPlayer = nullptr;
    if (m_pWorld->TryGetComponent(h, pPlayer))
      RespawnPlayer(pPlayer);
  }
}

plFpsWorldModule* plFpsGameMode::GetModule() const
{
  return m_pWorld->GetOrCreateModule<plFpsWorldModule>();
}

plFpsGameWorldModule* plFpsGameMode::GetGameModule() const
{
  return m_pWorld->GetOrCreateModule<plFpsGameWorldModule>();
}

plTime plFpsGameMode::GetTime() const
{
  return m_pWorld->GetClock().GetAccumulatedTime();
}

plString plFpsGameMode::GetObjectiveText() const
{
  return {};
}

const plString& plFpsGameMode::GetResultText() const
{
  static const plString s_sNone;
  return s_sNone;
}

bool plFpsGameMode::CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const
{
  PL_IGNORE_UNUSED(pVictim);
  PL_IGNORE_UNUSED(pInstigator);
  return true;
}

bool plFpsGameMode::GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const
{
  PL_IGNORE_UNUSED(pAi);
  PL_IGNORE_UNUSED(out_vGoal);
  return false;
}

bool plFpsGameMode::QueryAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const
{
  if (pAi == nullptr)
    return false;

  if (const plFpsRulesComponent* pRules = plFpsRulesComponent::FindInWorld(m_pWorld))
  {
    if (pRules->GetAiGoal(GetRoot(pAi)->GetTeamID(), out_vGoal))
      return true;
  }

  return GetAiGoal(pAi, out_vGoal);
}

bool plFpsGameMode::CanDamageWithRules(const plGameObject* pVictim, const plGameObject* pInstigator) const
{
  if (const plFpsRulesComponent* pRules = plFpsRulesComponent::FindInWorld(m_pWorld))
  {
    if (!pRules->IsDamageEnabled())
      return false;
  }

  return CanDamage(pVictim, pInstigator);
}

plString plFpsGameMode::GetDisplayedObjectiveText() const
{
  if (!m_sObjectiveTextOverride.IsEmpty())
    return m_sObjectiveTextOverride;

  return GetObjectiveText();
}

bool plFpsGameMode::SpawnEnemy(const plPrefabResourceHandle& hPrefab, plUInt16 uiTeam, plDynamicArray<plGameObject*>& out_roots)
{
  if (!hPrefab.IsValid() || m_pWorld == nullptr)
    return false;

  const plFpsSpawnPointComponent* pPoint = PickSpawnPoint(plFpsSpawnUse::Enemies, uiTeam, false);
  if (pPoint == nullptr)
    return false;

  const plUInt32 uiFirst = out_roots.GetCount();

  plDynamicArray<plGameObject*> roots;
  plPrefabInstantiationOptions options;
  options.m_pCreatedRootObjectsOut = &roots;
  options.m_pOverrideTeamID = &uiTeam;
  plPrefabResource::InstantiatePrefab(hPrefab, true, *m_pWorld, pPoint->GetOwner()->GetGlobalTransform(), options);

  for (plGameObject* pRoot : roots)
  {
    ApplyDifficultyToEnemy(pRoot);
    out_roots.PushBack(pRoot);
  }

  return out_roots.GetCount() > uiFirst;
}

const plFpsSpawnPointComponent* plFpsGameMode::PickSpawnPoint(plFpsSpawnUse::Enum use, plUInt16 uiTeam, bool bTeamMatters, const plGameObject* pSpawning)
{
  plHybridArray<const plFpsSpawnPointComponent*, 32> candidates;

  if (auto* pManager = m_pWorld->GetComponentManager<plFpsSpawnPointComponentManager>())
  {
    for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
    {
      const plFpsSpawnPointComponent* pPoint = it;
      if (!pPoint->IsActiveAndInitialized())
        continue;

      if (pPoint->m_Use != plFpsSpawnUse::Both && pPoint->m_Use != use)
        continue;

      if (bTeamMatters && pPoint->m_uiTeam != uiTeam)
        continue;

      // a point kept for other modes
      if (!pPoint->IsUsedBy(m_sAsset))
        continue;

      candidates.PushBack(pPoint);
    }
  }

  if (candidates.IsEmpty())
    return nullptr;

  const plFpsWorldModule* pModule = GetModule();
  const plGameObject* pSpawningRoot = pSpawning ? GetRoot(pSpawning) : nullptr;

  auto IsSpawningCharacter = [&](const plFpsHealthComponent* pHealth)
  {
    return pSpawningRoot != nullptr && GetRoot(pHealth->GetOwner()) == pSpawningRoot;
  };

  // points someone else stands on are left out, unless all of them are taken
  {
    plHybridArray<const plFpsSpawnPointComponent*, 32> free;
    for (const plFpsSpawnPointComponent* pPoint : candidates)
    {
      bool bTaken = false;
      ForEachLiving(m_pWorld, pModule, [&](const plFpsHealthComponent* pHealth)
        {
          if (!IsSpawningCharacter(pHealth) && (pHealth->GetOwner()->GetGlobalPosition() - pPoint->GetOwner()->GetGlobalPosition()).GetLengthSquared() < 1.0f)
            bTaken = true; });

      if (!bTaken)
        free.PushBack(pPoint);
    }

    if (!free.IsEmpty())
      candidates = free;
  }

  // Prefer spawn points outside minimum enemy distance and out of enemy line-of-sight.
  if (m_fMinSpawnEnemyDistance > 0.0f || m_bAvoidSpawnInEnemySight)
  {
    plHybridArray<const plFpsSpawnPointComponent*, 32> safe;
    for (const plFpsSpawnPointComponent* pPoint : candidates)
    {
      if (IsSpawnPointSafe(pPoint->GetOwner()->GetGlobalPosition(), uiTeam, bTeamMatters, pSpawning))
        safe.PushBack(pPoint);
    }

    if (!safe.IsEmpty())
      candidates = safe;
  }

  switch (m_SpawnSelection)
  {
    case plFpsSpawnSelection::Random:
      return candidates[m_Random.UIntInRange(candidates.GetCount())];

    case plFpsSpawnSelection::FarthestFromEnemy:
    {
      const plFpsSpawnPointComponent* pBest = candidates[0];
      float fBestDist = -1.0f;

      for (const plFpsSpawnPointComponent* pPoint : candidates)
      {
        float fNearest = plMath::MaxValue<float>();
        ForEachLiving(m_pWorld, pModule, [&](const plFpsHealthComponent* pHealth)
          {
            // the spawning character is not its own enemy; with teams, neither are its team mates
            if (IsSpawningCharacter(pHealth) || (bTeamMatters && pHealth->GetOwner()->GetTeamID() == uiTeam))
              return;

            fNearest = plMath::Min(fNearest, (pHealth->GetOwner()->GetGlobalPosition() - pPoint->GetOwner()->GetGlobalPosition()).GetLengthSquared()); });

        if (fNearest > fBestDist)
        {
          fBestDist = fNearest;
          pBest = pPoint;
        }
      }

      return pBest;
    }

    default:
      return candidates[(m_uiSpawnIndex++) % candidates.GetCount()];
  }
}

bool plFpsGameMode::IsSpawnPointSafe(const plVec3& vSpawnPos, plUInt16 uiTeam, bool bTeamMatters, const plGameObject* pSpawning) const
{
  if (m_pWorld == nullptr)
    return true;

  const plFpsWorldModule* pModule = GetModule();
  if (pModule == nullptr)
    return true;

  const plGameObject* pSpawningRoot = pSpawning ? GetRoot(pSpawning) : nullptr;
  const float fMinDistSq = m_fMinSpawnEnemyDistance * m_fMinSpawnEnemyDistance;
  const plPhysicsWorldModuleInterface* pPhysics = m_bAvoidSpawnInEnemySight ? m_pWorld->GetModuleReadOnly<plPhysicsWorldModuleInterface>() : nullptr;
  const plVec3 vSpawnEye = vSpawnPos + plVec3(0.0f, 0.0f, 1.6f);

  bool bSafe = true;
  ForEachLiving(m_pWorld, pModule, [&](const plFpsHealthComponent* pHealth)
    {
      if (!bSafe)
        return;

      const plGameObject* pEnemyRoot = GetRoot(pHealth->GetOwner());
      if (pSpawningRoot != nullptr && pEnemyRoot == pSpawningRoot)
        return;

      if (bTeamMatters && pEnemyRoot->GetTeamID() == uiTeam)
        return;

      const plVec3 vEnemyPos = pHealth->GetOwner()->GetGlobalPosition();
      const float fDistSq = (vEnemyPos - vSpawnPos).GetLengthSquared();
      if (fMinDistSq > 0.0f && fDistSq < fMinDistSq)
      {
        bSafe = false;
        return;
      }

      if (pPhysics != nullptr)
      {
        const plVec3 vEnemyEye = vEnemyPos + plVec3(0.0f, 0.0f, 1.6f);
        const plVec3 vDelta = vSpawnEye - vEnemyEye;
        const float fDist = vDelta.GetLength();
        if (fDist < 0.25f)
        {
          bSafe = false;
          return;
        }

        plPhysicsQueryParameters query(m_uiSpawnSightCollisionLayer);
        query.m_ShapeTypes = plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic;
        plPhysicsCastResult hit;
        if (!pPhysics->Raycast(hit, vEnemyEye, vDelta / fDist, fDist - 0.1f, query))
        {
          // Unobstructed line-of-sight between a living enemy and this spawn point.
          bSafe = false;
        }
      } });

  return bSafe;
}

void plFpsGameMode::RespawnPlayer(plFpsActorComponent* pPlayer)
{
  if (!plFpsWorldModule::IsWorldAuthority(GetWorld()))
    return;

  plGameObject* pObject = pPlayer->GetOwner();

  if (const plFpsSpawnPointComponent* pPoint = PickSpawnPoint(plFpsSpawnUse::Players, pObject->GetTeamID(), UsesTeams(), pObject))
  {
    const plTransform t = pPoint->GetOwner()->GetGlobalTransform();

    plVec3 vForward = t.m_qRotation * plVec3::MakeAxisX();
    vForward.z = 0.0f;
    vForward.NormalizeIfNotZero(plVec3::MakeAxisX()).IgnoreResult();
    pObject->SetGlobalRotation(plQuat::MakeShortestRotation(plVec3::MakeAxisX(), vForward));

    if (plFpsCharacterComponent* pCharacter = pPlayer->GetCharacter())
      pCharacter->RespawnAt(t.m_vPosition);
    else
      pObject->SetGlobalPosition(t.m_vPosition);
  }

  if (plFpsHealthComponent* pHealth = pPlayer->GetHealth())
    pHealth->Revive();

  if (plFpsInventoryComponent* pInventory = pPlayer->GetInventory(); pInventory != nullptr && ResetsInventoryOnRespawn())
    pInventory->ResetToStart();

  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
  {
    if (pModule->m_OnAuthoritativeRespawn.IsValid())
      pModule->m_OnAuthoritativeRespawn(pObject->GetHandle(), pObject->GetGlobalTransform());
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsMatchMode

plFpsMatchMode::plFpsMatchMode() = default;
plFpsMatchMode::~plFpsMatchMode() = default;

void plFpsMatchMode::OnEnter()
{
  m_PendingRespawns.Clear();
  m_LivesUsed.Clear();
  m_Bots.Clear();
  m_BotKillsPerTeam.Clear();
  m_bPlayersWon = false;
  m_sResult.Clear();
  m_Phase = plFpsMatchPhase::None;

  SetPhase(m_Warmup.IsPositive() ? plFpsMatchPhase::Warmup : plFpsMatchPhase::InProgress);
}

void plFpsMatchMode::OnStart()
{
  SUPER::OnStart();
  SpawnBots();
}

plUInt16 plFpsMatchMode::GetBotSpawnTeam(plUInt32 uiBotIndex, plUInt16 uiTeam) const
{
  // without teams every bot is its own side; 100 keeps clear of the players' team ids
  return UsesTeams() ? uiTeam : static_cast<plUInt16>(100 + uiBotIndex);
}

bool plFpsMatchMode::IsBotAlive(const Bot& bot) const
{
  plGameObject* pObject = nullptr;
  if (!GetWorld()->TryGetObject(bot.m_hObject, pObject))
    return false;

  const plFpsHealthComponent* pHealth = plFpsUtils::FindComponentInChildren<plFpsHealthComponent>(pObject);
  return pHealth == nullptr || !pHealth->IsDead();
}

bool plFpsMatchMode::SpawnBot(Bot& inout_bot)
{
  plWorld* pWorld = GetWorld();

  // the body of a bot that died stays until its health component removes it; a new life does not wait for that
  if (!inout_bot.m_hObject.IsInvalidated())
  {
    pWorld->DeleteObjectDelayed(inout_bot.m_hObject);
    inout_bot.m_hObject.Invalidate();
  }

  plTransform t = plTransform::MakeIdentity();
  if (const plFpsSpawnPointComponent* pPoint = PickSpawnPoint(plFpsSpawnUse::Players, inout_bot.m_uiTeam, UsesTeams()))
    t = pPoint->GetOwner()->GetGlobalTransform();

  plHybridArray<plGameObjectHandle, 1> roots;
  if (!SpawnPrefab(m_sBotPrefab, t, &roots, &inout_bot.m_uiTeam) || roots.IsEmpty())
    return false;

  inout_bot.m_hObject = roots[0];
  inout_bot.m_bDead = false;
  return true;
}

void plFpsMatchMode::SpawnBots()
{
  if (m_sBotPrefab.IsEmpty() || m_uiBotTeamSize == 0 || !plFpsWorldModule::IsWorldAuthority(GetWorld()))
    return;

  const plUInt16 uiTeams = plMath::Max<plUInt16>(1, GetTeamCount());

  for (plUInt16 uiTeam = 0; uiTeam < uiTeams; ++uiTeam)
  {
    // the players on this team take places first; without teams every player takes one
    plUInt32 uiPlayers = 0;
    for (const plComponentHandle& h : GetModule()->GetPlayers())
    {
      plFpsActorComponent* pPlayer = nullptr;
      if (GetWorld()->TryGetComponent(h, pPlayer) && (!UsesTeams() || pPlayer->GetOwner()->GetTeamID() == uiTeam))
        ++uiPlayers;
    }

    for (plUInt32 i = uiPlayers; i < m_uiBotTeamSize; ++i)
    {
      Bot bot;
      bot.m_uiTeam = GetBotSpawnTeam(m_Bots.GetCount(), uiTeam);
      if (SpawnBot(bot))
        m_Bots.PushBack(bot);
    }
  }
}

void plFpsMatchMode::RespawnAllBots()
{
  for (Bot& bot : m_Bots)
    SpawnBot(bot);
}

void plFpsMatchMode::UpdateBots(plTime now)
{
  for (Bot& bot : m_Bots)
  {
    if (IsBotAlive(bot))
      continue;

    if (!bot.m_bDead)
    {
      bot.m_bDead = true;
      bot.m_DiedAt = now;
    }

    if (RespawnsBots() && !IsMatchOver() && now - bot.m_DiedAt >= m_RespawnDelay * m_ActiveDifficulty.m_fRespawnDelayScale)
      SpawnBot(bot);
  }
}

bool plFpsMatchMode::IsBot(const plGameObject* pObject) const
{
  if (pObject == nullptr)
    return false;

  const plGameObject* pRoot = GetRoot(pObject);
  for (const Bot& bot : m_Bots)
  {
    if (bot.m_hObject == pRoot->GetHandle())
      return true;
  }

  return false;
}

plUInt32 plFpsMatchMode::GetBotCount(plUInt16 uiTeam) const
{
  plUInt32 uiCount = 0;
  for (const Bot& bot : m_Bots)
  {
    if (bot.m_uiTeam == uiTeam)
      ++uiCount;
  }
  return uiCount;
}

plUInt32 plFpsMatchMode::GetLivingBotCount(plUInt16 uiTeam) const
{
  plUInt32 uiCount = 0;
  for (const Bot& bot : m_Bots)
  {
    if (bot.m_uiTeam == uiTeam && IsBotAlive(bot))
      ++uiCount;
  }
  return uiCount;
}

plInt32 plFpsMatchMode::GetBotKills(plUInt16 uiTeam) const
{
  plInt32 iKills = 0;
  m_BotKillsPerTeam.TryGetValue(uiTeam, iKills);
  return iKills;
}

bool plFpsMatchMode::FindNearestEnemy(const plGameObject* pAi, plVec3& out_vPosition) const
{
  const plVec3 vFrom = pAi->GetGlobalPosition();
  float fBest = plMath::MaxValue<float>();
  bool bFound = false;

  ForEachLiving(GetWorld(), GetModule(), [&](const plFpsHealthComponent* pHealth)
    {
      if (!IsEnemy(pHealth->GetOwner(), pAi))
        return;

      const plVec3 vPos = pHealth->GetOwner()->GetGlobalPosition();
      const float fDist = (vPos - vFrom).GetLengthSquared();
      if (fDist < fBest)
      {
        fBest = fDist;
        out_vPosition = vPos;
        bFound = true;
      } });

  return bFound;
}

bool plFpsMatchMode::GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const
{
  // the mode's bots hunt; the level's own AIs keep to their encounters
  return IsBot(pAi) && FindNearestEnemy(pAi, out_vGoal);
}

void plFpsMatchMode::SetPhase(plFpsMatchPhase::Enum phase)
{
  if (m_Phase == phase)
    return;

  m_Phase = phase;
  m_PhaseStart = GetTime();

  if (phase == plFpsMatchPhase::InProgress)
    m_MatchStart = m_PhaseStart;

  plFpsGameEvent e;
  e.m_Type = plFpsGameEvent::Type::PhaseChanged;
  e.m_fValue = static_cast<float>(phase);
  e.m_sText = m_sDisplayName;
  GetModule()->RaiseEvent(e);

  if (phase == plFpsMatchPhase::InProgress)
  {
    plFpsRulesComponent::RaiseMatchStarted(GetWorld(), m_sDisplayName);

    // scores from the warmup do not count
    for (const plComponentHandle& h : GetModule()->GetPlayers())
    {
      plFpsActorComponent* pPlayer = nullptr;
      if (GetWorld()->TryGetComponent(h, pPlayer))
      {
        pPlayer->m_iKills = 0;
        pPlayer->m_iScore = 0;
        pPlayer->m_iDeaths = 0;
        pPlayer->m_iAssists = 0;
      }
    }

    OnMatchStarted();
  }
}

bool plFpsMatchMode::IsFriendlyFireOn() const
{
  bool bOn = m_bFriendlyFire;

  if (const plFpsRulesComponent* pRules = plFpsRulesComponent::FindInWorld(GetWorld()))
    pRules->GetFriendlyFire(bOn);

  return bOn;
}

plTime plFpsMatchMode::GetTimeLeft() const
{
  if (!m_TimeLimit.IsPositive())
    return plTime::MakeFromSeconds(-1.0);

  if (!IsRunning() || m_Phase != plFpsMatchPhase::InProgress)
    return m_Phase == plFpsMatchPhase::PostMatch ? plTime::MakeZero() : m_TimeLimit;

  return plMath::Max(plTime::MakeZero(), m_TimeLimit - (GetTime() - m_MatchStart));
}

void plFpsMatchMode::AddScore(const plGameObject* pObject, plInt32 iPoints)
{
  if (pObject == nullptr || !IsRunning())
    return;

  plFpsActorComponent* pActor = plFpsActorComponent::FindActor(pObject);
  if (pActor == nullptr)
    return;

  pActor->m_iScore += iPoints;

  plFpsGameEvent score;
  score.m_Type = plFpsGameEvent::Type::ScoreChanged;
  score.m_hObject = pActor->GetOwner()->GetHandle();
  score.m_fValue = (float)pActor->m_iScore;
  GetModule()->RaiseEvent(score);
}

bool plFpsMatchMode::CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const
{
  if (IsFriendlyFireOn() || pVictim == pInstigator)
    return true;

  // hurting yourself (rocket at your feet) is allowed; the same team is not
  const plGameObject* pVictimRoot = GetRoot(pVictim);
  const plGameObject* pInstigatorRoot = GetRoot(pInstigator);

  if (pVictimRoot == pInstigatorRoot)
    return true;

  return pVictimRoot->GetTeamID() != pInstigatorRoot->GetTeamID();
}

bool plFpsMatchMode::IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const
{
  const plGameObject* pVictimRoot = GetRoot(pVictim);
  const plGameObject* pKillerRoot = GetRoot(pKiller);
  return pVictimRoot != pKillerRoot && pVictimRoot->GetTeamID() != pKillerRoot->GetTeamID();
}

void plFpsMatchMode::EndMatch(plGameObjectHandle hWinner, plStringView sReason, bool bPlayersWon)
{
  if (IsMatchOver() || !IsRunning())
    return;

  m_sResult = sReason;

  // a winner that is a player is a win for the player side as well
  if (plGameObject* pWinner = nullptr; GetWorld()->TryGetObject(hWinner, pWinner))
  {
    const plFpsActorComponent* pPlayer = nullptr;
    bPlayersWon |= pWinner->TryGetComponentOfBaseType(pPlayer);
  }

  m_bPlayersWon = bPlayersWon;
  SetPhase(plFpsMatchPhase::PostMatch);

  plFpsGameEvent e;
  e.m_Type = plFpsGameEvent::Type::MatchEnded;
  e.m_hObject = hWinner;
  e.m_sText = sReason;
  e.m_fValue = bPlayersWon ? 1.0f : 0.0f;
  GetModule()->RaiseEvent(e);

  plFpsRulesComponent::RaiseMatchEnded(GetWorld(), bPlayersWon, sReason);
}

bool plFpsMatchMode::IsWaitingToRespawn(const plFpsActorComponent* pPlayer) const
{
  for (const PendingRespawn& r : m_PendingRespawns)
  {
    if (r.m_hPlayer == pPlayer->GetHandle())
      return true;
  }

  return false;
}

void plFpsMatchMode::OnGameEvent(const plFpsGameEvent& e)
{
  if (e.m_Type != plFpsGameEvent::Type::Died)
    return;

  plWorld* pWorld = GetWorld();
  plFpsWorldModule* pModule = GetModule();

  plGameObject* pVictim = nullptr;
  pWorld->TryGetObject(e.m_hObject, pVictim);

  plGameObject* pKiller = nullptr;
  pWorld->TryGetObject(e.m_hInstigator, pKiller);

  plFpsActorComponent* pVictimPlayer = pVictim ? plFpsActorComponent::FindPlayerActor(pVictim) : nullptr;
  plFpsActorComponent* pKillerPlayer = pKiller ? plFpsActorComponent::FindPlayerActor(pKiller) : nullptr;

  // kill credit while the match runs: not for killing yourself or a team mate, friendly fire or not
  if (m_Phase == plFpsMatchPhase::InProgress && pKillerPlayer != nullptr && pKillerPlayer != pVictimPlayer && (pVictim == nullptr || IsEnemy(pVictim, pKiller)))
  {
    ++pKillerPlayer->m_iKills;

    if (ScoresKills())
    {
      pKillerPlayer->m_iScore += m_iKillScore + (e.m_Zone == plFpsHitZone::Head ? m_iHeadshotBonus : 0);

      plFpsGameEvent score;
      score.m_Type = plFpsGameEvent::Type::ScoreChanged;
      score.m_hObject = pKillerPlayer->GetOwner()->GetHandle();
      score.m_fValue = (float)pKillerPlayer->m_iScore;
      pModule->RaiseEvent(score);
    }
  }

  // a bot's kill counts for its team (and for itself, in modes without teams)
  if (m_Phase == plFpsMatchPhase::InProgress && pKiller != nullptr && pKillerPlayer == nullptr && (pVictim == nullptr || IsEnemy(pVictim, pKiller)))
  {
    const plGameObject* pKillerRoot = GetRoot(pKiller);
    for (Bot& bot : m_Bots)
    {
      if (bot.m_hObject == pKillerRoot->GetHandle())
      {
        ++bot.m_iKills;
        ++m_BotKillsPerTeam[bot.m_uiTeam];
        break;
      }
    }
  }

  if (pVictimPlayer != nullptr && !IsMatchOver())
  {
    plUInt32& uiUsed = m_LivesUsed[pVictimPlayer->GetHandle()];

    // the difficulty may set its own lives
    const plUInt32 uiLives = m_ActiveDifficulty.m_iLives >= 0 ? (plUInt32)m_ActiveDifficulty.m_iLives : m_uiLives;

    if (uiLives == 0 || uiUsed < uiLives || m_Phase == plFpsMatchPhase::Warmup)
    {
      if (m_Phase != plFpsMatchPhase::Warmup)
        ++uiUsed;

      auto& r = m_PendingRespawns.ExpandAndGetRef();
      r.m_hPlayer = pVictimPlayer->GetHandle();
      r.m_Time = GetTime() + m_RespawnDelay * m_ActiveDifficulty.m_fRespawnDelayScale;
    }
    else
    {
      // out of lives: the match is lost when no other player is still in it, alive or about to respawn
      bool bAnyLeft = false;
      for (const plComponentHandle& h : pModule->GetPlayers())
      {
        plFpsActorComponent* pPlayer = nullptr;
        if (!pWorld->TryGetComponent(h, pPlayer) || pPlayer == pVictimPlayer)
          continue;

        if ((pPlayer->GetHealth() && !pPlayer->GetHealth()->IsDead()) || IsWaitingToRespawn(pPlayer))
          bAnyLeft = true;
      }

      if (!bAnyLeft)
        EndMatch(plGameObjectHandle(), "Out of lives");
    }
  }

  if (m_Phase == plFpsMatchPhase::InProgress)
    CheckEnd();
}

void plFpsMatchMode::OnUpdate()
{
  plWorld* pWorld = GetWorld();
  if (!plFpsWorldModule::IsWorldAuthority(pWorld))
    return;
  const plTime now = GetTime();

  if (cvar_FpsDebugEndMatch != 0)
  {
    const bool bWon = cvar_FpsDebugEndMatch == 1;
    cvar_FpsDebugEndMatch = 0;
    EndMatch(plGameObjectHandle(), bWon ? "All waves cleared" : "You died", bWon);
  }

  for (plUInt32 i = m_PendingRespawns.GetCount(); i > 0; --i)
  {
    if (now < m_PendingRespawns[i - 1].m_Time)
      continue;

    const plComponentHandle hPlayer = m_PendingRespawns[i - 1].m_hPlayer;
    m_PendingRespawns.RemoveAtAndSwap(i - 1);

    plFpsActorComponent* pPlayer = nullptr;
    if (pWorld->TryGetComponent(hPlayer, pPlayer))
      RespawnPlayer(pPlayer);
  }

  UpdateBots(now);

  if (m_Phase == plFpsMatchPhase::Warmup)
  {
    if (now - m_PhaseStart >= m_Warmup)
      SetPhase(plFpsMatchPhase::InProgress);
    return;
  }

  if (m_Phase != plFpsMatchPhase::InProgress)
    return;

  if (m_TimeLimit.IsPositive() && now - m_MatchStart >= m_TimeLimit)
  {
    EndMatch(plGameObjectHandle(), "Time limit reached");
    return;
  }

  UpdateMatch();
}

plString plFpsMatchMode::GetObjectiveText() const
{
  if (IsMatchOver())
    return m_sResult;

  if (m_Phase == plFpsMatchPhase::Warmup && IsRunning())
  {
    const double fIn = plMath::Max(0.0, (m_Warmup - (GetTime() - m_PhaseStart)).GetSeconds());
    plStringBuilder s;
    s.SetFormat("Match starts in {}", (plInt32)plMath::Ceil(fIn));
    return s;
  }

  return {};
}

//////////////////////////////////////////////////////////////////////////
// plFpsSinglePlayerMode

plFpsSinglePlayerMode::plFpsSinglePlayerMode() = default;

namespace
{
  bool IsPlayerSide(const plGameObject* pObject)
  {
    return pObject != nullptr && plFpsActorComponent::FindPlayerActor(const_cast<plGameObject*>(pObject)) != nullptr;
  }
} // namespace

bool plFpsSinglePlayerMode::CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const
{
  if (IsFriendlyFireOn() || pVictim == nullptr || pInstigator == nullptr || GetRoot(pVictim) == GetRoot(pInstigator))
    return true;

  return IsPlayerSide(pVictim) != IsPlayerSide(pInstigator);
}

bool plFpsSinglePlayerMode::IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const
{
  return GetRoot(pVictim) != GetRoot(pKiller) && IsPlayerSide(pVictim) != IsPlayerSide(pKiller);
}
plFpsSinglePlayerMode::~plFpsSinglePlayerMode() = default;

//////////////////////////////////////////////////////////////////////////
// plFpsWavesMode

plFpsWavesMode::plFpsWavesMode() = default;
plFpsWavesMode::~plFpsWavesMode() = default;

void plFpsWavesMode::OnEnter()
{
  m_iWave = 0;
  m_uiToSpawn = 0;
  m_bWaitingForWave = false;
  m_Enemies.Clear();
  m_ActiveGroups.Clear();
  m_uiNextGroupCursor = 0;
  m_Waves.Clear();

  if (m_bUseInlineWaves)
  {
    m_Waves = m_InlineWaves;
  }
  else if (const plFpsWaveSpawnerComponent* pSpawner = plFpsWaveSpawnerComponent::FindInWorld(GetWorld()))
  {
    m_Waves = pSpawner->m_Waves;
  }

  for (const plFpsWave& w : m_Waves)
  {
    plHybridArray<plFpsWaveGroup, 4> groups;
    w.GetEffectiveGroups(groups);
    for (const plFpsWaveGroup& g : groups)
    {
      if (!g.m_sEnemyPrefab.IsEmpty())
        plResourceManager::PreloadResource(plResourceManager::LoadResource<plPrefabResource>(g.m_sEnemyPrefab));
    }

    if (!w.m_sIntermissionPrefab.IsEmpty())
      plResourceManager::PreloadResource(plResourceManager::LoadResource<plPrefabResource>(w.m_sIntermissionPrefab));
  }

  SUPER::OnEnter();
}

plUInt32 plFpsWavesMode::GetWaveCount() const
{
  return m_Waves.GetCount();
}

const plFpsWave* plFpsWavesMode::GetWave(plInt32 iWave) const
{
  return (iWave >= 1 && iWave <= (plInt32)m_Waves.GetCount()) ? &m_Waves[iWave - 1] : nullptr;
}

plUInt32 plFpsWavesMode::GetEnemiesAlive() const
{
  if (!IsRunning())
    return 0;

  plUInt32 uiAlive = 0;

  for (const Enemy& enemy : m_Enemies)
  {
    if (IsEnemyAlive(enemy))
      ++uiAlive;
  }

  return uiAlive;
}

bool plFpsWavesMode::IsEnemyAlive(const Enemy& enemy) const
{
  plGameObject* pEnemy = nullptr;
  if (!GetWorld()->TryGetObject(enemy.m_hObject, pEnemy))
    return false;

  const plFpsHealthComponent* pHealth = nullptr;
  return !GetWorld()->TryGetComponent(enemy.m_hHealth, pHealth) || !pHealth->IsDead();
}

plUInt32 plFpsWavesMode::GetGroupAliveCount(plUInt32 uiGroupIndex) const
{
  plUInt32 uiAlive = 0;
  for (const Enemy& enemy : m_Enemies)
  {
    if (enemy.m_uiGroupIndex == uiGroupIndex && IsEnemyAlive(enemy))
      ++uiAlive;
  }
  return uiAlive;
}

void plFpsWavesMode::StartWave(plInt32 iWave)
{
  m_iWave = iWave;
  m_bWaitingForWave = false;
  m_ActiveGroups.Clear();
  m_uiNextGroupCursor = 0;
  m_uiToSpawn = 0;

  const plTime now = GetTime();
  const plFpsWave& wave = *GetWave(iWave);

  plHybridArray<plFpsWaveGroup, 4> groups;
  wave.GetEffectiveGroups(groups);

  for (const plFpsWaveGroup& g : groups)
  {
    const plUInt32 uiCount = g.m_uiCount == 0 ? 0u : (g.m_bBoss ? g.m_uiCount : plMath::Max(1u, (plUInt32)plMath::Round(g.m_uiCount * m_ActiveDifficulty.m_fWaveSizeScale)));
    if (uiCount == 0)
      continue;

    GroupRuntime& rt = m_ActiveGroups.ExpandAndGetRef();
    rt.m_hPrefab = g.m_sEnemyPrefab.IsEmpty() ? plPrefabResourceHandle() : plResourceManager::LoadResource<plPrefabResource>(g.m_sEnemyPrefab);
    rt.m_uiRemaining = uiCount;
    rt.m_uiMaxConcurrent = g.m_uiMaxConcurrent;
    rt.m_ReadyTime = now + g.m_SpawnDelay;
    rt.m_bBoss = g.m_bBoss;
    m_uiToSpawn += uiCount;
  }

  m_NextSpawn = now;

  plFpsGameEvent e;
  e.m_Type = plFpsGameEvent::Type::WaveStarted;
  e.m_fValue = (float)iWave;
  GetModule()->RaiseEvent(e);
}

bool plFpsWavesMode::TrySpawnNextEnemy(plTime now)
{
  if (m_ActiveGroups.IsEmpty())
  {
    m_uiToSpawn = 0;
    return false;
  }

  const plUInt32 uiGroupCount = m_ActiveGroups.GetCount();
  plUInt32 uiSelected = plInvalidIndex;

  bool bAnyValidPrefabRemaining = false;
  for (plUInt32 offset = 0; offset < uiGroupCount; ++offset)
  {
    const plUInt32 idx = (m_uiNextGroupCursor + offset) % uiGroupCount;
    const GroupRuntime& g = m_ActiveGroups[idx];
    if (g.m_uiRemaining == 0)
      continue;
    if (!g.m_hPrefab.IsValid())
      continue;

    bAnyValidPrefabRemaining = true;
    if (now < g.m_ReadyTime)
      continue;

    if (g.m_uiMaxConcurrent > 0 && GetGroupAliveCount(idx) >= g.m_uiMaxConcurrent)
      continue;

    uiSelected = idx;
    m_uiNextGroupCursor = (idx + 1) % uiGroupCount;
    break;
  }

  if (!bAnyValidPrefabRemaining)
  {
    for (GroupRuntime& g : m_ActiveGroups)
      g.m_uiRemaining = 0;
    m_uiToSpawn = 0;
    return false;
  }

  if (uiSelected == plInvalidIndex)
    return false;

  GroupRuntime& group = m_ActiveGroups[uiSelected];
  plDynamicArray<plGameObject*> roots;
  if (!SpawnEnemy(group.m_hPrefab, m_uiEnemyTeam, roots))
  {
    plLog::Warning("FPS waves: wave {} has enemies but the level has no spawn point for enemies.", m_iWave);
    for (GroupRuntime& g : m_ActiveGroups)
      g.m_uiRemaining = 0;
    m_uiToSpawn = 0;
    return false;
  }

  for (plGameObject* pRoot : roots)
  {
    Enemy& enemy = m_Enemies.ExpandAndGetRef();
    enemy.m_hObject = pRoot->GetHandle();
    enemy.m_uiGroupIndex = uiSelected;

    if (const plFpsHealthComponent* pHealth = plFpsUtils::FindComponentInChildren<plFpsHealthComponent>(pRoot))
      enemy.m_hHealth = pHealth->GetHandle();
  }

  --group.m_uiRemaining;
  if (m_uiToSpawn > 0)
    --m_uiToSpawn;

  return true;
}

void plFpsWavesMode::TriggerIntermission(const plFpsWave& wave)
{
  if (!wave.m_sIntermissionPrefab.IsEmpty())
  {
    plTransform t = plTransform::MakeIdentity();
    if (const plFpsWaveSpawnerComponent* pSpawner = plFpsWaveSpawnerComponent::FindInWorld(GetWorld()))
      t = pSpawner->GetOwner()->GetGlobalTransform();
    else if (const plFpsSpawnPointComponent* pPoint = PickSpawnPoint(plFpsSpawnUse::Players, 0, false))
      t = pPoint->GetOwner()->GetGlobalTransform();

    SpawnPrefab(wave.m_sIntermissionPrefab, t);
  }
}

void plFpsWavesMode::UpdateMatch()
{
  if (m_Waves.IsEmpty())
    return;

  const plTime now = GetTime();

  // forget enemies that are gone or dead
  for (plUInt32 i = m_Enemies.GetCount(); i > 0; --i)
  {
    if (!IsEnemyAlive(m_Enemies[i - 1]))
      m_Enemies.RemoveAtAndSwap(i - 1);
  }

  if (m_iWave == 0)
  {
    if (!m_bWaitingForWave)
    {
      m_bWaitingForWave = true;
      m_NextWaveStart = now + m_WaveDelay;
    }
    else if (now >= m_NextWaveStart)
    {
      StartWave(1);
    }
    return;
  }

  if (m_uiToSpawn > 0)
  {
    const plUInt32 uiMaxAlive = plMath::Max(1u, (plUInt32)plMath::Round(m_uiMaxAlive * m_ActiveDifficulty.m_fMaxAliveScale));
    if (now >= m_NextSpawn && m_Enemies.GetCount() < uiMaxAlive)
    {
      if (TrySpawnNextEnemy(now))
        m_NextSpawn = now + m_SpawnInterval;
    }
    return;
  }

  if (!m_Enemies.IsEmpty())
    return;

  if (!m_bWaitingForWave)
  {
    const plFpsWave* pClearedWave = GetWave(m_iWave);

    plFpsGameEvent e;
    e.m_Type = plFpsGameEvent::Type::WaveCleared;
    e.m_fValue = (float)m_iWave;
    if (pClearedWave != nullptr)
      e.m_sText = pClearedWave->m_sIntermissionEvent;
    GetModule()->RaiseEvent(e);

    if (pClearedWave != nullptr)
      TriggerIntermission(*pClearedWave);

    if (m_iWave >= (plInt32)m_Waves.GetCount())
    {
      EndMatch(plGameObjectHandle(), "All waves cleared", true);
      return;
    }

    m_bWaitingForWave = true;
    m_NextWaveStart = now + m_WaveDelay;
  }
  else if (now >= m_NextWaveStart)
  {
    StartWave(m_iWave + 1);
  }
}

bool plFpsWavesMode::GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const
{
  if (pAi == nullptr)
    return false;

  if (!IsBot(pAi) && GetRoot(pAi)->GetTeamID() != m_uiEnemyTeam)
    return false;

  return FindNearestEnemy(pAi, out_vGoal);
}

plString plFpsWavesMode::GetObjectiveText() const
{
  if (IsMatchOver() || GetPhase() == plFpsMatchPhase::Warmup)
    return SUPER::GetObjectiveText();

  plStringBuilder s;

  if (IsRunning() && m_bWaitingForWave)
  {
    const double fIn = plMath::Max(0.0, (m_NextWaveStart - GetTime()).GetSeconds());
    s.SetFormat("Wave {} in {}", m_iWave + 1, (plInt32)plMath::Ceil(fIn));
  }
  else if (m_iWave > 0)
  {
    s.SetFormat("Wave {} / {}  -  {} left", m_iWave, m_Waves.GetCount(), GetEnemiesLeft());
  }

  return s;
}

//////////////////////////////////////////////////////////////////////////
// plFpsDeathmatchMode

plFpsDeathmatchMode::plFpsDeathmatchMode() = default;
plFpsDeathmatchMode::~plFpsDeathmatchMode() = default;

bool plFpsDeathmatchMode::CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const
{
  PL_IGNORE_UNUSED(pVictim);
  PL_IGNORE_UNUSED(pInstigator);
  return true;
}

bool plFpsDeathmatchMode::IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const
{
  // everyone else is an enemy
  return GetRoot(pVictim) != GetRoot(pKiller);
}

void plFpsDeathmatchMode::CheckEnd()
{
  if (m_uiScoreLimit == 0)
    return;

  for (const plComponentHandle& h : GetModule()->GetPlayers())
  {
    plFpsActorComponent* pPlayer = nullptr;
    if (GetWorld()->TryGetComponent(h, pPlayer) && pPlayer->m_iKills >= (plInt32)m_uiScoreLimit)
    {
      plStringBuilder s;
      s.SetFormat("{} wins", pPlayer->GetOwner()->GetName());
      EndMatch(pPlayer->GetOwner()->GetHandle(), s);
      return;
    }
  }

  for (const Bot& bot : m_Bots)
  {
    if (bot.m_iKills >= (plInt32)m_uiScoreLimit)
    {
      EndMatch(plGameObjectHandle(), "A bot wins");
      return;
    }
  }
}

plString plFpsDeathmatchMode::GetObjectiveText() const
{
  plString s = SUPER::GetObjectiveText();

  if (s.IsEmpty() && m_uiScoreLimit > 0)
  {
    plStringBuilder sb;
    sb.SetFormat("First to {} kills", m_uiScoreLimit);
    s = sb;
  }

  return s;
}

//////////////////////////////////////////////////////////////////////////
// plFpsTeamDeathmatchMode

plFpsTeamDeathmatchMode::plFpsTeamDeathmatchMode() = default;
plFpsTeamDeathmatchMode::~plFpsTeamDeathmatchMode() = default;

bool plFpsTeamDeathmatchMode::CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const
{
  // team rules again, as in every match mode
  return plFpsMatchMode::CanDamage(pVictim, pInstigator);
}

bool plFpsTeamDeathmatchMode::IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const
{
  return plFpsMatchMode::IsEnemy(pVictim, pKiller);
}

void plFpsMatchMode::AutoBalanceTeams(plUInt16 uiTeams)
{
  if (uiTeams == 0)
    return;

  plHybridArray<plUInt32, 16> members;
  members.SetCount(uiTeams);

  plHybridArray<plFpsActorComponent*, 16> unassigned;

  for (const plComponentHandle& h : GetModule()->GetPlayers())
  {
    plFpsActorComponent* pPlayer = nullptr;
    if (!GetWorld()->TryGetComponent(h, pPlayer))
      continue;

    const plInt32 iPreferred = plFpsGameSession::Get().GetPlayer(pPlayer->m_uiPlayerIndex).m_iPreferredTeam;
    if (iPreferred >= 0 && iPreferred < (plInt32)uiTeams)
    {
      pPlayer->GetOwner()->SetTeamID((plUInt16)iPreferred);
      ++members[iPreferred];
    }
    else
    {
      unassigned.PushBack(pPlayer);
    }
  }

  for (plFpsActorComponent* pPlayer : unassigned)
  {
    plUInt32 uiSmallest = 0;
    for (plUInt32 t = 1; t < members.GetCount(); ++t)
    {
      if (members[t] < members[uiSmallest])
        uiSmallest = t;
    }

    pPlayer->GetOwner()->SetTeamID((plUInt16)uiSmallest);
    ++members[uiSmallest];
  }
}

void plFpsTeamDeathmatchMode::OnStart()
{
  // teams first, so the spawn points of each team are used
  if (m_bAutoBalance)
    AutoBalanceTeams(m_uiTeams);

  SUPER::OnStart();
}

void plFpsTeamDeathmatchMode::CheckEnd()
{
  if (m_uiScoreLimit == 0)
    return;

  plHashTable<plUInt32, plInt32> teamKills;

  for (const plComponentHandle& h : GetModule()->GetPlayers())
  {
    plFpsActorComponent* pPlayer = nullptr;
    if (GetWorld()->TryGetComponent(h, pPlayer))
      teamKills[pPlayer->GetOwner()->GetTeamID()] += pPlayer->m_iKills;
  }

  for (plUInt16 uiTeam = 0; uiTeam < m_uiTeams; ++uiTeam)
  {
    if (const plInt32 iBotKills = GetBotKills(uiTeam); iBotKills > 0)
      teamKills[uiTeam] += iBotKills;
  }

  for (auto it : teamKills)
  {
    if (it.Value() < (plInt32)m_uiScoreLimit)
      continue;

    // the players won when the winning team is the local player's (player 0)
    bool bPlayersWon = false;
    if (const plFpsActorComponent* pLocal = GetModule()->FindPlayer(0))
      bPlayersWon = pLocal->GetOwner()->GetTeamID() == it.Key();

    plStringBuilder s;
    s.SetFormat("Team {} wins", it.Key());
    EndMatch(plGameObjectHandle(), s, bPlayersWon);
    return;
  }
}

namespace
{
  void AutoBalancePlayerTeams(plWorld* pWorld, plFpsWorldModule* pModule, plUInt16 uiTeams)
  {
    if (uiTeams == 0)
      return;

    plHybridArray<plUInt32, 16> members;
    members.SetCount(uiTeams);

    plHybridArray<plFpsActorComponent*, 16> unassigned;
    for (const plComponentHandle& h : pModule->GetPlayers())
    {
      plFpsActorComponent* pPlayer = nullptr;
      if (!pWorld->TryGetComponent(h, pPlayer))
        continue;

      const plInt32 iPreferred = plFpsGameSession::Get().GetPlayer(pPlayer->m_uiPlayerIndex).m_iPreferredTeam;
      if (iPreferred >= 0 && iPreferred < (plInt32)uiTeams)
      {
        pPlayer->GetOwner()->SetTeamID((plUInt16)iPreferred);
        ++members[iPreferred];
      }
      else
      {
        unassigned.PushBack(pPlayer);
      }
    }

    for (plFpsActorComponent* pPlayer : unassigned)
    {
      plUInt32 uiSmallest = 0;
      for (plUInt32 t = 1; t < members.GetCount(); ++t)
      {
        if (members[t] < members[uiSmallest])
          uiSmallest = t;
      }

      pPlayer->GetOwner()->SetTeamID((plUInt16)uiSmallest);
      ++members[uiSmallest];
    }
  }
} // namespace

//////////////////////////////////////////////////////////////////////////
// plFpsDominationMode

plFpsDominationMode::plFpsDominationMode() = default;
plFpsDominationMode::~plFpsDominationMode() = default;

void plFpsDominationMode::OnEnter()
{
  m_TeamScores.Clear();
  SUPER::OnEnter();
}

void plFpsDominationMode::OnStart()
{
  if (m_bAutoBalance && m_uiTeams > 0)
    AutoBalancePlayerTeams(GetWorld(), GetModule(), m_uiTeams);

  SUPER::OnStart();
}

float plFpsDominationMode::GetTeamScore(plUInt16 uiTeam) const
{
  float fScore = 0.0f;
  m_TeamScores.TryGetValue(uiTeam, fScore);
  return fScore;
}

void plFpsDominationMode::UpdateMatch()
{
  plWorld* pWorld = GetWorld();
  plFpsWorldModule* pModule = GetModule();
  const float fDt = (float)pWorld->GetClock().GetTimeDiff().GetSeconds();
  if (fDt <= 0.0f)
    return;

  for (const plComponentHandle& hZone : GetGameModule()->GetCaptureZones())
  {
    const plFpsCaptureZoneComponent* pZone = nullptr;
    if (!pWorld->TryGetComponent(hZone, pZone) || !pZone->IsActiveZone() || pZone->IsContested())
      continue;

    const plUInt16 uiOwner = pZone->GetOwnerTeam();
    if (uiOwner == plFpsCaptureZoneComponent::NeutralTeam)
      continue;

    float& fScore = m_TeamScores[uiOwner];
    fScore += pZone->m_fPointsPerSecond * m_fPointsPerZonePerSecond * fDt;

    if (m_fScoreLimit > 0.0f && fScore >= m_fScoreLimit)
    {
      bool bPlayersWon = false;
      if (const plFpsActorComponent* pLocal = pModule->FindPlayer(0))
        bPlayersWon = pLocal->GetOwner()->GetTeamID() == uiOwner;

      plStringBuilder s;
      s.SetFormat("Team {} dominates", uiOwner);
      EndMatch(plGameObjectHandle(), s, bPlayersWon);
      return;
    }
  }
}

bool plFpsDominationMode::GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const
{
  if (!IsBot(pAi))
    return false;

  plWorld* pWorld = GetWorld();
  const plUInt16 uiTeam = GetRoot(pAi)->GetTeamID();
  const plVec3 vFrom = pAi->GetGlobalPosition();
  float fBest = plMath::MaxValue<float>();
  bool bFound = false;

  for (const plComponentHandle& hZone : GetGameModule()->GetCaptureZones())
  {
    const plFpsCaptureZoneComponent* pZone = nullptr;
    if (!pWorld->TryGetComponent(hZone, pZone) || !pZone->IsActiveZone())
      continue;

    // a zone the team holds needs no visit unless someone contests it
    if (pZone->GetOwnerTeam() == uiTeam && !pZone->IsContested())
      continue;

    const plVec3 vZone = pZone->GetOwner()->GetGlobalPosition();
    const float fDist = (vZone - vFrom).GetLengthSquared();
    if (fDist < fBest)
    {
      fBest = fDist;
      out_vGoal = vZone;
      bFound = true;
    }
  }

  return bFound || FindNearestEnemy(pAi, out_vGoal);
}

plString plFpsDominationMode::GetObjectiveText() const
{
  plString s = SUPER::GetObjectiveText();
  if (!s.IsEmpty())
    return s;

  plStringBuilder sb;
  sb.SetFormat("Domination  -  T0: {}  /  T1: {}  (Goal {})",
    (plInt32)plMath::Floor(GetTeamScore(0)),
    (plInt32)plMath::Floor(GetTeamScore(1)),
    (plInt32)plMath::Round(m_fScoreLimit));
  return sb;
}

//////////////////////////////////////////////////////////////////////////
// plFpsKothMode

plFpsKothMode::plFpsKothMode() = default;
plFpsKothMode::~plFpsKothMode() = default;

void plFpsKothMode::OnEnter()
{
  m_TeamScores.Clear();
  m_uiActiveHill = 0;
  m_bHillInitialized = false;
  SUPER::OnEnter();
}

void plFpsKothMode::OnStart()
{
  if (m_bAutoBalance && m_uiTeams > 0)
    AutoBalancePlayerTeams(GetWorld(), GetModule(), m_uiTeams);

  SUPER::OnStart();
}

float plFpsKothMode::GetTeamScore(plUInt16 uiTeam) const
{
  float fScore = 0.0f;
  m_TeamScores.TryGetValue(uiTeam, fScore);
  return fScore;
}

void plFpsKothMode::ActivateHill(plUInt32 uiIndex)
{
  plWorld* pWorld = GetWorld();
  plFpsWorldModule* pModule = GetModule();
  const auto& zones = GetGameModule()->GetCaptureZones();
  if (zones.IsEmpty())
    return;

  m_uiActiveHill = uiIndex % zones.GetCount();
  m_HillActivatedAt = GetTime();
  m_bHillInitialized = true;

  for (plUInt32 i = 0; i < zones.GetCount(); ++i)
  {
    plFpsCaptureZoneComponent* pZone = nullptr;
    if (!pWorld->TryGetComponent(zones[i], pZone))
      continue;

    const bool bShouldBeActive = (i == m_uiActiveHill);
    pZone->SetActiveZone(bShouldBeActive);
    if (bShouldBeActive)
      pZone->ResetZone();
  }
}

void plFpsKothMode::UpdateMatch()
{
  plWorld* pWorld = GetWorld();
  plFpsWorldModule* pModule = GetModule();
  const auto& zones = GetGameModule()->GetCaptureZones();
  if (zones.IsEmpty())
    return;

  if (!m_bHillInitialized)
    ActivateHill(0);

  const plTime now = GetTime();
  if (zones.GetCount() > 1 && m_HillDuration.IsPositive() && now - m_HillActivatedAt >= m_HillDuration)
  {
    plUInt32 uiNext = (m_uiActiveHill + 1) % zones.GetCount();
    if (m_bRandomOrder)
    {
      uiNext = m_Random.UIntInRange(zones.GetCount());
      if (uiNext == m_uiActiveHill)
        uiNext = (uiNext + 1) % zones.GetCount();
    }
    ActivateHill(uiNext);
  }

  const float fDt = (float)pWorld->GetClock().GetTimeDiff().GetSeconds();
  if (fDt <= 0.0f || m_uiActiveHill >= zones.GetCount())
    return;

  const plFpsCaptureZoneComponent* pActive = nullptr;
  if (!pWorld->TryGetComponent(zones[m_uiActiveHill], pActive) || !pActive->IsActiveZone() || pActive->IsContested())
    return;

  const plUInt16 uiOwner = pActive->GetOwnerTeam();
  if (uiOwner == plFpsCaptureZoneComponent::NeutralTeam)
    return;

  float& fScore = m_TeamScores[uiOwner];
  fScore += pActive->m_fPointsPerSecond * fDt;

  if (m_fScoreLimit > 0.0f && fScore >= m_fScoreLimit)
  {
    bool bPlayersWon = false;
    if (const plFpsActorComponent* pLocal = pModule->FindPlayer(0))
      bPlayersWon = pLocal->GetOwner()->GetTeamID() == uiOwner;

    plStringBuilder s;
    s.SetFormat("Team {} holds the hill", uiOwner);
    EndMatch(plGameObjectHandle(), s, bPlayersWon);
  }
}

bool plFpsKothMode::GetAiGoal(const plGameObject* pAi, plVec3& out_vGoal) const
{
  if (!IsBot(pAi))
    return false;

  const auto& zones = GetGameModule()->GetCaptureZones();
  const plFpsCaptureZoneComponent* pHill = nullptr;
  if (m_uiActiveHill < zones.GetCount() && GetWorld()->TryGetComponent(zones[m_uiActiveHill], pHill) && pHill->IsActiveZone())
  {
    out_vGoal = pHill->GetOwner()->GetGlobalPosition();
    return true;
  }

  return FindNearestEnemy(pAi, out_vGoal);
}

plString plFpsKothMode::GetObjectiveText() const
{
  plString s = SUPER::GetObjectiveText();
  if (!s.IsEmpty())
    return s;

  plStringBuilder sb;
  sb.SetFormat("King of the Hill  -  T0: {}  /  T1: {}  (Goal {})",
    (plInt32)plMath::Floor(GetTeamScore(0)),
    (plInt32)plMath::Floor(GetTeamScore(1)),
    (plInt32)plMath::Round(m_fScoreLimit));
  return sb;
}

//////////////////////////////////////////////////////////////////////////
// plFpsEliminationMode

plFpsEliminationMode::plFpsEliminationMode()
{
  // Elimination rounds have no mid-round respawns; plFpsEliminationMode manages round resets itself.
  m_uiLives = 0;
}

plFpsEliminationMode::~plFpsEliminationMode() = default;

void plFpsEliminationMode::OnEnter()
{
  m_TeamRoundWins.Clear();
  m_uiCurrentRound = 0;
  m_bBetweenRounds = false;
  SUPER::OnEnter();
}

void plFpsEliminationMode::OnStart()
{
  if (m_bAutoBalance && m_uiTeams > 0)
    AutoBalancePlayerTeams(GetWorld(), GetModule(), m_uiTeams);

  SUPER::OnStart();
}

void plFpsEliminationMode::OnMatchStarted()
{
  StartNextRound();
}

plUInt32 plFpsEliminationMode::GetTeamRoundWins(plUInt16 uiTeam) const
{
  plUInt32 uiWins = 0;
  m_TeamRoundWins.TryGetValue(uiTeam, uiWins);
  return uiWins;
}

void plFpsEliminationMode::StartNextRound()
{
  m_bBetweenRounds = false;
  ++m_uiCurrentRound;
  m_RoundStart = GetTime();

  plWorld* pWorld = GetWorld();
  plFpsWorldModule* pModule = GetModule();

  // Respawn every player fresh for the new round.
  for (const plComponentHandle& h : pModule->GetPlayers())
  {
    plFpsActorComponent* pPlayer = nullptr;
    if (pWorld->TryGetComponent(h, pPlayer))
      RespawnPlayer(pPlayer);
  }

  // the first round's bots spawn with the match (OnStart); later rounds bring every bot back
  if (m_uiCurrentRound > 1)
    RespawnAllBots();

  // Reset carry objectives and capture zones between rounds.
  for (const plComponentHandle& h : GetGameModule()->GetCaptureZones())
  {
    plFpsCaptureZoneComponent* pZone = nullptr;
    if (pWorld->TryGetComponent(h, pZone))
      pZone->ResetZone();
  }
  for (const plComponentHandle& h : GetGameModule()->GetCarryObjectives())
  {
    plFpsCarryObjectiveComponent* pObj = nullptr;
    if (pWorld->TryGetComponent(h, pObj))
      pObj->ReturnHome();
  }
}

void plFpsEliminationMode::AwardRoundToTeam(plUInt16 uiTeam, plStringView sReason)
{
  if (IsMatchOver() || m_bBetweenRounds)
    return;

  plUInt32& uiWins = m_TeamRoundWins[uiTeam];
  ++uiWins;

  if (m_uiRoundsToWin > 0 && uiWins >= m_uiRoundsToWin)
  {
    bool bPlayersWon = false;
    if (const plFpsActorComponent* pLocal = GetModule()->FindPlayer(0))
      bPlayersWon = pLocal->GetOwner()->GetTeamID() == uiTeam;

    plStringBuilder s;
    s.SetFormat("Team {} wins ({})", uiTeam, sReason);
    EndMatch(plGameObjectHandle(), s, bPlayersWon);
    return;
  }

  m_bBetweenRounds = true;
  m_NextRoundAt = GetTime() + m_RoundEndDelay;
}

void plFpsEliminationMode::OnGameEvent(const plFpsGameEvent& e)
{
  if (e.m_Type == plFpsGameEvent::Type::Died)
  {
    // Suppress base class mid-round respawn while still tracking kill score and round elimination.
    plWorld* pWorld = GetWorld();
    plFpsWorldModule* pModule = GetModule();

    plGameObject* pVictim = nullptr;
    pWorld->TryGetObject(e.m_hObject, pVictim);
    plGameObject* pKiller = nullptr;
    pWorld->TryGetObject(e.m_hInstigator, pKiller);

    plFpsActorComponent* pVictimPlayer = pVictim ? plFpsActorComponent::FindPlayerActor(pVictim) : nullptr;
    plFpsActorComponent* pKillerPlayer = pKiller ? plFpsActorComponent::FindPlayerActor(pKiller) : nullptr;

    if (GetPhase() == plFpsMatchPhase::InProgress && pKillerPlayer != nullptr && pKillerPlayer != pVictimPlayer && (pVictim == nullptr || IsEnemy(pVictim, pKiller)))
    {
      ++pKillerPlayer->m_iKills;
      pKillerPlayer->m_iScore += m_iKillScore + (e.m_Zone == plFpsHitZone::Head ? m_iHeadshotBonus : 0);

      plFpsGameEvent score;
      score.m_Type = plFpsGameEvent::Type::ScoreChanged;
      score.m_hObject = pKillerPlayer->GetOwner()->GetHandle();
      score.m_fValue = (float)pKillerPlayer->m_iScore;
      pModule->RaiseEvent(score);
    }

    if (GetPhase() == plFpsMatchPhase::InProgress)
      CheckEnd();
    return;
  }

  SUPER::OnGameEvent(e);
}

void plFpsEliminationMode::CheckEnd()
{
  if (m_bBetweenRounds || IsMatchOver())
    return;

  plWorld* pWorld = GetWorld();
  plFpsWorldModule* pModule = GetModule();

  plHashTable<plUInt32, plUInt32> alivePerTeam;
  plHashTable<plUInt32, plUInt32> totalPerTeam;

  for (const plComponentHandle& h : pModule->GetPlayers())
  {
    plFpsActorComponent* pPlayer = nullptr;
    if (!pWorld->TryGetComponent(h, pPlayer))
      continue;

    const plUInt32 uiTeam = pPlayer->GetOwner()->GetTeamID();
    ++totalPerTeam[uiTeam];
    if (pPlayer->GetHealth() == nullptr || !pPlayer->GetHealth()->IsDead())
      ++alivePerTeam[uiTeam];
  }

  for (plUInt16 uiTeam = 0; uiTeam < m_uiTeams; ++uiTeam)
  {
    if (const plUInt32 uiBots = GetBotCount(uiTeam); uiBots > 0)
    {
      totalPerTeam[uiTeam] += uiBots;
      alivePerTeam[uiTeam] += GetLivingBotCount(uiTeam);
    }
  }

  // Need at least 2 participating teams to resolve an elimination round.
  if (totalPerTeam.GetCount() < 2)
    return;

  plUInt32 uiTeamsAlive = 0;
  plUInt16 uiSurvivingTeam = 0;
  for (auto it : totalPerTeam)
  {
    plUInt32 uiAlive = 0;
    alivePerTeam.TryGetValue(it.Key(), uiAlive);
    if (uiAlive > 0)
    {
      ++uiTeamsAlive;
      uiSurvivingTeam = (plUInt16)it.Key();
    }
  }

  if (uiTeamsAlive == 1)
  {
    AwardRoundToTeam(uiSurvivingTeam, "Elimination");
  }
  else if (uiTeamsAlive == 0)
  {
    // Mutual wipe: start next round without awarding points.
    m_bBetweenRounds = true;
    m_NextRoundAt = GetTime() + m_RoundEndDelay;
  }
}

void plFpsEliminationMode::UpdateMatch()
{
  const plTime now = GetTime();

  if (m_uiCurrentRound == 0)
  {
    StartNextRound();
    return;
  }

  if (m_bBetweenRounds)
  {
    if (now >= m_NextRoundAt)
      StartNextRound();
    return;
  }

  if (m_RoundTimeLimit.IsPositive() && now - m_RoundStart >= m_RoundTimeLimit)
  {
    // Time expired: award round to defending team 0 (or restart if tied).
    AwardRoundToTeam(0, "Time expired");
  }
}

plString plFpsEliminationMode::GetObjectiveText() const
{
  plString s = SUPER::GetObjectiveText();
  if (!s.IsEmpty())
    return s;

  plStringBuilder sb;
  sb.SetFormat("Round {}  -  T0: {}  /  T1: {}  (First to {})",
    m_uiCurrentRound,
    GetTeamRoundWins(0),
    GetTeamRoundWins(1),
    m_uiRoundsToWin);
  return sb;
}

//////////////////////////////////////////////////////////////////////////
// plFpsScriptedRulesMode

plFpsScriptedRulesMode::plFpsScriptedRulesMode() = default;
plFpsScriptedRulesMode::~plFpsScriptedRulesMode() = default;

bool plFpsScriptedRulesMode::CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const
{
  // every player for themselves: everyone may hurt everyone
  if (!UsesTeams())
    return true;

  return SUPER::CanDamage(pVictim, pInstigator);
}

bool plFpsScriptedRulesMode::IsEnemy(const plGameObject* pVictim, const plGameObject* pKiller) const
{
  if (!UsesTeams())
    return GetRoot(pVictim) != GetRoot(pKiller);

  return SUPER::IsEnemy(pVictim, pKiller);
}

void plFpsScriptedRulesMode::OnStart()
{
  // teams first, so the spawn points of each team are used
  if (UsesTeams() && m_bAutoBalance)
    AutoBalanceTeams(m_uiTeams);

  m_RulesObjects.Clear();

  if (!m_sRulesPrefab.IsEmpty())
  {
    plTransform t = plTransform::MakeIdentity();
    if (const plFpsLevelComponent* pLevel = plFpsLevelComponent::FindInWorld(GetWorld()))
      t = pLevel->GetOwner()->GetGlobalTransform();

    SpawnPrefab(m_sRulesPrefab, t, &m_RulesObjects);
  }

  SUPER::OnStart();
}

void plFpsScriptedRulesMode::OnLeave()
{
  // a mode switched in this level takes its own rules
  for (const plGameObjectHandle& hObject : m_RulesObjects)
    GetWorld()->DeleteObjectDelayed(hObject);

  m_RulesObjects.Clear();

  SUPER::OnLeave();
}

//////////////////////////////////////////////////////////////////////////
// plFpsMenuGameMode

plFpsMenuGameMode::plFpsMenuGameMode()
{
  m_bSpawnPlayers = false;
}

plFpsMenuGameMode::~plFpsMenuGameMode() = default;
