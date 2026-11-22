#include <FpsPlugin/FpsPCH.h>

#include <Core/Input/DeviceTypes/MouseKeyboard.h>
#include <Core/Input/InputManager.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Core/ResourceManager/ResourceManager.h>
#include <Foundation/Configuration/CVar.h>
#include <Foundation/System/Screen.h>
#include <Foundation/Utilities/Stats.h>
#include <GameUiPlugin/Resources/UiDocumentResource.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/GameMode/FpsGameModeComponent.h>
#include <FpsPlugin/GameMode/FpsGameModeData.h>
#include <FpsPlugin/GameMode/FpsGameSession.h>
#include <FpsPlugin/Menu/FpsMenuComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>
#include <GameEngine/Configuration/GameSettings.h>
#include <GameEngine/Configuration/InputBindings.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <GameEngine/GameState/GameState.h>
#include <GameUiPlugin/Components/UiCanvasComponent.h>
#include <GameUiPlugin/Components/UiMessages.h>
#include <GameUiPlugin/Elements/UiElements.h>
#include <RendererCore/Pipeline/View.h>
#include <RendererCore/RenderWorld/RenderWorld.h>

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

extern plCVarBool cvar_FpsDebugIgnoreDevices; // FpsPlayerComponent.cpp
extern plCVarBool cvar_FpsDebugStats;         // FpsPlayerComponent.cpp

plCVarString cvar_FpsDebugKey("Fps.Debug.Key", "", plCVarFlags::None, "Scripted menu tests: input slots to press once, separated by spaces (keyboard_down keyboard_return keyboard_escape keyboard_q ...). A menu clears it when it has pressed them.");

namespace
{
  constexpr const char* s_szInputSet = "FpsMenu";
  constexpr plUInt32 s_uiMaxModes = 8;
  constexpr plUInt32 s_uiMaxBinds = 20;

  /// Where the invisible slider of a settings row rests (0 to 1). See plFpsMenuComponent::UpdateSettings.
  constexpr float s_fStepRest = 0.25f;

  const plStringView s_Tabs[] = {"Controls"_plsv, "Bindings"_plsv, "Display"_plsv, "Graphics"_plsv, "Audio"_plsv, "Accessibility"_plsv};

  plString Text(const plVariantDictionary& values, plStringView sKey)
  {
    const plVariant* pValue = values.GetValue(sKey);
    return (pValue != nullptr && pValue->CanConvertTo<plString>()) ? pValue->ConvertTo<plString>() : plString();
  }

  bool Flag(const plVariantDictionary& values, plStringView sKey)
  {
    const plVariant* pValue = values.GetValue(sKey);
    return pValue != nullptr && pValue->CanConvertTo<bool>() && pValue->ConvertTo<bool>();
  }

  plVariantArray List(const plVariantDictionary& values, plStringView sKey)
  {
    const plVariant* pValue = values.GetValue(sKey);
    return (pValue != nullptr && pValue->IsA<plVariantArray>()) ? pValue->Get<plVariantArray>() : plVariantArray();
  }

  plVariantDictionary Dict(const plVariantDictionary& values, plStringView sKey)
  {
    const plVariant* pValue = values.GetValue(sKey);
    return (pValue != nullptr && pValue->IsA<plVariantDictionary>()) ? pValue->Get<plVariantDictionary>() : plVariantDictionary();
  }

  plString BoardText(const plBlackboard& board, plStringView sEntry)
  {
    const plVariant value = board.GetEntryValue(plTempHashedString(sEntry));
    return value.IsA<plString>() ? value.Get<plString>() : (value.IsA<plHashedString>() ? plString(value.Get<plHashedString>().GetView()) : plString());
  }

  bool Pressed(const char* szSet, const char* szAction)
  {
    return plInputManager::GetInputActionState(szSet, szAction) == plKeyState::Pressed;
  }

  plGameSettings* GetSettings()
  {
    plGameApplication* pApp = plGameApplication::GetGameApplicationInstance();
    return pApp != nullptr ? &pApp->GetGameSettings() : nullptr;
  }

  plInputBindings* GetBindings()
  {
    plGameApplication* pApp = plGameApplication::GetGameApplicationInstance();
    return pApp != nullptr ? &pApp->GetInputBindings() : nullptr;
  }

  /// Whether the first binding of an action, as a Query for one input scheme lists it, can be changed in a menu.
  bool IsBindingEditable(const plVariantDictionary& action)
  {
    const plVariantArray bindings = List(action, "Bindings");
    if (bindings.IsEmpty() || !bindings[0].IsA<plVariantDictionary>())
      return Flag(action, "Rebindable");

    const plVariantDictionary& binding = bindings[0].Get<plVariantDictionary>();

    // a binding made of several keys is edited in the action map
    return Flag(binding, "Rebindable") && List(binding, "Slots").GetCount() <= 1;
  }

  /// The settings row a step button belongs to ("Display_Mode_Inc" gives "Display_Mode"), or the name itself.
  plStringView WithoutStepSuffix(plStringView sElement)
  {
    if (sElement.EndsWith("_Inc") || sElement.EndsWith("_Dec"))
      return plStringView(sElement.GetStartPointer(), sElement.GetElementCount() - 4);

    return sElement;
  }

  /// Elements that are for the pointer only: the veil under a dialog and the key hints at the foot of a screen.
  bool IsPointerOnly(plStringView sElement)
  {
    return sElement.StartsWith("Veil") || sElement.StartsWith("Hint_");
  }

