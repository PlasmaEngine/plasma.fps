#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/Utils/Blackboard.h>
#include <Foundation/Configuration/CVar.h>
#include <Foundation/IO/FileSystem/FileReader.h>
#include <Foundation/IO/OpenDdlReader.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsGameFramework/GameMode/FpsGameModeData.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/GameMode/FpsPlaylist.h>
#include <FpsGameFramework/GameMode/FpsRulesComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <GameEngine/GameState/GameState.h>

plCVarString cvar_FpsPlayAs("Fps.PlayAs", "", plCVarFlags::None, "A Game Mode asset every level runs, whatever it or the session asks for. The editor's Play As sets it; empty: off.");

// clang-format off
PL_BEGIN_SUBSYSTEM_DECLARATION(Fps, GameSession)
  BEGIN_SUBSYSTEM_DEPENDENCIES
    "Foundation"
  END_SUBSYSTEM_DEPENDENCIES

  ON_HIGHLEVELSYSTEMS_SHUTDOWN
  {
    plFpsGameSession::Shutdown();
  }

  ON_CORESYSTEMS_SHUTDOWN
  {
    // what the session allocated must be gone before the leak check
    plFpsGameSession::Shutdown();
  }
PL_END_SUBSYSTEM_DECLARATION;
// clang-format on

plFpsGameSession* plFpsGameSession::s_pSession = nullptr;

namespace
{
  plGameState* GetGameState()
  {
    plGameApplication* pApp = plGameApplication::GetGameApplicationInstance();
    return pApp != nullptr ? plDynamicCast<plGameState*>(pApp->GetActiveGameState()) : nullptr;
  }
} // namespace

plStringView plFpsModeSource::GetName(Enum source)
{
  switch (source)
  {
    case PlayAs:
      return "Play As";
    case Travel:
      return "travel";
    case SetMode:
      return "SetMode";
    case LevelOverride:
      return "the level's Game Mode Override";
    case LevelSupported:
      return "the level's first Supported Mode";
    case ProjectDefault:
      return "the project's Default Mode";
    case LevelComponent:
      return "the level's game mode component";
    default:
      return "none";
  }
}

plFpsGameSession::plFpsGameSession() = default;
// the plugin resets the session when it unloads; by then every world has left it
plFpsGameSession::~plFpsGameSession() = default;

plFpsGameSession& plFpsGameSession::Get()
{
  if (s_pSession == nullptr)
    s_pSession = PL_DEFAULT_NEW(plFpsGameSession);

  return *s_pSession;
}

void plFpsGameSession::Shutdown()
{
  if (s_pSession == nullptr)
    return;

  s_pSession->Reset();
  PL_DEFAULT_DELETE(s_pSession);
}

void plFpsGameSession::Reset()
{
  StopMode();

  // a world that is gone has taken its modes along, so the worlds of these still exist
  while (!m_RetiredModes.IsEmpty())
    LeaveRetiredModes(m_RetiredModes.PeekBack().m_pWorld);

  m_pWorld = nullptr;
  m_hLevelObject.Invalidate();
  m_sScene.Clear();
  m_sPendingScene.Clear();
  m_sPendingMode.Clear();
  m_bTravelPending = false;
  m_Players.Clear();
  m_Players.Compact();
  m_sPlaylist.Clear();
  m_iPlaylistEntry = -1;
  m_sDifficulty.Clear();
  m_bConfigLoaded = false;
}

const plFpsGameSession::Config& plFpsGameSession::GetConfig()
{
  if (m_bConfigLoaded)
    return m_Config;

  m_bConfigLoaded = true;
  m_Config = {};

  plFileReader file;
  if (file.Open(":project/RuntimeConfigs/FpsGame.ddl").Failed())
    return m_Config;

  plOpenDdlReader ddl;
  if (ddl.ParseDocument(file).Failed())
  {
    plLog::Warning("FPS session: RuntimeConfigs/FpsGame.ddl could not be read.");
    return m_Config;
  }

  if (const plOpenDdlReaderElement* pRoot = ddl.GetRootElement()->FindChildOfType("FpsGame"))
  {
    auto ReadString = [pRoot](plStringView sName, plString& out_sValue)
    {
      if (const plOpenDdlReaderElement* pValue = pRoot->FindChildOfType(plOpenDdlPrimitiveType::String, sName))
        out_sValue = pValue->GetPrimitivesString()[0];
    };

    ReadString("DefaultMode", m_Config.m_sDefaultMode);
    ReadString("MenuScene", m_Config.m_sMenuScene);
  }

  return m_Config;
}

