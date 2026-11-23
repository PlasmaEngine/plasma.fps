#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/FpsDLL.h>

class plFpsMissionComponent;
class plFpsPlayerComponent;
class plFpsWorldModule;

/// \brief What an objective sees while it runs: the world, the local player and the mission it belongs to.
struct PL_FPS_DLL plFpsObjectiveContext
{
  plWorld* m_pWorld = nullptr;
  plFpsWorldModule* m_pModule = nullptr;
  plFpsMissionComponent* m_pMission = nullptr;

  /// The local player (player 0). May be null for a frame while the player spawns.
  plFpsPlayerComponent* m_pPlayer = nullptr;

  plTime m_Now;
  float m_fDeltaSeconds = 0.0f;

  /// \brief The object with this Global Key, or null.
  plGameObject* FindObject(plStringView sGlobalKey) const;
};

/// \brief One step of a mission. Each kind of step is its own type with only its own settings (Reach, Eliminate,
/// Interact, Collect, Defend, Group); the mission lists them in order.
///
/// Objects are named by their Global Key (set on the object in the scene), because an objective is not a component and
/// cannot resolve editor object references.
class PL_FPS_DLL plFpsObjective : public plReflectedClass
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsObjective, plReflectedClass);

public:
  plFpsObjective();
  ~plFpsObjective();

  /// The line the HUD shows, e.g. "Find the gate keycard".
  plString m_sTitle; // [ property ]

  /// A radio line shown as a subtitle when the objective starts. Empty: none.
  plString m_sRadioLine; // [ property ]

  /// Who speaks the radio line, e.g. "Overwatch".
  plString m_sRadioSpeaker; // [ property ]

  /// Global Key of the object the HUD marker points at. Empty: the objective's own target, if it has one.
  plString m_sMarker; // [ property ]

  /// Global Keys of encounters (plFpsEncounterComponent) to wake when the objective starts.
  plDynamicArray<plString> m_WakeEncounters; // [ property ]

  /// Global Keys of doors to open (and unlock) when the objective is done.
  plDynamicArray<plString> m_OpenDoors; // [ property ]

  /// Global Key of a checkpoint (plFpsCheckpointComponent) to save when the objective is done. Empty: none.
  plString m_sCheckpoint; // [ property ]

  /// \brief Called once when the objective becomes current. Wakes its encounters; derived types set up their state.
  virtual void Begin(const plFpsObjectiveContext& ctx);

  /// \brief Called every update while the objective is current. Returns true once it is done.
  virtual bool Update(const plFpsObjectiveContext& ctx);

  /// \brief Called once when the objective is done: opens its doors and saves its checkpoint.
  virtual void Finish(const plFpsObjectiveContext& ctx);

  /// \brief The progress line under the title ("3 enemies left", "0:37 left"). Empty: none.
  virtual plString GetProgressText(const plFpsObjectiveContext& ctx) const;

  /// \brief Progress from 0 to 1 for the HUD bar. Negative: no bar.
  virtual float GetProgress(const plFpsObjectiveContext& ctx) const;

  /// \brief The position of the HUD marker. False: no marker.
  virtual bool GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const;

  /// \brief Sub-lines with a done state (the generators of an Interact, the members of a Group).
  virtual void GetChecklist(const plFpsObjectiveContext& ctx, plDynamicArray<plString>& out_Lines, plDynamicArray<bool>& out_Done) const;

  bool IsStarted() const { return m_bStarted; }
  bool IsDone() const { return m_bDone; }

  /// \brief Called by the mission: starts the objective if needed and steps it. Returns true while it is done.
  bool Step(const plFpsObjectiveContext& ctx);

  /// \brief Forgets the runtime state (a mission restart).
  virtual void Reset();

protected:
  bool m_bStarted = false;
  bool m_bDone = false;
};

/// \brief Done when the player is within Radius of the Target object.
class PL_FPS_DLL plFpsReachObjective : public plFpsObjective
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsReachObjective, plFpsObjective);

public:
  plString m_sTarget;     // [ property ]
  float m_fRadius = 3.0f; // [ property ]

  virtual bool Update(const plFpsObjectiveContext& ctx) override;
  virtual plString GetProgressText(const plFpsObjectiveContext& ctx) const override;
  virtual bool GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const override;
};

/// \brief Done when every AI of the listed encounters is dead. The encounters wake when the objective starts.
class PL_FPS_DLL plFpsEliminateObjective : public plFpsObjective
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsEliminateObjective, plFpsObjective);

public:
  plDynamicArray<plString> m_Encounters; // [ property ]
  bool m_bShowRemaining = true;            // [ property ]

  virtual void Begin(const plFpsObjectiveContext& ctx) override;
  virtual bool Update(const plFpsObjectiveContext& ctx) override;
  virtual plString GetProgressText(const plFpsObjectiveContext& ctx) const override;
  virtual float GetProgress(const plFpsObjectiveContext& ctx) const override;
  virtual bool GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const override;
  virtual void Reset() override;

