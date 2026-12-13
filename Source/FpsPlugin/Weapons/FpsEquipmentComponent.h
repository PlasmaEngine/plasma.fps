#pragma once

#include <FpsPlugin/Core/FpsTypes.h>

using plFpsEquipmentComponentManager = plComponentManagerSimple<class plFpsEquipmentComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Quick melee and throwables (grenades, equipment) for an actor, besides its weapon.
///
/// Put it on the actor's object. Both strike and throw from the actor's view object (plFpsActorComponent). A
/// controller calls QuickMelee on a press, StartThrow on a press and ReleaseThrow on the release (holding cooks the
/// fuse); ThrowNow throws at once. A throw takes one Throw Ammo Item from the inventory when one is named.
class PL_FPS_DLL plFpsEquipmentComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsEquipmentComponent, plComponent, plFpsEquipmentComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsEquipmentComponent

public:
  plFpsEquipmentComponent();
  ~plFpsEquipmentComponent();

  /// Quick melee damage, reach, cooldown and damage type.
  float m_fMeleeDamage = 45.0f;        // [ property ]
  float m_fMeleeRange = 2.0f;          // [ property ]
  float m_fMeleeCooldown = 0.65f;      // [ property ]
  plString m_sMeleeDamageType = "Melee"; // [ property ]

  /// The thrown object. Empty: a plain projectile. Its plFpsProjectileComponent is set up with the values below.
  plString m_sThrowProjectilePrefab; // [ property ]

  /// The inventory item or ammo a throw takes. Empty: unlimited throws.
  plString m_sThrowAmmoItem; // [ property ]

  float m_fThrowSpeed = 18.0f;      // [ property ]
  float m_fThrowFuseSeconds = 3.0f; // [ property ]
  float m_fThrowDamage = 110.0f;    // [ property ]
  float m_fThrowRadius = 5.5f;      // [ property ]
  float m_fThrowCooldown = 0.75f;   // [ property ]
  plString m_sThrowDamageType = "Explosive"; // [ property ]

  /// \brief Strikes from the view now. Returns false while on cooldown.
  bool QuickMelee(); // [ scriptable ]

  /// \brief Starts cooking a throw. Returns false while on cooldown, already cooking, or without a throwable.
  bool StartThrow(); // [ scriptable ]

  /// \brief Throws what StartThrow cooks. Returns false when nothing is being cooked.
  bool ReleaseThrow(); // [ scriptable ]

  /// \brief Throws at once, with \a fCookedSeconds of the fuse already gone. Returns false while on cooldown or
  /// without a throwable.
  bool ThrowNow(float fCookedSeconds); // [ scriptable ]

  bool IsMeleeReady() const { return m_fMeleeTimer <= 0.0f; } // [ scriptable ]
  bool IsCookingThrow() const { return m_bCooking; }          // [ scriptable ]
  bool HasThrowable() const;                                  // [ scriptable ]

  /// \brief 0 to 1 while cooking a throw; 0 otherwise.
  float GetThrowCookProgress() const; // [ scriptable ]

private:
  void Update();

  float m_fMeleeTimer = 0.0f;
  float m_fThrowTimer = 0.0f;
  bool m_bCooking = false;
  float m_fCookTime = 0.0f;
};
