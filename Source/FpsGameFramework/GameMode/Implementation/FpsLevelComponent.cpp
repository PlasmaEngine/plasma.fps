#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/GameMode/FpsLevelComponent.h>
#include <Core/ResourceManager/ResourceManager.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsSpawnPointComponent, 2, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ENUM_MEMBER_PROPERTY("Use", plFpsSpawnUse, m_Use),
    PL_MEMBER_PROPERTY("Team", m_uiTeam),
    PL_ARRAY_MEMBER_PROPERTY("Modes", m_Modes)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsGameMode", plDependencyFlags::Package)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plDirectionVisualizerAttribute(plBasisAxis::PositiveX, 1.0f, plColorScheme::LightUI(plColorScheme::Lime)),
    new plCapsuleVisualizerAttribute(nullptr, nullptr, plColorScheme::LightUI(plColorScheme::Lime), nullptr, plVisualizerAnchor::NegZ),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsLevelComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("GameModeOverride", m_sGameModeOverride)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsGameMode", plDependencyFlags::Package)),
    PL_ARRAY_MEMBER_PROPERTY("SupportedModes", m_SupportedModes)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsGameMode", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("LevelName", m_sLevelName),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(Travel, In, "Scene", In, "GameMode"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetMode, In, "GameMode"),
    PL_SCRIPT_FUNCTION_PROPERTY(ReturnToMenu),
    PL_SCRIPT_FUNCTION_PROPERTY(Restart),
    PL_SCRIPT_FUNCTION_PROPERTY(GetModeName),
    PL_SCRIPT_FUNCTION_PROPERTY(GetObjectiveText),
    PL_SCRIPT_FUNCTION_PROPERTY(IsMatchOver),
    PL_SCRIPT_FUNCTION_PROPERTY(HavePlayersWon),
    PL_SCRIPT_FUNCTION_PROPERTY(GetPhase),
    PL_SCRIPT_FUNCTION_PROPERTY(EndMatch, In, "PlayersWon", In, "Reason"),
    PL_SCRIPT_FUNCTION_PROPERTY(AddScore, In, "Object", In, "Points"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetTimeLeft),
    PL_SCRIPT_FUNCTION_PROPERTY(SetTimeLimit, In, "Seconds"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetObjectiveText, In, "Text"),
    PL_SCRIPT_FUNCTION_PROPERTY(RespawnPlayer, In, "Player"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetDifficulty, In, "Name"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetDifficulty),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsWaveSpawnerComponent, 3, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Waves", m_Waves),
    PL_MEMBER_PROPERTY("SpawnInterval", m_SpawnInterval)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.75)), new plGroupAttribute("Script Waves")),
    PL_MEMBER_PROPERTY("MaxAlive", m_uiMaxAlive)->AddAttributes(new plDefaultValueAttribute(8), new plClampValueAttribute(1, 200), new plGroupAttribute("Script Waves")),
    PL_MEMBER_PROPERTY("EnemyTeam", m_uiEnemyTeam)->AddAttributes(new plDefaultValueAttribute(1), new plGroupAttribute("Script Waves")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(StartWave, In, "Wave"),
    PL_SCRIPT_FUNCTION_PROPERTY(SpawnEnemy, In, "Prefab"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetEnemiesAlive),
    PL_SCRIPT_FUNCTION_PROPERTY(GetEnemiesToSpawn),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

//////////////////////////////////////////////////////////////////////////
// plFpsSpawnPointComponent

plFpsSpawnPointComponent::plFpsSpawnPointComponent() = default;
plFpsSpawnPointComponent::~plFpsSpawnPointComponent() = default;

void plFpsSpawnPointComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  inout_stream.GetStream() << m_Use << m_uiTeam;
  inout_stream.GetStream().WriteArray(m_Modes).AssertSuccess();
}

void plFpsSpawnPointComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  inout_stream.GetStream() >> m_Use >> m_uiTeam;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    inout_stream.GetStream().ReadArray(m_Modes).AssertSuccess();
}

bool plFpsSpawnPointComponent::IsUsedBy(plStringView sModeAsset) const
{
  if (m_Modes.IsEmpty() || sModeAsset.IsEmpty())
    return true;

  for (const plString& s : m_Modes)
  {
    if (s == sModeAsset)
      return true;
  }

  return false;
}