private:
  plUInt32 CountAlive(const plFpsObjectiveContext& ctx) const;
  plUInt32 m_uiPeak = 0;
};

/// \brief Done when the player has used Required of the listed interactables (hold Use), in any order.
class PL_FPS_DLL plFpsInteractObjective : public plFpsObjective
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsInteractObjective, plFpsObjective);

public:
  plDynamicArray<plString> m_Interactables; // [ property ]

  /// How many must be used. Zero: all of them.
  plUInt32 m_uiRequired = 0; // [ property ]

  /// A noun for the progress line, e.g. "generators".
  plString m_sNoun = "done"; // [ property ]

  virtual void Begin(const plFpsObjectiveContext& ctx) override;
  virtual bool Update(const plFpsObjectiveContext& ctx) override;
  virtual plString GetProgressText(const plFpsObjectiveContext& ctx) const override;
  virtual float GetProgress(const plFpsObjectiveContext& ctx) const override;
  virtual bool GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const override;
  virtual void GetChecklist(const plFpsObjectiveContext& ctx, plDynamicArray<plString>& out_Lines, plDynamicArray<bool>& out_Done) const override;

private:
  plUInt32 CountUsed(const plFpsObjectiveContext& ctx) const;
  plUInt32 GetRequired() const;
};

/// \brief Done when the player carries Count of the inventory item (a keycard from a pickup).
class PL_FPS_DLL plFpsCollectObjective : public plFpsObjective
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsCollectObjective, plFpsObjective);

public:
  plString m_sItem;          // [ property ]
  plUInt32 m_uiCount = 1;    // [ property ]
  plString m_sItemObject;    // [ property ] Global Key of the pickup, for the marker.

  virtual bool Update(const plFpsObjectiveContext& ctx) override;
  virtual plString GetProgressText(const plFpsObjectiveContext& ctx) const override;
  virtual bool GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const override;
};

/// \brief Done when the player has stayed within Radius of the Zone object for Duration (leaving pauses the timer).
/// The encounters to fight wake when it starts (Wake Encounters).
class PL_FPS_DLL plFpsDefendObjective : public plFpsObjective
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsDefendObjective, plFpsObjective);

public:
  plString m_sZone;                                    // [ property ]
  float m_fRadius = 12.0f;                             // [ property ]
  plTime m_Duration = plTime::MakeFromSeconds(60.0);   // [ property ]

  virtual void Begin(const plFpsObjectiveContext& ctx) override;
  virtual bool Update(const plFpsObjectiveContext& ctx) override;
  virtual plString GetProgressText(const plFpsObjectiveContext& ctx) const override;
  virtual float GetProgress(const plFpsObjectiveContext& ctx) const override;
  virtual bool GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const override;
  virtual void Reset() override;

  bool IsPlayerInZone() const { return m_bInZone; }

private:
  float m_fHeld = 0.0f;
  bool m_bInZone = false;
};

/// \brief Runs its objectives side by side; done when all of them are.
class PL_FPS_DLL plFpsObjectiveGroup : public plFpsObjective
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsObjectiveGroup, plFpsObjective);

public:
  plFpsObjectiveGroup();
  ~plFpsObjectiveGroup();

  plDynamicArray<plFpsObjective*> m_Objectives; // [ property ]

  virtual void Begin(const plFpsObjectiveContext& ctx) override;
  virtual bool Update(const plFpsObjectiveContext& ctx) override;
  virtual plString GetProgressText(const plFpsObjectiveContext& ctx) const override;
  virtual float GetProgress(const plFpsObjectiveContext& ctx) const override;
  virtual bool GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const override;
  virtual void GetChecklist(const plFpsObjectiveContext& ctx, plDynamicArray<plString>& out_Lines, plDynamicArray<bool>& out_Done) const override;
  virtual void Reset() override;
};

//////////////////////////////////////////////////////////////////////////

using plFpsMissionComponentManager = plComponentManagerSimple<class plFpsMissionComponent, plComponentUpdateType::WhenSimulating>;

/// \brief A story mission: an ordered list of objectives on the level. The Single Player mode ends the match as a win
/// when the last one is done. The HUD shows the current objective, its marker and the radio lines.
class PL_FPS_DLL plFpsMissionComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsMissionComponent, plComponent, plFpsMissionComponentManager);

public:
  plFpsMissionComponent();
  ~plFpsMissionComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;

