#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Core/FpsGameWorldModule.h>

#include <Core/Input/DeviceTypes/MouseKeyboard.h>
#include <Core/Input/InputManager.h>
#include <Core/ResourceManager/ResourceManager.h>
#include <Foundation/Configuration/CVar.h>
#include <Foundation/Utilities/Stats.h>
#include <FpsPlugin/Core/FpsScriptedInput.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsGameFramework/Menu/FpsMenuComponent.h>
#include <FpsGameFramework/Menu/FpsMenuNavigation.h>
#include "FpsMenuInternal.h"
#include <GameEngine/Configuration/GameSettings.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <GameEngine/GameState/GameState.h>
#include <GameUiPlugin/Components/UiCanvasComponent.h>
#include <GameUiPlugin/Elements/UiElements.h>
#include <GameUiPlugin/Resources/UiDocumentResource.h>
#include <RendererCore/Pipeline/View.h>
#include <RendererCore/RenderWorld/RenderWorld.h>


plCVarString cvar_FpsDebugKey("Fps.Debug.Key", "", plCVarFlags::None, "Scripted menu tests: input slots to press once, separated by spaces (keyboard_down keyboard_return keyboard_escape keyboard_q ...). A menu clears it when it has pressed them.");

namespace
{
  constexpr const char* s_szInputSet = "FpsMenu";
  const plStringView s_Tabs[] = {"Controls"_plsv, "Bindings"_plsv, "Display"_plsv, "Graphics"_plsv, "Audio"_plsv, "Accessibility"_plsv};