plFpsSessionPlayer& plFpsGameSession::GetPlayer(plUInt8 uiPlayerIndex)
{
  for (plFpsSessionPlayer& p : m_Players)
  {
    if (p.m_uiPlayerIndex == uiPlayerIndex)
      return p;
  }

  plFpsSessionPlayer& p = m_Players.ExpandAndGetRef();
  p.m_uiPlayerIndex = uiPlayerIndex;
  return p;
}

void plFpsGameSession::JoinLevel(plWorld* pWorld, plGameObjectHandle hLevelObject, plStringView sScene, plStringView sOverride, plArrayPtr<const plString> supportedModes, plUniquePtr<plFpsGameMode>&& pInlineMode)
{
  if (m_pWorld != nullptr && m_pWorld != pWorld)
  {
    plLog::Dev("FPS session: a level in another world starts; the mode of the previous one stops.");
    RetireMode();
  }

  if (m_pWorld == pWorld && m_pMode != nullptr)
  {
    // a second level component in the same world: the first one decides
    plLog::Warning("FPS session: this world has two levels; the second one is ignored.");
    return;
  }

  m_pWorld = pWorld;
  m_hLevelObject = hLevelObject;

  if (m_bTravelPending)
    m_sScene = m_sPendingScene;
  else if (!sScene.IsEmpty())
    m_sScene = sScene;

  plStringBuilder sSupported;
  for (const plString& s : supportedModes)
    sSupported.AppendWithSeparator(";", s);
  m_sLevelSupported = sSupported;

  // the order of plFpsLevelComponent's documentation; a source whose asset does not load falls through to the next
  struct Candidate
  {
    plStringView m_sAsset;
    plFpsModeSource::Enum m_Source;
  };

  plHybridArray<Candidate, 6> candidates;
  const plString sPlayAs = cvar_FpsPlayAs.GetValue();
  const plString sPendingMode = m_sPendingMode;

  if (!sPlayAs.IsEmpty())
    candidates.PushBack({sPlayAs, plFpsModeSource::PlayAs});
  if (m_bTravelPending && !sPendingMode.IsEmpty())
    candidates.PushBack({sPendingMode, plFpsModeSource::Travel});

  m_bTravelPending = false;
  m_sPendingMode.Clear();
  m_sPendingScene.Clear();

  for (const Candidate& c : candidates)
  {
    plString sName;
    if (plUniquePtr<plFpsGameMode> pMode = plFpsGameModes::CreateMode(c.m_sAsset, &sName))
    {
      pMode->m_sDisplayName = sName;
      StartMode(std::move(pMode), c.m_sAsset, c.m_Source);
      return;
    }
  }

  if (pInlineMode != nullptr)
  {
    if (pInlineMode->m_sDisplayName.IsEmpty())
      pInlineMode->m_sDisplayName = plFpsGameModes::MakeDisplayName(pInlineMode->GetDynamicRTTI());

    StartMode(std::move(pInlineMode), {}, plFpsModeSource::LevelComponent);
    return;
  }

  candidates.Clear();
  if (!sOverride.IsEmpty())
    candidates.PushBack({sOverride, plFpsModeSource::LevelOverride});
  for (const plString& s : supportedModes)
  {
    if (!s.IsEmpty())
      candidates.PushBack({s, plFpsModeSource::LevelSupported});
  }

  const plString sDefault = GetConfig().m_sDefaultMode;
  if (!sDefault.IsEmpty())
    candidates.PushBack({sDefault, plFpsModeSource::ProjectDefault});

  for (const Candidate& c : candidates)
  {
    plString sName;
    if (plUniquePtr<plFpsGameMode> pMode = plFpsGameModes::CreateMode(c.m_sAsset, &sName))
    {
      pMode->m_sDisplayName = sName;
      StartMode(std::move(pMode), c.m_sAsset, c.m_Source);
      return;
    }
  }

  // no mode: the level runs without rules, as a level without any FPS game mode
  m_ModeSource = plFpsModeSource::None;
  Publish();
}

void plFpsGameSession::LeaveLevel(plWorld* pWorld)
{
  if (pWorld == nullptr)
    return;

  LeaveRetiredModes(pWorld);

  if (pWorld != m_pWorld)
    return;

  StopMode();
  m_pWorld = nullptr;
  m_hLevelObject.Invalidate();
}

