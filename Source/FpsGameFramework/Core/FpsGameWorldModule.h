#pragma once

#include <Core/World/WorldModule.h>
#include <Foundation/Types/Variant.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

class plFpsCaptureZoneComponent;
class plFpsCarryObjectiveComponent;
class plFpsGameMode;
class plFpsWorldModule;
struct plFpsGameEvent;

/// \brief Per-world hub of the FPS game framework: the session's game rules in this world, the objective registries,
/// the pause menu and the state the menus keep.
///
/// Every world with a plFpsWorldModule gets one while the game framework plugin is loaded. A project that writes its
/// own game without this plugin has none, and the building blocks work the same.
class PL_FPSGAME_DLL plFpsGameWorldModule final : public plWorldModule
{
  PL_DECLARE_WORLD_MODULE();
  PL_ADD_DYNAMIC_REFLECTION(plFpsGameWorldModule, plWorldModule);

public:
  plFpsGameWorldModule(plWorld* pWorld);
  ~plFpsGameWorldModule();

  virtual void Initialize() override;
  virtual void Deinitialize() override;

  /// \brief The game mode the session runs in this world, or nullptr. The HUD reads its objective.
  plFpsGameMode* GetActiveMode() const;

  void RegisterCaptureZone(plFpsCaptureZoneComponent* pZone);
  void UnregisterCaptureZone(plFpsCaptureZoneComponent* pZone);
  const plDynamicArray<plComponentHandle>& GetCaptureZones() const { return m_CaptureZones; }

  void RegisterCarryObjective(plFpsCarryObjectiveComponent* pObjective);
  void UnregisterCarryObjective(plFpsCarryObjectiveComponent* pObjective);
  const plDynamicArray<plComponentHandle>& GetCarryObjectives() const { return m_CarryObjectives; }

  /// \brief The item of the pause menu's first page that the next menu on the pause canvas gives the focus to. Set
  /// when the pause menu is opened anew to leave its settings page; that menu clears it.
  plString m_sPauseMenuFocus;

  /// \brief The game settings a menu applied last where they are not saved (the editor's play mode), so the
  /// settings screen shows them when it opens again. Empty until something was applied.
  plVariantDictionary m_SessionSettings;

  /// \brief Adds the game module to the world of \a ref_module. The plugin calls it for every new FPS world module.
  static void OnFpsModuleCreated(plFpsWorldModule& ref_module);

private:
  void Subscribe(plFpsWorldModule& ref_module);
  void Update(const plWorldModule::UpdateContext& context);
  void OnGameEvent(const plFpsGameEvent& e);

  /// \brief Posts gunfire and damage to plasma.ai's perception as Sound and Damage stimuli, with the source's team as
  /// "Team<id>".
  void ForwardToAiPerception(const plFpsGameEvent& e);

  /// \brief Puts a plFpsMenuComponent on the canvas the engine creates for its pause menu, so the pause document can
  /// show the settings screen and the match values.
  void HostPauseMenu();

  /// \brief Writes the game mode's state to the stats under Fps/Mode/ (cvar Fps.Debug.Stats).
  void PublishDebugStats() const;

  plDynamicArray<plComponentHandle> m_CaptureZones;
  plDynamicArray<plComponentHandle> m_CarryObjectives;
  bool m_bSubscribed = false;
};
