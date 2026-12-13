#pragma once

#include <Foundation/Containers/Map.h>
#include <Foundation/Strings/String.h>
#include <Foundation/Time/Time.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

class plFpsMenuComponent;
class plUiCanvasComponent;
class plBlackboard;

/// \brief Collaborator owning menu focus memory, hover-follow, dialog modal lock, input routing, pause-key capture,
/// document switching, and mouse cursor ownership for plFpsMenuComponent.
class PL_FPSGAME_DLL plFpsMenuNavigation
{
public:
  plFpsMenuNavigation() = default;
  ~plFpsMenuNavigation() = default;

  void Reset();

  void UpdateDocument(plFpsMenuComponent& host);
  void UpdateInput(plFpsMenuComponent& host);
  void UpdateFocus(plFpsMenuComponent& host);
  void UpdateCursor(plFpsMenuComponent& host);
  void RestoreCursor();
  void TakePauseKey(plFpsMenuComponent& host, bool bTake);
  void ForwardPauseRequests(plFpsMenuComponent& host);
  void GoBack(plFpsMenuComponent& host);
  void LeaveSettingsScreen(plFpsMenuComponent& host);
  void PublishDebugStats(plFpsMenuComponent& host);

  void WantFocus();
  bool IsDialogOpen(const plFpsMenuComponent& host) const;
  bool CanHaveFocus(const plFpsMenuComponent& host, const plUiCanvasComponent& canvas, const plVec2& vViewport, plStringView sElement) const;
  plStringView FocusDefault(const plFpsMenuComponent& host, plUiCanvasComponent& ref_canvas, const plVec2& vViewport);

  /// \brief Pure helper: true for elements that are pointer-only (dialog veils and footer key hints).
  static bool IsPointerOnly(plStringView sElement);

  /// \brief Pure helper: strips "_Inc" or "_Dec" suffix from a settings step button element name.
  static plStringView WithoutStepSuffix(plStringView sElement);

  /// \brief Pure helper: reads a string/hashed-string blackboard entry safely.
  static plString BoardText(const plBlackboard& board, plStringView sEntry);

  /// \brief Focus memory & modal state (public for host lifecycle & unit tests).
  bool m_bInputRegistered = false;
  bool m_bPauseKeyTaken = false;
  bool m_bScripted = false;
  bool m_bScriptedAccept = false;
  plInt32 m_iScriptedTab = 0;

  plString m_sShownDocument;
  plString m_sOriginalDocument;
  bool m_bOriginalDocumentKnown = false;
  bool m_bDocumentSet = false;

  bool m_bWantFocus = false;
  plTime m_FocusRequested;
  plString m_sReturnFocus;
  plString m_sStartFocus;
  plString m_sKeptFocus;
  plMap<plString, plString> m_PlaceFocus;
  plString m_sFocusPlace;
  bool m_bFocusDialog = false;
  plUInt32 m_uiFocusDepth = 0;
  plString m_sHoverFollowed;

  bool m_bCursorTaken = false;
  bool m_bCursorWasVisible = true;
  plInt32 m_iCursorClip = 0;
};
