#pragma once

#include <Core/World/Component.h>
#include <Core/World/ComponentManager.h>
#include <Core/World/World.h>

class plInputComponent;
class plFpsActorComponent;

using FpsStarterPlayerComponentManager = plComponentManagerSimple<class FpsStarterPlayerComponent, plComponentUpdateType::WhenSimulating>;

/// \brief The starter player controller in C++: reads the input map's actions and drives the FPS building blocks.
///
/// Create FPS Player copied it into your project. It is yours: rename it, change what the keys do, or replace it. Put it
/// on the player's root object next to a plInputComponent, a plFpsActorComponent and the blocks it drives (character,
/// inventory, weapon, equipment, interactor, aim assist, lean ability). A block that is missing is skipped.
///
/// It does the same as the C#, AngelScript and Visual Script starters, so you can switch languages and keep the
/// behaviour.
class FpsStarterPlayerComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(FpsStarterPlayerComponent, plComponent, FpsStarterPlayerComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  //////////////////////////////////////////////////////////////////////////
  // FpsStarterPlayerComponent

public:
  FpsStarterPlayerComponent();
  ~FpsStarterPlayerComponent();

  /// Radians of turn per unit of the turn actions, before the player's own look sensitivity.
  float m_fLookSensitivity = 1.0f; // [ property ]

  /// Crouch and aim latch on a press instead of being held. The player's settings (Fps.ToggleCrouch, Fps.ToggleAim)
  /// win over these.
  bool m_bToggleCrouch = false; // [ property ]
  bool m_bToggleAim = false;    // [ property ]

  /// Firing or aiming stops a sprint.
  bool m_bSprintCancelOnFire = true; // [ property ]
  bool m_bSprintCancelOnAim = true;  // [ property ]

private:
  void Update();

  /// The value of an input action, 0 when there is no input component.
  float Read(const plInputComponent* pInput, const char* szAction) const;

  /// Whether an action went down this frame. \a uiBit is the action's bit in m_uiHeld.
  bool Pressed(bool bDown, plUInt32 uiBit);

  /// Stops everything the controller holds down (dead, a menu open, input off).
  void ReleaseAll(plFpsActorComponent& ref_actor);

  plUInt32 m_uiHeld = 0;
  plUInt32 m_uiHeldPrevious = 0;
  bool m_bCrouchLatched = false;
  bool m_bAimLatched = false;
};