//////////////////////////////////////////////////////////////////////////
// plFpsLevelComponent

plFpsLevelComponent::plFpsLevelComponent() = default;
plFpsLevelComponent::~plFpsLevelComponent() = default;

void plFpsLevelComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_sGameModeOverride;
  s.WriteArray(m_SupportedModes).AssertSuccess();
  s << m_sLevelName;
}

void plFpsLevelComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_sGameModeOverride;
  s.ReadArray(m_SupportedModes).AssertSuccess();
  s >> m_sLevelName;
}

void plFpsLevelComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  m_bJoined = true;
  plFpsGameSession::Get().JoinLevel(GetWorld(), GetOwner()->GetHandle(), {}, m_sGameModeOverride, m_SupportedModes);
}

void plFpsLevelComponent::OnDeactivated()
{
  if (m_bJoined)
  {
    m_bJoined = false;
    plFpsGameSession::Get().LeaveLevel(GetWorld());
  }

  SUPER::OnDeactivated();
}

plFpsLevelComponent* plFpsLevelComponent::FindInWorld(plWorld* pWorld)
{
  if (auto* pManager = pWorld->GetComponentManager<plFpsLevelComponentManager>())
  {
    for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
    {
      if (it->IsActiveAndInitialized())
        return it;
    }
  }

  return nullptr;
}

bool plFpsLevelComponent::Travel(plStringView sScene, plStringView sGameMode)
{
  return plFpsGameSession::Get().Travel(sScene, sGameMode).Succeeded();
}

bool plFpsLevelComponent::SetMode(plStringView sGameMode)
{
  if (plFpsGameSession::Get().GetMode(GetWorld()) == nullptr && !m_bJoined)
    return false;

  return plFpsGameSession::Get().SetMode(sGameMode).Succeeded();
}

bool plFpsLevelComponent::ReturnToMenu()
{
  return plFpsGameSession::Get().ReturnToMenu().Succeeded();
}

bool plFpsLevelComponent::Restart()
{
  return plFpsGameSession::Get().Restart().Succeeded();
}

plString plFpsLevelComponent::GetModeName() const
{
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  return pMode ? pMode->m_sDisplayName : plString();
}

plString plFpsLevelComponent::GetObjectiveText() const
{
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  return pMode ? pMode->GetDisplayedObjectiveText() : plString();
}

bool plFpsLevelComponent::IsMatchOver() const
{
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  return pMode != nullptr && pMode->IsMatchOver();
}

bool plFpsLevelComponent::HavePlayersWon() const
{
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  return pMode != nullptr && pMode->HavePlayersWon();
}

plInt32 plFpsLevelComponent::GetPhase() const
{
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  return pMode ? (plInt32)pMode->GetPhase() : 0;
}

void plFpsLevelComponent::SetDifficulty(plStringView sName)
{
  plFpsGameSession::Get().SetDifficulty(sName);
}

plString plFpsLevelComponent::GetDifficulty() const
{
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  return pMode ? pMode->GetDifficulty().m_sName : plString();
}

bool plFpsLevelComponent::EndMatch(bool bPlayersWon, plStringView sReason)
{
  plFpsMatchMode* pMatch = plDynamicCast<plFpsMatchMode*>(plFpsGameSession::Get().GetMode(GetWorld()));
  if (pMatch == nullptr || pMatch->IsMatchOver())
    return false;

  pMatch->EndMatch(plGameObjectHandle(), sReason, bPlayersWon);
  return true;
}

void plFpsLevelComponent::AddScore(plGameObjectHandle hObject, plInt32 iPoints)
{
  plFpsMatchMode* pMatch = plDynamicCast<plFpsMatchMode*>(plFpsGameSession::Get().GetMode(GetWorld()));
  plGameObject* pObject = nullptr;
  if (pMatch != nullptr && GetWorld()->TryGetObject(hObject, pObject))
    pMatch->AddScore(pObject, iPoints);
}

double plFpsLevelComponent::GetTimeLeft() const
{
  const plFpsMatchMode* pMatch = plDynamicCast<const plFpsMatchMode*>(plFpsGameSession::Get().GetMode(GetWorld()));
  return pMatch ? pMatch->GetTimeLeft().GetSeconds() : -1.0;
}

