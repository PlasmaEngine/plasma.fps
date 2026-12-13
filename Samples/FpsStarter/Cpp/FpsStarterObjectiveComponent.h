#pragma once

#include <Core/World/Component.h>
#include <Core/World/ComponentManager.h>
#include <Core/World/World.h>

struct plMsgFpsUse;
struct plMsgFpsObjectiveStarted;

using FpsStarterObjectiveComponentManager = plComponentManager<class FpsStarterObjectiveComponent, plBlockStorageType::Compact>;

/// \brief The starter objective in C++: a terminal the player uses a number of times to finish a mission step.
///
/// Create FPS Objective copied it into your project. It is yours: change what counts, or replace it. Put it on an object
/// with an Fps Interactable (Single Use off, so it can be used again) and an Fps Objective component, give the object a
/// Global Key, and add a Script objective naming that key to the mission. Each use fills the HUD bar; the last one
/// completes the objective. It does the same as the C#, AngelScript and Visual Script starters.
class FpsStarterObjectiveComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(FpsStarterObjectiveComponent, plComponent, FpsStarterObjectiveComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  //////////////////////////////////////////////////////////////////////////
  // FpsStarterObjectiveComponent

public:
  FpsStarterObjectiveComponent();
  ~FpsStarterObjectiveComponent();

  /// How many uses finish the objective.
  plUInt32 m_uiUsesNeeded = 3; // [ property ]

  /// The noun of the progress line: "1 of 3 uploads".
  plString m_sNoun = "uploads"; // [ property ]

  plUInt32 GetUses() const { return m_uiUses; }

private:
  void OnStarted(plMsgFpsObjectiveStarted& msg);
  void OnUse(plMsgFpsUse& msg);
  void ShowProgress();

  plUInt32 m_uiUses = 0;
};
