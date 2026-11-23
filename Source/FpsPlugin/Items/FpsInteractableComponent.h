#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/FpsDLL.h>

struct plMsgFpsUse;

using plFpsInteractableComponentManager = plComponentManager<class plFpsInteractableComponent, plBlockStorageType::Compact>;

/// \brief Something a player can Use: a door, a switch, a terminal.
///
/// A player looking at it within Use Distance sees Prompt on the HUD; pressing Use (held for Hold Time, if set) sends
/// plMsgFpsUse to this object, where a script or another component reacts. The player finds it by looking at a physics
/// shape on this object or a child, or, without one, by pointing roughly at the object.
class PL_FPS_DLL plFpsInteractableComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsInteractableComponent, plComponent, plFpsInteractableComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnActivated() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsInteractableComponent

public:
  plFpsInteractableComponent();
  ~plFpsInteractableComponent();

  /// Shown on the HUD, e.g. "Open door". The HUD adds the key.
  plString m_sPrompt = "Use"; // [ property ]

  float m_fUseDistance = 2.0f; // [ property ]

  /// Use must be held this long. Zero uses on press.
  plTime m_HoldTime; // [ property ]

  /// Only usable once; afterwards the prompt disappears.
  bool m_bSingleUse = false; // [ property ]

  /// Turn off to hide the prompt and ignore Use, e.g. a locked door.
  bool m_bEnabled = true; // [ property ]

  /// An item the user must carry (inventory item name), e.g. "RedKey". Empty: none.
  plString m_sRequiredItem; // [ property ]

  /// Shown instead of Prompt when the required item is missing.
  plString m_sMissingItemPrompt = "Locked"; // [ property ]

  bool IsUsable() const { return m_bEnabled && !(m_bSingleUse && m_bUsed); } // [ scriptable ]

  void SetEnabled(bool bEnabled) { m_bEnabled = bEnabled; }                 // [ scriptable ]

  /// \brief Whether someone has used it since the simulation started (Interact objectives read it).
  bool WasUsed() const { return m_bUsed; }

  /// \brief Uses it on behalf of \a hUser. Returns false when it is not usable or the user lacks the required item.
  bool Use(plGameObjectHandle hUser);

  /// \brief Whether \a pUser carries the required item (always true without one).
  bool HasRequiredItem(plGameObject* pUser) const;

private:
  bool m_bUsed = false;
};
