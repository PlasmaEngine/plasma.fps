#pragma once

#include <Core/World/World.h>
#include <Foundation/Math/Random.h>
#include <FpsGameFramework/GameMode/FpsAiMover.h>
#include <FpsPlugin/Core/FpsTypes.h>

struct plFpsGameEvent;
struct plFpsDifficulty;
class plFpsWeaponComponent;

// The AI building blocks. Each does one job and decides nothing: a brain (your script, the ready-made
// plFpsAiShooterComponent or a plasma.ai behaviour) tells them what to do through their commands and reads them through
// their queries. Put them on the AI's object, next to its plFpsCharacterComponent; the weapon goes on a child object.
//
// A block updates itself every frame. A brain written in C++ may step blocks itself instead, in the order it needs, by
// calling SetDrivenByBrain(true) and then their Step functions.

/// \brief The plasma.ai faction name of the FPS team \a uiTeam: "Team0", "Team1" ... Set these names in the plasma.ai
/// faction settings so plasma.ai agents and FPS actors fight along the same lines.
PL_FPSGAME_DLL plHashedString plFpsAiTeamName(plUInt16 uiTeam);

//////////////////////////////////////////////////////////////////////////

using plFpsAiSensesComponentManager = plComponentManagerSimple<class plFpsAiSensesComponent, plComponentUpdateType::WhenSimulating>;

/// \brief What an AI knows: the closest hostile actor it can see, and where it last saw or heard one.
///
/// Sight is a cone of Field Of View and Sight Range from the Eye Object, with a line of sight to the target's chest or
/// head (lower for a crouched target). Gunfire within the weapon's loudness is heard. Allies (same team, or what the game
/// mode says may not be damaged) are never targets.
///
/// Events: plMsgFpsAiTargetSpotted, plMsgFpsAiTargetLost, plMsgFpsAiHeardNoise.
class PL_FPSGAME_DLL plFpsAiSensesComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsAiSensesComponent, plComponent, plFpsAiSensesComponentManager);

public:
  plFpsAiSensesComponent();
  ~plFpsAiSensesComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

public:
  /// The object the AI sees from, usually a child at eye height. Empty: the AI's own object.
  void SetEyeObjectReference(const char* szReference); // [ property ]
  void SetEyeObject(plGameObjectHandle hEye) { m_hEye = hEye; }
  plGameObjectHandle GetEyeObject() const { return m_hEye; }

  float m_fSightRange = 40.0f;                            // [ property ]
  plAngle m_FieldOfView = plAngle::MakeFromDegree(140.0f); // [ property ]

  /// Physics collision layer used for line-of-sight raycasts.
  plUInt8 m_uiVisibilityLayer = 0; // [ property ]

  /// Targets any hostile actor with a plFpsHealthComponent (AI against AI, allied bots), not only players.
  bool m_bTargetAllFactions = true; // [ property ]

  //////////////////////////////////////////////////////////////////////////
  // commands

  /// \brief Makes the AI aware of something at \a vPosition, as if it heard it.
  void Alert(const plVec3& vPosition); // [ scriptable ]

  /// \brief Forgets the target and the last known position.
  void ForgetTarget(); // [ scriptable ]

  /// \brief Forgets the last known position (a brain that went there and found nothing).
  void ClearLastKnownPosition(); // [ scriptable ]

  //////////////////////////////////////////////////////////////////////////
  // queries

  /// \brief The enemy seen now, or an invalid handle.
  plGameObjectHandle GetTarget() const { return m_hTarget; } // [ scriptable ]

  bool CanSeeTarget() const { return m_bSeeing; } // [ scriptable ]

  /// \brief The point on the target the AI sees (chest or head).
  plVec3 GetAimPoint() const { return m_vAimPoint; } // [ scriptable ]

  /// \brief Whether there is a place to go: where an enemy was seen or heard last.
  bool HasLastKnownPosition() const { return m_bHasLastKnown; } // [ scriptable ]
  plVec3 GetLastKnownPosition() const { return m_vLastKnown; }  // [ scriptable ]

  /// \brief Where the last enemy seen stood (its feet), for taking cover from it.
  bool HasThreat() const { return m_bHasThreat; }              // [ scriptable ]
  plVec3 GetThreatPosition() const { return m_vThreat; }      // [ scriptable ]

  /// \brief Whether the running game mode or the rules give this AI a place to go: a zone to capture, the nearest
  /// enemy to hunt, or the team goal a rules script set. Asked every time, so a moving goal is followed.
  bool HasGameGoal() const; // [ scriptable ]

  /// \brief The game goal (see HasGameGoal); the AI's own position when there is none.
  plVec3 GetGameGoal() const; // [ scriptable ]

  /// \brief Seconds since an enemy was seen last; a large number when never.
  float GetTimeSinceSeen() const; // [ scriptable ]

  /// \brief Seconds the current target has been in sight without a break; zero when none is.
  float GetTimeSeen() const; // [ scriptable ]

  /// \brief Whether \a hOther is on this AI's side (never a target).
  bool IsFriendly(plGameObjectHandle hOther) const; // [ scriptable ]
  bool IsFriendlyTo(const plGameObject* pOther) const { return AreFriends(GetOwner(), pOther); }

  /// \brief Whether \a pOther is on \a pSelf's side: the same non-zero team, the same team in a team mode, or what the
  /// game mode says \a pSelf may not damage.
  static bool AreFriends(const plGameObject* pSelf, const plGameObject* pOther);

  //////////////////////////////////////////////////////////////////////////
  // stepping

  /// \brief Looks around once. Called by Update, or by a brain that drives the senses.
  void Sense();

  void SetDrivenByBrain(bool bDriven) { m_bDrivenByBrain = bDriven; }

  /// A brain steps a block only once it has started: one added this frame starts on the next.
  using plComponent::IsSimulationStarted;
  void Update();