void plFpsGameSession::RetireMode()
{
  // This runs in the update of the next level's world. The mode's own world is not marked for writing here, and another
  // thread may be updating it right now. So the mode keeps running there until that world lets it leave.
  PL_LOCK(m_WorldChangeMutex);

  if (m_pMode != nullptr)
  {
    RetiredMode& retired = m_RetiredModes.ExpandAndGetRef();
    retired.m_pWorld = m_pWorld;
    retired.m_pMode = std::move(m_pMode);
  }

  m_pWorld = nullptr;
  m_hLevelObject.Invalidate();
  m_sModeAsset.Clear();
  m_ModeSource = plFpsModeSource::None;
}

void plFpsGameSession::LeaveRetiredModes(plWorld* pWorld)
{
  plHybridArray<plUniquePtr<plFpsGameMode>, 1> modes;

  {
    PL_LOCK(m_WorldChangeMutex);

    for (plUInt32 i = m_RetiredModes.GetCount(); i-- > 0;)
    {
      if (m_RetiredModes[i].m_pWorld != pWorld)
        continue;

      modes.PushBack(std::move(m_RetiredModes[i].m_pMode));
      m_RetiredModes.RemoveAtAndSwap(i);
    }
  }

  // without the lock: a mode may send messages to scripts while it leaves
  for (plUniquePtr<plFpsGameMode>& pMode : modes)
    pMode->Leave();
}

void plFpsGameSession::StartMode(plUniquePtr<plFpsGameMode>&& pMode, plStringView sAsset, plFpsModeSource::Enum source)
{
  StopMode();

  m_pMode = std::move(pMode);
  m_pMode->m_sAsset = sAsset;
  m_sModeAsset = sAsset;
  m_ModeSource = source;

  plLog::Info("FPS session: running '{}' ({}).", m_pMode->m_sDisplayName, plFpsModeSource::GetName(source));

  m_pMode->Enter(m_pWorld);

  plFpsGameEvent e;
  e.m_Type = plFpsGameEvent::Type::ModeChanged;
  e.m_sText = m_pMode->m_sDisplayName;
  m_pWorld->GetOrCreateModule<plFpsWorldModule>()->RaiseEvent(e);

  Publish();
}

void plFpsGameSession::StopMode()
{
  if (m_pMode == nullptr)
    return;

  m_pMode->Leave();
  m_pMode.Clear();
  m_sModeAsset.Clear();
  m_ModeSource = plFpsModeSource::None;
}

plFpsGameMode* plFpsGameSession::GetMode(const plWorld* pWorld) const
{
  // The mode stays valid for this world's thread after the lock: only this world lets it leave and deletes it.
  PL_LOCK(m_WorldChangeMutex);

  return (pWorld != nullptr && pWorld == m_pWorld) ? m_pMode.Borrow() : nullptr;
}

void plFpsGameSession::UpdateWorld(plWorld* pWorld)
{
  LeaveRetiredModes(pWorld);

  if (plFpsGameMode* pMode = GetMode(pWorld))
    pMode->Update();
}

void plFpsGameSession::OnGameEvent(plWorld* pWorld, const plFpsGameEvent& e)
{
  if (pWorld == nullptr || pWorld != m_pWorld)
    return;

  // the career: what each player did in every match that ended
  if (e.m_Type == plFpsGameEvent::Type::MatchEnded)
  {
    const plFpsWorldModule* pModule = pWorld->GetModule<plFpsWorldModule>();
    const bool bPlayersWon = e.m_fValue > 0.5f;

    for (const plComponentHandle& h : pModule->GetPlayers())
    {
      plFpsActorComponent* pPlayer = nullptr;
      if (!pWorld->TryGetComponent(h, pPlayer))
        continue;

      plFpsSessionPlayer& record = GetPlayer(pPlayer->m_uiPlayerIndex);
      record.m_iCareerKills += pPlayer->m_iKills;
      record.m_iCareerScore += pPlayer->m_iScore;
      ++record.m_uiMatchesPlayed;
      record.m_uiMatchesWon += bPlayersWon ? 1 : 0;
    }
  }

  // the level's scripts and the rules scripts see every event
  {
    plMsgFpsGameEvent msg;
    msg.m_Type = static_cast<plFpsGameEventType::Enum>(e.m_Type);
    msg.m_hObject = e.m_hObject;
    msg.m_hInstigator = e.m_hInstigator;
    msg.m_fValue = e.m_fValue;
    msg.m_bKilled = e.m_bKilled;
    msg.m_sText = e.m_sText;
    msg.m_vPosition = e.m_vPosition;

    plGameObject* pLevel = nullptr;
    if (pWorld->TryGetObject(m_hLevelObject, pLevel))
      pLevel->SendMessage(msg);

    plFpsRulesComponent::SendToAll(pWorld, msg, m_hLevelObject);
  }

  switch (e.m_Type)
  {
    case plFpsGameEvent::Type::ModeChanged:
    case plFpsGameEvent::Type::PhaseChanged:
    case plFpsGameEvent::Type::MatchEnded:
    case plFpsGameEvent::Type::ScoreChanged:
      Publish();
      break;
    default:
      break;
  }
}

