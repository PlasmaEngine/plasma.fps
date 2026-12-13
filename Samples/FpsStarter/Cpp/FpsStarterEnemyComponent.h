#pragma once

#include <Core/World/Component.h>
#include <Core/World/ComponentManager.h>
#include <Core/World/World.h>

struct plMsgFpsAiTargetSpotted;
struct plMsgFpsAiTargetLost;
struct plMsgFpsAiHeardNoise;
struct plMsgFpsAiArrived;

using FpsStarterEnemyComponentManager = plComponentManagerSimple<class FpsStarterEnemyComponent, plComponentUpdateType::WhenSimulating>;

/// \brief The starter enemy brain in C++: decides what the enemy does and tells the FPS AI blocks.
///
/// Create FPS Player (Enemy) copied it into your project. It is yours: add states, change when it fights, or replace it.
/// Put it on the enemy's root object next to an FPS character, a health component, a weapon and the AI blocks it
/// commands: plFpsAiSensesComponent, plFpsAiMoverComponent, plFpsAiGunnerComponent and (to fight from cover)
/// plFpsAiCoverComponent. Leave the ready-made plFpsAiShooterComponent off: this is the brain instead.
///
/// It has three states. Idle: walk to the game mode's goal (the nearest player in Waves, a zone to capture) or stand
/// still when there is none. Investigate: walk to where a target was last seen or a noise was heard.
/// Fight: aim at the target, fire bursts and hold the preferred distance, or a cover point. The blocks' events switch
/// between them. It does the same as the C#, AngelScript and Visual Script starters.
class FpsStarterEnemyComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(FpsStarterEnemyComponent, plComponent, FpsStarterEnemyComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  //////////////////////////////////////////////////////////////////////////
  // FpsStarterEnemyComponent

public:
  FpsStarterEnemyComponent();
  ~FpsStarterEnemyComponent();

  /// How close it walks to a target it fights in the open (metres).
  float m_fPreferredDistance = 10.0f; // [ property ]

  /// Fights from cover points when the enemy has a cover block.
  bool m_bUseCover = true; // [ property ]

  /// Walking speed while investigating (0 to 1).
  float m_fInvestigateSpeed = 0.6f; // [ property ]

  enum class State : plUInt8
  {
    Idle,
    Investigate,
    Fight,
  };

  State GetState() const { return m_State; }

private:
  void Update();

  void OnTargetSpotted(plMsgFpsAiTargetSpotted& msg);
  void OnTargetLost(plMsgFpsAiTargetLost& msg);
  void OnHeardNoise(plMsgFpsAiHeardNoise& msg);
  void OnArrived(plMsgFpsAiArrived& msg);

  State m_State = State::Idle;
};