private:
  const char* DummyGetter() const { return nullptr; }
  void OnGameEvent(const plFpsGameEvent& e);
  bool CanSee(const plGameObject* pTarget, plVec3& out_vAimPoint) const;
  bool HasClearRay(const plVec3& vEye, const plVec3& vPoint, const plGameObject* pTarget) const;

  plGameObjectHandle m_hEye;
  plGameObjectHandle m_hTarget;
  plVec3 m_vAimPoint = plVec3::MakeZero();
  bool m_bSeeing = false;
  plTime m_SeenSince;
  plTime m_LastSeen;
  bool m_bEverSeen = false;
  plVec3 m_vLastKnown = plVec3::MakeZero();
  bool m_bHasLastKnown = false;
  plVec3 m_vThreat = plVec3::MakeZero();
  bool m_bHasThreat = false;
  bool m_bSubscribed = false;
  bool m_bDrivenByBrain = false;
};

//////////////////////////////////////////////////////////////////////////

using plFpsAiMoverComponentManager = plComponentManagerSimple<class plFpsAiMoverComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Walks the AI's character: along plasma.ai navmesh paths with crowd avoidance, or a navigation provider the
/// game binds, and straight with short obstacle rays where there is no path. Turns the body towards a facing point, or
/// along the path.
///
/// Events: plMsgFpsAiArrived, plMsgFpsAiPathFailed.
class PL_FPSGAME_DLL plFpsAiMoverComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsAiMoverComponent, plComponent, plFpsAiMoverComponentManager);

public:
  plFpsAiMoverComponent();
  ~plFpsAiMoverComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnDeactivated() override;

