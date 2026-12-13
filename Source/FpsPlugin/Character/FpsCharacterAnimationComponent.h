#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/FpsDLL.h>
#include <RendererCore/AnimationSystem/AnimGraph/AnimController.h>
#include <RendererCore/AnimationSystem/AnimPoseGenerator.h>
#include <RendererCore/AnimationSystem/AnimationClipResource.h>
#include <RendererCore/AnimationSystem/SkeletonResource.h>

class plFpsCharacterComponent;
class plFpsHealthComponent;
class plFpsWeaponComponent;

using plFpsCharacterAnimationComponentManager = plComponentManagerSimple<class plFpsCharacterAnimationComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Which clip a character plays.
struct PL_FPS_DLL plFpsCharacterAnim
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    // Legacy v1/v2 slots (0..8) - never reorder for serialization backwards compatibility.
    Idle,
    Walk,
    Run,
    Air,
    AimIdle,
    AimWalk,
    AimRun,
    Hit,
    Death,

    // Phase 3 extended locomotion & weapon-action slots (9..20).
    CrouchIdle,
    CrouchWalk,
    Slide,
    Ladder,
    Mantle,
    Swim,
    WalkBack,
    StrafeLeft,
    StrafeRight,
    Fire,
    Reload,
    Equip,

    Count,
    LegacyClipCount = 9,
    Default = Idle
  };

  /// \brief What the character is doing, read from its components each frame.
  struct Inputs
  {
    float m_fSpeed = 0.0f;                                        ///< horizontal, metres per second
    bool m_bOnGround = true;
    bool m_bAiming = false;                                       ///< has a target, or fired recently
    bool m_bDead = false;
    float m_fTimeSinceHit = 1000.0f;

    // Extended inputs (defaulted so legacy callers still compile and pass).
    plFpsMovementState::Enum m_MovementState = plFpsMovementState::Idle;
    plVec2 m_vLocalVelocity = plVec2::MakeZero();                 ///< (forward, right) in character space
    float m_fAimPitchDegrees = 0.0f;                              ///< vertical aim angle (+up, -down)
    bool m_bReloading = false;
    bool m_bEquipping = false;
    bool m_bJustFired = false;
    bool m_bUpperBodyLayered = false;                             ///< when true, Hit/Fire/Reload/Equip play on upper layer
  };

  /// \brief Picks the lower-body / primary clip for \a in.
  static Enum Choose(const Inputs& in, float fWalkSpeed, float fRunSpeed, float fHitTime);

  /// \brief Picks an optional upper-body overlay clip (Hit, Fire, Reload, Equip), or Count if none is active.
  static Enum ChooseUpperBody(const Inputs& in, float fHitTime);

  /// \brief Picks a 4-way directional walk clip from local (forward, right) velocity.
  static Enum ChooseDirectionalWalk(const plVec2& vLocalVel, bool bAiming);

  /// \brief Whether the clip loops (death, hit, mantle, fire, reload, equip play once).
  static bool Loops(Enum anim)
  {
    return anim != Hit && anim != Death && anim != Mantle && anim != Fire && anim != Reload && anim != Equip;
  }
};

/// \brief Animates a skinned character from the FPS framework's state: full movement state set, 4-way directional
/// locomotion, upper/lower-body bone masking for Hit/Fire/Reload/Equip, and vertical aim-pitch IK.
///
/// Clips that are not set fall back cleanly to related slots, so a character with only Idle, Walk and Death still works.
class PL_FPS_DLL plFpsCharacterAnimationComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsCharacterAnimationComponent, plComponent, plFpsCharacterAnimationComponentManager);

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;

