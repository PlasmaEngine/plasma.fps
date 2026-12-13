#pragma once

#include <Foundation/Containers/HybridArray.h>
#include <Foundation/Strings/String.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

/// \brief Which menu screen is up: a stack of screens with at most one dialog over the top one.
///
/// "Main" opens "Play", Back returns to "Main". A dialog ("Quit to desktop?") sits over the current screen and is what
/// Back closes first. Pure state: plFpsMenuComponent publishes it to the UI document and the FpsTest program checks it.
class PL_FPSGAME_DLL plFpsMenuFlow
{
public:
  /// \brief Closes everything and, when \a sStartScreen is not empty, opens it as the only screen.
  void Reset(plStringView sStartScreen);

  /// \brief Puts \a sScreen on top. Does nothing when it is the top screen already. Closes an open dialog.
  void Open(plStringView sScreen);

  /// \brief Shows a dialog over the current screen. Without a screen there is nothing to ask over: ignored.
  void Ask(plStringView sDialog);

  /// \brief Closes the dialog, or else the top screen. The first screen stays, and false is returned for it.
  bool Back();

  /// \brief Closes the dialog only. False when none was open.
  bool CloseDialog();

  /// \brief Closes all screens and the dialog.
  void CloseAll();

  /// \brief The top screen, or an empty view.
  plStringView GetScreen() const;

  /// \brief The open dialog, or an empty view.
  plStringView GetDialog() const { return m_sDialog; }

  plUInt32 GetDepth() const { return m_Stack.GetCount(); }
  bool IsOpen() const { return !m_Stack.IsEmpty(); }

  /// \brief Counts up with every change, so a host can tell that it has to publish.
  plUInt32 GetRevision() const { return m_uiRevision; }

private:
  plHybridArray<plString, 4> m_Stack;
  plString m_sDialog;
  plUInt32 m_uiRevision = 0;
};

/// \brief Cycles through a fixed list of pages (the tabs of the settings screen).
namespace plFpsMenuTabs
{
  /// \brief The index of \a sCurrent in \a tabs moved by \a iDirection, wrapping around. An unknown name gives 0.
  PL_FPSGAME_DLL plUInt32 Step(plArrayPtr<const plStringView> tabs, plStringView sCurrent, plInt32 iDirection);
} // namespace plFpsMenuTabs
