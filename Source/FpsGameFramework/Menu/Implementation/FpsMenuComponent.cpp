#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Core/FpsGameWorldModule.h>

#include <Core/Input/InputManager.h>
#include <Core/ResourceManager/ResourceManager.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>
#include <FpsGameFramework/GameMode/FpsGameModeData.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/Menu/FpsMenuComponent.h>
#include "FpsMenuInternal.h"
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsScriptedInput.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <GameEngine/GameState/GameState.h>
#include <GameUiPlugin/Components/UiCanvasComponent.h>
#include <GameUiPlugin/Components/UiMessages.h>
#include <GameUiPlugin/Resources/UiDocumentResource.h>

// clang-format off
PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsMenuMode, plNoBase, 1, plRTTIDefaultAllocator<plFpsMenuMode>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Name", m_sName),
    PL_MEMBER_PROPERTY("Description", m_sDescription),
    PL_MEMBER_PROPERTY("Scene", m_sScene),
    PL_MEMBER_PROPERTY("GameMode", m_sGameMode)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsGameMode", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("LevelName", m_sLevelName),
    PL_MEMBER_PROPERTY("Available", m_bAvailable)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("LockedText", m_sLockedText),
    PL_ARRAY_MEMBER_PROPERTY("Facts", m_Facts),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsMenuScreen, plNoBase, 1, plRTTIDefaultAllocator<plFpsMenuScreen>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Name", m_sName),
    PL_MEMBER_PROPERTY("Document", m_sDocument)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Ui_Document", plDependencyFlags::Package)),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsMenuComponent, 3, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("StartScreen", m_sStartScreen),
    PL_ARRAY_MEMBER_PROPERTY("Screens", m_Screens),
    PL_ARRAY_MEMBER_PROPERTY("Modes", m_Modes),
    PL_MEMBER_PROPERTY("Playlist", m_sPlaylist)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsPlaylist", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("MenuScene", m_sMenuScene),
    PL_MEMBER_PROPERTY("LoadingScreen", m_sLoadingScreen),
    PL_MEMBER_PROPERTY("LevelName", m_sLevelName),
    PL_MEMBER_PROPERTY("Version", m_sVersion),
    PL_MEMBER_PROPERTY("ShowResult", m_bShowResult)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Match Result")),
    PL_MEMBER_PROPERTY("ResultScreen", m_sResultScreen)->AddAttributes(new plDefaultValueAttribute(plStringView("Result")), new plGroupAttribute("Match Result")),
    PL_MEMBER_PROPERTY("ResultDelay", m_ResultDelay)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(2.0)), new plClampValueAttribute(plTime::MakeZero(), plVariant()), new plGroupAttribute("Match Result")),
    PL_ACCESSOR_PROPERTY("MoveSound", GetMoveSoundFile, SetMoveSoundFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Sounds")),
    PL_ACCESSOR_PROPERTY("SelectSound", GetSelectSoundFile, SetSelectSoundFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Sounds")),
    PL_ACCESSOR_PROPERTY("BackSound", GetBackSoundFile, SetBackSoundFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Sounds")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgUiEvent, OnMsgUiEvent),
  }
  PL_END_MESSAGEHANDLERS;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(OpenScreen, In, "Screen"),
    PL_SCRIPT_FUNCTION_PROPERTY(CloseMenu),
    PL_SCRIPT_FUNCTION_PROPERTY(IsMenuOpen),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on




plFpsMenuComponent::plFpsMenuComponent() = default;
plFpsMenuComponent::~plFpsMenuComponent() = default;

void plFpsMenuComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_sStartScreen;
  s << m_sMenuScene;
  s << m_sLoadingScreen;
  s << m_sVersion;
  s << m_bShowResult;
  s << m_sResultScreen;
  s << m_ResultDelay;
  s << m_hMoveSound;
  s << m_hSelectSound;
  s << m_hBackSound;

  s << m_Modes.GetCount();
  for (const plFpsMenuMode& mode : m_Modes)
  {
    s << mode.m_sName;
    s << mode.m_sDescription;
    s << mode.m_sScene;
    s << mode.m_bAvailable;
    s << mode.m_sLockedText;

    s << mode.m_Facts.GetCount();
    for (const plString& sFact : mode.m_Facts)
      s << sFact;
  }

  s << m_Screens.GetCount();
  for (const plFpsMenuScreen& screen : m_Screens)
  {
    s << screen.m_sName;
    s << screen.m_sDocument;
  }

  // version 2
  s << m_sLevelName;
  for (const plFpsMenuMode& mode : m_Modes)
    s << mode.m_sLevelName;

  // version 3
  for (const plFpsMenuMode& mode : m_Modes)
    s << mode.m_sGameMode;
  s << m_sPlaylist;
}

void plFpsMenuComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_sStartScreen;
  s >> m_sMenuScene;
  s >> m_sLoadingScreen;
  s >> m_sVersion;
  s >> m_bShowResult;
  s >> m_sResultScreen;
  s >> m_ResultDelay;
  s >> m_hMoveSound;
  s >> m_hSelectSound;
  s >> m_hBackSound;

  plUInt32 uiModes = 0;
  s >> uiModes;
  m_Modes.SetCount(uiModes);
  for (plFpsMenuMode& mode : m_Modes)
  {
    s >> mode.m_sName;
    s >> mode.m_sDescription;
    s >> mode.m_sScene;
    s >> mode.m_bAvailable;
    s >> mode.m_sLockedText;

    plUInt32 uiFacts = 0;
    s >> uiFacts;
    mode.m_Facts.SetCount(uiFacts);
    for (plString& sFact : mode.m_Facts)
      s >> sFact;
  }

  plUInt32 uiScreens = 0;
  s >> uiScreens;
  m_Screens.SetCount(uiScreens);
  for (plFpsMenuScreen& screen : m_Screens)
  {
    s >> screen.m_sName;
    s >> screen.m_sDocument;
  }

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
  {
    s >> m_sLevelName;
    for (plFpsMenuMode& mode : m_Modes)
      s >> mode.m_sLevelName;
  }

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 3)
  {
    for (plFpsMenuMode& mode : m_Modes)
      s >> mode.m_sGameMode;
    s >> m_sPlaylist;
  }
}


void plFpsMenuComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  m_pBoard = plBlackboard::Create();
  // no focus ring from the canvas: the document shows what is active itself (through Ui_Active)
  m_pBoard->SetEntryValue("Ui.FocusColor", plColor(0.0f, 0.0f, 0.0f, 0.0f));
  m_bBoardRegistered = false;

  plFpsUtils::PreloadEffectPrefab(m_hMoveSound);
  plFpsUtils::PreloadEffectPrefab(m_hSelectSound);
  plFpsUtils::PreloadEffectPrefab(m_hBackSound);

  // a playlist's entries replace the Modes list for this run
  m_bModesFromPlaylist = false;
  if (!m_sPlaylist.IsEmpty())
  {
    plFpsPlaylistDataResourceHandle hPlaylist = plResourceManager::LoadResource<plFpsPlaylistDataResource>(m_sPlaylist);
    plResourceLock<plFpsPlaylistDataResource> pRes(hPlaylist, plResourceAcquireMode::BlockTillLoaded_NeverFail);

    if (pRes.GetAcquireResult() == plResourceAcquireResult::Final && pRes->GetData() != nullptr)
    {
      m_Modes = pRes->GetData()->m_Entries;
      m_bModesFromPlaylist = true;
    }
    else
    {
      plLog::Warning("FPS menu: the playlist '{}' could not be loaded; the Play screen shows Modes.", m_sPlaylist);
    }
  }

  // the screens bind a fixed number of entries: say so instead of dropping the rest silently
  if (m_Modes.GetCount() > FpsMenuDetail::s_uiMaxModes)
    plLog::Warning("FPS menu '{}': {} play entries, the Play screen shows the first {}.", GetOwner()->GetName(), m_Modes.GetCount(), FpsMenuDetail::s_uiMaxModes);

  if (!m_bSubscribed)
  {
    GetWorld()->GetOrCreateModule<plFpsWorldModule>()->m_Events.AddEventHandler(plMakeDelegate(&plFpsMenuComponent::OnGameEvent, this));
    m_bSubscribed = true;
  }

  if (m_bHosted)
  {
    // The world module made this menu a moment ago, without properties: the level's own menu has the documents of
    // the settings pages, the level's name and the sounds.
    for (auto it = GetWorld()->GetOrCreateComponentManager<plFpsMenuComponentManager>()->GetComponents(); it.IsValid(); ++it)
    {
      if (it->IsHosted() || it->m_Screens.IsEmpty())
        continue;

      m_Screens = it->m_Screens;
      m_sLevelName = it->m_sLevelName;
      m_hMoveSound = it->m_hMoveSound;
      m_hSelectSound = it->m_hSelectSound;
      m_hBackSound = it->m_hBackSound;
      break;
    }

    // The pause menu decides the page; this flow only carries the dialogs of the settings screen.
    m_Flow.Reset("Pause");

    // The pause menu's own keys act whatever has the focus and whatever is open: Return, R and Q on its first page,
    // Escape and Backspace out of the settings page with changes that were not applied. The document's buttons
    // decide here, and Back comes through the canvas like on every other screen of this menu.
    for (const char* szAction : {"Back", "Confirm", "Restart", "Exit"})
      plInputManager::RemoveInputAction("Pause", szAction);

    m_Nav.TakePauseKey(*this, true);

    if (plUiCanvasComponent* pCanvas = GetCanvas(); pCanvas != nullptr && plStringUtils::IsNullOrEmpty(pCanvas->GetCancelEvent()))
      pCanvas->SetCancelEvent("Menu_Back");

    // back from the settings page the pause menu was opened anew: the focus goes to the item that led there
    if (plFpsGameWorldModule* pModule = GetWorld()->GetModule<plFpsGameWorldModule>())
    {
      m_Nav.m_sStartFocus = pModule->m_sPauseMenuFocus;
      pModule->m_sPauseMenuFocus.Clear();
    }
  }
  else
  {
    m_Flow.Reset(m_sStartScreen);
  }

  // every screen is ready when it is opened
  for (const plFpsMenuScreen& screen : m_Screens)
  {
    if (!screen.m_sDocument.IsEmpty())
      plResourceManager::PreloadResource(plResourceManager::LoadResource<plUiDocumentResource>(screen.m_sDocument));
  }

  m_Nav.Reset();
  m_Settings.Reset();
  m_bMatchEnded = false;
  m_bResultShown = false;
}