public:
  void Update();

  plString m_sMissionName = "Mission";              // [ property ]
  plString m_sCompleteText = "Mission complete";    // [ property ]
  plDynamicArray<plFpsObjective*> m_Objectives;     // [ property ]

  /// The objective the player works on; null before the first update and after the last.
  const plFpsObjective* GetCurrentObjective() const;
  plInt32 GetCurrentIndex() const { return m_iCurrent; }
  plUInt32 GetObjectiveCount() const { return m_Objectives.GetCount(); }
  bool IsComplete() const { return m_bComplete; }

  /// The objective done last (the HUD fades it out).
  const plFpsObjective* GetPreviousObjective() const;
  plTime GetPreviousDoneTime() const { return m_PreviousDoneAt; }

  /// \brief Shows a radio line as a subtitle (objectives and triggers call it).
  void ShowRadioLine(plStringView sSpeaker, plStringView sLine);

  /// \brief The subtitle to show now, if any.
  bool GetSubtitle(plString& out_sSpeaker, plString& out_sLine) const;

  /// \brief Shows "Checkpoint" on the HUD for a moment.
  void NotifyCheckpoint();
  bool IsCheckpointToastShown() const;

  /// \brief The context objectives run with this frame.
  plFpsObjectiveContext MakeContext() const;

  /// \brief The mission of \a pWorld (the first one), or null.
  static plFpsMissionComponent* FindMission(const plWorld* pWorld);

private:
  void ClearObjectives();
  void Complete();

  plInt32 m_iCurrent = -1;
  bool m_bComplete = false;
  plTime m_PreviousDoneAt;

  plString m_sSubtitleSpeaker;
  plString m_sSubtitleLine;
  plTime m_SubtitleUntil;
  plTime m_CheckpointToastUntil;
};

//////////////////////////////////////////////////////////////////////////

using plFpsEncounterComponentManager = plComponentManagerSimple<class plFpsEncounterComponent, plComponentUpdateType::WhenSimulating>;

/// \brief A hand-placed fight: the AI under this object stay asleep (no sight, no movement) until an objective, a
/// trigger, damage or the player coming close wakes them; then they fight as usual.
class PL_FPS_DLL plFpsEncounterComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsEncounterComponent, plComponent, plFpsEncounterComponentManager);

public:
  plFpsEncounterComponent();
  ~plFpsEncounterComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  void Update();

  bool m_bStartAwake = false;   // [ property ]
  bool m_bWakeOnDamage = true;  // [ property ]

  /// The player coming this close wakes the encounter. Zero: only objectives, triggers and damage do.
  float m_fWakeRadius = 0.0f; // [ property ]

  void Wake(); // [ scriptable ]
  bool IsAwake() const { return m_bAwake; }

  /// The AI under this object that are alive.
  plUInt32 GetAliveCount() const;

  /// The position of a living AI of the encounter (for markers). False when none is alive.
  bool GetAnyAlivePosition(plVec3& out_vPosition) const;

private:
  void ApplySleep(bool bAsleep);
  bool m_bAwake = false;
  bool m_bInitialized = false;
};

//////////////////////////////////////////////////////////////////////////

using plFpsCheckpointComponentManager = plComponentManagerSimple<class plFpsCheckpointComponent, plComponentUpdateType::WhenSimulating>;

/// \brief A respawn point that takes over when its objective is done. Needs a plFpsSpawnPointComponent (Players) on the
/// same object: it stays off until the checkpoint saves, then the other player spawn points turn off.
class PL_FPS_DLL plFpsCheckpointComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsCheckpointComponent, plComponent, plFpsCheckpointComponentManager);

public:
  plFpsCheckpointComponent();
  ~plFpsCheckpointComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;

public:
  void Update() {}

  /// Shown in the toast and the Solo screen, e.g. "Clear the yard".
  plString m_sName; // [ property ]

  /// \brief Makes this the respawn point (the player spawn points elsewhere turn off).
  void Save(); // [ scriptable ]
  bool IsSaved() const { return m_bSaved; }

private:
  bool m_bSaved = false;
};

//////////////////////////////////////////////////////////////////////////

using plFpsTriggerComponentManager = plComponentManagerSimple<class plFpsTriggerComponent, plComponentUpdateType::WhenSimulating>;

/// \brief A box the player walks into: wakes encounters and shows a radio line, once (or every time).
class PL_FPS_DLL plFpsTriggerComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsTriggerComponent, plComponent, plFpsTriggerComponentManager);

public:
  plFpsTriggerComponent();
  ~plFpsTriggerComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  void Update();

  plVec3 m_vHalfExtents = plVec3(2.0f, 2.0f, 1.5f); // [ property ]
  bool m_bOnce = true;                              // [ property ]
  plDynamicArray<plString> m_WakeEncounters;      // [ property ]
  plString m_sRadioLine;                            // [ property ]
  plString m_sRadioSpeaker;                         // [ property ]

  bool HasFired() const { return m_bFired; }

private:
  bool m_bFired = false;
  bool m_bInside = false;
};
