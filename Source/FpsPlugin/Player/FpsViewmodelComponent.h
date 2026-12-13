#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/FpsDLL.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

class plFpsWeaponComponent;

using plFpsViewmodelComponentManager = plComponentManagerSimple<class plFpsViewmodelComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Shows the held weapon in first person: spawns the weapon's Viewmodel Prefab under this object and moves it
/// with sway, walk bob, the aim offset, a lowered sprint pose, a reload motion and a kick per shot. A child of the prefab
/// named "Magazine" drops out and goes back in during magazine reloads.
///
/// Put it on a child of the camera object, where the weapon should sit at the hip. Shots come from a child of the
/// viewmodel prefab named "Muzzle" when there is one.
///
/// The spawned prefab receives plMsgGenericEvent "Fire", "Reload" and "Equip" (sent to the whole prefab), so an
/// animation graph or a script in it can play the matching animations. Without animations the procedural motion still
/// shows what happens.
class PL_FPS_DLL plFpsViewmodelComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsViewmodelComponent, plComponent, plFpsViewmodelComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsViewmodelComponent

public:
  plFpsViewmodelComponent();
  ~plFpsViewmodelComponent();

  /// How strongly the weapon lags behind turning (metres per radian).
  float m_fSwayAmount = 0.02f; // [ property ]

  /// Walk bob size in metres at full walking speed.
  float m_fBobAmount = 0.012f; // [ property ]

  /// Kick back per shot, in metres.
  float m_fKickBack = 0.025f; // [ property ]

  /// Pitch kick per shot.
  plAngle m_KickPitch = plAngle::MakeFromDegree(2.5f); // [ property ]

  /// Rotation of the lowered (sprinting) pose: pitched down and rolled.
  plAngle m_LoweredPitch = plAngle::MakeFromDegree(25.0f); // [ property ]
  plAngle m_LoweredYaw = plAngle::MakeFromDegree(20.0f);   // [ property ]

  /// How far the weapon rolls over during a reload, to show the magazine well.
  plAngle m_ReloadRoll = plAngle::MakeFromDegree(32.0f); // [ property ]

  /// Anti-wall clipping: forward sphere cast retracts and cants the viewmodel when close to a wall. Zero disables.
  float m_fWallCheckDistance = 0.65f;  // [ property ]
  float m_fWallRetractMax = 0.25f;     // [ property ]
  plUInt8 m_uiWallCheckLayer = 0;      // [ property ]

  /// Procedural roll when strafing and cant when crouching, plus jump/land vertical spring impulse.
  plAngle m_StrafeRoll = plAngle::MakeFromDegree(2.5f);   // [ property ]
  plAngle m_CrouchCant = plAngle::MakeFromDegree(6.0f);   // [ property ]
  float m_fJumpLandSpring = 0.04f;                        // [ property ]

  /// \brief Triggers a dedicated melee slash/lunge animation curve (used for melee weapons and quick-melee).
  void TriggerMeleeSwing(float fDuration = 0.32f); // [ scriptable ]

  void OnMsgMeleeSwing(struct plMsgFpsMeleeSwing&) { TriggerMeleeSwing(0.32f); }

  struct MeleePose
  {
    plVec3 m_vOffset = plVec3::MakeZero();
    plAngle m_Pitch;
    plAngle m_Yaw;
    plAngle m_Roll;
  };

  static MeleePose ComputeMeleePose(float fProgress);

  /// \brief The procedural reload: where the weapon is at \a fProgress (0-1 through the reload, or through one round for
  /// per-round reloads) while \a fWeight (0-1) blends the reload pose in and out.
  ///
  /// A magazine reload tilts the weapon over, jolts as the magazine comes out, bumps as the new one seats and pulls back
  /// for the charging handle before it returns. A per-round reload stays tilted and pushes once per round.
  struct ReloadPose
  {
    plVec3 m_vOffset = plVec3::MakeZero(); ///< metres, viewmodel space (x forward, y right, z up)
    plAngle m_Roll;
    plAngle m_Pitch;
    float m_fMagazineDrop = 0.0f; ///< 0-1: how far a "Magazine" child is out of the weapon
  };

  static ReloadPose ComputeReloadPose(float fProgress, float fWeight, bool bPerRound, plAngle roll);

private:
  void Update();
  void Respawn(const plFpsWeaponData* pData);
  void SendToViewmodel(const char* szEvent);
  plFpsWeaponComponent* FindWeapon() const;

  plTransform m_HipTransform = plTransform::MakeIdentity();
  bool m_bHasHip = false;

  plFpsWeaponDataResourceHandle m_hShownData;
  plGameObjectHandle m_hSpawned;

  plUInt32 m_uiLastShotCounter = 0;
  plEnum<plFpsWeaponState> m_LastState;

  plQuat m_qLastCamera = plQuat::MakeIdentity();
  bool m_bHasCamera = false;

  plVec2 m_vSway = plVec2::MakeZero();
  float m_fBobPhase = 0.0f;
  float m_fBobWeight = 0.0f;
  float m_fLowered = 0.0f;
  float m_fDip = 0.0f;
  float m_fReloadWeight = 0.0f;
  plGameObjectHandle m_hMagazine;
  plVec3 m_vMagazineRest = plVec3::MakeZero();
  float m_fKick = 0.0f;
  float m_fKickVelocity = 0.0f;
  float m_fWallRetract = 0.0f;
  float m_fStrafeRollAmount = 0.0f;
  float m_fCrouchCantAmount = 0.0f;
  float m_fJumpDip = 0.0f;
  float m_fJumpDipVelocity = 0.0f;
  float m_fMeleeTime = -1.0f;
  float m_fMeleeDuration = 0.32f;
  bool m_bWasGrounded = true;
  plVec3 m_vLastOwnerPos = plVec3::MakeZero();
};
