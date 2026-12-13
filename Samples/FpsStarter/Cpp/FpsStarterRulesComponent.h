#pragma once

#include <Core/World/Component.h>
#include <Core/World/ComponentManager.h>
#include <Core/World/World.h>

struct plMsgFpsGameEvent;
struct plMsgFpsMatchStarted;
struct plMsgFpsMatchEnded;
class plFpsRulesComponent;

using FpsStarterRulesComponentManager = plComponentManagerSimple<class FpsStarterRulesComponent, plComponentUpdateType::WhenSimulating>;

/// \brief The starter game mode rules in C++: a timed kill race.
///
/// Create FPS Rules copied it into your project. It is yours: change how players score and when the match ends, or
/// replace it. Put it on the root of a prefab with an Fps Rules component, and name the prefab as Rules Prefab in a Game
/// Mode asset of class Fps Scripted Rules Mode.
///
/// When the match starts nobody can be hurt for Freeze Seconds. Then every kill scores Kill Points, the first player or
/// bot to reach Score Target wins, and when Time Limit runs out the mode ends the match. The HUD's objective line shows
/// the countdown, the target and the time left. It does the same as the C#, AngelScript and Visual Script starters.
class FpsStarterRulesComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(FpsStarterRulesComponent, plComponent, FpsStarterRulesComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  //////////////////////////////////////////////////////////////////////////
  // FpsStarterRulesComponent

public:
  FpsStarterRulesComponent();
  ~FpsStarterRulesComponent();

  /// Length of the match after the freeze (seconds).
  float m_fTimeLimit = 300.0f; // [ property ]

  /// Points that win the match.
  plInt32 m_iScoreTarget = 1500; // [ property ]

  /// Points for a kill.
  plInt32 m_iKillPoints = 100; // [ property ]

  /// Seconds at the start in which nobody can be hurt.
  float m_fFreezeSeconds = 3.0f; // [ property ]

  void Update();

private:
  void OnMatchStarted(plMsgFpsMatchStarted& msg);
  void OnMatchEnded(plMsgFpsMatchEnded& msg);
  void OnGameEvent(plMsgFpsGameEvent& msg);

  plFpsRulesComponent* GetRules();

  bool m_bRunning = false;
  bool m_bFrozen = false;
};
