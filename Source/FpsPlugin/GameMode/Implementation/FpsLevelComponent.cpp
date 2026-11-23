#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/GameMode/FpsGameSession.h>
#include <FpsPlugin/GameMode/FpsLevelComponent.h>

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
    PL_SCRIPT_FUNCTION_PROPERTY(SetDifficulty, In, "Name"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetDifficulty),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsWaveSpawnerComponent, 2, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Waves", m_Waves),
  }
  PL_END_PROPERTIES;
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
  return pMode ? pMode->GetObjectiveText() : plString();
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
