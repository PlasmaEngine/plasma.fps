#pragma once

#include <Foundation/Strings/HashedString.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>
#include <GameEngine/StateMachine/StateMachine.h>

class plFpsAiSensesComponent;
class plFpsAiMoverComponent;
class plFpsAiGunnerComponent;
class plFpsAiCoverComponent;

/// \brief The base of the FPS AI states: a plasma.ai (or any) state machine on an enemy drives the FPS AI blocks on the
/// same object with them, instead of a script brain.
///
/// Every update the states write what the senses know to the blackboard, for transitions to test:
/// 'Fps_SeesTarget' (bool) and 'Fps_HasLastKnown' (bool). Each state also writes a result code to its Result Entry:
/// 0 while it works, 1 when it is done, 2 when it can not (see each state).
///
/// The enemy needs plFpsAiSensesComponent, plFpsAiMoverComponent and plFpsAiGunnerComponent (and plFpsAiCoverComponent
/// for Take Cover) and no plFpsAiShooterComponent: the state machine is the brain.
class PL_FPSGAME_DLL plStateMachineState_FpsAiBase : public plStateMachineState
{
  PL_ADD_DYNAMIC_REFLECTION(plStateMachineState_FpsAiBase, plStateMachineState);

public:
  plStateMachineState_FpsAiBase(plStringView sName = plStringView());
  ~plStateMachineState_FpsAiBase();

  virtual void OnEnter(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pFromState) const override;
  virtual void Update(plStateMachineInstance& ref_instance, void* pInstanceData, plTime deltaTime) const override;

  virtual plResult Serialize(plStreamWriter& inout_stream) const override;
  virtual plResult Deserialize(plStreamReader& inout_stream) override;

  void SetResultEntry(const char* szName) { m_sResultEntry.Assign(szName); } // [ property ]
  const char* GetResultEntry() const { return m_sResultEntry.GetData(); }    // [ property ]

  plHashedString m_sResultEntry;

protected:
  struct Blocks
  {
    plGameObject* m_pOwner = nullptr;
    plFpsAiSensesComponent* m_pSenses = nullptr;
    plFpsAiMoverComponent* m_pMover = nullptr;
    plFpsAiGunnerComponent* m_pGunner = nullptr;
    plFpsAiCoverComponent* m_pCover = nullptr;
  };

  /// \brief Finds the blocks on the state machine's object. False without senses, mover and gunner.
  static bool GetBlocks(plStateMachineInstance& ref_instance, Blocks& out_blocks);

  /// \brief What the state does each update; returns the result code.
  virtual plInt32 Step(plStateMachineInstance& ref_instance, const Blocks& blocks, bool bEnter) const = 0;

  void SetResult(plStateMachineInstance& ref_instance, plInt32 iResult) const;
};

/// \brief Fights the target the senses see: aims, fires bursts and holds the preferred distance in the open.
///
/// Result: 0 while the target is in sight, 2 once it is lost (the senses keep where it was: chain Investigate).
class PL_FPSGAME_DLL plStateMachineState_FpsAiEngage : public plStateMachineState_FpsAiBase
{
  PL_ADD_DYNAMIC_REFLECTION(plStateMachineState_FpsAiEngage, plStateMachineState_FpsAiBase);

public:
  plStateMachineState_FpsAiEngage(plStringView sName = plStringView());

  virtual void OnExit(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pToState) const override;
  virtual plResult Serialize(plStreamWriter& inout_stream) const override;
  virtual plResult Deserialize(plStreamReader& inout_stream) override;

  /// How close it walks to the target (metres).
  float m_fPreferredDistance = 10.0f; // [ property ]

protected:
  virtual plInt32 Step(plStateMachineInstance& ref_instance, const Blocks& blocks, bool bEnter) const override;
};

/// \brief Takes a cover point facing the threat and fights from it: ducks behind low cover while the gun rests, and
/// fires whenever the target is in sight.
///
/// Result: 0 while it looks for cover or walks there, 1 at the cover point, 2 when there is no threat or no cover block.
class PL_FPSGAME_DLL plStateMachineState_FpsAiTakeCover : public plStateMachineState_FpsAiBase
{
  PL_ADD_DYNAMIC_REFLECTION(plStateMachineState_FpsAiTakeCover, plStateMachineState_FpsAiBase);

public:
  plStateMachineState_FpsAiTakeCover(plStringView sName = plStringView());

  virtual void OnExit(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pToState) const override;
  virtual plResult Serialize(plStreamWriter& inout_stream) const override;
  virtual plResult Deserialize(plStreamReader& inout_stream) override;

  /// Gives the cover point up when the state is left; off keeps it for the next state.
  bool m_bReleaseOnExit = true; // [ property ]

protected:
  virtual plInt32 Step(plStateMachineInstance& ref_instance, const Blocks& blocks, bool bEnter) const override;
};

/// \brief Walks to where the target was last seen or a noise was heard, and forgets the place on arrival.
///
/// Result: 0 while walking, 1 on arrival, 2 when there is nothing to investigate or no path there.
class PL_FPSGAME_DLL plStateMachineState_FpsAiInvestigate : public plStateMachineState_FpsAiBase
{
  PL_ADD_DYNAMIC_REFLECTION(plStateMachineState_FpsAiInvestigate, plStateMachineState_FpsAiBase);

public:
  plStateMachineState_FpsAiInvestigate(plStringView sName = plStringView());

  virtual void OnExit(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pToState) const override;
  virtual plResult Serialize(plStreamWriter& inout_stream) const override;
  virtual plResult Deserialize(plStreamReader& inout_stream) override;

  /// Walking speed (0 to 1).
  float m_fSpeed = 0.6f; // [ property ]

protected:
  virtual plInt32 Step(plStateMachineInstance& ref_instance, const Blocks& blocks, bool bEnter) const override;
};

/// \brief Walks to the running game mode's goal for this enemy (plFpsGameMode::GetAiGoal): a zone to capture, an enemy
/// to hunt, and stays there.
///
/// Result: 0 while walking, 1 at the goal, 2 when the mode has no goal for it.
class PL_FPSGAME_DLL plStateMachineState_FpsAiGoToModeGoal : public plStateMachineState_FpsAiBase
{
  PL_ADD_DYNAMIC_REFLECTION(plStateMachineState_FpsAiGoToModeGoal, plStateMachineState_FpsAiBase);

public:
  plStateMachineState_FpsAiGoToModeGoal(plStringView sName = plStringView());

  virtual void OnExit(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pToState) const override;

protected:
  virtual plInt32 Step(plStateMachineInstance& ref_instance, const Blocks& blocks, bool bEnter) const override;
};