  bool Pressed(const char* szSet, const char* szAction)
  {
    return plInputManager::GetInputActionState(szSet, szAction) == plKeyState::Pressed;
  }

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

void plFpsMenuNavigation::Reset()
{
  WantFocus();
  m_sReturnFocus.Clear();
  m_sKeptFocus.Clear();
  m_PlaceFocus.Clear();
  m_sFocusPlace.Clear();
  m_bFocusDialog = false;
  m_uiFocusDepth = 0;
  m_sHoverFollowed.Clear();
  m_bOriginalDocumentKnown = false;
  m_bDocumentSet = false;
  m_sShownDocument.Clear();
}

void plFpsMenuNavigation::RestoreCursor()
{
  if (!m_bCursorTaken)
    return;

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

bool plFpsMenuNavigation::IsPointerOnly(plStringView sElement)
{
  return sElement.StartsWith("Veil") || sElement.StartsWith("Hint_");
}

plStringView plFpsMenuNavigation::WithoutStepSuffix(plStringView sElement)
{
  if (sElement.EndsWith("_Inc") || sElement.EndsWith("_Dec"))
    return plStringView(sElement.GetStartPointer(), sElement.GetElementCount() - 4);

  return sElement;
}

plString plFpsMenuNavigation::BoardText(const plBlackboard& board, plStringView sEntry)
{
  const plVariant value = board.GetEntryValue(plTempHashedString(sEntry));
  return value.IsA<plString>() ? value.Get<plString>() : (value.IsA<plHashedString>() ? plString(value.Get<plHashedString>().GetView()) : plString());
}

void plFpsMenuNavigation::UpdateDocument(plFpsMenuComponent& host)
{
  plUiCanvasComponent* pCanvas = host.GetCanvas();

  if (!m_bOriginalDocumentKnown)
  {
    // what the canvas was authored with (on a hosted menu: the engine's pause document) shows whenever no screen
    // of this menu has a document of its own
    m_bOriginalDocumentKnown = true;
    m_sOriginalDocument = plFpsUtils::GetResourceId(pCanvas->GetUiDocument());
  }

  const bool bSettings = host.m_bHosted ? host.m_Settings.IsSettingsOpen(host) : host.m_Flow.GetScreen() == "Settings";

  plStringBuilder sScreen;
  if (bSettings)
  {
    sScreen.Set("Settings.", host.m_Settings.m_sTab);
    if (host.FindDocument(sScreen).IsEmpty())
      sScreen = "Settings";
  }
  else if (!host.m_bHosted)
  {
    sScreen = host.m_Flow.GetScreen();
  }

  plStringView sDocument = host.FindDocument(sScreen);
  if (sDocument.IsEmpty())
    sDocument = m_sOriginalDocument;

  if (m_sShownDocument == sDocument && m_bDocumentSet)
    return;

  m_bDocumentSet = true;
  m_sShownDocument = sDocument;

  pCanvas->SetUiDocument(sDocument.IsEmpty() ? plUiDocumentResourceHandle() : plResourceManager::LoadResource<plUiDocumentResource>(sDocument));

  WantFocus();
}

void plFpsMenuNavigation::GoBack(plFpsMenuComponent& host)
{
  host.PlaySound(host.m_hBackSound);

  if (host.m_Rebind.m_iListenRow >= 0)
  {
    host.m_Rebind.CancelRebind(host);
    return;
  }

  const plStringView sDialog = host.m_Flow.GetDialog();

  // Back answers the display question with the safe choice
  if (sDialog == "KeepDisplay")
  {
    if (plGameSettings* pSettings = FpsMenuDetail::GetSettings(); pSettings != nullptr && host.m_Settings.m_uiTransaction != 0)
      pSettings->Revert(host.m_Settings.m_uiTransaction);
    return;
  }

  if (host.m_Flow.CloseDialog())
    return;

  if (host.m_Settings.IsSettingsOpen(host))
  {
    if (host.m_Settings.IsDraftDirty() && host.m_Settings.m_uiTransaction == 0)
      host.m_Flow.Ask("ApplyChanges");
    else
      LeaveSettingsScreen(host);

    return;
  }

  if (host.m_bHosted)
  {
    // a page of the pause menu itself: Back takes its question back, or resumes the game
    host.RequestOfPauseMenu(BoardText(*host.m_pBoard, "Menu_PausePage") == "ConfirmExit" ? "Pause_Cancel" : "Pause_Resume");
    return;
  }

  // the result of a match is left through its buttons
  if (host.m_bResultShown && host.m_Flow.GetDepth() <= 1)
    return;

  host.m_Flow.Back();
}

void plFpsMenuNavigation::LeaveSettingsScreen(plFpsMenuComponent& host)
{
  if (!host.m_bHosted)
  {
    host.m_Flow.Back();
    return;
  }

  plGameState* pState = host.GetGameState();
  if (pState == nullptr || !host.m_Settings.IsSettingsOpen(host))
    return;

  // The engine's pause menu has no request that leaves its settings page. Opening it anew puts it on its first
  // page; the menu that is hosted there next starts on the item that led to the settings.
  if (plFpsGameWorldModule* pModule = host.GetWorld()->GetModule<plFpsGameWorldModule>())
    m_PlaceFocus.TryGetValue("Menu", pModule->m_sPauseMenuFocus);

  pState->ClosePauseMenu();
  pState->OpenPauseMenu();
}

void plFpsMenuNavigation::ForwardPauseRequests(plFpsMenuComponent& host)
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
    if (host.m_pBoard->HasEntry(sEntry))
    {
      bAsked = host.m_pBoard->GetEntryValue(sEntry).ConvertTo<bool>();
      host.m_pBoard->RemoveEntry(sEntry);
    }

    if (bAsked || !pPause->HasEntry(sEntry))
      pPause->SetEntryValue(sEntry, bAsked);
  }
}