void plFpsLevelComponent::SetTimeLimit(double fSeconds)
{
  if (plFpsMatchMode* pMatch = plDynamicCast<plFpsMatchMode*>(plFpsGameSession::Get().GetMode(GetWorld())))
    pMatch->SetTimeLimit(plTime::MakeFromSeconds(plMath::Max(0.0, fSeconds)));
}

void plFpsLevelComponent::SetObjectiveText(plStringView sText)
{
  if (plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld()))
    pMode->SetObjectiveTextOverride(sText);
}

bool plFpsLevelComponent::RespawnPlayer(plGameObjectHandle hPlayer)
{
  plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  plGameObject* pObject = nullptr;
  if (pMode == nullptr || !GetWorld()->TryGetObject(hPlayer, pObject))
    return false;

  plFpsActorComponent* pPlayer = plFpsActorComponent::FindPlayerActor(pObject);
  if (pPlayer == nullptr)
    return false;

  pMode->RespawnPlayer(pPlayer);
  return true;
}

//////////////////////////////////////////////////////////////////////////
// plFpsWaveSpawnerComponent

plFpsWaveSpawnerComponent::plFpsWaveSpawnerComponent() = default;
plFpsWaveSpawnerComponent::~plFpsWaveSpawnerComponent() = default;

void plFpsWaveSpawnerComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_Waves.GetCount();
  for (const plFpsWave& w : m_Waves)
  {
    s << w.m_sEnemyPrefab;
    s << w.m_uiCount;

    // v2: multi-squad groups + intermission hooks
    s << w.m_Groups.GetCount();
    for (const plFpsWaveGroup& g : w.m_Groups)
    {
      s << g.m_sEnemyPrefab;
      s << g.m_uiCount;
      s << g.m_SpawnDelay;
      s << g.m_uiMaxConcurrent;
      s << g.m_bBoss;
    }
    s << w.m_sIntermissionEvent;
    s << w.m_sIntermissionPrefab;
  }

  // v3: script waves
  s << m_SpawnInterval;
  s << m_uiMaxAlive;
  s << m_uiEnemyTeam;
}

void plFpsWaveSpawnerComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  const plTypeVersion uiVersion = inout_stream.GetComponentTypeVersion(GetStaticRTTI());

  plUInt32 uiCount = 0;
  s >> uiCount;
  m_Waves.SetCount(uiCount);
  for (plFpsWave& w : m_Waves)
  {
    s >> w.m_sEnemyPrefab;
    s >> w.m_uiCount;

    if (uiVersion >= 2)
    {
      plUInt32 uiGroupCount = 0;
      s >> uiGroupCount;
      w.m_Groups.SetCount(uiGroupCount);
      for (plFpsWaveGroup& g : w.m_Groups)
      {
        s >> g.m_sEnemyPrefab;
        s >> g.m_uiCount;
        s >> g.m_SpawnDelay;
        s >> g.m_uiMaxConcurrent;
        s >> g.m_bBoss;
      }
      s >> w.m_sIntermissionEvent;
      s >> w.m_sIntermissionPrefab;
    }
  }

  if (uiVersion >= 3)
  {
    s >> m_SpawnInterval;
    s >> m_uiMaxAlive;
    s >> m_uiEnemyTeam;
  }
}

bool plFpsWaveSpawnerComponent::StartWave(plInt32 iWave)
{
  if (iWave < 1 || iWave > (plInt32)m_Waves.GetCount() || plFpsGameSession::Get().GetMode(GetWorld()) == nullptr)
    return false;

  const float fSizeScale = plFpsGameSession::Get().GetMode(GetWorld())->GetDifficulty().m_fWaveSizeScale;

  plHybridArray<plFpsWaveGroup, 4> groups;
  m_Waves[iWave - 1].GetEffectiveGroups(groups);

  m_Queue.Clear();
  for (const plFpsWaveGroup& g : groups)
  {
    if (g.m_sEnemyPrefab.IsEmpty() || g.m_uiCount == 0)
      continue;

    // a boss comes as many times as written; the rest scale with the difficulty
    const plUInt32 uiCount = g.m_bBoss ? g.m_uiCount : plMath::Max(1u, (plUInt32)plMath::Round(g.m_uiCount * fSizeScale));
    const plPrefabResourceHandle hPrefab = plResourceManager::LoadResource<plPrefabResource>(g.m_sEnemyPrefab);
    plResourceManager::PreloadResource(hPrefab);

    for (plUInt32 i = 0; i < uiCount; ++i)
      m_Queue.PushBack(hPrefab);
  }

  m_iWave = iWave;
  m_NextSpawn = GetWorld()->GetClock().GetAccumulatedTime();
  return true;
}