public:
  plAngle m_TurnSpeed = plAngle::MakeFromDegree(220.0f); // [ property ]

  /// Steers around crates and walls with short rays where there is no navmesh path, and while strafing.
  bool m_bAvoidObstacles = true; // [ property ]

  /// Physics collision layer of the obstacle rays.
  plUInt8 m_uiVisibilityLayer = 0; // [ property ]

  //////////////////////////////////////////////////////////////////////////
  // commands

  /// \brief Walks to \a vGoal until within \a fArriveDistance. \a fSpeed scales the move input (0 to 1).
  void MoveTo(const plVec3& vGoal, float fArriveDistance, float fSpeed); // [ scriptable ]

  /// \brief Stops walking. The AI stays in the crowd as an obstacle others walk around.
  void Stop(); // [ scriptable ]

  /// \brief Sidesteps while standing or walking: -1 left, 1 right, 0 none. Kept until changed.
  void Strafe(float fDirection); // [ scriptable ]

  /// \brief Turns the body towards \a vPoint, kept until ClearFacing. Without one the body turns along the path.
  void FaceTowards(const plVec3& vPoint); // [ scriptable ]
  void ClearFacing();                     // [ scriptable ]

  //////////////////////////////////////////////////////////////////////////
  // queries

  bool IsMoving() const { return m_bMoving; }     // [ scriptable ]
  bool HasArrived() const { return m_bArrived; }  // [ scriptable ]
  bool HasPath() const { return m_Mover.HasPath(); } // [ scriptable ]
  float GetDistanceToGoal() const;                // [ scriptable ]

  /// \brief The direction walked this frame (world space, up to unit length).
  plVec3 GetMoveDirection() const { return m_vMove; } // [ scriptable ]

  const plFpsAiMover& GetMover() const { return m_Mover; }

  /// \brief Pure math helper: adjusts desired local (forward, right) move input using normalized whisker clearances [0..1].
  static plVec2 ComputeWhiskerAvoidance(const plVec2& vDesiredLocal, float fCenterClear, float fLeftClear, float fRightClear);

  //////////////////////////////////////////////////////////////////////////
  // stepping

  /// \brief Walks and turns once. Called by Update, or by a brain that drives the mover.
  void Step(float fDeltaSeconds);

  void SetDrivenByBrain(bool bDriven) { m_bDrivenByBrain = bDriven; }

  /// A brain steps a block only once it has started: one added this frame starts on the next.
  using plComponent::IsSimulationStarted;
  void Update();

private:
  void ApplyWhiskerAvoidance(float& inout_fForward, float& inout_fRight) const;

  plFpsAiMover m_Mover;
  plVec3 m_vGoal = plVec3::MakeZero();
  float m_fArrive = 1.0f;
  float m_fSpeed = 1.0f;
  float m_fStrafe = 0.0f;
  bool m_bHasGoal = false;
  bool m_bMoving = false;
  bool m_bArrived = false;
  bool m_bPathFailed = false;
  plVec3 m_vFacing = plVec3::MakeZero();
  bool m_bHasFacing = false;
  plVec3 m_vMove = plVec3::MakeZero();
  bool m_bDrivenByBrain = false;
};

//////////////////////////////////////////////////////////////////////////

using plFpsAiGunnerComponentManager = plComponentManagerSimple<class plFpsAiGunnerComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Aims and fires the AI's weapon (the plFpsWeaponComponent below it): turns the Eye Object towards an aim point
/// with a wandering Aim Error, trailing a moving target by Aim Lag, and fires bursts.
///
/// SetEngaging(true) fires bursts of Burst Min to Burst Max shots with Burst Pause between them, the first once Reaction
/// Time has passed; FireBurst fires one burst now. Bursts share the level's firing slots, so a crowd of AIs doesn't fire
/// all at once. Reloads in pauses when the magazine is below Tactical Reload Threshold. A difficulty scales the aim
/// error, the reaction time and the aim lag.
///
/// Events: plMsgFpsAiBurstFinished.
class PL_FPSGAME_DLL plFpsAiGunnerComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsAiGunnerComponent, plComponent, plFpsAiGunnerComponentManager);

public:
  plFpsAiGunnerComponent();
  ~plFpsAiGunnerComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

