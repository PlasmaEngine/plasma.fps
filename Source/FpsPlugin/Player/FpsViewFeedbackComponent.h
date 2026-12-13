#pragma once

#include <FpsPlugin/Core/FpsTypes.h>

struct plMsgFpsViewFeedback;

using plFpsViewFeedbackComponentManager = plComponentManager<class plFpsViewFeedbackComponent, plBlockStorageType::Compact>;

/// \brief Applies what the FPS blocks ask of an actor's view to its camera: aim-down-sights zoom, lean, hit shake and
/// the landing dip, through the player's camera director (plasma.cameras).
///
/// Put it on the actor's object, beside plFpsActorComponent. The weapon, character and health send it
/// plMsgFpsViewFeedback; scripts can call it directly too. Without it the view has no feedback.
class PL_FPS_DLL plFpsViewFeedbackComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsViewFeedbackComponent, plComponent, plFpsViewFeedbackComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsViewFeedbackComponent

public:
  plFpsViewFeedbackComponent();
  ~plFpsViewFeedbackComponent();

  bool m_bZoom = true;    // [ property ]
  bool m_bLean = true;    // [ property ]
  bool m_bShake = true;   // [ property ]
  bool m_bLanding = true; // [ property ]

  /// Scales shakes and landing dips (on top of the accessibility screen shake setting).
  float m_fImpulseScale = 1.0f; // [ property ]

  /// \brief Zooms the view in (aim down sights) to \a fFovScale of its field of view, or back out.
  void SetZoom(bool bZoomed, float fFovScale); // [ scriptable ]

  /// \brief Leans the view, -1 (left) to 1 (right).
  void SetLean(float fLean); // [ scriptable ]

  /// \brief Shakes the view, strength 0 to 1.
  void Shake(float fStrength); // [ scriptable ]

  void OnMsgViewFeedback(plMsgFpsViewFeedback& msg);
};