void plFpsMenuNavigation::PublishDebugStats(plFpsMenuComponent& host)
{
  // a level's own menu and the one on the pause canvas can be up at the same time
  const char* szPrefix = host.m_bHosted ? "Fps/PauseMenu/" : "Fps/Menu/";
  plStringBuilder sName;

  auto set = [&](const char* szWhat, const plVariant& value)
  {
    sName.Set(szPrefix, szWhat);
    plStats::SetStat(sName, value);
  };

  set("Screen", plString(host.m_Flow.GetScreen()));
  set("Dialog", plString(host.m_Flow.GetDialog()));
  set("Tab", host.m_Settings.m_sTab);
  set("Document", m_sShownDocument);
  set("Focused", plString(host.GetCanvas()->GetFocusedElementName()));
  set("Hovered", BoardText(*host.m_pBoard, "Ui_Hovered"));
  set("FocusRow", host.m_Settings.m_sFocusRow);
  set("Mode", host.m_iMode);
  set("SettingsOpen", host.m_Settings.m_bSettingsOpen);
  set("Dirty", host.m_Settings.IsDraftDirty());

  // the settings that differ from the applied ones
  plStringBuilder sDirty;
  for (auto it = host.m_Settings.m_Draft.GetIterator(); it.IsValid(); ++it)
  {
    const plVariant* pApplied = host.m_Settings.m_Confirmed.GetValue(it.Key());
    if (pApplied == nullptr || *pApplied != it.Value())
      sDirty.AppendWithSeparator(" ", it.Key());
  }
  set("DirtyKeys", plString(sDirty));

  const plGameState* pState = host.GetGameState();
  set("Paused", pState != nullptr && pState->IsPaused());
  set("GameState", plString(pState != nullptr ? pState->GetDynamicRTTI()->GetTypeName() : plStringView("none")));
  if (const plSharedPtr<plBlackboard> pPause = plBlackboard::FindGlobal(plTempHashedString("Pause")); host.m_bHosted && pPause != nullptr)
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
  set("GameStateBusy", plString(pState == nullptr ? "" : (pState->IsLoadingFlowActive() ? "loading" : (pState->IsBootFlowActive() ? "boot" : (pState->GetMainWorld() == nullptr ? "no main world" : (pState->GetMainWorld() != host.GetWorld() ? "other main world" : ""))))));
  set("Toast", BoardText(*host.m_pBoard, "Menu_Toast"));
  set("Binds", host.m_Rebind.m_Binds.GetCount());

  if (const plFpsSettingRow* pRow = plFpsSettingsModel::FindRow(host.m_Settings.m_sFocusRow))
    set("FocusValue", plFpsSettingsModel::Format(*pRow, host.m_Settings.m_Context, host.m_Settings.ValuesOf(*pRow)));
}

void plFpsMenuNavigation::UpdateInput(plFpsMenuComponent& host)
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
  if (host.m_bHosted && Pressed(s_szInputSet, "PadStart"))
    host.HandleEvent("Menu_Back", -1);

  // Scripted tests (Fps.Debug.IgnoreDevices): the canvas takes its moves from Fps.Debug.Key instead of the devices,
  // so someone using the machine does not disturb the test and the view needs no input focus.
  plUiCanvasComponent* pCanvas = host.GetCanvas();
  if (m_bScripted != plFpsScriptedInput::IgnoresDevices())
  {
    m_bScripted = plFpsScriptedInput::IgnoresDevices();
    if (!host.m_Rebind.m_bInjecting)
      pCanvas->SetInputInjectionEnabled(m_bScripted);
  }

  m_bScriptedAccept = false;
  m_iScriptedTab = 0;

  if (!cvar_FpsDebugKey.GetValue().IsEmpty())
  {
    plHybridArray<plStringView, 4> words;
    const plString sWords = cvar_FpsDebugKey.GetValue();
    sWords.GetView().Split(false, words, " ");

    plGameState* pState = host.GetGameState();

    if (!host.m_bHosted && !host.m_Flow.IsOpen())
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

  if (!host.m_Settings.m_bSettingsOpen || !host.m_Flow.GetDialog().IsEmpty() || host.m_Rebind.m_iListenRow >= 0 || (host.m_Rebind.m_bInjecting && !m_bScripted))
    return;

  const plInt32 iTab = m_iScriptedTab != 0 ? m_iScriptedTab : (Pressed(s_szInputSet, "TabRight") ? 1 : (Pressed(s_szInputSet, "TabLeft") ? -1 : 0));
  if (iTab != 0)
  {
    host.m_Settings.SetTab(host, s_Tabs[plFpsMenuTabs::Step(plMakeArrayPtr(s_Tabs), host.m_Settings.m_sTab, iTab)]);
    host.PlaySound(host.m_hMoveSound);
    return;
  }

  // Left and right reach a row through its slider (see UpdateSettings). Accept is not a slider's business: on a
  // row that is not a plain button it moves on to the next option.
  if (!m_bScriptedAccept && !Pressed("UiNav", "Accept"))
    return;

  const plFpsSettingRow* pRow = plFpsSettingsModel::FindRow(pCanvas->GetFocusedElementName());
  if (pRow != nullptr && pRow->m_Kind != plFpsSettingKind::Slider && pRow->m_Kind != plFpsSettingKind::Action)
    host.m_Settings.StepRow(host, *pRow, 1);
}

