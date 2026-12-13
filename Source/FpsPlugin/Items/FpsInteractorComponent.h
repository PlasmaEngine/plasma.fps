#pragma once

#include <FpsPlugin/Core/FpsTypes.h>

class plFpsInteractableComponent;

using plFpsInteractorComponentManager = plComponentManagerSimple<class plFpsInteractorComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Finds the plFpsInteractableComponent an actor looks at, keeps its prompt and uses it.
///
/// Put it on the actor's object. It looks from the actor's view object (plFpsActorComponent). A controller calls
/// SetUseHeld every frame with the state of its Use input: a press uses an interactable without a hold time, holding
/// fills the progress of one with a hold time. Raises plMsgFpsFocusChanged on its object when the focus changes.
class PL_FPS_DLL plFpsInteractorComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsInteractorComponent, plComponent, plFpsInteractorComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsInteractorComponent

public:
  plFpsInteractorComponent();
  ~plFpsInteractorComponent();

  /// Physics collision layer of the rays that find interactables and check that nothing is in between.
  plUInt8 m_uiInteractionLayer = 0; // [ property ]

  /// \brief Whether Use is held this frame. Hold it every frame.
  void SetUseHeld(bool bHeld); // [ scriptable ]

  /// \brief Uses the interactable in focus now, without its hold time. Returns false when there is none or the
  /// actor lacks its required item.
  bool Use(); // [ scriptable ]

  /// \brief The interactable in focus, or nullptr.
  plFpsInteractableComponent* GetFocused() const;

  /// \brief The object of the interactable in focus; invalid when there is none.
  plGameObjectHandle GetFocusedObject() const; // [ scriptable ]

  /// \brief The prompt for the interactable in focus ("Open door", "Locked"), empty when there is none.
  plString GetPrompt() const { return m_sPrompt; } // [ scriptable ]

  /// \brief 0 to 1 while Use is held on an interactable with a hold time.
  float GetUseProgress() const { return m_fUseProgress; } // [ scriptable ]

private:
  void Update();
  plFpsInteractableComponent* FindTarget(const plVec3& vEye, const plVec3& vDir) const;
  void SetFocus(plFpsInteractableComponent* pFocus, plStringView sPrompt);

  bool m_bUseHeld = false;
  bool m_bUseHeldBefore = false;
  bool m_bUseReleaseRequired = false;

  plComponentHandle m_hFocused;
  plString m_sPrompt;
  float m_fUseProgress = 0.0f;
};
