#pragma once

#include <Core/World/World.h>
#include <Foundation/Containers/HashTable.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

using plFpsRulesComponentManager = plComponentManager<class plFpsRulesComponent, plBlockStorageType::Compact>;

/// \brief Rules a script sets for the running game mode: friendly fire, whether damage counts at all, and where each
/// team's AI goes. Every built-in mode, and the Scripted Rules mode, asks it.
///
/// Put it with your rules script on an object of the level, or of the Scripted Rules mode's Rules Prefab. Scripts on
/// its object get plMsgFpsMatchStarted, plMsgFpsMatchEnded and every game event (plMsgFpsGameEvent). The match itself (score, time limit, the objective line,
/// respawns, the end) is driven through the level's plFpsLevelComponent.
///
/// A rule that was never set leaves the mode's own: Friendly Fire is the mode's until SetFriendlyFire is called.
class PL_FPSGAME_DLL plFpsRulesComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsRulesComponent, plComponent, plFpsRulesComponentManager);

public:
  plFpsRulesComponent();
  ~plFpsRulesComponent();

protected:
  virtual void OnSimulationStarted() override;

public:

  //////////////////////////////////////////////////////////////////////////
  // commands

  /// \brief Team mates hurt each other (true) or not (false), whatever the mode's Friendly Fire says.
  void SetFriendlyFire(bool bOn); // [ scriptable ]

  /// \brief Back to the mode's Friendly Fire.
  void ClearFriendlyFire(); // [ scriptable ]

  /// \brief Off: nothing takes damage (a pre-round freeze, a cutscene, a safe zone).
  void SetDamageEnabled(bool bEnabled); // [ scriptable ]

  /// \brief The AI of team \a uiTeam (bots, and enemies following the mode's goal) head for \a vPosition while they
  /// have no target. Replaces the mode's goal for that team.
  void SetAiGoal(plUInt16 uiTeam, const plVec3& vPosition); // [ scriptable ]

  /// \brief Team \a uiTeam's AI take the mode's goal again.
  void ClearAiGoal(plUInt16 uiTeam); // [ scriptable ]

  //////////////////////////////////////////////////////////////////////////
  // the running match (the same as the level component's)

  /// \brief Adds \a iPoints (may be negative) to the score of the player or actor \a hObject belongs to.
  void AddScore(plGameObjectHandle hObject, plInt32 iPoints); // [ scriptable ]

  /// \brief The score of the player or actor \a hObject belongs to, zero for anything else.
  plInt32 GetScore(plGameObjectHandle hObject) const; // [ scriptable ]

  /// \brief Seconds the running match has left. Negative: no time limit.
  double GetTimeLeft() const; // [ scriptable ]

  /// \brief The running match ends \a fSeconds after it started. Zero: no time limit.
  void SetTimeLimit(double fSeconds); // [ scriptable ]

  /// \brief Shows \a sText as the HUD's objective line instead of the mode's own. Empty: the mode's line again.
  void SetObjectiveText(plStringView sText); // [ scriptable ]

  /// \brief Puts the player \a hPlayer at a spawn point now, with health and the start loadout.
  bool RespawnPlayer(plGameObjectHandle hPlayer); // [ scriptable ]

  /// \brief Ends the match, won by \a hWinner (the players win when it is one of them). False when there is no match
  /// or it is over.
  bool EndMatch(plGameObjectHandle hWinner, plStringView sReason); // [ scriptable ]

  /// \brief Whether the match runs (after the warmup, before the end).
  bool IsMatchRunning() const; // [ scriptable ]

  //////////////////////////////////////////////////////////////////////////
  // queries

  bool IsDamageEnabled() const { return m_bDamageEnabled; } // [ scriptable ]

  /// \brief Whether friendly fire is set by this component, and to what.
  bool GetFriendlyFire(bool& out_bOn) const;

  /// \brief The goal set for team \a uiTeam, if any.
  bool GetAiGoal(plUInt16 uiTeam, plVec3& out_vPosition) const;

  /// \brief The first active rules component of \a pWorld, or null.
  static const plFpsRulesComponent* FindInWorld(const plWorld* pWorld);

  /// \brief The match of \a pWorld started: every rules object gets plMsgFpsMatchStarted next frame, once its scripts
  /// run. A rules component that starts later in the match gets it when it starts.
  static void RaiseMatchStarted(plWorld* pWorld, plStringView sMode);

  /// \brief The match of \a pWorld ended: every rules object gets plMsgFpsMatchEnded now.
  static void RaiseMatchEnded(plWorld* pWorld, bool bPlayersWon, plStringView sReason);

  /// \brief Sends \a ref_msg to the object of every active rules component of \a pWorld but \a hSkip.
  static void SendToAll(plWorld* pWorld, plMessage& ref_msg, plGameObjectHandle hSkip = {});

private:
  void PostMatchStarted(plStringView sMode);

  bool m_bMatchStartedPosted = false;
  plInt8 m_iFriendlyFire = -1; ///< -1: the mode's, 0 off, 1 on
  bool m_bDamageEnabled = true;
  plHashTable<plUInt32, plVec3> m_AiGoals; ///< by team
};