public:
  plFpsCharacterAnimationComponent();
  ~plFpsCharacterAnimationComponent();

  void SetClipFile(plFpsCharacterAnim::Enum anim, plStringView sFile);
  const char* GetClipFile(plFpsCharacterAnim::Enum anim) const;

  /// A Locomotion Set asset. Set: its clips and speeds replace the ones below when the simulation starts.
  plString m_sLocomotionSet; // [ property ]

  /// \brief The object the character aims at, or invalid: while set, it plays the aiming clips and pitches the upper
  /// body towards it. The FPS AI sets its target here; a controller script can too.
  void SetAimTarget(plGameObjectHandle hTarget) { m_hAimTarget = hTarget; }
  plGameObjectHandle GetAimTarget() const { return m_hAimTarget; }

  // Legacy clips
  void SetIdleClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Idle, sz); }
  const char* GetIdleClip() const { return GetClipFile(plFpsCharacterAnim::Idle); }
  void SetWalkClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Walk, sz); }
  const char* GetWalkClip() const { return GetClipFile(plFpsCharacterAnim::Walk); }
  void SetRunClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Run, sz); }
  const char* GetRunClip() const { return GetClipFile(plFpsCharacterAnim::Run); }
  void SetAirClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Air, sz); }
  const char* GetAirClip() const { return GetClipFile(plFpsCharacterAnim::Air); }
  void SetAimIdleClip(const char* sz) { SetClipFile(plFpsCharacterAnim::AimIdle, sz); }
  const char* GetAimIdleClip() const { return GetClipFile(plFpsCharacterAnim::AimIdle); }
  void SetAimWalkClip(const char* sz) { SetClipFile(plFpsCharacterAnim::AimWalk, sz); }
  const char* GetAimWalkClip() const { return GetClipFile(plFpsCharacterAnim::AimWalk); }
  void SetAimRunClip(const char* sz) { SetClipFile(plFpsCharacterAnim::AimRun, sz); }
  const char* GetAimRunClip() const { return GetClipFile(plFpsCharacterAnim::AimRun); }
  void SetHitClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Hit, sz); }
  const char* GetHitClip() const { return GetClipFile(plFpsCharacterAnim::Hit); }
  void SetDeathClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Death, sz); }
  const char* GetDeathClip() const { return GetClipFile(plFpsCharacterAnim::Death); }

  // Extended clips (Phase 3)
  void SetCrouchIdleClip(const char* sz) { SetClipFile(plFpsCharacterAnim::CrouchIdle, sz); }
  const char* GetCrouchIdleClip() const { return GetClipFile(plFpsCharacterAnim::CrouchIdle); }
  void SetCrouchWalkClip(const char* sz) { SetClipFile(plFpsCharacterAnim::CrouchWalk, sz); }
  const char* GetCrouchWalkClip() const { return GetClipFile(plFpsCharacterAnim::CrouchWalk); }
  void SetSlideClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Slide, sz); }
  const char* GetSlideClip() const { return GetClipFile(plFpsCharacterAnim::Slide); }
  void SetLadderClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Ladder, sz); }
  const char* GetLadderClip() const { return GetClipFile(plFpsCharacterAnim::Ladder); }
  void SetMantleClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Mantle, sz); }
  const char* GetMantleClip() const { return GetClipFile(plFpsCharacterAnim::Mantle); }
  void SetSwimClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Swim, sz); }
  const char* GetSwimClip() const { return GetClipFile(plFpsCharacterAnim::Swim); }
  void SetWalkBackClip(const char* sz) { SetClipFile(plFpsCharacterAnim::WalkBack, sz); }
  const char* GetWalkBackClip() const { return GetClipFile(plFpsCharacterAnim::WalkBack); }
  void SetStrafeLeftClip(const char* sz) { SetClipFile(plFpsCharacterAnim::StrafeLeft, sz); }
  const char* GetStrafeLeftClip() const { return GetClipFile(plFpsCharacterAnim::StrafeLeft); }
  void SetStrafeRightClip(const char* sz) { SetClipFile(plFpsCharacterAnim::StrafeRight, sz); }
  const char* GetStrafeRightClip() const { return GetClipFile(plFpsCharacterAnim::StrafeRight); }
  void SetFireClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Fire, sz); }
  const char* GetFireClip() const { return GetClipFile(plFpsCharacterAnim::Fire); }
  void SetReloadClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Reload, sz); }
  const char* GetReloadClip() const { return GetClipFile(plFpsCharacterAnim::Reload); }
  void SetEquipClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Equip, sz); }
  const char* GetEquipClip() const { return GetClipFile(plFpsCharacterAnim::Equip); }

  float m_fWalkClipSpeed = 1.5f;                               // [ property ]
  float m_fRunClipSpeed = 4.0f;                                // [ property ]
  float m_fWalkThreshold = 0.3f;                               // [ property ]
  float m_fRunThreshold = 3.0f;                                // [ property ]
  plTime m_CrossfadeTime = plTime::MakeFromSeconds(0.2);       // [ property ]
  plTime m_HitReactionTime = plTime::MakeFromSeconds(0.45);    // [ property ]

  /// Upper-body bone mask root (e.g. "spine_01"); Hit, Fire, Reload, and Equip layer onto this subtree so feet keep moving.
  bool m_bUseUpperBodyLayer = true;                            // [ property ]
  plString m_sUpperBodyRootBone = "spine_01";                  // [ property ]

  /// Aim-pitch IK bone (e.g. "spine_02") and blend weight [0..1] for looking up/down at elevated targets.
  plString m_sAimPitchBone = "spine_02";                       // [ property ]
  float m_fAimPitchWeight = 0.55f;                             // [ property ]

  plFpsCharacterAnim::Enum GetCurrentAnim() const { return m_Current.m_Anim; }
  plFpsCharacterAnim::Enum GetUpperBodyAnim() const { return m_UpperBody.m_Anim; }
  float GetCurrentSamplePos() const { return m_Current.m_fPosition; }
  float GetPreviousSamplePos() const { return m_Current.m_fPreviousPosition; }

  /// \brief Resolves an unset slot via the fallback chain (public for tests).
  plFpsCharacterAnim::Enum ResolveClip(plFpsCharacterAnim::Enum anim) const { return Resolve(anim); }