bool plFpsWaveSpawnerComponent::SpawnEnemy(plStringView sPrefab)
{
  if (sPrefab.IsEmpty())
    return false;

  const plPrefabResourceHandle hPrefab = plResourceManager::LoadResource<plPrefabResource>(sPrefab);
  {
    // an unloaded prefab spawns nothing
    plResourceLock<plPrefabResource> pRes(hPrefab, plResourceAcquireMode::BlockTillLoaded_NeverFail);
    if (pRes.GetAcquireResult() != plResourceAcquireResult::Final)
      return false;
  }

  return SpawnFromPrefab(hPrefab);
}

bool plFpsWaveSpawnerComponent::SpawnFromPrefab(const plPrefabResourceHandle& hPrefab)
{
  plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  if (pMode == nullptr)
    return false;

  plDynamicArray<plGameObject*> roots;
  if (!pMode->SpawnEnemy(hPrefab, m_uiEnemyTeam, roots))
  {
    plLog::Warning("FPS wave spawner: the level has no spawn point for enemies.");
    return false;
  }

  for (plGameObject* pRoot : roots)
  {
    m_Alive.PushBack(pRoot->GetHandle());

    plMsgFpsEnemySpawned msg;
    msg.m_hEnemy = pRoot->GetHandle();
    GetOwner()->SendMessage(msg);
  }

  return true;
}

bool plFpsWaveSpawnerComponent::IsAlive(const plGameObjectHandle& hObject) const
{
  const plGameObject* pObject = nullptr;
  if (!GetWorld()->TryGetObject(hObject, pObject))
    return false;

  const plFpsHealthComponent* pHealth = plFpsUtils::FindComponentInChildren<plFpsHealthComponent>(const_cast<plGameObject*>(pObject));
  return pHealth == nullptr || !pHealth->IsDead();
}

plInt32 plFpsWaveSpawnerComponent::GetEnemiesAlive() const
{
  plInt32 iAlive = 0;
  for (const plGameObjectHandle& hObject : m_Alive)
  {
    if (IsAlive(hObject))
      ++iAlive;
  }

  return iAlive;
}

void plFpsWaveSpawnerComponent::Update()
{
  if (m_Alive.IsEmpty() && m_Queue.IsEmpty())
    return;

  for (plUInt32 i = m_Alive.GetCount(); i > 0; --i)
  {
    if (!IsAlive(m_Alive[i - 1]))
      m_Alive.RemoveAtAndSwap(i - 1);
  }

  const plTime now = GetWorld()->GetClock().GetAccumulatedTime();

  if (!m_Queue.IsEmpty())
  {
    if (now >= m_NextSpawn && m_Alive.GetCount() < plMath::Max(1u, m_uiMaxAlive))
    {
      const plPrefabResourceHandle hPrefab = m_Queue[0];
      m_Queue.RemoveAtAndCopy(0);

      if (!SpawnFromPrefab(hPrefab))
        m_Queue.Clear();

      m_NextSpawn = now + m_SpawnInterval;
    }

    return;
  }

  if (m_iWave > 0 && m_Alive.IsEmpty())
  {
    plMsgFpsWaveCleared msg;
    msg.m_iWave = m_iWave;
    m_iWave = 0;
    GetOwner()->SendMessage(msg);
  }
}

const plFpsWaveSpawnerComponent* plFpsWaveSpawnerComponent::FindInWorld(const plWorld* pWorld)
{
  if (auto* pManager = pWorld->GetComponentManager<plFpsWaveSpawnerComponentManager>())
  {
    for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
    {
      if (it->IsActiveAndInitialized())
        return it;
    }
  }

  return nullptr;
}
