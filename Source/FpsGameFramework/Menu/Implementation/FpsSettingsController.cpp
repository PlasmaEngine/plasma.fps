#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Core/FpsGameWorldModule.h>

#include <Foundation/System/Screen.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsGameFramework/Menu/FpsMenuComponent.h>
#include <FpsGameFramework/Menu/FpsSettingsController.h>
#include "FpsMenuInternal.h"
#include <GameEngine/Configuration/GameSettings.h>
#include <GameEngine/Configuration/InputBindings.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <GameEngine/GameState/GameState.h>
#include <GameUiPlugin/Components/UiCanvasComponent.h>

namespace
{
  constexpr float s_fStepRest = 0.25f;
} // namespace

void plFpsSettingsController::Reset()
{
  m_sStepHeld.Clear();
  m_bSettingsOpen = false;
}

void plFpsSettingsController::ShutdownCalibration()
{
  if (m_uiCalibrationStep != 0)
  {
    if (plGameSettings* pSettings = FpsMenuDetail::GetSettings())
      pSettings->SetHDRCalibrationStep(0);
    m_uiCalibrationStep = 0;
  }
}

bool plFpsSettingsController::HandleEvent(plFpsMenuComponent& host, plStringView sEvent)
{
  plStringView s = sEvent;
  if (s.TrimWordStart("Menu_Tab_"))
  {
    SetTab(host, s);
    return true;
  }
  if (s == "Set_Apply")
  {
    const bool bLeave = host.m_Flow.GetDialog() == "ApplyChanges";
    host.m_Flow.CloseDialog();
    ApplyDraft(host);
    m_bLeaveAfterApply = bLeave && m_uiTransaction != 0;
    return true;
  }
  if (s == "Set_Discard")
  {
    DiscardDraft();
    host.m_Flow.CloseDialog();
    host.m_Nav.LeaveSettingsScreen(host);
    return true;
  }
  if (s == "Set_Keep" || s == "Set_Revert")
  {
    if (plGameSettings* pSettings = FpsMenuDetail::GetSettings(); pSettings != nullptr && m_uiTransaction != 0)
    {
      if (s == "Set_Keep")
        pSettings->Confirm(m_uiTransaction);
      else
        pSettings->Revert(m_uiTransaction);
    }
    return true;
  }
  if (s == "Set_ResetPage")
  {
    ResetPage(host);
    return true;
  }
  if (s.TrimWordStart("Set_"))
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
        StepRow(host, *pRow, iDirection);
    }
    return true;
  }
  return false;
}

bool plFpsSettingsController::IsSettingsOpen(const plFpsMenuComponent& host) const
{
  if (host.m_bHosted)
  {
    const plSharedPtr<plBlackboard> pPause = plBlackboard::FindGlobal(plTempHashedString("Pause"));
    return pPause != nullptr && plFpsMenuNavigation::BoardText(*pPause, "Pause_Page") == "Settings";
  }

  return host.m_Flow.GetScreen() == "Settings";
}

bool plFpsSettingsController::IsDraftDirty() const
{
  return m_Draft != m_Confirmed;
}

plVariantDictionary& plFpsSettingsController::ValuesOf(const plFpsSettingRow& row)
{
  return row.m_Source == plFpsSettingSource::ControlValue ? m_Controls : m_Draft;
}