protected:
  void Update();

private:
  struct Layer
  {
    plFpsCharacterAnim::Enum m_Anim = plFpsCharacterAnim::Idle;
    plAnimationClipResourceHandle m_hClip;
    float m_fPosition = 0.0f;
    float m_fPreviousPosition = 0.0f;
    float m_fSpeed = 1.0f;
    bool m_bWrapped = false;
  };

  plFpsCharacterAnim::Enum Resolve(plFpsCharacterAnim::Enum anim) const;
  void Advance(Layer& layer, float fDelta);
  void FindSources();
  void RebuildBoneMasks(const plSkeleton& skeleton);

  plAnimationClipResourceHandle m_hClips[plFpsCharacterAnim::Count];
  plSkeletonResourceHandle m_hSkeleton;

  plComponentHandle m_hCharacter;
  plComponentHandle m_hHealth;
  plComponentHandle m_hWeapon;
  plGameObjectHandle m_hAimTarget;

  Layer m_Current;
  Layer m_Previous;
  Layer m_UpperBody;
  bool m_bUpperBodyActive = false;
  float m_fUpperBodyWeight = 0.0f;
  float m_fBlend = 1.0f;
  plUInt32 m_uiSeenHits = 0;
  plUInt32 m_uiSeenShots = 0;
  float m_fTimeSinceHit = 1000.0f;
  float m_fTimeSinceFire = 1000.0f;
  float m_fSmoothedAimPitch = 0.0f;

  bool m_bBoneMasksBuilt = false;
  plUInt16 m_uiAimPitchJointIdx = plInvalidJointIndex;
  plDynamicArray<ozz::math::SimdFloat4, plAlignedAllocatorWrapper> m_UpperBodyWeights;
  plDynamicArray<ozz::math::SimdFloat4, plAlignedAllocatorWrapper> m_LowerBodyWeights;

  plAnimPoseGenerator m_PoseGenerator;
};