plStringView plFpsMenuComponent::FindDocument(plStringView sScreen) const
{
  for (const plFpsMenuScreen& screen : m_Screens)
  {
    if (screen.m_sName == sScreen)
      return screen.m_sDocument;
  }

  return plStringView();
}

void plFpsMenuComponent::OnDeactivated()
{
  plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();

  if (m_bSubscribed && pModule != nullptr)
    pModule->m_Events.RemoveEventHandler(plMakeDelegate(&plFpsMenuComponent::OnGameEvent, this));
  m_bSubscribed = false;

  if (m_bCountedOpen && pModule != nullptr)
    pModule->RemoveOpenMenu();
  m_bCountedOpen = false;

  if (m_bHosted && pModule != nullptr && pModule->IsMenuOpen())
    m_Nav.m_bPauseKeyTaken = false;
  else
    m_Nav.TakePauseKey(*this, false);

  plUiCanvasComponent* pCanvas = nullptr;
  GetWorld()->TryGetComponent(m_hCanvas, pCanvas);
  m_Rebind.Shutdown(pCanvas);

  if (pCanvas != nullptr && m_bBoardRegistered && m_pBoard != nullptr)
    pCanvas->UnregisterBlackboard(m_pBoard.Borrow());

  m_Settings.ShutdownCalibration();
  m_Nav.RestoreCursor();

  m_pBoard = nullptr;
  m_bBoardRegistered = false;

  SUPER::OnDeactivated();
}

plUiCanvasComponent* plFpsMenuComponent::GetCanvas()
{
  plUiCanvasComponent* pCanvas = nullptr;
  if (GetWorld()->TryGetComponent(m_hCanvas, pCanvas))
    return pCanvas;

  if (GetOwner()->TryGetComponentOfBaseType(pCanvas))
  {
    m_hCanvas = pCanvas->GetHandle();
    m_bBoardRegistered = false;
    return pCanvas;
  }

  return nullptr;
}

