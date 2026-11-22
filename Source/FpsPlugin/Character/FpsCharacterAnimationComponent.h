#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/FpsDLL.h>
#include <RendererCore/AnimationSystem/AnimPoseGenerator.h>
#include <RendererCore/AnimationSystem/AnimationClipResource.h>
#include <RendererCore/AnimationSystem/SkeletonResource.h>

class plFpsCharacterComponent;
class plFpsHealthComponent;
class plFpsWeaponComponent;
class plFpsAiShooterComponent;

using plFpsCharacterAnimationComponentManager = plComponentManagerSimple<class plFpsCharacterAnimationComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Which clip a character plays.
struct PL_FPS_DLL plFpsCharacterAnim
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    Idle,
    Walk,
    Run,
    Air,
    AimIdle,
    AimWalk,
    AimRun,
    Hit,
    Death,

    Count,
    Default = Idle
  };

  /// \brief What the character is doing, read from its components each frame.
  struct Inputs
  {
    float m_fSpeed = 0.0f;        ///< horizontal, metres per second
    bool m_bOnGround = true;
    bool m_bAiming = false;       ///< has a target, or fired recently
    bool m_bDead = false;
    float m_fTimeSinceHit = 1000.0f;
  };

  /// \brief Picks the clip for \a in. Slots without a clip fall back (aim clips to the plain ones, Air to Idle).
  /// \a fWalkSpeed is the speed from which the character walks, \a fRunSpeed the speed from which it runs, and
  /// \a fHitTime how long the hit reaction plays.
  static Enum Choose(const Inputs& in, float fWalkSpeed, float fRunSpeed, float fHitTime);

  /// \brief Whether the clip loops (death and hit reactions play once).
  static bool Loops(Enum anim) { return anim != Hit && anim != Death; }
};

/// \brief Animates a skinned character from the FPS framework's state: idle, walk and run (scaled to the measured
/// speed), the aiming variants while it has a target or is firing, a hit reaction when it takes damage, and death.
/// Clip changes cross-fade.
///
/// Put it next to the plAnimatedMeshComponent (usually a child of the character). It reads the plFpsCharacterComponent,
/// plFpsHealthComponent and plFpsAiShooterComponent above it and the plFpsWeaponComponent below that character.
/// Clips that are not set fall back to a related one, so a character with only Idle, Walk and Death still works.
class PL_FPS_DLL plFpsCharacterAnimationComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsCharacterAnimationComponent, plComponent, plFpsCharacterAnimationComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsCharacterAnimationComponent

public:
  plFpsCharacterAnimationComponent();
  ~plFpsCharacterAnimationComponent();

  void SetClipFile(plFpsCharacterAnim::Enum anim, plStringView sFile);

  /// \brief The clip asset of a slot, or "" when it has none.
  const char* GetClipFile(plFpsCharacterAnim::Enum anim) const;

  /// A Locomotion Set asset. Set: its clips and speeds replace the ones below when the simulation starts.
  plString m_sLocomotionSet; // [ property ]

  // one accessor pair per slot, for reflection
  void SetIdleClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Idle, sz); }         // [ property ]
  const char* GetIdleClip() const { return GetClipFile(plFpsCharacterAnim::Idle); }
  void SetWalkClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Walk, sz); }         // [ property ]
  const char* GetWalkClip() const { return GetClipFile(plFpsCharacterAnim::Walk); }
  void SetRunClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Run, sz); }           // [ property ]
  const char* GetRunClip() const { return GetClipFile(plFpsCharacterAnim::Run); }
  void SetAirClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Air, sz); }           // [ property ]
  const char* GetAirClip() const { return GetClipFile(plFpsCharacterAnim::Air); }
  void SetAimIdleClip(const char* sz) { SetClipFile(plFpsCharacterAnim::AimIdle, sz); }   // [ property ]
  const char* GetAimIdleClip() const { return GetClipFile(plFpsCharacterAnim::AimIdle); }
  void SetAimWalkClip(const char* sz) { SetClipFile(plFpsCharacterAnim::AimWalk, sz); }   // [ property ]
  const char* GetAimWalkClip() const { return GetClipFile(plFpsCharacterAnim::AimWalk); }
  void SetAimRunClip(const char* sz) { SetClipFile(plFpsCharacterAnim::AimRun, sz); }     // [ property ]
  const char* GetAimRunClip() const { return GetClipFile(plFpsCharacterAnim::AimRun); }
  void SetHitClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Hit, sz); }           // [ property ]
  const char* GetHitClip() const { return GetClipFile(plFpsCharacterAnim::Hit); }
  void SetDeathClip(const char* sz) { SetClipFile(plFpsCharacterAnim::Death, sz); }       // [ property ]
  const char* GetDeathClip() const { return GetClipFile(plFpsCharacterAnim::Death); }

  /// The speed the walk and run clips were animated for: playback is scaled by measured speed over this.
  float m_fWalkClipSpeed = 1.5f; // [ property ]
  float m_fRunClipSpeed = 4.0f;  // [ property ]

  /// From this speed the character walks, and from this one it runs.
  float m_fWalkThreshold = 0.3f; // [ property ]
  float m_fRunThreshold = 3.0f;  // [ property ]

  /// How long a clip change blends.
  plTime m_CrossfadeTime = plTime::MakeFromSeconds(0.2); // [ property ]

  /// How long the hit reaction plays (0 turns it off).
  plTime m_HitReactionTime = plTime::MakeFromSeconds(0.45); // [ property ]

  /// The current clip (for debugging and tests).
  plFpsCharacterAnim::Enum GetCurrentAnim() const { return m_Current.m_Anim; }

protected:
  void Update();

private:
  struct Layer
  {
    plFpsCharacterAnim::Enum m_Anim = plFpsCharacterAnim::Idle;
    plAnimationClipResourceHandle m_hClip;
    float m_fPosition = 0.0f;
    float m_fSpeed = 1.0f;
  };

  plFpsCharacterAnim::Enum Resolve(plFpsCharacterAnim::Enum anim) const;
  void Advance(Layer& layer, float fDelta);
  void FindSources();

  plAnimationClipResourceHandle m_hClips[plFpsCharacterAnim::Count];
  plSkeletonResourceHandle m_hSkeleton;

  plComponentHandle m_hCharacter;
  plComponentHandle m_hHealth;
  plComponentHandle m_hWeapon;
  plComponentHandle m_hAi;

  Layer m_Current;
  Layer m_Previous;
  float m_fBlend = 1.0f; // 1 = only the current layer
  plUInt32 m_uiSeenHits = 0;
  float m_fTimeSinceHit = 1000.0f;

  plAnimPoseGenerator m_PoseGenerator;
};