void plFpsGameSession::Publish()
{
  const plSharedPtr<plBlackboard> pBoard = plBlackboard::GetOrCreateGlobal(plMakeHashedString("FpsSession"));

  pBoard->SetEntryValue("Session_Mode", m_pMode ? m_pMode->m_sDisplayName : plString());
  pBoard->SetEntryValue("Session_ModeAsset", m_sModeAsset);
  pBoard->SetEntryValue("Session_ModeSource", plString(plFpsModeSource::GetName(m_ModeSource)));
  pBoard->SetEntryValue("Session_Phase", m_pMode ? (plInt32)m_pMode->GetPhase() : 0);
  pBoard->SetEntryValue("Session_Level", m_sScene);

  // the difficulty chosen, and the one the running mode plays at (its default when the choice is not one of its)
  pBoard->SetEntryValue("Session_Difficulty", m_sDifficulty);
  pBoard->SetEntryValue("Session_ModeDifficulty", m_pMode ? m_pMode->GetDifficulty().m_sName : plString());

  plFpsSessionPlayer& local = GetPlayer(0);
  pBoard->SetEntryValue("Session_PlayerName", local.m_sName);
  pBoard->SetEntryValue("Session_CareerKills", local.m_iCareerKills);
  pBoard->SetEntryValue("Session_Matches", (plInt32)local.m_uiMatchesPlayed);
  pBoard->SetEntryValue("Session_MatchesWon", (plInt32)local.m_uiMatchesWon);
}

plResult plFpsGameSession::Travel(plStringView sScene, plStringView sGameMode, plStringView sLoadingScreen)
{
  plGameState* pState = GetGameState();

  if (sScene.IsEmpty())
  {
    plLog::Warning("FPS session: Travel needs a scene.");
    return PL_FAILURE;
  }

  if (pState == nullptr)
  {
    plLog::Warning("FPS session: Travel to '{}' needs a running game (the Player). The editor's play mode runs one scene; use Play As to try a mode.", sScene);
    return PL_FAILURE;
  }

  m_bTravelPending = true;
  m_sPendingScene = sScene;
  m_sPendingMode = sGameMode;

  plLog::Info("FPS session: travelling to '{}' with '{}'.", sScene, sGameMode.IsEmpty() ? plStringView("the level's mode") : sGameMode);
  pState->LoadScene(sScene, {}, {}, plTransform::MakeIdentity(), sLoadingScreen);
  return PL_SUCCESS;
}

plResult plFpsGameSession::SetMode(plStringView sGameMode)
{
  if (m_pWorld == nullptr)
  {
    plLog::Warning("FPS session: SetMode needs a running level.");
    return PL_FAILURE;
  }

  plString sName;
  plUniquePtr<plFpsGameMode> pMode = plFpsGameModes::CreateMode(sGameMode, &sName);
  if (pMode == nullptr)
    return PL_FAILURE;

  pMode->m_sDisplayName = sName;
  StartMode(std::move(pMode), sGameMode, plFpsModeSource::SetMode);
  return PL_SUCCESS;
}

plResult plFpsGameSession::ReturnToMenu(plStringView sLoadingScreen)
{
  plString sScene = GetConfig().m_sMenuScene;

  if (plGameState* pState = GetGameState(); sScene.IsEmpty() && pState != nullptr)
    sScene = pState->GetStartupConfig().m_sMenuScene;

  if (sScene.IsEmpty())
  {
    plLog::Warning("FPS session: there is no menu scene (FpsGame.ddl or Startup.ddl Menu Scene).");
    return PL_FAILURE;
  }

  return Travel(sScene, {}, sLoadingScreen);
}