plGameState* plFpsMenuComponent::GetGameState() const
{
  plGameApplication* pApp = plGameApplication::GetGameApplicationInstance();
  return pApp != nullptr ? plDynamicCast<plGameState*>(pApp->GetActiveGameState()) : nullptr;
}

void plFpsMenuComponent::OpenScreen(plStringView sScreen)
{
  m_Flow.Open(sScreen);
}

void plFpsMenuComponent::CloseMenu()
{
  m_Flow.CloseAll();
}

void plFpsMenuComponent::OnMsgUiEvent(plMsgUiEvent& ref_msg)
{
  HandleEvent(ref_msg.m_sIdentifier.GetView(), ref_msg.m_iItemIndex);
}

void plFpsMenuComponent::HandleEvent(plStringView sEvent, plInt32 iItemIndex)
{
  PL_IGNORE_UNUSED(iItemIndex);
  if (m_pBoard == nullptr)
    return;

  plStringView s = sEvent;
  if (s == "Menu_Back")
  {
    m_Nav.GoBack(*this);
    return;
  }

  if (m_Rebind.IsListening())
    return;

  PlaySound(m_hSelectSound);

  if (m_Settings.HandleEvent(*this, s) || m_Rebind.HandleEvent(*this, s))
    return;

  if (s.TrimWordStart("Menu_Open_"))
    m_Flow.Open(s);
  else if (s.TrimWordStart("Menu_Ask_"))
    m_Flow.Ask(s);
  else if (s == "Menu_Close")
    m_Flow.CloseAll();
  else if (s.TrimWordStart("Menu_Mode_"))
  {
    plInt32 iMode = 0;
    if (plConversionUtils::StringToInt(s, iMode).Succeeded())
      SelectMode(iMode, true);
  }
  else if (s == "Menu_Start")
    StartSelectedMode();
  else if (s == "Menu_Difficulty_Next" || s == "Menu_Difficulty_Previous")
  {
    const plDynamicArray<plString> names = GetSelectedDifficulties();
    if (!names.IsEmpty())
    {
      const plString sCurrent = GetShownDifficulty(names);
      plInt32 iIndex = 0;
      for (plUInt32 i = 0; i < names.GetCount(); ++i)
      {
        if (names[i].IsEqual_NoCase(sCurrent))
          iIndex = (plInt32)i;
      }
      iIndex = (iIndex + (s == "Menu_Difficulty_Next" ? 1 : -1) + (plInt32)names.GetCount()) % (plInt32)names.GetCount();
      plFpsGameSession::Get().SetDifficulty(names[iIndex]);
      PublishModes();
    }
  }
  else if (s == "Menu_Next")
  {
    if (plFpsGameSession::Get().TravelToNext(m_sLoadingScreen).Failed())
      plFpsGameSession::Get().Restart(m_sLoadingScreen).IgnoreResult();
  }
  else if (s == "Menu_Restart")
  {
    SetLoadingTitle(m_sLevelName);
    if (plFpsGameSession::Get().Restart(m_sLoadingScreen).Failed())
    {
      if (plGameState* pState = GetGameState())
        pState->ReloadScene(m_sLoadingScreen);
    }
  }
  else if (s == "Menu_MainMenu")
  {
    plString sScene = m_sMenuScene;
    if (plGameState* pState = GetGameState(); sScene.IsEmpty() && pState != nullptr)
      sScene = pState->GetStartupConfig().m_sMenuScene;
    SetLoadingTitle("Main menu");
    if (sScene.IsEmpty() || plFpsGameSession::Get().Travel(sScene, {}, m_sLoadingScreen).Failed())
      LoadScene(sScene);
  }
  else if (s == "Menu_Quit")
  {
    m_Flow.CloseDialog();
    if (plGameState* pState = GetGameState())
      pState->RequestQuit();
  }
}

