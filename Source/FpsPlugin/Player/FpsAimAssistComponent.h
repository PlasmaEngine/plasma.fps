#pragma once

#include <FpsPlugin/Core/FpsTypes.h>

using plFpsAimAssistComponentManager = plComponentManager<class plFpsAimAssistComponent, plBlockStorageType::Compact>;

/// \brief Gamepad aim assist: slows the look near a hostile target and pulls the aim towards it.
///
/// Put it on the actor's object. It aims from the actor's view object. The controller calls Compute once a frame with
/// the right stick's deflection, then scales its yaw input with GetSensitivityScale() and adds GetYawPull().
class PL_FPS_DLL plFpsAimAssistComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsAimAssistComponent, plComponent, plFpsAimAssistComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsAimAssistComponent

public:
  plFpsAimAssistComponent();
  ~plFpsAimAssistComponent();

  float m_fSlowdown = 0.55f;      // [ property ] look speed scale at the target's centre
  float m_fMagnetism = 35.0f;     // [ property ] degrees per second of pull at full stick
  float m_fRange = 35.0f;         // [ property ]
  float m_fConeDegrees = 8.0f;    // [ property ]
  float m_fTargetHeight = 1.1f;   // [ property ] aim point above the target's origin

  /// \brief Finds the closest hostile target in the cone and works out the slowdown and pull for this frame.
  /// \a fStickMagnitude is the look stick's deflection, 0 to 1; nothing is assisted below 0.05. Returns whether a
  /// target is in the cone.
  bool Compute(float fStickMagnitude); // [ scriptable ]

  /// \brief The look speed scale from the last Compute, 1 without a target.
  float GetSensitivityScale() const { return m_fSensitivityScale; } // [ scriptable ]

  /// \brief The yaw pull from the last Compute in radians (positive turns left), 0 without a target.
  float GetYawPull() const { return m_fYawPull; } // [ scriptable ]

  struct Result
  {
    float m_fSlowdownScale = 1.0f;
    float m_fYawPullRadians = 0.0f;
    bool m_bTargetInCone = false;
  };

  /// \brief The aim assist for one target, without a world: look speed scale and yaw pull towards \a vTargetPos.
  static Result ComputeForTarget(const plVec3& vViewPos, const plVec3& vViewForward, const plVec3& vTargetPos, float fRange, float fConeDegrees, float fSlowdown, float fMagnetismDegPerSec, float fStickMagnitude, float fDelta);

private:
  float m_fSensitivityScale = 1.0f;
  float m_fYawPull = 0.0f;
};
