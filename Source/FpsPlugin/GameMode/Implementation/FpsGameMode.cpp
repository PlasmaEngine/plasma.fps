#include <FpsPlugin/FpsPCH.h>

#include <Core/ResourceManager/ResourceManager.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/GameMode/FpsGameMode.h>
#include <FpsPlugin/GameMode/FpsGameSession.h>
#include <FpsPlugin/GameMode/FpsLevelComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>

static plCVarInt cvar_FpsDebugEndMatch("Fps.Debug.EndMatch", 0, plCVarFlags::None, "Scripted tests: ends the running match. 1 = the players win, 2 = they lose. Set back to 0 when it is used.");

// clang-format off
PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsSpawnUse, 1)
  PL_ENUM_CONSTANTS(plFpsSpawnUse::Players, plFpsSpawnUse::Enemies, plFpsSpawnUse::Both)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsMatchPhase, 1)
  PL_ENUM_CONSTANTS(plFpsMatchPhase::None, plFpsMatchPhase::Warmup, plFpsMatchPhase::InProgress, plFpsMatchPhase::PostMatch)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsWave, plNoBase, 1, plRTTIDefaultAllocator<plFpsWave>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("EnemyPrefab", m_sEnemyPrefab)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("Count", m_uiCount)->AddAttributes(new plDefaultValueAttribute(5), new plClampValueAttribute(1, 1000)),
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
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsMatchMode, 1, plRTTINoAllocator)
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
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsSinglePlayerMode, 1, plRTTIDefaultAllocator<plFpsSinglePlayerMode>)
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
  return plFpsUtils::FindComponentInParents<plFpsPlayerComponent>(pObject) != nullptr ? m_ActiveDifficulty.m_fPlayerDamageScale : m_ActiveDifficulty.m_fEnemyDamageScale;
}

void plFpsGameMode::ApplyDifficultyToAi(plFpsAiShooterComponent* pAi) const
{
  if (pAi != nullptr)
    pAi->ApplyDifficulty(m_ActiveDifficulty);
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
  pModule->m_CanDamage = plMakeDelegate(&plFpsGameMode::CanDamage, this);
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

  for (const plComponentHandle& h : GetModule()->GetPlayers())
  {
    plFpsPlayerComponent* pPlayer = nullptr;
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
    plFpsPlayerComponent* pPlayer = nullptr;
    if (m_pWorld->TryGetComponent(h, pPlayer))
      RespawnPlayer(pPlayer);
  }
}

plFpsWorldModule* plFpsGameMode::GetModule() const
{
  return m_pWorld->GetOrCreateModule<plFpsWorldModule>();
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

void plFpsGameMode::RespawnPlayer(plFpsPlayerComponent* pPlayer)
{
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

  if (plFpsInventoryComponent* pInventory = pPlayer->GetInventory())
    pInventory->ResetToStart();
}

//////////////////////////////////////////////////////////////////////////
// plFpsMatchMode

plFpsMatchMode::plFpsMatchMode() = default;
plFpsMatchMode::~plFpsMatchMode() = default;

void plFpsMatchMode::OnEnter()
{
  m_PendingRespawns.Clear();
  m_LivesUsed.Clear();
  m_bPlayersWon = false;
  m_sResult.Clear();
  m_Phase = plFpsMatchPhase::None;

  SetPhase(m_Warmup.IsPositive() ? plFpsMatchPhase::Warmup : plFpsMatchPhase::InProgress);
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
    // scores from the warmup do not count
    for (const plComponentHandle& h : GetModule()->GetPlayers())
    {
      plFpsPlayerComponent* pPlayer = nullptr;
      if (GetWorld()->TryGetComponent(h, pPlayer))
      {
        pPlayer->m_iKills = 0;
        pPlayer->m_iScore = 0;
        pPlayer->m_iDeaths = 0;
      }
    }

    OnMatchStarted();
  }
}

bool plFpsMatchMode::CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const
{
  if (m_bFriendlyFire || pVictim == pInstigator)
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
    const plFpsPlayerComponent* pPlayer = nullptr;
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
}

bool plFpsMatchMode::IsWaitingToRespawn(const plFpsPlayerComponent* pPlayer) const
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

  plFpsPlayerComponent* pVictimPlayer = pVictim ? plFpsUtils::FindComponentInParents<plFpsPlayerComponent>(pVictim) : nullptr;
  plFpsPlayerComponent* pKillerPlayer = pKiller ? plFpsUtils::FindComponentInParents<plFpsPlayerComponent>(pKiller) : nullptr;

  // kill credit while the match runs: not for killing yourself or a team mate, friendly fire or not
  if (m_Phase == plFpsMatchPhase::InProgress && pKillerPlayer != nullptr && pKillerPlayer != pVictimPlayer && (pVictim == nullptr || IsEnemy(pVictim, pKiller)))
  {
    ++pKillerPlayer->m_iKills;
    pKillerPlayer->m_iScore += m_iKillScore + (e.m_Zone == plFpsHitZone::Head ? m_iHeadshotBonus : 0);

    plFpsGameEvent score;
    score.m_Type = plFpsGameEvent::Type::ScoreChanged;
    score.m_hObject = pKillerPlayer->GetOwner()->GetHandle();
    score.m_fValue = (float)pKillerPlayer->m_iScore;
    pModule->RaiseEvent(score);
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
        plFpsPlayerComponent* pPlayer = nullptr;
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

    plFpsPlayerComponent* pPlayer = nullptr;
    if (pWorld->TryGetComponent(hPlayer, pPlayer))
      RespawnPlayer(pPlayer);
  }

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
    if (!w.m_sEnemyPrefab.IsEmpty())
      plResourceManager::PreloadResource(plResourceManager::LoadResource<plPrefabResource>(w.m_sEnemyPrefab));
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

