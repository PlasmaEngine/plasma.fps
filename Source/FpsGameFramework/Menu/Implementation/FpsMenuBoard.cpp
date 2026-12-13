#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Menu/FpsMenuComponent.h>
#include "FpsMenuInternal.h"

#include <GameEngine/Configuration/InputBindings.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <Core/ResourceManager/ResourceManager.h>
#include <Core/Input/InputManager.h>
#include <Core/Prefabs/PrefabResource.h>
#include <Core/Utils/Blackboard.h>
#include <Core/World/World.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsPlugin/Core/FpsActorComponent.h>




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


void plFpsMenuComponent::PublishFlow()
{
  plBlackboard& board = *m_pBoard;

  board.SetEntryValue("Menu_Screen", plString(m_Flow.GetScreen()));
  board.SetEntryValue("Menu_Dialog", plString(m_Flow.GetDialog()));
  board.SetEntryValue("Menu_Tab", m_Settings.m_sTab);
  board.SetEntryValue("Menu_Hosted", m_bHosted);
  board.SetEntryValue("Menu_Version", m_sVersion);
  board.SetEntryValue("Menu_Focus", m_Settings.m_sFocusRow);

  const plInputBindings* pBindings = FpsMenuDetail::GetBindings();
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

  for (plUInt32 i = 0; i < FpsMenuDetail::s_uiMaxModes; ++i)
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


void plFpsMenuComponent::PublishMatch()
{
  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  if (pModule == nullptr)
    return;

  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  if (pMode == nullptr || pMode->GetPhase() == plFpsMatchPhase::None)
    return;

  const plSharedPtr<plBlackboard> pBoard = plBlackboard::GetOrCreateGlobal(plMakeHashedString("FpsMatch"));
  plStringBuilder s;

  if (const plFpsActorComponent* pPlayer = pModule->FindPlayer(0))
  {
    pBoard->SetEntryValue("Match_Score", pPlayer->m_iScore);
    pBoard->SetEntryValue("Match_Kills", pPlayer->m_iKills);
    pBoard->SetEntryValue("Match_Deaths", pPlayer->m_iDeaths);
  }

  const plUInt32 uiWaves = pMode->GetWaveCount();
  s.SetFormat("{} / {}", plMath::Clamp<plInt32>(pMode->GetCurrentWave(), 0, uiWaves), uiWaves);
  pBoard->SetEntryValue("Match_Wave", plString(s));
  pBoard->SetEntryValue("Match_HasWaves", uiWaves > 0);
  pBoard->SetEntryValue("Match_Objective", pMode->GetDisplayedObjectiveText());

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


void plFpsMenuComponent::UpdateResult()
{
  if (m_bHosted || !m_bShowResult || !m_bMatchEnded || m_bResultShown)
    return;

  if (plTime::Now() - m_MatchEndTime < m_ResultDelay)
    return;

  m_bResultShown = true;
  m_Flow.Reset(m_sResultScreen);
}