void plFpsSettingsController::RefreshContext(plFpsMenuComponent& host)
{
  PL_IGNORE_UNUSED(host);
  m_LastContextRefresh = plTime::Now();
  m_Context = plFpsSettingsContext();

  plGameSettings* pSettings = FpsMenuDetail::GetSettings();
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
      m_Context.m_Unsupported.Insert(FpsMenuDetail::Text(d, "Id"), FpsMenuDetail::Text(d, "Reason"));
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

void plFpsSettingsController::EnterSettings(plFpsMenuComponent& host)
{
  RefreshContext(host);

  // the settings open on their first page every time
  m_sTab = "Controls";
  m_bLeaveAfterApply = false;

  if (plGameSettings* pSettings = FpsMenuDetail::GetSettings(); pSettings != nullptr && m_uiTransaction == 0)
  {
    m_Confirmed = GetAppliedSettings(host);
    m_Draft = m_Confirmed;
  }

  m_Controls.Clear();
  if (const plInputBindings* pBindings = FpsMenuDetail::GetBindings())
  {
    for (const plFpsSettingRow& row : plFpsSettingsModel::GetRows())
    {
      if (row.m_Source == plFpsSettingSource::ControlValue)
        m_Controls.Insert(row.m_szKey, pBindings->GetValue(row.m_szKey, static_cast<float>(row.m_fDefault)));
    }
  }

  host.m_Rebind.RefreshBindings(host);

  m_sState.Clear();
  host.m_Nav.WantFocus();
}

void plFpsSettingsController::LeaveSettings(plFpsMenuComponent& host)
{
  host.m_Rebind.CancelRebind(host);

  // changes that were not applied are dropped, except while the display question is still up
  if (m_uiTransaction == 0 && IsDraftDirty())
    DiscardDraft();
}

void plFpsSettingsController::SetTab(plFpsMenuComponent& host, plStringView sTab)
{
  if (m_sTab == sTab)
    return;

  host.m_Rebind.CancelRebind(host);

  m_sTab = sTab;
  host.m_Nav.WantFocus();
}

void plFpsSettingsController::StepRow(plFpsMenuComponent& host, const plFpsSettingRow& row, plInt32 iDirection)
{
  plVariantDictionary& values = ValuesOf(row);

  const plString sReason = plFpsSettingsModel::GetUnavailableReason(row, m_Context, values);
  if (!sReason.IsEmpty())
  {
    host.Toast(sReason);
    return;
  }

  if (row.m_Kind == plFpsSettingKind::Action)
  {
    host.m_Flow.Ask("Calibrate");
    return;
  }

  if (plFpsSettingsModel::Step(row, m_Context, values, iDirection))
    RowChanged(host, row);
}

void plFpsSettingsController::RowChanged(plFpsMenuComponent& host, const plFpsSettingRow& row)
{
  if (row.m_Source == plFpsSettingSource::ControlValue)
  {
    // kept right away, with the player's bindings
    if (plInputBindings* pBindings = FpsMenuDetail::GetBindings())
      pBindings->SetValue(row.m_szKey, static_cast<float>(plFpsSettingsModel::GetNumber(row, m_Controls)));

    return;
  }

  // the calibration picture follows the sliders while they move, without saving anything
  if (plStringView(row.m_szPage) == "Calibrate")
  {
    if (plGameSettings* pSettings = FpsMenuDetail::GetSettings())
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

void plFpsSettingsController::ApplyDraft(plFpsMenuComponent& host)
{
  plGameSettings* pSettings = FpsMenuDetail::GetSettings();
  if (pSettings == nullptr || m_uiTransaction != 0 || !IsDraftDirty())
    return;

  // Without a place to save them (the editor plays a game without its settings folder) the settings still apply,
  // for the session.
  m_uiTransaction = pSettings->Apply(m_Draft, !CanSaveSettings(host));

  if (m_uiTransaction == 0)
  {
    const plGameSettingsState state = pSettings->GetApplyState();
    host.Toast(state.m_sMessage.IsEmpty() ? plStringView("These settings could not be applied.") : state.m_sMessage.GetView());
  }
}

bool plFpsSettingsController::CanSaveSettings(const plFpsMenuComponent& host) const
{
  const plGameSettings* pSettings = FpsMenuDetail::GetSettings();
  return pSettings != nullptr && !pSettings->GetRootPath().IsEmpty();
}

plVariantDictionary plFpsSettingsController::GetAppliedSettings(const plFpsMenuComponent& host) const
{
  const plGameSettings* pSettings = FpsMenuDetail::GetSettings();
  if (pSettings == nullptr)
    return plVariantDictionary();

  // What the player has applied. Where nothing is saved that is what a menu of this level applied last: the engine's
  // settings in effect are no stand-in, the editor puts its own quality preview into them.
  if (!CanSaveSettings(host))
  {
    const plFpsGameWorldModule* pModule = host.GetWorld()->GetModule<plFpsGameWorldModule>();
    if (pModule != nullptr && !pModule->m_SessionSettings.IsEmpty())
      return pModule->m_SessionSettings;
  }

  return pSettings->GetConfirmedSettings();
}

void plFpsSettingsController::DiscardDraft()
{
  m_Draft = m_Confirmed;
}

void plFpsSettingsController::ResetPage(plFpsMenuComponent& host)
{
  if (m_sTab == "Controls")
  {
    plFpsSettingsModel::ResetControlValues(m_sTab, m_Controls);

    if (plInputBindings* pBindings = FpsMenuDetail::GetBindings())
    {
      for (const plFpsSettingRow& row : plFpsSettingsModel::GetRows())
      {
        if (row.m_Source == plFpsSettingSource::ControlValue)
          pBindings->SetValue(row.m_szKey, static_cast<float>(row.m_fDefault));
      }
    }

    host.Toast("Controls are back to their defaults.");
    return;
  }

  if (m_sTab == "Bindings")
  {
    host.m_Rebind.CancelRebind(host);

    if (plInputBindings* pBindings = FpsMenuDetail::GetBindings())
      pBindings->ResetToDefaults();

    host.m_Rebind.RefreshBindings(host);
    host.Toast("Every key and button is back to its default.");
    return;
  }

  plGameSettings* pSettings = FpsMenuDetail::GetSettings();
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
  host.Toast(s);
}

void plFpsSettingsController::UpdateApplyState(plFpsMenuComponent& host)
{
  plGameSettings* pSettings = FpsMenuDetail::GetSettings();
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
        host.m_Flow.Ask("KeepDisplay");
      }

      plStringBuilder s;
      s.SetFormat("{} s", static_cast<plInt32>(plMath::Ceil(state.m_fSecondsRemaining)));
      host.m_pBoard->SetEntryValue("Set_Countdown", plString(s));
      return;
    }

    case plGameSettingsStatus::Applied:
      if (!CanSaveSettings(host))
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

  host.Toast(state.m_sMessage.IsEmpty() ? plStringView(szDone) : state.m_sMessage.GetView());

  m_uiTransaction = 0;

  if (m_bAwaitingKeep)
  {
    m_bAwaitingKeep = false;
    if (host.m_Flow.GetDialog() == "KeepDisplay")
      host.m_Flow.CloseDialog();
  }

  // settings that are not saved hold for as long as this level is up
  if (state.m_Status == plGameSettingsStatus::Applied && !CanSaveSettings(host))
    host.GetWorld()->GetOrCreateModule<plFpsGameWorldModule>()->m_SessionSettings = m_Draft;

  m_Confirmed = GetAppliedSettings(host);
  m_Draft = m_Confirmed;
  RefreshContext(host);

  if (m_bLeaveAfterApply)
  {
    m_bLeaveAfterApply = false;
    host.m_Nav.LeaveSettingsScreen(host);
  }
}

void plFpsSettingsController::UpdateSettings(plFpsMenuComponent& host)
{
  const bool bOpen = IsSettingsOpen(host);

  if (bOpen != m_bSettingsOpen)
  {
    m_bSettingsOpen = bOpen;

    if (bOpen)
      EnterSettings(host);
    else
      LeaveSettings(host);
  }

  UpdateApplyState(host);

  // the calibration picture replaces the game image while its dialog is up
  const plUInt32 uiStep = (host.m_Flow.GetDialog() != "Calibrate") ? 0 : (m_sFocusRow == "Display_HDR_Paper") ? 2 : (m_sFocusRow == "Display_HDR_Ui") ? 3 : 1;
  if (uiStep != m_uiCalibrationStep)
  {
    m_uiCalibrationStep = uiStep;
    if (plGameSettings* pSettings = FpsMenuDetail::GetSettings())
      pSettings->SetHDRCalibrationStep(uiStep);
  }

  if (!bOpen)
    return;

  // displays come and go, and the engine's reasons change with them
  if (plTime::Now() - m_LastContextRefresh > plTime::MakeFromSeconds(2.0))
    RefreshContext(host);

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
    const plVariant value = host.m_pBoard->GetEntryValue(plTempHashedString(sEntry.GetView()));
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
        host.Toast(sReason);
      }
      else if (plMath::Abs(plMath::Abs(fMoved) - 0.05) < 5e-4)
      {
        // A key: about a twentieth of the range as the canvas means it, in whole steps of the row and one at least.
        const plInt32 iSteps = plMath::Max<plInt32>(1, static_cast<plInt32>(plMath::Round((row.m_fMax - row.m_fMin) / (20.0 * row.m_fStep))));

        for (plInt32 i = 0; i < iSteps; ++i)
          StepRow(host, row, fMoved < 0.0 ? -1 : 1);
      }
      else if (plFpsSettingsModel::SetFraction(row, values, fBoard))
      {
        // a drag: where the pointer is
        RowChanged(host, row);
      }

      continue;
    }

    // one step per press: while the pointer is held the canvas keeps writing
    if (m_sStepHeld == row.m_szId)
      continue;

    m_sStepHeld = row.m_szId;
    StepRow(host, row, plMath::Abs(fMoved + 0.05) < 5e-4 ? -1 : 1);
  }

  host.m_Rebind.UpdateRebind(host);
}


void plFpsSettingsController::PublishSettings(plFpsMenuComponent& host)
{
  plBlackboard& board = *host.m_pBoard;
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