public:
  /// The object the weapon aims with (its Aim Object), usually at eye height.
  void SetEyeObjectReference(const char* szReference); // [ property ]
  void SetEyeObject(plGameObjectHandle hEye) { m_hEye = hEye; }

  float m_fAimError = 3.0f;                              // [ property ] degrees
  plTime m_AimLag = plTime::MakeFromSeconds(0.3);        // [ property ]
  plTime m_ReactionTime = plTime::MakeFromSeconds(0.5);  // [ property ]
  plUInt32 m_uiBurstMin = 3;                             // [ property ]
  plUInt32 m_uiBurstMax = 6;                             // [ property ]
  plTime m_BurstPause = plTime::MakeFromSeconds(0.9);    // [ property ]
  float m_fTacticalReloadThreshold = 0.4f;               // [ property ]

  //////////////////////////////////////////////////////////////////////////
  // commands

  /// \brief Aims at \a vPoint, trailing it by Aim Lag when it moves. Kept until StopAiming.
  void AimAt(const plVec3& vPoint); // [ scriptable ]

  /// \brief Aims at \a hObject while it moves, and the body animation aims there too: at the point the AI's senses see
  /// of it (chest or head) when it is their target, else at its chest.
  void AimAtObject(plGameObjectHandle hObject); // [ scriptable ]

  void StopAiming(); // [ scriptable ]

  /// \brief While engaging, bursts follow each other with Burst Pause between them; the first after Reaction Time.
  void SetEngaging(bool bEngaging); // [ scriptable ]

  /// \brief Fires one burst of \a uiShots now (0: Burst Min to Burst Max), if the weapon is ready.
  void FireBurst(plUInt32 uiShots); // [ scriptable ]

  /// \brief Stops the burst and engaging.
  void HoldFire(); // [ scriptable ]

  //////////////////////////////////////////////////////////////////////////
  // queries

  bool IsFiring() const { return m_uiBurstLeft > 0; } // [ scriptable ]
  bool IsEngaging() const { return m_bEngaging; }     // [ scriptable ]
  bool IsAiming() const { return m_bAiming; }         // [ scriptable ]

  /// \brief Whether the weapon is between bursts or reloading: a good moment to duck.
  bool IsResting() const; // [ scriptable ]

  /// \brief Whether the eye points within twice the aim error of the aim point.
  bool IsOnTarget() const; // [ scriptable ]

  float GetAimError() const { return m_fAimError; } // [ scriptable ]

  plFpsWeaponComponent* GetWeapon();

  /// \brief Moves \a vAim toward \a vTarget so that it trails a steadily moving target by \a fLag seconds.
  static plVec3 TrackAim(const plVec3& vAim, const plVec3& vTarget, float fLag, float fDelta);

  /// \brief Scales the tuning by \a difficulty (its aim, reaction and aim lag scales). A brain that owns the gunner's
  /// tuning (the ready-made shooter) applies the difficulty to itself instead.
  void ApplyDifficulty(const plFpsDifficulty& difficulty);

  //////////////////////////////////////////////////////////////////////////
  // stepping

  /// \brief Aims and fires once. Called by Update, or by a brain that drives the gunner.
  void Step(float fDeltaSeconds);

  void SetDrivenByBrain(bool bDriven) { m_bDrivenByBrain = bDriven; }

  /// A brain steps a block only once it has started: one added this frame starts on the next.
  using plComponent::IsSimulationStarted;
  bool IsDrivenByBrain() const { return m_bDrivenByBrain; }
  void Update();

private:
  const char* DummyGetter() const { return nullptr; }
  void ReleaseSlot();
  void StartBurst(plUInt32 uiShots);

  plGameObjectHandle m_hEye;
  plGameObjectHandle m_hAimObject;
  plComponentHandle m_hCachedWeapon;
  plVec3 m_vAimPoint = plVec3::MakeZero();
  plVec3 m_vTrackedAim = plVec3::MakeZero();
  bool m_bAiming = false;
  bool m_bHasTrackedAim = false;
  bool m_bEngaging = false;
  plTime m_EngagedSince;
  plUInt32 m_uiBurstLeft = 0;
  plUInt32 m_uiBurstShots = 0;
  plUInt32 m_uiLastShotCounter = 0;
  plTime m_NextBurst;
  bool m_bHasFiringSlot = false;
  plVec2 m_vAimOffset = plVec2::MakeZero();
  plVec2 m_vAimGoal = plVec2::MakeZero();
  plTime m_NextAimGoal;
  bool m_bDrivenByBrain = false;

  // the own tuning and the difficulty on top (only when no brain owns the tuning)
  float m_fOwnAimError = 0.0f;
  plTime m_OwnReactionTime;
  plTime m_OwnAimLag;
  bool m_bOwnCaptured = false;
  bool m_bHasDifficulty = false;
  float m_fDifficultyAimErrorScale = 1.0f;
  float m_fDifficultyReactionScale = 1.0f;
  float m_fDifficultyAimLagScale = 1.0f;
  void ApplyDifficultyNow();

  plRandom m_Random;
};

