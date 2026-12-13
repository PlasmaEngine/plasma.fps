#pragma once

#include <FpsPlugin/Core/FpsTypes.h>

class plFpsCharacterComponent;

/// \brief An optional movement ability of a plFpsCharacterComponent on the same object.
///
/// The character only slides, mantles, climbs ladders, swims, leans or spends stamina while the matching ability
/// component is on its object (and active). The Movement Profile tunes each ability. Without any of them the character
/// walks, sprints, crouches and jumps.
class PL_FPS_DLL plFpsMovementAbilityComponent : public plComponent
{
  PL_DECLARE_ABSTRACT_COMPONENT_TYPE(plFpsMovementAbilityComponent, plComponent);

public:
  plFpsMovementAbilityComponent();
  ~plFpsMovementAbilityComponent();

  /// \brief The character on this object, or nullptr.
  plFpsCharacterComponent* GetCharacter() const;
};

//////////////////////////////////////////////////////////////////////////

using plFpsSlideAbilityComponentManager = plComponentManager<class plFpsSlideAbilityComponent, plBlockStorageType::Compact>;

/// \brief Crouching while sprinting starts a slide that follows the slope.
class PL_FPS_DLL plFpsSlideAbilityComponent : public plFpsMovementAbilityComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsSlideAbilityComponent, plFpsMovementAbilityComponent, plFpsSlideAbilityComponentManager);

public:
  plFpsSlideAbilityComponent();
  ~plFpsSlideAbilityComponent();

  bool IsSliding() const;                  // [ scriptable ]
  float GetCooldownRemaining() const;      // [ scriptable ]
};

//////////////////////////////////////////////////////////////////////////

using plFpsMantleAbilityComponentManager = plComponentManager<class plFpsMantleAbilityComponent, plBlockStorageType::Compact>;

/// \brief A jump next to a ledge in reach climbs it, also from the air and out of water.
class PL_FPS_DLL plFpsMantleAbilityComponent : public plFpsMovementAbilityComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsMantleAbilityComponent, plFpsMovementAbilityComponent, plFpsMantleAbilityComponentManager);

public:
  plFpsMantleAbilityComponent();
  ~plFpsMantleAbilityComponent();

  bool IsMantling() const; // [ scriptable ]
};

//////////////////////////////////////////////////////////////////////////

using plFpsLadderAbilityComponentManager = plComponentManager<class plFpsLadderAbilityComponent, plBlockStorageType::Compact>;

/// \brief Climbs plFpsLadderComponent volumes when walking into them. A jump lets go.
class PL_FPS_DLL plFpsLadderAbilityComponent : public plFpsMovementAbilityComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsLadderAbilityComponent, plFpsMovementAbilityComponent, plFpsLadderAbilityComponentManager);

public:
  plFpsLadderAbilityComponent();
  ~plFpsLadderAbilityComponent();

  bool IsOnLadder() const; // [ scriptable ]
};

//////////////////////////////////////////////////////////////////////////

using plFpsSwimAbilityComponentManager = plComponentManager<class plFpsSwimAbilityComponent, plBlockStorageType::Compact>;

/// \brief Swims and dives in water volumes, with breath and drowning. Steer it with the character's SetSwimInput.
class PL_FPS_DLL plFpsSwimAbilityComponent : public plFpsMovementAbilityComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsSwimAbilityComponent, plFpsMovementAbilityComponent, plFpsSwimAbilityComponentManager);

public:
  plFpsSwimAbilityComponent();
  ~plFpsSwimAbilityComponent();

  bool IsSwimming() const; // [ scriptable ]
  float GetBreath() const; // [ scriptable ]
};

//////////////////////////////////////////////////////////////////////////

using plFpsLeanAbilityComponentManager = plComponentManager<class plFpsLeanAbilityComponent, plBlockStorageType::Compact>;

/// \brief A tactical lean that stops before walls. A plFpsViewFeedbackComponent rolls the camera with it.
class PL_FPS_DLL plFpsLeanAbilityComponent : public plFpsMovementAbilityComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsLeanAbilityComponent, plFpsMovementAbilityComponent, plFpsLeanAbilityComponentManager);

public:
  plFpsLeanAbilityComponent();
  ~plFpsLeanAbilityComponent();

  /// \brief -1 (left) to 1 (right). Hold it every frame.
  void SetLeanInput(float fLean); // [ scriptable ]

  /// \brief The smoothed lean, cut short by walls.
  float GetLeanAmount() const; // [ scriptable ]
};

//////////////////////////////////////////////////////////////////////////

using plFpsStaminaAbilityComponentManager = plComponentManager<class plFpsStaminaAbilityComponent, plBlockStorageType::Compact>;

/// \brief Sprinting, sliding and jumping cost stamina (the profile's Max Stamina and costs); without stamina the
/// character can not sprint.
class PL_FPS_DLL plFpsStaminaAbilityComponent : public plFpsMovementAbilityComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsStaminaAbilityComponent, plFpsMovementAbilityComponent, plFpsStaminaAbilityComponentManager);

public:
  plFpsStaminaAbilityComponent();
  ~plFpsStaminaAbilityComponent();

  float GetStamina() const;         // [ scriptable ]
  float GetStaminaFraction() const; // [ scriptable ]

  /// \brief Adds stamina (an energy drink), up to the maximum.
  void Restore(float fAmount); // [ scriptable ]

  /// \brief Takes stamina away, down to zero.
  void Drain(float fAmount); // [ scriptable ]
};
