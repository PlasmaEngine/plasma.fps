#pragma once

#include <Core/World/World.h>
#include <Foundation/Math/Random.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/GameMode/FpsAiMover.h>

struct plFpsGameEvent;

using plFpsAiShooterComponentManager = plComponentManagerSimple<class plFpsAiShooterComponent, plComponentUpdateType::WhenSimulating>;

/// \brief A simple enemy brain for FPS waves: finds a player it can see, turns to face them, keeps a preferred
/// distance and fires bursts with the plFpsWeaponComponent below it, missing by Aim Error.
///
/// It hears gunfire within the weapon's loudness and turns toward it. Works without plasma.ai; with plasma.ai a
/// behaviour can drive the same character and weapon instead.
///
/// Expects an FPS character on this object and a child object (Eye Object) that the weapon aims with.
class PL_FPS_DLL plFpsAiShooterComponent : public plComponent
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

  /// \brief The player being fought, or an invalid handle.
  plGameObjectHandle GetTarget() const { return m_hTarget; }

  /// \brief What walks this AI along navmesh paths.
  const plFpsAiMover& GetMover() const { return m_Mover; }

  /// \brief Whether the AI holds a claimed cover point, and where it is.
  bool HasCover(plVec3* out_pPosition = nullptr) const
  {
    if (out_pPosition != nullptr)
      *out_pPosition = m_vCover;
    return m_bHasCover;
  }

  /// \brief Plays at \a difficulty: its AI Profile (if any) and its aim, reaction and aim lag scales, on top of this
  /// AI's own tuning. Applying another difficulty later starts from the own tuning again. An AI without one takes the
  /// running mode's when it starts.
  void ApplyDifficulty(const struct plFpsDifficulty& difficulty);

private:
  const char* DummyGetter() const { return nullptr; }

  void Update();
  void OnGameEvent(const plFpsGameEvent& e);
  bool CanSee(const plGameObject* pTarget, plVec3& out_vAimPoint) const;
  bool HasClearRay(const plVec3& vEye, const plVec3& vPoint, const plGameObject* pTarget) const;
  bool IsAlly(const plGameObject* pOther) const;
  void ApplyWhiskerAvoidance(float& inout_fForward, float& inout_fRight) const;

  /// Searches, claims and validates the cover point fought from.
  void UpdateCover(plTime now, const plVec3& vPosition);
  void DropCover();

  /// Lowers the eye while crouched behind low cover, so hiding breaks the line of sight both ways.
  void UpdateEyeHeight(bool bCrouched, float fDelta);

public:
  /// \brief Whether \a pOther is an ally of this AI (public for tests and squad helpers).
  bool IsFriendlyTo(const plGameObject* pOther) const { return IsAlly(pOther); }

private:

  plGameObjectHandle m_hEye;
  plGameObjectHandle m_hTarget;
  plTime m_SeenSince;
  bool m_bSeeing = false;
  plVec3 m_vLastKnown = plVec3::MakeZero();
  bool m_bHasLastKnown = false;

  /// m_vLastKnown is a goal the game mode gave (plFpsGameMode::GetAiGoal), not where a target was last seen.
  bool m_bFollowsModeGoal = false;

  plFpsAiMover m_Mover;

  // the enemy fought, also while it is hidden behind the cover this AI fights from
  plVec3 m_vThreat = plVec3::MakeZero();
  plTime m_LastSeen;
  bool m_bHasThreat = false;

  // cover: a plasma.ai cover point claimed for this AI, and peeking out of high cover to fire
  plUInt32 m_uiCoverQuery = 0xFFFFFFFF;
  plTime m_NextCoverSearch;
  plVec3 m_vCover = plVec3::MakeZero();
  bool m_bHasCover = false;
  bool m_bHighCover = false;
  bool m_bPeeking = false;
  bool m_bPeekSawTarget = false;
  plVec3 m_vPeek = plVec3::MakeZero();
  plTime m_PeekUntil;
  plTime m_NextPeek;

  float m_fEyeHeight = 0.0f;
  float m_fEyeDrop = 0.0f;
  bool m_bEyeHeightCaptured = false;

  plUInt32 m_uiBurstLeft = 0;
  plUInt32 m_uiLastShotCounter = 0;
  plTime m_NextBurst;
  plVec2 m_vAimOffset = plVec2::MakeZero();
  plVec2 m_vAimGoal = plVec2::MakeZero();
  plTime m_NextAimGoal;
  plVec3 m_vTrackedAim = plVec3::MakeZero();
  bool m_bHasTrackedAim = false;
  float m_fStrafe = 1.0f;
  plTime m_NextStrafeChange;
  bool m_bSubscribed = false;
  bool m_bHasFiringSlot = false;
  plComponentHandle m_hCachedWeapon;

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