//////////////////////////////////////////////////////////////////////////

using plFpsAiCoverComponentManager = plComponentManagerSimple<class plFpsAiCoverComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Takes cover with plasma.ai cover points: finds and claims a point that faces a threat, steps out of high cover
/// (a wall) to a peek position and back, and crouches behind low cover (a crate) with the eye lowered so hiding breaks
/// the line of sight both ways. It only finds places; the mover walks there.
///
/// Events: plMsgFpsAiCoverFound, plMsgFpsAiCoverLost.
class PL_FPSGAME_DLL plFpsAiCoverComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsAiCoverComponent, plComponent, plFpsAiCoverComponentManager);

public:
  plFpsAiCoverComponent();
  ~plFpsAiCoverComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

public:
  /// The object lowered while crouching behind low cover (the eye the AI sees and aims from).
  void SetEyeObjectReference(const char* szReference); // [ property ]
  void SetEyeObject(plGameObjectHandle hEye) { m_hEye = hEye; }

  /// The distance to the threat the cover should keep: cover is searched within this range, and not much closer.
  float m_fPreferredDistance = 12.0f; // [ property ]

  //////////////////////////////////////////////////////////////////////////
  // commands

  /// \brief Searches cover from a threat at \a vThreat and claims the best point, then searches again every few seconds
  /// until ReleaseCover (call it again as the threat moves). Keeps a held point while it stays among the good ones.
  void FindCover(const plVec3& vThreat); // [ scriptable ]

  /// \brief Steps out of high cover to a firing position, if there is one. False: none from this cover.
  bool StepOut(); // [ scriptable ]

  /// \brief Steps back behind the cover.
  void StepBack(); // [ scriptable ]

  /// \brief Crouches (behind low cover) with the eye lowered, or stands up.
  void SetCrouched(bool bCrouched); // [ scriptable ]

  /// \brief Gives the cover point up.
  void ReleaseCover(); // [ scriptable ]

  //////////////////////////////////////////////////////////////////////////
  // queries

  bool HasCover() const { return m_bHasCover; }             // [ scriptable ]
  plVec3 GetCoverPosition() const { return m_vCover; }       // [ scriptable ]
  bool IsHighCover() const { return m_bHighCover; }         // [ scriptable ]
  bool IsSteppedOut() const { return m_bSteppedOut; }       // [ scriptable ]

  /// \brief Where the AI should stand now: the peek position while stepped out, else the cover point.
  plVec3 GetStandPosition() const { return m_bSteppedOut ? m_vPeek : m_vCover; } // [ scriptable ]

  /// \brief Whether the AI stands at its cover point.
  bool IsAtCover() const; // [ scriptable ]

  //////////////////////////////////////////////////////////////////////////
  // stepping

  /// \brief Advances the search and the crouch once. Called by Update, or by a brain that drives the cover.
  void Step(float fDeltaSeconds);

  void SetDrivenByBrain(bool bDriven) { m_bDrivenByBrain = bDriven; }

  /// A brain steps a block only once it has started: one added this frame starts on the next.
  using plComponent::IsSimulationStarted;
  void Update();

  /// \brief Searches again on the next step (the brain found no firing position from this cover).
  void SearchNow() { m_NextSearch = plTime::MakeZero(); }

private:
  const char* DummyGetter() const { return nullptr; }
  void DropCover(bool bRaiseEvent);
  void UpdateEyeHeight(float fDelta);

  plGameObjectHandle m_hEye;
  plVec3 m_vThreat = plVec3::MakeZero();
  bool m_bHasThreat = false;
  plUInt32 m_uiQuery = 0xFFFFFFFF;
  plTime m_NextSearch;
  plVec3 m_vCover = plVec3::MakeZero();
  bool m_bHasCover = false;
  bool m_bHighCover = false;
  bool m_bSteppedOut = false;
  plVec3 m_vPeek = plVec3::MakeZero();
  bool m_bCrouched = false;
  bool m_bCrouchApplied = false;
  float m_fEyeHeight = 0.0f;
  float m_fEyeDrop = 0.0f;
  bool m_bEyeHeightCaptured = false;
  bool m_bDrivenByBrain = false;
  plRandom m_Random;
};