void plFpsMenuNavigation::WantFocus()
{
  m_bWantFocus = true;
  m_FocusRequested = plTime::Now();
}

bool plFpsMenuNavigation::IsDialogOpen(const plFpsMenuComponent& host) const
{
  if (!host.m_Flow.GetDialog().IsEmpty())
    return true;

  // the pause menu asks before it leaves the match: a dialog of its own document
  return host.m_bHosted && host.m_pBoard != nullptr && BoardText(*host.m_pBoard, "Menu_PausePage") == "ConfirmExit";
}

bool plFpsMenuNavigation::CanHaveFocus(const plFpsMenuComponent& host, const plUiCanvasComponent& canvas, const plVec2& vViewport, plStringView sElement) const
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

plStringView plFpsMenuNavigation::FocusDefault(const plFpsMenuComponent& host, plUiCanvasComponent& ref_canvas, const plVec2& vViewport)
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

void plFpsMenuNavigation::UpdateFocus(plFpsMenuComponent& host)
{
  plUiCanvasComponent* pCanvas = host.GetCanvas();

  plVec2 vViewport(1920.0f, 1080.0f);
  for (const plViewHandle& hView : plRenderWorld::GetMainViews())
  {
    plView* pView = nullptr;
    if (plRenderWorld::TryGetView(hView, pView) && pView->GetWorld() == host.GetWorld())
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
  if (host.m_bHosted)
  {
    const plSharedPtr<plBlackboard> pPause = plBlackboard::FindGlobal(plTempHashedString("Pause"));
    const plString sPage = pPause != nullptr ? BoardText(*pPause, "Pause_Page") : plString();

    if (sPage != BoardText(*host.m_pBoard, "Menu_PausePage"))
    {
      host.m_pBoard->SetEntryValue("Menu_PausePage", sPage);

      // the pause menu loads on its own: this level again (Restart), or the menu once the player confirmed leaving
      host.SetLoadingTitle(sPage == "ConfirmExit" ? plStringView("Main menu") : host.m_sLevelName.GetView());
    }

    sPlaceName = sPage == "ConfirmExit" ? plStringView("Menu") : sPage.GetView();
  }
  else
  {
    sPlaceName = host.m_Flow.GetScreen();
  }

  if (host.m_Settings.IsSettingsOpen(host))
    sPlaceName.Append(".", host.m_Settings.m_sTab);

  const plString sPlace = sPlaceName;
  const bool bDialog = IsDialogOpen(host);
  const plUInt32 uiDepth = host.m_Flow.GetDepth();
  const plUInt32 uiRevision = host.m_Flow.GetRevision();

  if (sPlace != m_sFocusPlace || bDialog != m_bFocusDialog || uiRevision != host.m_uiPublishedRevision)
  {
    // Back where the player came from (a dialog closed, a screen was left): the focus returns to what it was on.
    // Whatever opens starts at its default element, the pause menu included every time it comes up.
    bool bBack = false;
    if (sPlace == m_sFocusPlace)
      bBack = m_bFocusDialog && !bDialog;
    else if (host.m_bHosted)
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
    host.m_uiPublishedRevision = uiRevision;
    WantFocus();
  }

  const plString sHovered = BoardText(*host.m_pBoard, "Ui_Hovered");
  plString sFocused = pCanvas->GetFocusedElementName();
  bool bOwnMove = false;

  if (host.m_Rebind.m_iListenRow >= 0)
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

    if (!CanHaveFocus(host, *pCanvas, vViewport, sTarget) || !pCanvas->FocusElement(sTarget, vViewport))
      sTarget = FocusDefault(host, *pCanvas, vViewport);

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
  else if (!sHovered.IsEmpty() && m_sHoverFollowed != sHovered && !IsPointerOnly(sHovered) && !plFpsScriptedInput::IgnoresDevices())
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

    if (CanHaveFocus(host, *pCanvas, vViewport, sTarget))
    {
      if (sTarget != sFocused)
        pCanvas->FocusElement(sTarget, vViewport);

      m_sKeptFocus = sTarget;
    }
    else if (!CanHaveFocus(host, *pCanvas, vViewport, m_sKeptFocus) || !pCanvas->FocusElement(m_sKeptFocus, vViewport))
    {
      WantFocus();
    }

    sFocused = pCanvas->GetFocusedElementName();
  }

  if (!bDialog && !sFocused.IsEmpty() && sFocused == m_sKeptFocus)
    m_PlaceFocus[sPlace] = m_sKeptFocus;

  const plString sActive = !sFocused.IsEmpty() ? sFocused : sHovered;
  if (sActive != host.m_Settings.m_sLastActive)
  {
    if (!bOwnMove && !sActive.IsEmpty() && !host.m_Settings.m_sLastActive.IsEmpty() && (host.m_Flow.IsOpen() || host.m_bHosted))
      host.PlaySound(host.m_hMoveSound);

    host.m_Settings.m_sLastActive = sActive;
  }

  if (sActive.IsEmpty())
    return;

  // the mode under the focus is the selected one
  if (plStringView sMode = sActive; sMode.TrimWordStart("Mode"))
  {
    plInt32 iMode = 0;
    if (plConversionUtils::StringToInt(sMode, iMode).Succeeded())
      host.SelectMode(iMode, false);
  }

  // the settings row the description panel is about
  const plStringView sRow = WithoutStepSuffix(sActive);

  if (plFpsSettingsModel::FindRow(sRow) != nullptr)
    host.m_Settings.m_sFocusRow = sRow;
  else if (sActive.StartsWith("Bind"))
    host.m_Settings.m_sFocusRow = "Bind";
}

