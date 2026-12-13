#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Foundation/Utilities/ConversionUtils.h>
#include <FpsGameFramework/Menu/FpsMenuComponent.h>
#include <FpsGameFramework/Menu/FpsRebindController.h>
#include "FpsMenuInternal.h"
#include <GameEngine/Configuration/InputBindings.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <GameUiPlugin/Components/UiCanvasComponent.h>

namespace
{
  constexpr plUInt32 s_uiMaxBinds = 20;

  bool IsBindingEditable(const plVariantDictionary& action)
  {
    const plVariantArray bindings = FpsMenuDetail::List(action, "Bindings");
    if (bindings.IsEmpty() || !bindings[0].IsA<plVariantDictionary>())
      return FpsMenuDetail::Flag(action, "Rebindable");

    const plVariantDictionary& binding = bindings[0].Get<plVariantDictionary>();
    return FpsMenuDetail::Flag(binding, "Rebindable") && FpsMenuDetail::List(binding, "Slots").GetCount() <= 1;
  }
} // namespace

void plFpsRebindController::Shutdown(plUiCanvasComponent* pCanvas)
{
  if (m_iListenRow >= 0)
  {
    if (plInputBindings* pBindings = FpsMenuDetail::GetBindings())
      pBindings->CancelRebind();
    m_iListenRow = -1;
  }

  if (m_bInjecting && pCanvas != nullptr)
    pCanvas->SetInputInjectionEnabled(false);
  m_bInjecting = false;
}

bool plFpsRebindController::HandleEvent(plFpsMenuComponent& host, plStringView sEvent)
{
  plStringView s = sEvent;
  if (s.StartsWith("Bind_Key_") || s.StartsWith("Bind_Pad_"))
  {
    const bool bPad = s.StartsWith("Bind_Pad_");
    s.Shrink(9, 0);

    plInt32 iRow = 0;
    if (plConversionUtils::StringToInt(s, iRow).Succeeded())
      BeginRebind(host, iRow, bPad);
    return true;
  }
  return false;
}

void plFpsRebindController::RefreshBindings(plFpsMenuComponent& host)
{
  m_Binds.Clear();

  plInputBindings* pBindings = FpsMenuDetail::GetBindings();
  if (pBindings == nullptr)
  {
    PublishBindings(host);
    return;
  }

  plVariantDictionary args;
  args.Insert("Scheme", plString("KeyboardMouse"));
  const plVariantArray keyboard = FpsMenuDetail::List(pBindings->Execute("Query", args), "Actions");
  args.Insert("Scheme", plString("Gamepad"));
  const plVariantArray gamepad = FpsMenuDetail::List(pBindings->Execute("Query", args), "Actions");

  for (const plVariant& item : keyboard)
  {
    if (!item.IsA<plVariantDictionary>())
      continue;

    const plVariantDictionary& action = item.Get<plVariantDictionary>();

    BindRow row;
    row.m_sGuid = FpsMenuDetail::Text(action, "Guid");
    row.m_sKey = FpsMenuDetail::Text(action, "Primary");
    row.m_bKeyEditable = IsBindingEditable(action);

    const plString sName = FpsMenuDetail::Text(action, "Action");
    const plString sDisplay = FpsMenuDetail::Text(action, "Display");
    row.m_sLabel = (sDisplay.IsEmpty() || sDisplay == sName) ? plFpsMenuComponent::MakeDisplayName(sName) : sDisplay;

    for (const plVariant& padItem : gamepad)
    {
      if (!padItem.IsA<plVariantDictionary>())
        continue;

      const plVariantDictionary& padAction = padItem.Get<plVariantDictionary>();
      if (FpsMenuDetail::Text(padAction, "Guid") == row.m_sGuid)
      {
        row.m_sPad = FpsMenuDetail::Text(padAction, "Primary");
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

  PublishBindings(host);
}

void plFpsRebindController::BeginRebind(plFpsMenuComponent& host, plInt32 iRow, bool bPad)
{
  plInputBindings* pBindings = FpsMenuDetail::GetBindings();
  if (pBindings == nullptr || m_iListenRow >= 0 || iRow < 0 || iRow >= static_cast<plInt32>(m_Binds.GetCount()))
    return;

  const BindRow& row = m_Binds[iRow];
  if (!(bPad ? row.m_bPadEditable : row.m_bKeyEditable))
  {
    host.Toast("This control cannot be changed.");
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
  if (const plString sError = FpsMenuDetail::Text(reply, "Error"); !sError.IsEmpty())
  {
    host.Toast(sError);
    return;
  }

  m_iListenRow = iRow;
  m_bListenPad = bPad;

  // the key that is pressed now is the new binding, not a move through the menu
  if (plUiCanvasComponent* pCanvas = host.GetCanvas())
  {
    pCanvas->SetInputInjectionEnabled(true);
    m_bInjecting = true;
  }

  PublishBindings(host);
}

void plFpsRebindController::CancelRebind(plFpsMenuComponent& host)
{
  if (m_iListenRow < 0)
    return;

  if (plInputBindings* pBindings = FpsMenuDetail::GetBindings())
    pBindings->CancelRebind();

  m_iListenRow = -1;
  m_InjectionEnd = plTime::Now() + plTime::MakeFromSeconds(0.25);
  PublishBindings(host);
}

void plFpsRebindController::UpdateRebind(plFpsMenuComponent& host)
{
  plInputBindings* pBindings = FpsMenuDetail::GetBindings();

  if (m_iListenRow < 0 || pBindings == nullptr)
  {
    // the canvas gets the keys back a moment after the rebind ended, when its key press is over
    if (m_bInjecting && plTime::Now() > m_InjectionEnd)
    {
      if (plUiCanvasComponent* pCanvas = host.GetCanvas())
        pCanvas->SetInputInjectionEnabled(host.m_Nav.m_bScripted);
      m_bInjecting = false;
    }
    return;
  }

  const plVariantDictionary rebind = FpsMenuDetail::Dict(pBindings->Execute("Poll"), "Rebind");
  const plString sStatus = FpsMenuDetail::Text(rebind, "Status");

  if (FpsMenuDetail::Flag(rebind, "Active") || sStatus == "Listening" || sStatus == "Arming")
    return;

  const plString sLabel = (m_iListenRow < static_cast<plInt32>(m_Binds.GetCount())) ? m_Binds[m_iListenRow].m_sLabel : plString();

  plStringBuilder s;
  if (sStatus == "Completed")
    s.SetFormat("{} is now {}.", sLabel, FpsMenuDetail::Text(rebind, "SlotLabel"));
  else if (sStatus == "TimedOut")
    s = "No key was pressed.";
  else if (sStatus == "Failed")
    s = "This control cannot be changed.";
  else
    s = "Nothing changed.";

  m_iListenRow = -1;
  m_InjectionEnd = plTime::Now() + plTime::MakeFromSeconds(0.25);
  host.Toast(s);
  RefreshBindings(host);
}


void plFpsRebindController::PublishBindings(plFpsMenuComponent& host)
{
  if (host.m_pBoard == nullptr)
    return;

  plBlackboard& board = *host.m_pBoard;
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

