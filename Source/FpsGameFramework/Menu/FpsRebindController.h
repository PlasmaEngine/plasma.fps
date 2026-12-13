#pragma once

#include <Foundation/Containers/DynamicArray.h>
#include <Foundation/Strings/String.h>
#include <Foundation/Time/Time.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

class plFpsMenuComponent;
class plUiCanvasComponent;

/// \brief Collaborator owning key & gamepad rebinding: listen state, conflict feedback, canvas input-injection lockout,
/// and bind-row publication to the menu blackboard.
class PL_FPSGAME_DLL plFpsRebindController
{
public:
  struct BindRow
  {
    plString m_sGuid;
    plString m_sLabel;
    plString m_sKey;
    plString m_sPad;
    bool m_bKeyEditable = false;
    bool m_bPadEditable = false;
  };

  plFpsRebindController() = default;
  ~plFpsRebindController() = default;

  void Shutdown(plUiCanvasComponent* pCanvas);

  void RefreshBindings(plFpsMenuComponent& host);
  void BeginRebind(plFpsMenuComponent& host, plInt32 iRow, bool bPad);
  void CancelRebind(plFpsMenuComponent& host);
  void UpdateRebind(plFpsMenuComponent& host);
  void PublishBindings(plFpsMenuComponent& host);

  /// \brief Handles "Bind_Key_*" / "Bind_Pad_*" events. Returns true if consumed.
  bool HandleEvent(plFpsMenuComponent& host, plStringView sEvent);

  bool IsListening() const { return m_iListenRow >= 0; }
  bool IsInjecting() const { return m_bInjecting; }
  plUInt32 GetBindCount() const { return m_Binds.GetCount(); }
  const plDynamicArray<BindRow>& GetBinds() const { return m_Binds; }

  plDynamicArray<BindRow> m_Binds;
  plInt32 m_iListenRow = -1;
  bool m_bListenPad = false;
  bool m_bInjecting = false;
  plTime m_InjectionEnd;
};