  /// Whether a dialog's veil (a full-screen button named Veil...) is on screen.
  bool IsVeilShown(const plUiCanvasComponent& canvas, const plVec2& vViewport)
  {
    plHybridArray<plUiFocusable, 32> focusables;
    canvas.CollectFocusables(vViewport, focusables);

    for (const plUiFocusable& focusable : focusables)
    {
      if (focusable.m_pElement->m_sName.StartsWith("Veil"))
        return true;
    }

    return false;
  }
} // namespace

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
  if (m_Modes.GetCount() > s_uiMaxModes)
    plLog::Warning("FPS menu '{}': {} play entries, the Play screen shows the first {}.", GetOwner()->GetName(), m_Modes.GetCount(), s_uiMaxModes);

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

    TakePauseKey(true);

    if (plUiCanvasComponent* pCanvas = GetCanvas(); pCanvas != nullptr && plStringUtils::IsNullOrEmpty(pCanvas->GetCancelEvent()))
      pCanvas->SetCancelEvent("Menu_Back");

    // back from the settings page the pause menu was opened anew: the focus goes to the item that led there
    if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    {
      m_sStartFocus = pModule->m_sPauseMenuFocus;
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

  WantFocus();
  m_sReturnFocus.Clear();
  m_sKeptFocus.Clear();
  m_PlaceFocus.Clear();
  m_sFocusPlace.Clear();
  m_bFocusDialog = false;
  m_uiFocusDepth = 0;
  m_sHoverFollowed.Clear();
  m_sStepHeld.Clear();
  m_bSettingsOpen = false;
  m_bMatchEnded = false;
  m_bResultShown = false;
  m_bOriginalDocumentKnown = false;
  m_bDocumentSet = false;
  m_sShownDocument.Clear();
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

void plFpsMenuComponent::UpdateDocument()
{
  plUiCanvasComponent* pCanvas = GetCanvas();

  if (!m_bOriginalDocumentKnown)
  {
    // what the canvas was authored with (on a hosted menu: the engine's pause document) shows whenever no screen
    // of this menu has a document of its own
    m_bOriginalDocumentKnown = true;
    m_sOriginalDocument = plFpsUtils::GetResourceId(pCanvas->GetUiDocument());
  }

  const bool bSettings = m_bHosted ? IsSettingsOpen() : m_Flow.GetScreen() == "Settings";

  plStringBuilder sScreen;
  if (bSettings)
  {
    sScreen.Set("Settings.", m_sTab);
    if (FindDocument(sScreen).IsEmpty())
      sScreen = "Settings";
  }
  else if (!m_bHosted)
  {
    sScreen = m_Flow.GetScreen();
  }

  plStringView sDocument = FindDocument(sScreen);
  if (sDocument.IsEmpty())
    sDocument = m_sOriginalDocument;

  if (m_sShownDocument == sDocument && m_bDocumentSet)
    return;

  m_bDocumentSet = true;
  m_sShownDocument = sDocument;

  pCanvas->SetUiDocument(sDocument.IsEmpty() ? plUiDocumentResourceHandle() : plResourceManager::LoadResource<plUiDocumentResource>(sDocument));

  WantFocus();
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

  // The key that opens the pause menu comes back, unless a menu of the level is up that keeps it away (a match
  // result closes the pause menu, and with it this menu on the pause canvas).
  if (m_bHosted && pModule != nullptr && pModule->IsMenuOpen())
    m_bPauseKeyTaken = false;
  else
    TakePauseKey(false);

  if (m_iListenRow >= 0)
  {
    if (plInputBindings* pBindings = GetBindings())
      pBindings->CancelRebind();
    m_iListenRow = -1;
  }

  if (plUiCanvasComponent* pCanvas = nullptr; GetWorld()->TryGetComponent(m_hCanvas, pCanvas))
  {
    if (m_bInjecting)
      pCanvas->SetInputInjectionEnabled(false);

    if (m_bBoardRegistered && m_pBoard != nullptr)
      pCanvas->UnregisterBlackboard(m_pBoard.Borrow());
  }
  m_bInjecting = false;

  if (m_uiCalibrationStep != 0)
  {
    if (plGameSettings* pSettings = GetSettings())
      pSettings->SetHDRCalibrationStep(0);
    m_uiCalibrationStep = 0;
  }

  if (m_bCursorTaken)
  {
    for (plInputDevice* pDevice = plInputDevice::GetFirstInstance(); pDevice != nullptr; pDevice = pDevice->GetNextInstance())
    {
      if (plInputDeviceMouseKeyboard* pMouse = plDynamicCast<plInputDeviceMouseKeyboard*>(pDevice))
      {
        pMouse->SetShowMouseCursor(m_bCursorWasVisible);
        pMouse->SetClipMouseCursor(static_cast<plMouseCursorClipMode::Enum>(m_iCursorClip));
      }
    }
    m_bCursorTaken = false;
  }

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

plString plFpsMenuComponent::MakeDisplayName(plStringView sActionName)
{
  plStringBuilder sResult;
  bool bFirst = true;
  plUInt32 uiPrevious = 0;

  for (auto it = sActionName.GetIteratorFront(); it.IsValid(); ++it)
  {
    const plUInt32 c = it.GetCharacter();
    const bool bUpper = c >= 'A' && c <= 'Z';
    const bool bDigit = c >= '0' && c <= '9';
    const bool bPreviousDigit = uiPrevious >= '0' && uiPrevious <= '9';

    // a new word starts at a capital and where letters turn into digits
    if (!bFirst && (bUpper || (bDigit && !bPreviousDigit)))
      sResult.Append(" ");

    sResult.Append((bUpper && !bFirst) ? c + ('a' - 'A') : c);

    bFirst = false;
    uiPrevious = c;
  }

  return sResult;
}

//////////////////////////////////////////////////////////////////////////
// events

void plFpsMenuComponent::OnMsgUiEvent(plMsgUiEvent& ref_msg)
{
  HandleEvent(ref_msg.m_sIdentifier.GetView(), ref_msg.m_iItemIndex);
}

void plFpsMenuComponent::HandleEvent(plStringView sEvent, plInt32 iItemIndex)
{
  if (m_pBoard == nullptr)
    return;

  plStringView s = sEvent;

  if (s == "Menu_Back")
  {
    GoBack();
    return;
  }

  // the key that is being bound must not also press a button
  if (m_iListenRow >= 0)
    return;

  PlaySound(m_hSelectSound);

  if (s.TrimWordStart("Menu_Open_"))
  {
    m_Flow.Open(s);
  }
  else if (s.TrimWordStart("Menu_Ask_"))
  {
    m_Flow.Ask(s);
  }
  else if (s == "Menu_Close")
  {
    m_Flow.CloseAll();
  }
  else if (s.TrimWordStart("Menu_Mode_"))
  {
    plInt32 iMode = 0;
    if (plConversionUtils::StringToInt(s, iMode).Succeeded())
      SelectMode(iMode, true);
  }
  else if (s == "Menu_Start")
  {
    StartSelectedMode();
  }
  else if (s == "Menu_Difficulty_Next" || s == "Menu_Difficulty_Previous")
  {
    // through the difficulties of the selected entry's mode; the session keeps the choice for every level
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

      iIndex += (s == "Menu_Difficulty_Next") ? 1 : -1;
      iIndex = (iIndex + (plInt32)names.GetCount()) % (plInt32)names.GetCount();
      plFpsGameSession::Get().SetDifficulty(names[iIndex]);
      PublishModes();
    }
  }
  else if (s == "Menu_Next")
  {
    // the next entry of the playlist the session plays; without one, the same level again
    if (plFpsGameSession::Get().TravelToNext(m_sLoadingScreen).Failed())
      plFpsGameSession::Get().Restart(m_sLoadingScreen).IgnoreResult();
  }
  else if (s == "Menu_Restart")
  {
    SetLoadingTitle(m_sLevelName);

    // the same level with the same mode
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

    // the menu level decides its mode (the Menu mode)
    if (sScene.IsEmpty() || plFpsGameSession::Get().Travel(sScene, {}, m_sLoadingScreen).Failed())
      LoadScene(sScene);
  }
  else if (s == "Menu_Quit")
  {
    m_Flow.CloseDialog();

    if (plGameState* pState = GetGameState())
      pState->RequestQuit();
  }
  else if (s.TrimWordStart("Menu_Tab_"))
  {
    SetTab(s);
  }
  else if (s == "Set_Apply")
  {
    const bool bLeave = m_Flow.GetDialog() == "ApplyChanges";
    m_Flow.CloseDialog();
    ApplyDraft();

    // Asked on the way out: the settings are left once they are applied. A display change asks its own question
    // first, and settings that could not be applied keep the player here with the reason.
    m_bLeaveAfterApply = bLeave && m_uiTransaction != 0;
  }
  else if (s == "Set_Discard")
  {
    DiscardDraft();
    m_Flow.CloseDialog();
    LeaveSettingsScreen();
  }
  else if (s == "Set_Keep" || s == "Set_Revert")
  {
    if (plGameSettings* pSettings = GetSettings(); pSettings != nullptr && m_uiTransaction != 0)
    {
      if (s == "Set_Keep")
        pSettings->Confirm(m_uiTransaction);
      else
        pSettings->Revert(m_uiTransaction);
    }
  }
  else if (s == "Set_ResetPage")
  {
    ResetPage();
  }
  else if (s.StartsWith("Bind_Key_") || s.StartsWith("Bind_Pad_"))
  {
    const bool bPad = s.StartsWith("Bind_Pad_");
    s.Shrink(9, 0);

    plInt32 iRow = 0;
    if (plConversionUtils::StringToInt(s, iRow).Succeeded())
      BeginRebind(iRow, bPad);
  }
  else if (s.TrimWordStart("Set_"))
  {
    plInt32 iDirection = 0;
    if (s.EndsWith("_Inc") || s.EndsWith("_Press"))
      iDirection = 1;
    else if (s.EndsWith("_Dec"))
      iDirection = -1;

    if (iDirection != 0)
    {
      const plUInt32 uiSuffix = s.EndsWith("_Press") ? 6 : 4;
      const plStringView sRow(s.GetStartPointer(), s.GetElementCount() - uiSuffix);

      if (const plFpsSettingRow* pRow = plFpsSettingsModel::FindRow(sRow))
        StepRow(*pRow, iDirection);
    }
  }
}

void plFpsMenuComponent::GoBack()
{
  PlaySound(m_hBackSound);

  if (m_iListenRow >= 0)
  {
    CancelRebind();
    return;
  }

  const plStringView sDialog = m_Flow.GetDialog();

  // Back answers the display question with the safe choice
  if (sDialog == "KeepDisplay")
  {
    if (plGameSettings* pSettings = GetSettings(); pSettings != nullptr && m_uiTransaction != 0)
      pSettings->Revert(m_uiTransaction);
    return;
  }

  if (m_Flow.CloseDialog())
    return;

  if (IsSettingsOpen())
  {
    if (IsDraftDirty() && m_uiTransaction == 0)
      m_Flow.Ask("ApplyChanges");
    else
      LeaveSettingsScreen();

    return;
  }

  if (m_bHosted)
  {
    // a page of the pause menu itself: Back takes its question back, or resumes the game
    RequestOfPauseMenu(BoardText(*m_pBoard, "Menu_PausePage") == "ConfirmExit" ? "Pause_Cancel" : "Pause_Resume");
    return;
  }

  // the result of a match is left through its buttons
  if (m_bResultShown && m_Flow.GetDepth() <= 1)
    return;

  m_Flow.Back();
}

void plFpsMenuComponent::LeaveSettingsScreen()
{
  if (!m_bHosted)
  {
    m_Flow.Back();
    return;
  }

  plGameState* pState = GetGameState();
  if (pState == nullptr || !IsSettingsOpen())
    return;

  // The engine's pause menu has no request that leaves its settings page. Opening it anew puts it on its first
  // page; the menu that is hosted there next starts on the item that led to the settings.
  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    m_PlaceFocus.TryGetValue("Menu", pModule->m_sPauseMenuFocus);

  pState->ClosePauseMenu();
  pState->OpenPauseMenu();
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

void plFpsMenuComponent::Toast(plStringView sText)
{
  if (m_pBoard == nullptr)
    return;

  m_pBoard->SetEntryValue("Menu_Toast", plString(sText));
  m_ToastUntil = plTime::Now() + plTime::MakeFromSeconds(2.8);
}

void plFpsMenuComponent::PlaySound(const plPrefabResourceHandle& hPrefab)
{
  if (hPrefab.IsValid())
    plFpsUtils::SpawnEffect(GetWorld(), hPrefab, GetOwner()->GetGlobalTransform());
}

//////////////////////////////////////////////////////////////////////////
// settings

bool plFpsMenuComponent::IsSettingsOpen() const
{
  if (m_bHosted)
  {
    const plSharedPtr<plBlackboard> pPause = plBlackboard::FindGlobal(plTempHashedString("Pause"));
    return pPause != nullptr && BoardText(*pPause, "Pause_Page") == "Settings";
  }

  return m_Flow.GetScreen() == "Settings";
}

bool plFpsMenuComponent::IsDraftDirty() const
{
  return m_Draft != m_Confirmed;
}

plVariantDictionary& plFpsMenuComponent::ValuesOf(const plFpsSettingRow& row)
{
  return row.m_Source == plFpsSettingSource::ControlValue ? m_Controls : m_Draft;
}

void plFpsMenuComponent::RefreshContext()
{
  m_LastContextRefresh = plTime::Now();
  m_Context = plFpsSettingsContext();

  plGameSettings* pSettings = GetSettings();
  if (pSettings == nullptr)
    return;

  // the UI canvases follow the text and interface scale, so these settings have an effect
  pSettings->SetAccessibilitySupported(true);

  for (const plVariant& item : pSettings->GetDescriptors())
  {
    if (!item.IsA<plVariantDictionary>())
      continue;

    const plVariantDictionary& d = item.Get<plVariantDictionary>();
    const plVariant* pSupported = d.GetValue("Supported");

    if (pSupported != nullptr && !pSupported->ConvertTo<bool>())
      m_Context.m_Unsupported.Insert(Text(d, "Id"), Text(d, "Reason"));
  }

  for (const plQualityPreset& preset : pSettings->GetPresets())
  {
    plFpsSettingsPreset& p = m_Context.m_Presets.ExpandAndGetRef();
    p.m_sId = preset.m_sId;
    p.m_sLabel = preset.m_sLabel;
    p.m_Values = preset.m_Values;
  }

  for (const plVariant& item : pSettings->GetDisplayModes())
  {
    if (!item.IsA<plVariantDictionary>())
      continue;

    const plVariantDictionary& d = item.Get<plVariantDictionary>();
    const plVariant* pWidth = d.GetValue("Width");
    const plVariant* pHeight = d.GetValue("Height");
    const plVariant* pRate = d.GetValue("RefreshRate");

    if (pWidth != nullptr && pHeight != nullptr)
      m_Context.m_DisplayModes.PushBack(plVec3I32(pWidth->ConvertTo<plInt32>(), pHeight->ConvertTo<plInt32>(), pRate != nullptr ? pRate->ConvertTo<plInt32>() : 0));
  }

  plHybridArray<plScreenInfo, 2> screens;
  if (plScreen::EnumerateScreens(screens).Succeeded() && screens.GetCount() > 1)
  {
    for (plUInt32 i = 0; i < screens.GetCount(); ++i)
    {
      plStringBuilder s;
      s.SetFormat("{}: {} x {}", i + 1, screens[i].m_iResolutionX, screens[i].m_iResolutionY);
      m_Context.m_Monitors.PushBack(s);
    }
  }

  m_Context.m_bHdrActive = pSettings->GetHDRStatus().m_bActive;
  m_Context.m_sHdrStatus = pSettings->GetHDRStatusMessage();
}

void plFpsMenuComponent::EnterSettings()
{
  RefreshContext();

  // the settings open on their first page every time
  m_sTab = s_Tabs[0];
  m_bLeaveAfterApply = false;

  if (plGameSettings* pSettings = GetSettings(); pSettings != nullptr && m_uiTransaction == 0)
  {
    m_Confirmed = GetAppliedSettings();
    m_Draft = m_Confirmed;
  }

  m_Controls.Clear();
  if (const plInputBindings* pBindings = GetBindings())
  {
    for (const plFpsSettingRow& row : plFpsSettingsModel::GetRows())
    {
      if (row.m_Source == plFpsSettingSource::ControlValue)
        m_Controls.Insert(row.m_szKey, pBindings->GetValue(row.m_szKey, static_cast<float>(row.m_fDefault)));
    }
  }

  RefreshBindings();

  m_sState.Clear();
  WantFocus();
}

void plFpsMenuComponent::LeaveSettings()
{
  CancelRebind();

  // changes that were not applied are dropped, except while the display question is still up
  if (m_uiTransaction == 0 && IsDraftDirty())
    DiscardDraft();
}

void plFpsMenuComponent::SetTab(plStringView sTab)
{
  if (m_sTab == sTab)
    return;

  CancelRebind();

  m_sTab = sTab;
  WantFocus();
}

void plFpsMenuComponent::StepRow(const plFpsSettingRow& row, plInt32 iDirection)
{
  plVariantDictionary& values = ValuesOf(row);

  const plString sReason = plFpsSettingsModel::GetUnavailableReason(row, m_Context, values);
  if (!sReason.IsEmpty())
  {
    Toast(sReason);
    return;
  }

  if (row.m_Kind == plFpsSettingKind::Action)
  {
    m_Flow.Ask("Calibrate");
    return;
  }

  if (plFpsSettingsModel::Step(row, m_Context, values, iDirection))
    RowChanged(row);
}

void plFpsMenuComponent::RowChanged(const plFpsSettingRow& row)
{
  if (row.m_Source == plFpsSettingSource::ControlValue)
  {
    // kept right away, with the player's bindings
    if (plInputBindings* pBindings = GetBindings())
      pBindings->SetValue(row.m_szKey, static_cast<float>(plFpsSettingsModel::GetNumber(row, m_Controls)));

    return;
  }

  // the calibration picture follows the sliders while they move, without saving anything
  if (plStringView(row.m_szPage) == "Calibrate")
  {
    if (plGameSettings* pSettings = GetSettings())
    {
      plVariantDictionary preview = m_Confirmed;
      for (const char* szKey : {"Display.HDR.PeakNits", "Display.HDR.PaperWhiteNits", "Display.HDR.UIBrightnessNits"})
      {
        if (const plVariant* pValue = m_Draft.GetValue(szKey))
          preview.Insert(szKey, *pValue);
      }

      pSettings->Apply(preview, true);
    }
  }
}

void plFpsMenuComponent::ApplyDraft()
{
  plGameSettings* pSettings = GetSettings();
  if (pSettings == nullptr || m_uiTransaction != 0 || !IsDraftDirty())
    return;

  // Without a place to save them (the editor plays a game without its settings folder) the settings still apply,
  // for the session.
  m_uiTransaction = pSettings->Apply(m_Draft, !CanSaveSettings());

  if (m_uiTransaction == 0)
  {
    const plGameSettingsState state = pSettings->GetApplyState();
    Toast(state.m_sMessage.IsEmpty() ? plStringView("These settings could not be applied.") : state.m_sMessage.GetView());
  }
}

bool plFpsMenuComponent::CanSaveSettings() const
{
  const plGameSettings* pSettings = GetSettings();
  return pSettings != nullptr && !pSettings->GetRootPath().IsEmpty();
}

plVariantDictionary plFpsMenuComponent::GetAppliedSettings() const
{
  const plGameSettings* pSettings = GetSettings();
  if (pSettings == nullptr)
    return plVariantDictionary();

  // What the player has applied. Where nothing is saved that is what a menu of this level applied last: the engine's
  // settings in effect are no stand-in, the editor puts its own quality preview into them.
  if (!CanSaveSettings())
  {
    const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
    if (pModule != nullptr && !pModule->m_SessionSettings.IsEmpty())
      return pModule->m_SessionSettings;
  }

  return pSettings->GetConfirmedSettings();
}

void plFpsMenuComponent::DiscardDraft()
{
  m_Draft = m_Confirmed;
}

void plFpsMenuComponent::ResetPage()
{
  if (m_sTab == "Controls")
  {
    plFpsSettingsModel::ResetControlValues(m_sTab, m_Controls);

    if (plInputBindings* pBindings = GetBindings())
    {
      for (const plFpsSettingRow& row : plFpsSettingsModel::GetRows())
      {
        if (row.m_Source == plFpsSettingSource::ControlValue)
          pBindings->SetValue(row.m_szKey, static_cast<float>(row.m_fDefault));
      }
    }

    Toast("Controls are back to their defaults.");
    return;
  }

  if (m_sTab == "Bindings")
  {
    CancelRebind();

    if (plInputBindings* pBindings = GetBindings())
      pBindings->ResetToDefaults();

    RefreshBindings();
    Toast("Every key and button is back to its default.");
    return;
  }

  plGameSettings* pSettings = GetSettings();
  if (pSettings == nullptr)
    return;

  // the engine names its categories by the first part of the key; the graphics page holds the quality keys
  const plStringView sCategory = (m_sTab == "Graphics") ? plStringView("Quality.") : (m_sTab == "Display") ? plStringView("Display.") : (m_sTab == "Audio") ? plStringView("Audio.") : plStringView("Accessibility.");
  const plVariantDictionary defaults = pSettings->ResetToDefaults(sCategory);

  for (auto it = defaults.GetIterator(); it.IsValid(); ++it)
  {
    if (it.Key().StartsWith(sCategory))
      m_Draft.Insert(it.Key(), it.Value());
  }

  plStringBuilder s;
  s.SetFormat("{} defaults are set. Apply to keep them.", m_sTab);
  Toast(s);
}

void plFpsMenuComponent::UpdateApplyState()
{
  plGameSettings* pSettings = GetSettings();
  if (pSettings == nullptr || m_uiTransaction == 0)
    return;

  const plGameSettingsState state = pSettings->GetApplyState();
  if (state.m_uiTransaction != m_uiTransaction)
    return;

  const char* szDone = nullptr;

  switch (state.m_Status)
  {
    case plGameSettingsStatus::Queued:
    case plGameSettingsStatus::Ready:
      return;

    case plGameSettingsStatus::AwaitingConfirmation:
    {
      if (!m_bAwaitingKeep)
      {
        m_bAwaitingKeep = true;
        m_Flow.Ask("KeepDisplay");
      }

      plStringBuilder s;
      s.SetFormat("{} s", static_cast<plInt32>(plMath::Ceil(state.m_fSecondsRemaining)));
      m_pBoard->SetEntryValue("Set_Countdown", plString(s));
      return;
    }

    case plGameSettingsStatus::Applied:
      if (!CanSaveSettings())
        szDone = "Settings applied for this session. They are not saved here.";
      else
        szDone = state.m_bRestartRequired ? "Settings saved. Restart the game to finish applying them." : "Settings applied and saved.";
      break;

    case plGameSettingsStatus::Reverted:
      szDone = "Display settings went back to what they were.";
      break;

    default:
      szDone = "These settings could not be applied.";
      break;
  }

  Toast(state.m_sMessage.IsEmpty() ? plStringView(szDone) : state.m_sMessage.GetView());

  m_uiTransaction = 0;

  if (m_bAwaitingKeep)
  {
    m_bAwaitingKeep = false;
    if (m_Flow.GetDialog() == "KeepDisplay")
      m_Flow.CloseDialog();
  }

  // settings that are not saved hold for as long as this level is up
  if (state.m_Status == plGameSettingsStatus::Applied && !CanSaveSettings())
    GetWorld()->GetOrCreateModule<plFpsWorldModule>()->m_SessionSettings = m_Draft;

  m_Confirmed = GetAppliedSettings();
  m_Draft = m_Confirmed;
  RefreshContext();

  if (m_bLeaveAfterApply)
  {
    m_bLeaveAfterApply = false;
    LeaveSettingsScreen();
  }
}

void plFpsMenuComponent::UpdateSettings()
{
  const bool bOpen = IsSettingsOpen();

  if (bOpen != m_bSettingsOpen)
  {
    m_bSettingsOpen = bOpen;

    if (bOpen)
      EnterSettings();
    else
      LeaveSettings();
  }

  UpdateApplyState();

  // the calibration picture replaces the game image while its dialog is up
  const plUInt32 uiStep = (m_Flow.GetDialog() != "Calibrate") ? 0 : (m_sFocusRow == "Display_HDR_Paper") ? 2 : (m_sFocusRow == "Display_HDR_Ui") ? 3 : 1;
  if (uiStep != m_uiCalibrationStep)
  {
    m_uiCalibrationStep = uiStep;
    if (plGameSettings* pSettings = GetSettings())
      pSettings->SetHDRCalibrationStep(uiStep);
  }

  if (!bOpen)
    return;

  // displays come and go, and the engine's reasons change with them
  if (plTime::Now() - m_LastContextRefresh > plTime::MakeFromSeconds(2.0))
    RefreshContext();

  // Every row has a slider that writes its position to the board. A slider row shows it, and what the player drags
  // is the new value. On the other rows it is invisible and rests at s_fStepRest: the canvas moves a focused slider
  // by one twentieth for Left and Right (which is how those keys reach a row without moving the focus), and a click
  // puts it anywhere else.
  //
  // Only a position that differs from the one this component last published is the player's doing. The value itself
  // is no measure: it also changes when settings are read anew, discarded or reset, before the board hears of it.
  const plArrayPtr<const plFpsSettingRow> rows = plFpsSettingsModel::GetRows();

  for (plUInt32 uiRow = 0; uiRow < rows.GetCount() && uiRow < m_PublishedPositions.GetCount(); ++uiRow)
  {
    const plFpsSettingRow& row = rows[uiRow];

    if (row.m_Kind == plFpsSettingKind::Action)
      continue;

    plStringBuilder sEntry("Set_", row.m_szId, "_N");
    const plVariant value = m_pBoard->GetEntryValue(plTempHashedString(sEntry.GetView()));
    if (!value.IsNumber())
      continue;

    const double fBoard = value.ConvertTo<double>();
    const double fMoved = fBoard - m_PublishedPositions[uiRow];

    if (plMath::Abs(fMoved) < 1e-4)
    {
      if (m_sStepHeld == row.m_szId)
        m_sStepHeld.Clear();

      continue;
    }

    if (row.m_Kind == plFpsSettingKind::Slider)
    {
      plVariantDictionary& values = ValuesOf(row);

      if (const plString sReason = plFpsSettingsModel::GetUnavailableReason(row, m_Context, values); !sReason.IsEmpty())
      {
        Toast(sReason);
      }
      else if (plMath::Abs(plMath::Abs(fMoved) - 0.05) < 5e-4)
      {
        // A key: about a twentieth of the range as the canvas means it, in whole steps of the row and one at least.
        const plInt32 iSteps = plMath::Max<plInt32>(1, static_cast<plInt32>(plMath::Round((row.m_fMax - row.m_fMin) / (20.0 * row.m_fStep))));

        for (plInt32 i = 0; i < iSteps; ++i)
          StepRow(row, fMoved < 0.0 ? -1 : 1);
      }
      else if (plFpsSettingsModel::SetFraction(row, values, fBoard))
      {
        // a drag: where the pointer is
        RowChanged(row);
      }

      continue;
    }

    // one step per press: while the pointer is held the canvas keeps writing
    if (m_sStepHeld == row.m_szId)
      continue;

    m_sStepHeld = row.m_szId;
    StepRow(row, plMath::Abs(fMoved + 0.05) < 5e-4 ? -1 : 1);
  }

  UpdateRebind();
}

//////////////////////////////////////////////////////////////////////////
// bindings

void plFpsMenuComponent::RefreshBindings()
{
  m_Binds.Clear();

  plInputBindings* pBindings = GetBindings();
  if (pBindings == nullptr)
  {
    PublishBindings();
    return;
  }

  plVariantDictionary args;
  args.Insert("Scheme", plString("KeyboardMouse"));
  const plVariantArray keyboard = List(pBindings->Execute("Query", args), "Actions");
  args.Insert("Scheme", plString("Gamepad"));
  const plVariantArray gamepad = List(pBindings->Execute("Query", args), "Actions");

  for (const plVariant& item : keyboard)
  {
    if (!item.IsA<plVariantDictionary>())
      continue;

    const plVariantDictionary& action = item.Get<plVariantDictionary>();

    BindRow row;
    row.m_sGuid = Text(action, "Guid");
    row.m_sKey = Text(action, "Primary");
    row.m_bKeyEditable = IsBindingEditable(action);

    const plString sName = Text(action, "Action");
    const plString sDisplay = Text(action, "Display");
    row.m_sLabel = (sDisplay.IsEmpty() || sDisplay == sName) ? MakeDisplayName(sName) : sDisplay;

    for (const plVariant& padItem : gamepad)
    {
      if (!padItem.IsA<plVariantDictionary>())
        continue;

      const plVariantDictionary& padAction = padItem.Get<plVariantDictionary>();
      if (Text(padAction, "Guid") == row.m_sGuid)
      {
        row.m_sPad = Text(padAction, "Primary");
        row.m_bPadEditable = IsBindingEditable(padAction);
        break;
      }
    }

    // an action with nothing to change (the mouse look) is not listed
    if (row.m_bKeyEditable || row.m_bPadEditable)
      m_Binds.PushBack(row);
  }

  if (m_Binds.GetCount() > s_uiMaxBinds)
    plLog::Warning("FPS menu: {} rebindable actions, the Bindings screen lists the first {}.", m_Binds.GetCount(), s_uiMaxBinds);

  PublishBindings();
}

void plFpsMenuComponent::BeginRebind(plInt32 iRow, bool bPad)
{
  plInputBindings* pBindings = GetBindings();
  if (pBindings == nullptr || m_iListenRow >= 0 || iRow < 0 || iRow >= static_cast<plInt32>(m_Binds.GetCount()))
    return;

  const BindRow& row = m_Binds[iRow];
  if (!(bPad ? row.m_bPadEditable : row.m_bKeyEditable))
  {
    Toast("This control cannot be changed.");
    return;
  }

  plVariantDictionary args;
  args.Insert("Action", row.m_sGuid);
  args.Insert("Scheme", plString(bPad ? "Gamepad" : "KeyboardMouse"));
  args.Insert("BindingIndex", 0);
  // a key that is taken goes to this action, and the other action gets this one's old key
  args.Insert("Conflict", plString("Swap"));
  args.Insert("Timeout", 8.0);

  const plVariantDictionary reply = pBindings->Execute("BeginRebind", args);
  if (const plString sError = Text(reply, "Error"); !sError.IsEmpty())
  {
    Toast(sError);
    return;
  }

  m_iListenRow = iRow;
  m_bListenPad = bPad;

  // the key that is pressed now is the new binding, not a move through the menu
  if (plUiCanvasComponent* pCanvas = GetCanvas())
  {
    pCanvas->SetInputInjectionEnabled(true);
    m_bInjecting = true;
  }

  PublishBindings();
}

void plFpsMenuComponent::CancelRebind()
{
  if (m_iListenRow < 0)
    return;

  if (plInputBindings* pBindings = GetBindings())
    pBindings->CancelRebind();

  m_iListenRow = -1;
  m_InjectionEnd = plTime::Now() + plTime::MakeFromSeconds(0.25);
  PublishBindings();
}

void plFpsMenuComponent::UpdateRebind()
{
  plInputBindings* pBindings = GetBindings();

  if (m_iListenRow < 0 || pBindings == nullptr)
  {
    // the canvas gets the keys back a moment after the rebind ended, when its key press is over
    if (m_bInjecting && plTime::Now() > m_InjectionEnd)
    {
      if (plUiCanvasComponent* pCanvas = GetCanvas())
        pCanvas->SetInputInjectionEnabled(m_bScripted);
      m_bInjecting = false;
    }
    return;
  }

  const plVariantDictionary rebind = Dict(pBindings->Execute("Poll"), "Rebind");
  const plString sStatus = Text(rebind, "Status");

  if (Flag(rebind, "Active") || sStatus == "Listening" || sStatus == "Arming")
    return;

  const plString sLabel = (m_iListenRow < static_cast<plInt32>(m_Binds.GetCount())) ? m_Binds[m_iListenRow].m_sLabel : plString();

  plStringBuilder s;
  if (sStatus == "Completed")
    s.SetFormat("{} is now {}.", sLabel, Text(rebind, "SlotLabel"));
  else if (sStatus == "TimedOut")
    s = "No key was pressed.";
  else if (sStatus == "Failed")
    s = "This control cannot be changed.";
  else
    s = "Nothing changed.";

  m_iListenRow = -1;
  m_InjectionEnd = plTime::Now() + plTime::MakeFromSeconds(0.25);
  Toast(s);
  RefreshBindings();
}

//////////////////////////////////////////////////////////////////////////
// per frame

void plFpsMenuComponent::Update()
{
  plUiCanvasComponent* pCanvas = GetCanvas();
  if (pCanvas == nullptr || m_pBoard == nullptr)
    return;

  if (!m_bBoardRegistered)
  {
    // first, so the canvas writes the hovered and focused element names here
    pCanvas->RegisterBlackboard(m_pBoard);
    pCanvas->RegisterBlackboard(plBlackboard::GetOrCreateGlobal(plMakeHashedString("FpsMatch")));
    m_bBoardRegistered = true;
  }

  if (m_bHosted)
    ForwardPauseRequests();

  UpdateResult();
  UpdateInput();
  UpdateSettings();
  UpdateDocument();
  UpdateFocus();
  UpdateCursor();

  PublishFlow();
  PublishModes();
  PublishMatch();

  if (m_bSettingsOpen || !m_Flow.GetDialog().IsEmpty())
    PublishSettings();

  m_pBoard->SetEntryValue("Menu_ToastOn", plTime::Now() < m_ToastUntil);

  if (cvar_FpsDebugStats)
    PublishDebugStats();
}

void plFpsMenuComponent::ForwardPauseRequests()
{
  const plSharedPtr<plBlackboard> pPause = plBlackboard::FindGlobal(plTempHashedString("Pause"));
  if (pPause == nullptr)
    return;

  // The pause document's buttons ask the engine's pause menu for things by setting entries of its "Pause" board.
  // The canvas writes an entry that no board has yet to its first board, and that is this menu's: so the pause
  // board gets the entries, and a request that landed here is passed on.
  for (const char* szEntry : {"Pause_Resume", "Pause_Settings", "Pause_Restart", "Pause_Exit", "Pause_Confirm", "Pause_Cancel"})
  {
    plHashedString sEntry;
    sEntry.Assign(szEntry);

    bool bAsked = false;
    if (m_pBoard->HasEntry(sEntry))
    {
      bAsked = m_pBoard->GetEntryValue(sEntry).ConvertTo<bool>();
      m_pBoard->RemoveEntry(sEntry);
    }

    if (bAsked || !pPause->HasEntry(sEntry))
      pPause->SetEntryValue(sEntry, bAsked);
  }
}

void plFpsMenuComponent::PublishDebugStats()
{
  // a level's own menu and the one on the pause canvas can be up at the same time
  const char* szPrefix = m_bHosted ? "Fps/PauseMenu/" : "Fps/Menu/";
  plStringBuilder sName;

  auto set = [&](const char* szWhat, const plVariant& value)
  {
    sName.Set(szPrefix, szWhat);
    plStats::SetStat(sName, value);
  };

  set("Screen", plString(m_Flow.GetScreen()));
  set("Dialog", plString(m_Flow.GetDialog()));
  set("Tab", m_sTab);
  set("Document", m_sShownDocument);
  set("Focused", plString(GetCanvas()->GetFocusedElementName()));
  set("Hovered", BoardText(*m_pBoard, "Ui_Hovered"));
  set("FocusRow", m_sFocusRow);
  set("Mode", m_iMode);
  set("SettingsOpen", m_bSettingsOpen);
  set("Dirty", IsDraftDirty());

  // the settings that differ from the applied ones
  plStringBuilder sDirty;
  for (auto it = m_Draft.GetIterator(); it.IsValid(); ++it)
  {
    const plVariant* pApplied = m_Confirmed.GetValue(it.Key());
    if (pApplied == nullptr || *pApplied != it.Value())
      sDirty.AppendWithSeparator(" ", it.Key());
  }
  set("DirtyKeys", plString(sDirty));

  const plGameState* pState = GetGameState();
  set("Paused", pState != nullptr && pState->IsPaused());
  set("GameState", plString(pState != nullptr ? pState->GetDynamicRTTI()->GetTypeName() : plStringView("none")));
  if (const plSharedPtr<plBlackboard> pPause = plBlackboard::FindGlobal(plTempHashedString("Pause")); m_bHosted && pPause != nullptr)
  {
    // the page the engine's pause menu is on, and the requests of the document's buttons it has not taken yet
    set("PausePage", BoardText(*pPause, "Pause_Page"));

    plStringBuilder sPending;
    for (const char* szEntry : {"Pause_Resume", "Pause_Settings", "Pause_Restart", "Pause_Exit", "Pause_Confirm", "Pause_Cancel"})
    {
      if (pPause->GetEntryValue(plTempHashedString(szEntry)).ConvertTo<bool>())
        sPending.AppendWithSeparator(" ", szEntry);
    }
    set("PausePending", plString(sPending));
  }

  // what keeps a pause menu from opening
  set("GameStateBusy", plString(pState == nullptr ? "" : (pState->IsLoadingFlowActive() ? "loading" : (pState->IsBootFlowActive() ? "boot" : (pState->GetMainWorld() == nullptr ? "no main world" : (pState->GetMainWorld() != GetWorld() ? "other main world" : ""))))));
  set("Toast", BoardText(*m_pBoard, "Menu_Toast"));
  set("Binds", m_Binds.GetCount());

  if (const plFpsSettingRow* pRow = plFpsSettingsModel::FindRow(m_sFocusRow))
    set("FocusValue", plFpsSettingsModel::Format(*pRow, m_Context, ValuesOf(*pRow)));
}

void plFpsMenuComponent::UpdateResult()
{
  if (m_bHosted || !m_bShowResult || !m_bMatchEnded || m_bResultShown)
    return;

  if (plTime::Now() - m_MatchEndTime < m_ResultDelay)
    return;

  m_bResultShown = true;
  m_Flow.Reset(m_sResultScreen);
}

void plFpsMenuComponent::UpdateInput()
{
  if (!m_bInputRegistered)
  {
    m_bInputRegistered = true;

    auto add = [](const char* szAction, const char* szSlot0, const char* szSlot1)
    {
      plInputActionConfig cfg;
      cfg.m_bApplyTimeScaling = false;
      cfg.m_sInputSlotTrigger[0] = szSlot0;
      cfg.m_sInputSlotTrigger[1] = szSlot1;
      plInputManager::SetInputActionConfig(s_szInputSet, szAction, cfg, true);
    };

    add("TabLeft", plInputSlot_KeyQ, plInputSlot_Controller0_LeftShoulder);
    add("TabRight", plInputSlot_KeyE, plInputSlot_Controller0_RightShoulder);
    add("PadStart", plInputSlot_Controller0_ButtonStart, plInputSlot_Controller0_ButtonStart);
  }

  // On the pause canvas this menu keeps the pause key from the engine (see OnSimulationStarted). Escape comes in as
  // the canvas' Back; the pad's Start button does the same here.
  if (m_bHosted && Pressed(s_szInputSet, "PadStart"))
    HandleEvent("Menu_Back", -1);

  // Scripted tests (Fps.Debug.IgnoreDevices): the canvas takes its moves from Fps.Debug.Key instead of the devices,
  // so someone using the machine does not disturb the test and the view needs no input focus.
  plUiCanvasComponent* pCanvas = GetCanvas();
  if (m_bScripted != cvar_FpsDebugIgnoreDevices.GetValue())
  {
    m_bScripted = cvar_FpsDebugIgnoreDevices;
    if (!m_bInjecting)
      pCanvas->SetInputInjectionEnabled(m_bScripted);
  }

  m_bScriptedAccept = false;
  m_iScriptedTab = 0;

  if (!cvar_FpsDebugKey.GetValue().IsEmpty())
  {
    plHybridArray<plStringView, 4> words;
    const plString sWords = cvar_FpsDebugKey.GetValue();
    sWords.GetView().Split(false, words, " ");

    plGameState* pState = GetGameState();

    if (!m_bHosted && !m_Flow.IsOpen())
    {
      // this menu shows nothing: it only opens the pause menu, whose own menu takes the other words
      bool bPause = false;
      for (plStringView sWord : words)
        bPause |= sWord == "pause";

      if (bPause && pState != nullptr)
      {
        cvar_FpsDebugKey = "";
        if (!pState->IsPaused())
          pState->OpenPauseMenu();
      }
    }
    else
    {
      cvar_FpsDebugKey = "";

      for (plStringView sWord : words)
      {
        if (sWord == "up")
          pCanvas->InjectNavAction(plUiNavAction::Up);
        else if (sWord == "down")
          pCanvas->InjectNavAction(plUiNavAction::Down);
        else if (sWord == "left")
          pCanvas->InjectNavAction(plUiNavAction::Left);
        else if (sWord == "right")
          pCanvas->InjectNavAction(plUiNavAction::Right);
        else if (sWord == "accept")
        {
          pCanvas->InjectNavAction(plUiNavAction::Accept);
          m_bScriptedAccept = true;
        }
        else if (sWord == "cancel")
          pCanvas->InjectNavAction(plUiNavAction::Cancel);
        else if (sWord == "tabl" || sWord == "tabr")
          m_iScriptedTab = sWord == "tabl" ? -1 : 1;
        else if (sWord == "pause" && pState != nullptr)
          pState->ClosePauseMenu();
        else
          plInputManager::InjectInputSlotValue(sWord, 1.0f); // an input slot, pressed for a frame: keyboard_g
      }
    }
  }

  if (!m_bSettingsOpen || !m_Flow.GetDialog().IsEmpty() || m_iListenRow >= 0 || (m_bInjecting && !m_bScripted))
    return;

  const plInt32 iTab = m_iScriptedTab != 0 ? m_iScriptedTab : (Pressed(s_szInputSet, "TabRight") ? 1 : (Pressed(s_szInputSet, "TabLeft") ? -1 : 0));
  if (iTab != 0)
  {
    SetTab(s_Tabs[plFpsMenuTabs::Step(plMakeArrayPtr(s_Tabs), m_sTab, iTab)]);
    PlaySound(m_hMoveSound);
    return;
  }

  // Left and right reach a row through its slider (see UpdateSettings). Accept is not a slider's business: on a
  // row that is not a plain button it moves on to the next option.
  if (!m_bScriptedAccept && !Pressed("UiNav", "Accept"))
    return;

  const plFpsSettingRow* pRow = plFpsSettingsModel::FindRow(pCanvas->GetFocusedElementName());
  if (pRow != nullptr && pRow->m_Kind != plFpsSettingKind::Slider && pRow->m_Kind != plFpsSettingKind::Action)
    StepRow(*pRow, 1);
}

void plFpsMenuComponent::WantFocus()
{
  m_bWantFocus = true;
  m_FocusRequested = plTime::Now();
}

bool plFpsMenuComponent::IsDialogOpen() const
{
  if (!m_Flow.GetDialog().IsEmpty())
    return true;

  // the pause menu asks before it leaves the match: a dialog of its own document
  return m_bHosted && m_pBoard != nullptr && BoardText(*m_pBoard, "Menu_PausePage") == "ConfirmExit";
}

bool plFpsMenuComponent::CanHaveFocus(const plUiCanvasComponent& canvas, const plVec2& vViewport, plStringView sElement) const
{
  if (sElement.IsEmpty() || IsPointerOnly(sElement))
    return false;

  plHybridArray<plUiFocusable, 32> focusables;
  canvas.CollectFocusables(vViewport, focusables);

  // A dialog keeps the focus: of everything on screen, only what is drawn after its veil can have it.
  bool bVeil = false;
  bool bAfterVeil = false;

  for (const plUiFocusable& focusable : focusables)
  {
    const plString& sName = focusable.m_pElement->m_sName;

    if (sName.StartsWith("Veil"))
    {
      bVeil = true;
      bAfterVeil = false;
    }
    else if (sName == sElement)
    {
      bAfterVeil = true;
    }
  }

  return !bVeil || bAfterVeil;
}

plStringView plFpsMenuComponent::FocusDefault(plUiCanvasComponent& ref_canvas, const plVec2& vViewport)
{
  plHybridArray<plUiFocusable, 32> focusables;
  ref_canvas.CollectFocusables(vViewport, focusables);

  // The last default drawn is the one on top: a dialog's button over the page's first row. Nothing under a
  // dialog's veil may have the focus, so a dialog without a default starts at its first control.
  const plUiElement* pDefault = nullptr;
  const plUiElement* pFirstInDialog = nullptr;
  bool bVeil = false;

  for (const plUiFocusable& focusable : focusables)
  {
    const plUiElement* pElement = focusable.m_pElement;

    if (pElement->m_sName.StartsWith("Veil"))
    {
      bVeil = true;
      pDefault = nullptr;
      pFirstInDialog = nullptr;
      continue;
    }

    if (focusable.m_iItemIndex >= 0 || pElement->m_sName.IsEmpty() || IsPointerOnly(pElement->m_sName))
      continue;

    if (bVeil && pFirstInDialog == nullptr)
      pFirstInDialog = pElement;

    if (pElement->m_bDefaultFocus)
      pDefault = pElement;
  }

  if (pDefault == nullptr)
    pDefault = pFirstInDialog;

  if (pDefault != nullptr && ref_canvas.FocusElement(pDefault->m_sName, vViewport))
    return pDefault->m_sName;

  return plStringView();
}

void plFpsMenuComponent::UpdateFocus()
{
  plUiCanvasComponent* pCanvas = GetCanvas();

  plVec2 vViewport(1920.0f, 1080.0f);
  for (const plViewHandle& hView : plRenderWorld::GetMainViews())
  {
    plView* pView = nullptr;
    if (plRenderWorld::TryGetView(hView, pView) && pView->GetWorld() == GetWorld())
    {
      const plRectFloat& rect = pView->GetViewport();
      if (rect.width > 0.0f && rect.height > 0.0f)
        vViewport.Set(rect.width, rect.height);
      break;
    }
  }

  // Where the focus is: a screen, a page of the settings, a page of the pause menu. A dialog belongs to the place
  // it is over.
  plStringBuilder sPlaceName;
  if (m_bHosted)
  {
    const plSharedPtr<plBlackboard> pPause = plBlackboard::FindGlobal(plTempHashedString("Pause"));
    const plString sPage = pPause != nullptr ? BoardText(*pPause, "Pause_Page") : plString();

    if (sPage != BoardText(*m_pBoard, "Menu_PausePage"))
    {
      m_pBoard->SetEntryValue("Menu_PausePage", sPage);

      // the pause menu loads on its own: this level again (Restart), or the menu once the player confirmed leaving
      SetLoadingTitle(sPage == "ConfirmExit" ? plStringView("Main menu") : m_sLevelName.GetView());
    }

    sPlaceName = sPage == "ConfirmExit" ? plStringView("Menu") : sPage.GetView();
  }
  else
  {
    sPlaceName = m_Flow.GetScreen();
  }

  if (IsSettingsOpen())
    sPlaceName.Append(".", m_sTab);

  const plString sPlace = sPlaceName;
  const bool bDialog = IsDialogOpen();
  const plUInt32 uiDepth = m_Flow.GetDepth();
  const plUInt32 uiRevision = m_Flow.GetRevision();

  if (sPlace != m_sFocusPlace || bDialog != m_bFocusDialog || uiRevision != m_uiPublishedRevision)
  {
    // Back where the player came from (a dialog closed, a screen was left): the focus returns to what it was on.
    // Whatever opens starts at its default element, the pause menu included every time it comes up.
    bool bBack = false;
    if (sPlace == m_sFocusPlace)
      bBack = m_bFocusDialog && !bDialog;
    else if (m_bHosted)
      bBack = sPlace == "Menu" && m_sFocusPlace.StartsWith("Settings");
    else
      bBack = uiDepth < m_uiFocusDepth;

    m_sReturnFocus.Clear();
    if (bBack)
    {
      m_PlaceFocus.TryGetValue(sPlace, m_sReturnFocus);
    }
    else if (!m_sStartFocus.IsEmpty())
    {
      m_sReturnFocus = m_sStartFocus;
      m_sStartFocus.Clear();
    }

    m_sFocusPlace = sPlace;
    m_bFocusDialog = bDialog;
    m_uiFocusDepth = uiDepth;
    m_uiPublishedRevision = uiRevision;
    WantFocus();
  }

  const plString sHovered = BoardText(*m_pBoard, "Ui_Hovered");
  plString sFocused = pCanvas->GetFocusedElementName();
  bool bOwnMove = false;

  if (m_iListenRow >= 0)
  {
    // nothing moves while a key is being bound
  }
  else if (m_bWantFocus && IsVeilShown(*pCanvas, vViewport) != bDialog && plTime::Now() - m_FocusRequested < plTime::MakeFromSeconds(0.3))
  {
    // The canvas shows and hides a dialog a frame after the flow opened or closed it. Until the two agree, what is
    // on screen is the old state and the focus waits: for a moment only, as a document may do without a veil.
  }
  else if (m_bWantFocus || sFocused.IsEmpty())
  {
    // An open menu always has the focus somewhere. The canvas drops the focus when its document changes, a focus
    // set in that same frame included, so this runs again until the focus stays.
    plStringView sTarget = m_bWantFocus ? m_sReturnFocus.GetView() : m_sKeptFocus.GetView();

    if (!CanHaveFocus(*pCanvas, vViewport, sTarget) || !pCanvas->FocusElement(sTarget, vViewport))
      sTarget = FocusDefault(*pCanvas, vViewport);

    if (!sTarget.IsEmpty())
    {
      m_bWantFocus = false;
      sFocused = sTarget;
      bOwnMove = true;
    }
    else if (plTime::Now() - m_FocusRequested > plTime::MakeFromSeconds(3.0))
    {
      // nothing here can have the focus
      m_bWantFocus = false;
    }
  }
  else if (!sHovered.IsEmpty() && m_sHoverFollowed != sHovered && !IsPointerOnly(sHovered) && !cvar_FpsDebugIgnoreDevices)
  {
    // The focus follows the pointer, so the highlight is where the player looks: once for every element the pointer
    // comes to, so the keys can move on from there. Over a row's step buttons the row itself has the focus.
    const plStringView sTarget = WithoutStepSuffix(sHovered);

    if (sTarget != sFocused && pCanvas->FocusElement(sTarget, vViewport))
      sFocused = sTarget;
  }

  m_sHoverFollowed = sHovered;

  // What the canvas moved the focus to on its own (a key, a click) has to be something that may have it.
  if (!sFocused.IsEmpty() && sFocused != m_sKeptFocus)
  {
    const plString sTarget = WithoutStepSuffix(sFocused);

    if (CanHaveFocus(*pCanvas, vViewport, sTarget))
    {
      if (sTarget != sFocused)
        pCanvas->FocusElement(sTarget, vViewport);

      m_sKeptFocus = sTarget;
    }
    else if (!CanHaveFocus(*pCanvas, vViewport, m_sKeptFocus) || !pCanvas->FocusElement(m_sKeptFocus, vViewport))
    {
      WantFocus();
    }

    sFocused = pCanvas->GetFocusedElementName();
  }

  if (!bDialog && !sFocused.IsEmpty() && sFocused == m_sKeptFocus)
    m_PlaceFocus[sPlace] = m_sKeptFocus;

  const plString sActive = !sFocused.IsEmpty() ? sFocused : sHovered;
  if (sActive != m_sLastActive)
  {
    if (!bOwnMove && !sActive.IsEmpty() && !m_sLastActive.IsEmpty() && (m_Flow.IsOpen() || m_bHosted))
      PlaySound(m_hMoveSound);

    m_sLastActive = sActive;
  }

  if (sActive.IsEmpty())
    return;

  // the mode under the focus is the selected one
  if (plStringView sMode = sActive; sMode.TrimWordStart("Mode"))
  {
    plInt32 iMode = 0;
    if (plConversionUtils::StringToInt(sMode, iMode).Succeeded())
      SelectMode(iMode, false);
  }

  // the settings row the description panel is about
  const plStringView sRow = WithoutStepSuffix(sActive);

  if (plFpsSettingsModel::FindRow(sRow) != nullptr)
    m_sFocusRow = sRow;
  else if (sActive.StartsWith("Bind"))
    m_sFocusRow = "Bind";
}

void plFpsMenuComponent::TakePauseKey(bool bTake)
{
  if (bTake == m_bPauseKeyTaken)
    return;

  plGameState* pState = GetGameState();
  if (pState == nullptr || !pState->GetStartupConfig().m_bPauseEnabled)
    return;

  m_bPauseKeyTaken = bTake;

  if (bTake)
  {
    plInputManager::RemoveInputAction("Pause", "Toggle");
    return;
  }

  // back to how the game state set it up: Escape and Start open the pause menu
  plInputActionConfig cfg;
  cfg.m_bApplyTimeScaling = false;
  cfg.m_sInputSlotTrigger[0] = plInputSlot_KeyEscape;
  cfg.m_sInputSlotTrigger[1] = plInputSlot_Controller0_ButtonStart;
  plInputManager::SetInputActionConfig("Pause", "Toggle", cfg, false);
}

void plFpsMenuComponent::UpdateCursor()
{
  const bool bOpen = m_Flow.IsOpen() && !m_bHosted;

  if (bOpen != m_bCountedOpen)
  {
    m_bCountedOpen = bOpen;

    plFpsWorldModule* pModule = GetWorld()->GetOrCreateModule<plFpsWorldModule>();
    if (bOpen)
      pModule->AddOpenMenu();
    else
      pModule->RemoveOpenMenu();
  }

  if (m_bHosted)
    return;

  // A main menu or a match result has no game to pause: Escape is Back here, not the pause menu.
  TakePauseKey(bOpen);
  if (plGameState* pState = GetGameState(); bOpen && pState != nullptr && pState->IsPaused())
    pState->ClosePauseMenu();

  for (plInputDevice* pDevice = plInputDevice::GetFirstInstance(); pDevice != nullptr; pDevice = pDevice->GetNextInstance())
  {
    plInputDeviceMouseKeyboard* pMouse = plDynamicCast<plInputDeviceMouseKeyboard*>(pDevice);
    if (pMouse == nullptr)
      continue;

    if (bOpen)
    {
      // something may hide it again after this menu came up (a boot screen handing over)
      if (!pMouse->GetShowMouseCursor() || pMouse->GetClipMouseCursor() != plMouseCursorClipMode::NoClip)
      {
        if (!m_bCursorTaken)
        {
          m_bCursorTaken = true;
          m_bCursorWasVisible = pMouse->GetShowMouseCursor();
          m_iCursorClip = pMouse->GetClipMouseCursor();
        }

        pMouse->SetShowMouseCursor(true);
        pMouse->SetClipMouseCursor(plMouseCursorClipMode::NoClip);
      }
    }
    else if (m_bCursorTaken)
    {
      pMouse->SetShowMouseCursor(m_bCursorWasVisible);
      pMouse->SetClipMouseCursor(static_cast<plMouseCursorClipMode::Enum>(m_iCursorClip));
    }
  }

  if (!bOpen)
    m_bCursorTaken = false;
}

//////////////////////////////////////////////////////////////////////////
// what the document binds to

void plFpsMenuComponent::PublishFlow()
{
  plBlackboard& board = *m_pBoard;

  board.SetEntryValue("Menu_Screen", plString(m_Flow.GetScreen()));
  board.SetEntryValue("Menu_Dialog", plString(m_Flow.GetDialog()));
  board.SetEntryValue("Menu_Tab", m_sTab);
  board.SetEntryValue("Menu_Hosted", m_bHosted);
  board.SetEntryValue("Menu_Version", m_sVersion);
  board.SetEntryValue("Menu_Focus", m_sFocusRow);

  const plInputBindings* pBindings = GetBindings();
  board.SetEntryValue("Menu_Pad", pBindings != nullptr && pBindings->GetActiveScheme() == plInputScheme::Gamepad);
}

plDynamicArray<plString> plFpsMenuComponent::GetSelectedDifficulties() const
{
  plDynamicArray<plString> names;

  if (m_iMode < 0 || m_iMode >= static_cast<plInt32>(m_Modes.GetCount()) || m_Modes[m_iMode].m_sGameMode.IsEmpty())
    return names;

  // the entry's mode as the session would run it (its Based On chain applied)
  const plString& sMode = m_Modes[m_iMode].m_sGameMode;
  if (m_sDifficultyModeCache != sMode)
  {
    m_sDifficultyModeCache = sMode;
    m_DifficultyCache.Clear();

    if (plUniquePtr<plFpsGameMode> pMode = plFpsGameModes::CreateMode(sMode))
    {
      for (const plFpsDifficulty& d : pMode->m_Difficulties)
        m_DifficultyCache.PushBack(d.m_sName);

      m_sDifficultyDefaultCache = pMode->m_sDefaultDifficulty;
    }
  }

  names = m_DifficultyCache;
  return names;
}

plString plFpsMenuComponent::GetShownDifficulty(const plDynamicArray<plString>& names) const
{
  // the session's choice when this mode has it, else the mode's default, else the first
  const plStringView sChosen = plFpsGameSession::Get().GetDifficulty();
  for (const plString& sName : names)
  {
    if (sName.IsEqual_NoCase(sChosen))
      return sName;
  }

  for (const plString& sName : names)
  {
    if (sName.IsEqual_NoCase(m_sDifficultyDefaultCache))
      return sName;
  }

  return names.IsEmpty() ? plString() : names[0];
}

void plFpsMenuComponent::PublishModes()
{
  plBlackboard& board = *m_pBoard;
  plStringBuilder sEntry;

  for (plUInt32 i = 0; i < s_uiMaxModes; ++i)
  {
    const plFpsMenuMode* pMode = i < m_Modes.GetCount() ? &m_Modes[i] : nullptr;

    auto set = [&](const char* szWhat, const plVariant& value)
    {
      sEntry.SetFormat("Menu_Mode{}_{}", i, szWhat);
      board.SetEntryValue(sEntry.GetView(), value);
    };

    set("Shown", pMode != nullptr);
    set("Name", pMode != nullptr ? pMode->m_sName : plString());
    set("Line", pMode != nullptr ? pMode->m_sDescription : plString());
    set("Tag", plString(pMode != nullptr && pMode->m_bAvailable ? "READY" : "PLANNED"));
    set("Ready", pMode != nullptr && pMode->m_bAvailable);
    set("Locked", pMode != nullptr && !pMode->m_bAvailable);
    set("Selected", pMode != nullptr && static_cast<plInt32>(i) == m_iMode);
  }

  const plFpsMenuMode* pSelected = (m_iMode >= 0 && m_iMode < static_cast<plInt32>(m_Modes.GetCount())) ? &m_Modes[m_iMode] : nullptr;

  board.SetEntryValue("Menu_Mode", m_iMode);
  board.SetEntryValue("Menu_ModeName", pSelected != nullptr ? pSelected->m_sName : plString());
  board.SetEntryValue("Menu_ModeReady", pSelected != nullptr && pSelected->m_bAvailable);
  board.SetEntryValue("Menu_ModeLocked", pSelected != nullptr && !pSelected->m_bAvailable);
  board.SetEntryValue("Menu_ModeNeeds", pSelected != nullptr ? pSelected->m_sLockedText : plString());

  // the difficulty the selected entry plays at; Menu_Difficulty_Next / _Previous change it
  {
    const plDynamicArray<plString> names = GetSelectedDifficulties();
    board.SetEntryValue("Menu_HasDifficulty", !names.IsEmpty());
    board.SetEntryValue("Menu_Difficulty", names.IsEmpty() ? plString() : GetShownDifficulty(names));

    plStringBuilder sAll;
    for (const plString& sName : names)
      sAll.AppendWithSeparator(" \xC2\xB7 ", sName);
    board.SetEntryValue("Menu_Difficulties", plString(sAll));
  }

  for (plUInt32 i = 0; i < 3; ++i)
  {
    plString sLabel, sValue;

    if (pSelected != nullptr && pSelected->m_bAvailable && i < pSelected->m_Facts.GetCount())
    {
      // "Map: The Range"
      const plStringView sFact = pSelected->m_Facts[i];
      if (const char* szColon = sFact.FindSubString(":"))
      {
        sLabel = plStringView(sFact.GetStartPointer(), szColon);
        plStringView sRest(szColon + 1, sFact.GetEndPointer());
        sRest.Trim(" ");
        sValue = sRest;
      }
      else
      {
        sValue = sFact;
      }
    }

    sEntry.SetFormat("Menu_ModeFact{}Label", i + 1);
    board.SetEntryValue(sEntry.GetView(), sLabel);
    sEntry.SetFormat("Menu_ModeFact{}Value", i + 1);
    board.SetEntryValue(sEntry.GetView(), sValue);
  }
}

void plFpsMenuComponent::PublishSettings()
{
  plBlackboard& board = *m_pBoard;
  plStringBuilder sEntry;

  const plArrayPtr<const plFpsSettingRow> rows = plFpsSettingsModel::GetRows();
  m_PublishedPositions.SetCount(rows.GetCount());

  for (plUInt32 uiRow = 0; uiRow < rows.GetCount(); ++uiRow)
  {
    const plFpsSettingRow& row = rows[uiRow];
    const plVariantDictionary& values = ValuesOf(row);

    sEntry.Set("Set_", row.m_szId);
    board.SetEntryValue(sEntry.GetView(), plFpsSettingsModel::Format(row, m_Context, values));

    sEntry.Set("Set_", row.m_szId, "_Off");
    board.SetEntryValue(sEntry.GetView(), !plFpsSettingsModel::GetUnavailableReason(row, m_Context, values).IsEmpty());

    if (row.m_Kind != plFpsSettingKind::Action)
    {
      // where the row's slider stands: at the value on a slider row, at rest on the others
      const float fPosition = row.m_Kind == plFpsSettingKind::Slider ? static_cast<float>(plFpsSettingsModel::GetFraction(row, values)) : s_fStepRest;
      m_PublishedPositions[uiRow] = fPosition;

      sEntry.Set("Set_", row.m_szId, "_N");
      board.SetEntryValue(sEntry.GetView(), fPosition);
    }

    if (row.m_Kind == plFpsSettingKind::Toggle)
    {
      sEntry.Set("Set_", row.m_szId, "_On");
      board.SetEntryValue(sEntry.GetView(), plFpsSettingsModel::GetNumber(row, values) > 0.5);
    }
  }

  const bool bLive = m_sTab == "Controls" || m_sTab == "Bindings";
  const bool bDirty = IsDraftDirty();

  board.SetEntryValue("Set_Live", bLive);
  board.SetEntryValue("Set_Dirty", bDirty && !bLive);
  board.SetEntryValue("Set_Clean", !bDirty || m_uiTransaction != 0);
  board.SetEntryValue("Set_State", plString(bLive ? "Saved as you change them" : (bDirty ? "Changes not applied" : "Nothing to apply")));

  // why the row under the focus cannot be changed, and where its value is kept
  plString sWhy, sKey, sSource;
  if (const plFpsSettingRow* pRow = plFpsSettingsModel::FindRow(m_sFocusRow))
  {
    sWhy = plFpsSettingsModel::GetUnavailableReason(*pRow, m_Context, ValuesOf(*pRow));
    sKey = pRow->m_szKey;
    sSource = pRow->m_Source == plFpsSettingSource::ControlValue ? "Saved with your bindings as you change it." : "Game settings. Saved for you when you apply.";

    if (pRow->m_Kind == plFpsSettingKind::Quality)
      sKey = "Quality.Overrides";

    // the engine's one line about HDR belongs to the HDR row whether it is available or not
    if (plStringView(pRow->m_szId) == "Display_HDR" && sWhy.IsEmpty())
      sWhy = m_Context.m_sHdrStatus;
  }
  else if (m_sFocusRow == "Bind")
  {
    sKey = "the input action map";
    sSource = "Saved with your bindings as you change it.";
  }

  board.SetEntryValue("Set_FocusWhy", sWhy);
  board.SetEntryValue("Set_FocusHasWhy", !sWhy.IsEmpty());
  board.SetEntryValue("Set_FocusKey", sKey);
  board.SetEntryValue("Set_FocusSource", sSource);
}

void plFpsMenuComponent::PublishBindings()
{
  if (m_pBoard == nullptr)
    return;

  plBlackboard& board = *m_pBoard;
  plStringBuilder sEntry;

  // one slot per action, as many as the document has rows for
  for (plUInt32 i = 0; i < s_uiMaxBinds; ++i)
  {
    const BindRow* pBind = i < m_Binds.GetCount() ? &m_Binds[i] : nullptr;
    const bool bListenKey = m_iListenRow == static_cast<plInt32>(i) && !m_bListenPad;
    const bool bListenPad = m_iListenRow == static_cast<plInt32>(i) && m_bListenPad;

    auto set = [&](const char* szWhat, const plVariant& value)
    {
      sEntry.SetFormat("Bind{}_{}", i, szWhat);
      board.SetEntryValue(sEntry.GetView(), value);
    };

    set("Shown", pBind != nullptr);
    set("Label", pBind != nullptr ? pBind->m_sLabel : plString());
    set("Key", plString(pBind == nullptr ? "" : (bListenKey ? "Press a key" : (pBind->m_sKey.IsEmpty() ? "Not set" : pBind->m_sKey.GetData()))));
    set("Pad", plString(pBind == nullptr ? "" : (bListenPad ? "Press a button" : (pBind->m_sPad.IsEmpty() ? "Not set" : pBind->m_sPad.GetData()))));
    set("KeyLocked", pBind == nullptr || !pBind->m_bKeyEditable);
    set("PadLocked", pBind == nullptr || !pBind->m_bPadEditable);
    set("KeyListen", bListenKey);
    set("PadListen", bListenPad);
  }

  board.SetEntryValue("Bind_Listening", m_iListenRow >= 0);
}

void plFpsMenuComponent::PublishMatch()
{
  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  if (pModule == nullptr)
    return;

  const plFpsGameMode* pMode = pModule->GetActiveMode();
  if (pMode == nullptr || pMode->GetPhase() == plFpsMatchPhase::None)
    return;

  const plSharedPtr<plBlackboard> pBoard = plBlackboard::GetOrCreateGlobal(plMakeHashedString("FpsMatch"));
  plStringBuilder s;

  if (const plFpsPlayerComponent* pPlayer = pModule->FindPlayer(0))
  {
    pBoard->SetEntryValue("Match_Score", pPlayer->m_iScore);
    pBoard->SetEntryValue("Match_Kills", pPlayer->m_iKills);
    pBoard->SetEntryValue("Match_Deaths", pPlayer->m_iDeaths);
  }

  const plUInt32 uiWaves = pMode->GetWaveCount();
  s.SetFormat("{} / {}", plMath::Clamp<plInt32>(pMode->GetCurrentWave(), 0, uiWaves), uiWaves);
  pBoard->SetEntryValue("Match_Wave", plString(s));
  pBoard->SetEntryValue("Match_HasWaves", uiWaves > 0);
  pBoard->SetEntryValue("Match_Objective", pMode->GetObjectiveText());

  // the wave with what is left of it, for a pause page
  if (!pMode->IsMatchOver() && pMode->GetCurrentWave() > 0)
    s.AppendFormat(" \xC2\xB7 {} left", pMode->GetEnemiesLeft());
  pBoard->SetEntryValue("Match_WaveState", plString(s));

  // what is being played and where, in capitals as the line over a headline is set: "WAVES · THE RANGE"
  s = pMode->m_sDisplayName;

  if (!m_sLevelName.IsEmpty())
    s.AppendWithSeparator(" \xC2\xB7 ", m_sLevelName);

  s.ToUpper();
  pBoard->SetEntryValue("Match_Place", plString(s));

  const bool bOver = pMode->IsMatchOver();
  const bool bWon = pMode->HavePlayersWon();
  pBoard->SetEntryValue("Match_Over", bOver);
  pBoard->SetEntryValue("Match_Won", bOver && bWon);
  pBoard->SetEntryValue("Match_Lost", bOver && !bWon);
  // the headline of the result screen, in capitals as menu headlines are set
  s = !bOver ? "" : (bWon ? pMode->GetResultText().GetData() : "Defeated");
  s.ToUpper();
  pBoard->SetEntryValue("Match_Title", plString(s));
  pBoard->SetEntryValue("Match_Reason", pMode->GetResultText());
}
