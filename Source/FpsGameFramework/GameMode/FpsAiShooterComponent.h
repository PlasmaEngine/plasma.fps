#pragma once

#include <Core/World/World.h>
#include <Foundation/Math/Random.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

class plFpsAiSensesComponent;
class plFpsAiMoverComponent;
class plFpsAiGunnerComponent;
class plFpsAiCoverComponent;

using plFpsAiShooterComponentManager = plComponentManagerSimple<class plFpsAiShooterComponent, plComponentUpdateType::WhenSimulating>;

/// \brief The ready-made enemy brain: finds a player it can see, turns to face them, keeps a preferred distance or fights
/// from cover, and fires bursts, missing by Aim Error. Without a target it walks to where it last saw or heard one, or
/// to the game mode's goal for it (a zone to capture, an enemy to hunt).
///
/// It decides; the AI blocks act. It uses the plFpsAiSensesComponent, plFpsAiMoverComponent, plFpsAiGunnerComponent and
/// (with Use Cover) plFpsAiCoverComponent on its object, and adds the ones that are missing when the simulation starts.
/// Its tuning below goes to the blocks it added, and a profile and the difficulty apply to it; blocks placed by hand keep
/// their own tuning. To write your own brain, leave this component off and drive the same blocks from a script.
///
/// Expects an FPS character on this object and a child object (Eye Object) that the weapon aims with.
class PL_FPSGAME_DLL plFpsAiShooterComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsAiShooterComponent, plComponent, plFpsAiShooterComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsAiShooterComponent

public:
  plFpsAiShooterComponent();
  ~plFpsAiShooterComponent();

  /// The object the weapon aims with (its Aim Object), usually at eye height.
  void SetEyeObjectReference(const char* szReference); // [ property ]

  /// An AI Profile asset. Set: its values replace the tuning below when the simulation starts.
  plString m_sProfile; // [ property ]

  float m_fSightRange = 40.0f;                               // [ property ]
  plAngle m_FieldOfView = plAngle::MakeFromDegree(140.0f);    // [ property ]

  /// Shots miss by up to this much (degrees). Lower is a harder enemy.
  float m_fAimError = 3.0f; // [ property ]

  /// How far the aim trails a moving target: it is where the target was about this long ago, so a target that keeps
  /// moving is missed and one that stands still is hit. Zero tracks perfectly.
  plTime m_AimLag = plTime::MakeFromSeconds(0.3); // [ property ]

  /// \brief Moves \a vAim toward \a vTarget so that it trails a steadily moving target by \a fLag seconds.
  static plVec3 TrackAim(const plVec3& vAim, const plVec3& vTarget, float fLag, float fDelta);

  plTime m_ReactionTime = plTime::MakeFromSeconds(0.5); // [ property ]
  plUInt32 m_uiBurstMin = 3;                            // [ property ]
  plUInt32 m_uiBurstMax = 6;                            // [ property ]
  plTime m_BurstPause = plTime::MakeFromSeconds(0.9);    // [ property ]

  float m_fPreferredDistance = 12.0f;                 // [ property ]
  plAngle m_TurnSpeed = plAngle::MakeFromDegree(220.0f); // [ property ]

  /// Physics collision layer used for line-of-sight and obstacle whisker raycasts.
  plUInt8 m_uiVisibilityLayer = 0; // [ property ]

  /// When true, targets any hostile actor with a plFpsHealthComponent (enabling AI-vs-AI and allied bots), not only players.
  bool m_bTargetAllFactions = true; // [ property ]

  /// Steers around crates and walls with short rays where there is no plasma.ai navmesh path (off the mesh, or while
  /// strafing in the open).
  bool m_bAvoidObstacles = true; // [ property ]

  /// Fights from plasma.ai cover points: takes cover that faces the target, pops out to fire bursts and ducks back to
  /// reload. Off: holds the preferred distance in the open.
  bool m_bUseCover = true; // [ property ]

  /// Magazine fraction below which the AI tactically reloads during burst pauses or when line-of-sight breaks.
  float m_fTacticalReloadThreshold = 0.4f; // [ property ]

  /// \brief Pure math helper: adjusts desired local (forward, right) move input using normalized whisker clearances [0..1].
  static plVec2 ComputeWhiskerAvoidance(const plVec2& vDesiredLocal, float fCenterClear, float fLeftClear, float fRightClear);

  /// \brief The enemy being fought, or an invalid handle.
  plGameObjectHandle GetTarget() const; // [ scriptable ]

  /// \brief Plays at \a difficulty: its AI Profile (if any) and its aim, reaction and aim lag scales, on top of this
  /// AI's own tuning. Applying another difficulty later starts from the own tuning again. An AI without one takes the
  /// running mode's when it starts.
  void ApplyDifficulty(const struct plFpsDifficulty& difficulty);

  /// \brief Whether \a pOther is an ally of this AI (public for tests and squad helpers).
  bool IsFriendlyTo(const plGameObject* pOther) const;

  void Update();

private:
  const char* DummyGetter() const { return nullptr; }

  /// Finds the blocks, adds the missing ones, and takes them over (the brain steps them in order).
  void BindBlocks();

  /// Gives this brain's tuning to the blocks it added.
  void PushTuning();

  plGameObjectHandle m_hEye;

  plComponentHandle m_hSenses;
  plComponentHandle m_hMover;
  plComponentHandle m_hGunner;
  plComponentHandle m_hCover;

  // which blocks this brain added: they take its tuning
  bool m_bOwnsSenses = false;
  bool m_bOwnsMover = false;
  bool m_bOwnsGunner = false;
  bool m_bOwnsCover = false;

  /// The goal is the game mode's (plFpsGameMode::GetAiGoal), not where a target was last seen.
  bool m_bFollowsModeGoal = false;
  plVec3 m_vModeGoal = plVec3::MakeZero();

  // peeking out of high cover to fire
  bool m_bPeekSawTarget = false;
  plTime m_PeekUntil;
  plTime m_NextPeek;
  bool m_bHadCover = false;

  float m_fStrafe = 1.0f;
  plTime m_NextStrafeChange;

  void ApplyDifficultyNow();

  /// The AI's own tuning (after its Profile), what a difficulty scales.
  struct Tuning
  {
    float m_fSightRange = 0.0f;
    plAngle m_FieldOfView;
    float m_fAimError = 0.0f;
    plTime m_AimLag;
    plTime m_ReactionTime;
    plUInt32 m_uiBurstMin = 0;
    plUInt32 m_uiBurstMax = 0;
    plTime m_BurstPause;
    float m_fPreferredDistance = 0.0f;
    plAngle m_TurnSpeed;
  };

  Tuning CaptureTuning() const;
  void RestoreTuning(const Tuning& tuning);

  Tuning m_OwnTuning;
  bool m_bOwnTuningCaptured = false;
  plString m_sDifficultyProfile;
  float m_fDifficultyAimErrorScale = 1.0f;
  float m_fDifficultyReactionScale = 1.0f;
  float m_fDifficultyAimLagScale = 1.0f;
  bool m_bHasDifficulty = false;

  plRandom m_Random;
};
