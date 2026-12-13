#pragma once

#include <FpsPlugin/FpsDLL.h>

class plFpsActorComponent;

/// \brief Drives players from cvars for scripted play tests, in place of their controllers.
///
/// While cvar Fps.Debug.Input holds words ("forward sprint fire slot3 turn=45") or Fps.Debug.IgnoreDevices is set,
/// plFpsActorComponent::IsInputAllowed() is false, so controllers stand still, and this drives the blocks of every
/// player actor instead. Fps.Debug.Reload and Fps.Debug.Stats work with any controller.
namespace plFpsScriptedInput
{
  /// \brief Whether the cvars drive the players now.
  PL_FPS_DLL bool IsActive();

  /// \brief Whether players and menus should ignore the keyboard, mouse and gamepad (cvar Fps.Debug.IgnoreDevices).
  PL_FPS_DLL bool IgnoresDevices();

  /// \brief Whether play tests asked for the game state in the stats (cvar Fps.Debug.Stats).
  PL_FPS_DLL bool PublishesStats();

  /// \brief Called by every actor once per frame. \a inout_uiPrevious keeps the actor's input of the last frame, so
  /// jump, reload and slot act once per press.
  void Update(plFpsActorComponent& ref_actor, plUInt32& inout_uiPrevious);
} // namespace plFpsScriptedInput