void plFpsMenuComponent::RequestOfPauseMenu(const char* szEntry)
{
  if (const plSharedPtr<plBlackboard> pPause = plBlackboard::FindGlobal(plTempHashedString("Pause")))
    pPause->SetEntryValue(plStringView(szEntry), true);
}

void plFpsMenuComponent::SelectMode(plInt32 iMode, bool bStartIfSelected)
{
  if (iMode < 0 || iMode >= static_cast<plInt32>(m_Modes.GetCount()))
    return;

  const bool bWasSelected = m_iMode == iMode;
  m_iMode = iMode;

  if (bStartIfSelected && (bWasSelected || m_Modes[iMode].m_bAvailable))
    StartSelectedMode();
}

void plFpsMenuComponent::StartSelectedMode()
{
  if (m_iMode < 0 || m_iMode >= static_cast<plInt32>(m_Modes.GetCount()))
    return;

  const plFpsMenuMode& mode = m_Modes[m_iMode];

  if (!mode.m_bAvailable)
  {
    plStringBuilder s;
    s.SetFormat("{} is not playable yet.", mode.m_sName);
    Toast(s);
    return;
  }

  SetLoadingTitle(!mode.m_sLevelName.IsEmpty() ? mode.m_sLevelName : MakeDisplayName(plPathUtils::GetFileName(mode.m_sScene)));

  // the session travels, so the level runs the entry's mode and the players come along
  plFpsGameSession& session = plFpsGameSession::Get();
  const plResult travelled = m_bModesFromPlaylist ? session.TravelToPlaylistEntry(m_sPlaylist, m_iMode, m_sLoadingScreen) : session.Travel(mode.m_sScene, mode.m_sGameMode, m_sLoadingScreen);

  if (mode.m_sScene.IsEmpty() || travelled.Failed())
    LoadScene(mode.m_sScene);
}

void plFpsMenuComponent::SetLoadingTitle(plStringView sLevelName)
{
  plStringBuilder s = sLevelName;
  s.ToUpper();

  plBlackboard::GetOrCreateGlobal(plMakeHashedString("Loading"))->SetEntryValue("Menu_LoadingTitle", plString(s));
}

void plFpsMenuComponent::LoadScene(plStringView sScene)
{
  plGameState* pState = GetGameState();

  if (sScene.IsEmpty() || pState == nullptr)
  {
    plLog::Warning("FPS menu: there is no level to load ('{}').", sScene);
    Toast("There is no level to load.");
    return;
  }

  pState->LoadScene(sScene, {}, {}, plTransform::MakeIdentity(), m_sLoadingScreen);
}

void plFpsMenuComponent::OnGameEvent(const plFpsGameEvent& e)
{
  if (e.m_Type != plFpsGameEvent::Type::MatchEnded || m_bMatchEnded)
    return;

  m_bMatchEnded = true;
  m_bMatchWon = e.m_fValue > 0.5f;
  m_MatchEndTime = plTime::Now();
}

void plFpsMenuComponent::Update()
{
  plUiCanvasComponent* pCanvas = GetCanvas();
  if (pCanvas == nullptr || m_pBoard == nullptr)
    return;

  if (!m_bBoardRegistered)
  {
    pCanvas->RegisterBlackboard(m_pBoard);
    pCanvas->RegisterBlackboard(plBlackboard::GetOrCreateGlobal(plMakeHashedString("FpsMatch")));
    m_bBoardRegistered = true;
  }

  if (m_bHosted)
    m_Nav.ForwardPauseRequests(*this);

  UpdateResult();
  m_Nav.UpdateInput(*this);
  m_Settings.UpdateSettings(*this);
  m_Nav.UpdateDocument(*this);
  m_Nav.UpdateFocus(*this);
  m_Nav.UpdateCursor(*this);

  PublishFlow();
  PublishModes();
  PublishMatch();

  if (m_Settings.IsOpen() || !m_Flow.GetDialog().IsEmpty())
    m_Settings.PublishSettings(*this);

  m_pBoard->SetEntryValue("Menu_ToastOn", plTime::Now() < m_ToastUntil);

  if (plFpsScriptedInput::PublishesStats())
    m_Nav.PublishDebugStats(*this);
}