void plFpsWavesMode::StartWave(plInt32 iWave)
{
  m_iWave = iWave;
  m_bWaitingForWave = false;

  const plFpsWave& wave = *GetWave(iWave);
  // the difficulty sizes the wave; a wave with enemies keeps at least one
  m_uiToSpawn = wave.m_uiCount == 0 ? 0u : plMath::Max(1u, (plUInt32)plMath::Round(wave.m_uiCount * m_ActiveDifficulty.m_fWaveSizeScale));
  m_hWavePrefab = wave.m_sEnemyPrefab.IsEmpty() ? plPrefabResourceHandle() : plResourceManager::LoadResource<plPrefabResource>(wave.m_sEnemyPrefab);
  m_NextSpawn = GetTime();

  plFpsGameEvent e;
  e.m_Type = plFpsGameEvent::Type::WaveStarted;
  e.m_fValue = (float)iWave;
  GetModule()->RaiseEvent(e);
}

void plFpsWavesMode::SpawnEnemy()
{
  if (!m_hWavePrefab.IsValid())
  {
    m_uiToSpawn = 0;
    return;
  }

  const plFpsSpawnPointComponent* pPoint = PickSpawnPoint(plFpsSpawnUse::Enemies, 0, false);
  if (pPoint == nullptr)
  {
    plLog::Warning("FPS waves: wave {} has enemies but the level has no spawn point for enemies.", m_iWave);
    m_uiToSpawn = 0;
    return;
  }

  plDynamicArray<plGameObject*> roots;
  plPrefabInstantiationOptions options;
  options.m_pCreatedRootObjectsOut = &roots;
  options.m_pOverrideTeamID = &m_uiEnemyTeam;

  plPrefabResource::InstantiatePrefab(m_hWavePrefab, true, *GetWorld(), pPoint->GetOwner()->GetGlobalTransform(), options);

  for (plGameObject* pRoot : roots)
  {
    // the enemy plays at the difficulty (its AI applies it again when it starts; once is all it takes)
    ApplyDifficultyToAi(plFpsUtils::FindComponentInChildren<plFpsAiShooterComponent>(pRoot));

    Enemy& enemy = m_Enemies.ExpandAndGetRef();
    enemy.m_hObject = pRoot->GetHandle();

    if (const plFpsHealthComponent* pHealth = plFpsUtils::FindComponentInChildren<plFpsHealthComponent>(pRoot))
      enemy.m_hHealth = pHealth->GetHandle();
  }

  --m_uiToSpawn;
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
      SpawnEnemy();
      m_NextSpawn = now + m_SpawnInterval;
    }
    return;
  }

  if (!m_Enemies.IsEmpty())
    return;

  if (!m_bWaitingForWave)
  {
    plFpsGameEvent e;
    e.m_Type = plFpsGameEvent::Type::WaveCleared;
    e.m_fValue = (float)m_iWave;
    GetModule()->RaiseEvent(e);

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
    plFpsPlayerComponent* pPlayer = nullptr;
    if (GetWorld()->TryGetComponent(h, pPlayer) && pPlayer->m_iKills >= (plInt32)m_uiScoreLimit)
    {
      plStringBuilder s;
      s.SetFormat("{} wins", pPlayer->GetOwner()->GetName());
      EndMatch(pPlayer->GetOwner()->GetHandle(), s);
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

void plFpsTeamDeathmatchMode::OnStart()
{
  // teams first, so the spawn points of each team are used
  if (m_bAutoBalance && m_uiTeams > 0)
  {
    plHybridArray<plUInt32, 16> members;
    members.SetCount(m_uiTeams);

    plHybridArray<plFpsPlayerComponent*, 16> unassigned;

    for (const plComponentHandle& h : GetModule()->GetPlayers())
    {
      plFpsPlayerComponent* pPlayer = nullptr;
      if (!GetWorld()->TryGetComponent(h, pPlayer))
        continue;

      const plInt32 iPreferred = plFpsGameSession::Get().GetPlayer(pPlayer->m_uiPlayerIndex).m_iPreferredTeam;
      if (iPreferred >= 0 && iPreferred < (plInt32)m_uiTeams)
      {
        pPlayer->GetOwner()->SetTeamID((plUInt16)iPreferred);
        ++members[iPreferred];
      }
      else
      {
        unassigned.PushBack(pPlayer);
      }
    }

    for (plFpsPlayerComponent* pPlayer : unassigned)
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

  SUPER::OnStart();
}

void plFpsTeamDeathmatchMode::CheckEnd()
{
  if (m_uiScoreLimit == 0)
    return;

  plHashTable<plUInt32, plInt32> teamKills;

  for (const plComponentHandle& h : GetModule()->GetPlayers())
  {
    plFpsPlayerComponent* pPlayer = nullptr;
    if (GetWorld()->TryGetComponent(h, pPlayer))
      teamKills[pPlayer->GetOwner()->GetTeamID()] += pPlayer->m_iKills;
  }

  for (auto it : teamKills)
  {
    if (it.Value() < (plInt32)m_uiScoreLimit)
      continue;

    // the players won when the winning team is the local player's (player 0)
    bool bPlayersWon = false;
    if (const plFpsPlayerComponent* pLocal = GetModule()->FindPlayer(0))
      bPlayersWon = pLocal->GetOwner()->GetTeamID() == it.Key();

    plStringBuilder s;
    s.SetFormat("Team {} wins", it.Key());
    EndMatch(plGameObjectHandle(), s, bPlayersWon);
    return;
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsMenuGameMode

plFpsMenuGameMode::plFpsMenuGameMode()
{
  m_bSpawnPlayers = false;
}

plFpsMenuGameMode::~plFpsMenuGameMode() = default;