void plFpsMenuNavigation::TakePauseKey(plFpsMenuComponent& host, bool bTake)
{
  if (bTake == m_bPauseKeyTaken)
    return;

  plGameState* pState = host.GetGameState();
  if (pState == nullptr || !pState->GetStartupConfig().m_bPauseEnabled)
    return;

  m_bPauseKeyTaken = bTake;

  if (bTake)
  {
    plInputManager::RemoveInputAction("Pause", "Toggle");
    return;
  }

  // Back to how the game state set it up: Escape and Start open the pause menu. The press that closed this page may still be
  // down and must not count for the new action, or it opens the menu again at once.
  plInputActionConfig cfg;
  cfg.m_bApplyTimeScaling = false;
  cfg.m_OnEnterArea = plInputActionConfig::RequireKeyUp;
  cfg.m_sInputSlotTrigger[0] = plInputSlot_KeyEscape;
  cfg.m_sInputSlotTrigger[1] = plInputSlot_Controller0_ButtonStart;
  plInputManager::SetInputActionConfig("Pause", "Toggle", cfg, false);
}

void plFpsMenuNavigation::UpdateCursor(plFpsMenuComponent& host)
{
  // The scene of this menu can outlive its turn: behind the loading screen of the next scene, and in the editor as long
  // as its document is open. The mouse pointer and the pause key belong to the scene the game is in.
  const plGameState* pActiveState = host.GetGameState();
  const bool bSceneInPlay = pActiveState == nullptr || (!pActiveState->IsLoadingFlowActive() && pActiveState->GetMainWorld() == host.GetWorld());
  const bool bOpen = host.m_Flow.IsOpen() && !host.m_bHosted && bSceneInPlay;

  if (bOpen != host.m_bCountedOpen)
  {
    host.m_bCountedOpen = bOpen;

    plFpsWorldModule* pModule = host.GetWorld()->GetOrCreateModule<plFpsWorldModule>();
    if (bOpen)
      pModule->AddOpenMenu();
    else
      pModule->RemoveOpenMenu();
  }

  if (host.m_bHosted)
    return;

  // A main menu or a match result has no game to pause: Escape is Back here, not the pause menu.
  TakePauseKey(host, bOpen);
  if (plGameState* pState = host.GetGameState(); bOpen && pState != nullptr && pState->IsPaused())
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