plResult plFpsGameSession::Restart(plStringView sLoadingScreen)
{
  if (!m_sScene.IsEmpty())
    return Travel(m_sScene, m_sModeAsset, sLoadingScreen);

  // the first scene of the game (or of an editor session) was not travelled to: reload it with the same mode
  plGameState* pState = GetGameState();
  if (pState == nullptr)
  {
    plLog::Warning("FPS session: Restart needs a running game (the Player).");
    return PL_FAILURE;
  }

  m_bTravelPending = true;
  m_sPendingMode = m_sModeAsset;
  pState->ReloadScene(sLoadingScreen);
  return PL_SUCCESS;
}

void plFpsGameSession::SetDifficulty(plStringView sName)
{
  m_sDifficulty = sName;

  if (m_pMode != nullptr)
    m_pMode->ChangeDifficulty(sName);

  Publish();
}

plResult plFpsGameSession::TravelToPlaylistEntry(plStringView sPlaylist, plInt32 iEntry, plStringView sLoadingScreen)
{
  plFpsPlaylistDataResourceHandle hPlaylist = plResourceManager::LoadResource<plFpsPlaylistDataResource>(sPlaylist);
  plResourceLock<plFpsPlaylistDataResource> pRes(hPlaylist, plResourceAcquireMode::BlockTillLoaded_NeverFail);

  if (pRes.GetAcquireResult() != plResourceAcquireResult::Final || pRes->GetData() == nullptr)
  {
    plLog::Warning("FPS session: the playlist '{}' could not be loaded.", sPlaylist);
    return PL_FAILURE;
  }

  const plFpsPlaylistData& playlist = *pRes->GetData();
  if (iEntry < 0 || iEntry >= (plInt32)playlist.m_Entries.GetCount())
    return PL_FAILURE;

  const plFpsMenuMode& entry = playlist.m_Entries[iEntry];
  if (Travel(entry.m_sScene, entry.m_sGameMode, sLoadingScreen).Failed())
    return PL_FAILURE;

  m_sPlaylist = sPlaylist;
  m_iPlaylistEntry = iEntry;
  return PL_SUCCESS;
}

plResult plFpsGameSession::TravelToNext(plStringView sLoadingScreen)
{
  if (m_sPlaylist.IsEmpty())
  {
    plLog::Warning("FPS session: there is no playlist to go on with.");
    return PL_FAILURE;
  }

  plFpsPlaylistDataResourceHandle hPlaylist = plResourceManager::LoadResource<plFpsPlaylistDataResource>(m_sPlaylist);
  plResourceLock<plFpsPlaylistDataResource> pRes(hPlaylist, plResourceAcquireMode::BlockTillLoaded_NeverFail);
  if (pRes.GetAcquireResult() != plResourceAcquireResult::Final || pRes->GetData() == nullptr)
    return PL_FAILURE;

  const plFpsPlaylistData& playlist = *pRes->GetData();
  const plInt32 iCount = (plInt32)playlist.m_Entries.GetCount();

  // the next available entry; unavailable (locked) ones are skipped
  for (plInt32 iStep = 1; iStep <= iCount; ++iStep)
  {
    plInt32 iNext = m_iPlaylistEntry + iStep;
    if (iNext >= iCount)
    {
      if (!playlist.m_bLoop)
        return PL_FAILURE;

      iNext %= iCount;
    }

    if (playlist.m_Entries[iNext].m_bAvailable)
      return TravelToPlaylistEntry(m_sPlaylist, iNext, sLoadingScreen);
  }

  return PL_FAILURE;
}

plString plFpsGameModes::MakeDisplayName(const plRTTI* pModeType)
{
  if (pModeType == nullptr)
    return {};

  plStringBuilder sName = pModeType->GetTypeName();
  if (sName.StartsWith("plFps"))
    sName.Shrink(5, 0);
  else if (sName.StartsWith("pl"))
    sName.Shrink(2, 0);

  if (sName.EndsWith("GameMode"))
    sName.Shrink(0, 8);
  else if (sName.EndsWith("Mode"))
    sName.Shrink(0, 4);

  // "TeamDeathmatch" is "Team Deathmatch"
  plStringBuilder sOut;
  plUInt32 uiPrev = 0;
  for (auto it = sName.GetIteratorFront(); it.IsValid(); ++it)
  {
    const plUInt32 c = it.GetCharacter();
    const bool bUpper = plStringUtils::ToLowerChar(c) != c;
    const bool bPrevUpper = plStringUtils::ToLowerChar(uiPrev) != uiPrev;
    if (uiPrev != 0 && bUpper && !bPrevUpper)
      sOut.Append(' ');

    sOut.Append(c);
    uiPrev = c;
  }

  return sOut.IsEmpty() ? plString(pModeType->GetTypeName()) : plString(sOut);
}
