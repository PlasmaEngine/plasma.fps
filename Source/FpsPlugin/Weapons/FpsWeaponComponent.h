#pragma once

#include <Foundation/Math/Random.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

class plFpsInventoryComponent;
class plFpsCharacterComponent;

using plFpsWeaponComponentManager = plComponentManagerSimple<class plFpsWeaponComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Runs a Weapon asset: trigger, rate of fire, magazine and reload, spread and bloom, recoil, aiming.
///
/// Put it on the player (or an AI) and point Aim Object at the camera: shots go where that object looks. Reserve
/// ammo comes from a plFpsInventoryComponent on this object or a parent; without one the reserve is unlimited.
/// Recoil is sent to the Aim Object as a camera Recoil impulse, which a plCameraRecoilModifier turns into the kick.
///
/// A controller (player input, AI, a script) calls SetTriggerDown and SetAiming every frame and Reload on demand.
/// Raises plMsgFpsWeaponFired and plMsgFpsReloaded on its object; aiming zooms the actor's view through
/// plFpsViewFeedbackComponent.
class PL_FPS_DLL plFpsWeaponComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsWeaponComponent, plComponent, plFpsWeaponComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsWeaponComponent

public:
  plFpsWeaponComponent();
  ~plFpsWeaponComponent();

  /// The weapon held at the start. An inventory replaces it with its own selection.
  void SetWeaponDataFile(plStringView sFile); // [ property ]
  plStringView GetWeaponDataFile() const;     // [ property ]

  /// Shots start at this object and go along its X axis (the camera). Empty: this object.
  void SetAimObjectReference(const char* szReference); // [ property ]

  /// Without an inventory, no reserve is needed to reload.
  bool m_bInfiniteReserve = true; // [ property ]

  /// \brief Switches to another weapon. \a iMagazine < 0 fills the magazine.
  void Equip(const plFpsWeaponDataResourceHandle& hData, plInt32 iMagazine = -1);
  void Holster();

  void SetTriggerDown(bool bDown);    // [ scriptable ]
  void SetAltTriggerDown(bool bDown); // [ scriptable ]
  void SetAiming(bool bAiming);       // [ scriptable ]

  /// \brief Cycles through the weapon's AllowedTriggerModes. Returns true if the trigger mode changed.
  bool CycleFireMode(); // [ scriptable ]

  /// \brief Active trigger mode (override from CycleFireMode, or weapon's default TriggerMode).
  plFpsTriggerMode::Enum GetActiveTriggerMode() const;

  /// \brief Can not fire while lowered (the player sprints, slides, climbs).
  void SetLowered(bool bLowered); // [ scriptable ]

  /// \brief Starts a reload if the magazine is not full and there is reserve ammo.
  bool Reload(); // [ scriptable ]

  /// \brief Reloads even with a full magazine (the cvar Fps.Debug.Reload uses it to show the reload).
  bool ForceReload();

  /// \brief Fires one shot right now if possible, ignoring trigger mode and rate. For scripts and AI.
  bool FireOnce(); // [ scriptable ]

  /// \brief The object that gets kill credit and is never hit by its own shots. Default: the topmost parent.
  void SetShooter(plGameObjectHandle hShooter) { m_hShooter = hShooter; }

  /// \brief Where muzzle effects and projectiles appear. Set by the viewmodel; default: the aim object.
  ///
  /// An object without components gets a child of its own, because an effect that ends also deletes its empty parents.
  void SetMuzzleObject(plGameObjectHandle hMuzzle);
  plGameObjectHandle GetMuzzleObject() const { return m_hMuzzle; }

  plFpsWeaponState::Enum GetState() const { return m_State; } // [ scriptable ]
  plUInt32 GetAmmoInMagazine() const { return m_uiMagazine; } // [ scriptable ]
  plUInt32 GetReserveAmmo() const;                            // [ scriptable ]
  bool IsAiming() const { return m_bAiming; }                 // [ scriptable ]

  /// \brief 0 at the hip, 1 fully aimed, blending over the weapon's Aim Time.
  float GetAimAmount() const { return m_fAimAmount; } // [ scriptable ]

  /// \brief The movement speed scale for the current aim: the weapon's Aim Move Scale while aiming, else 1.
  float GetAimMoveScale() const; // [ scriptable ]

  /// \brief The look speed scale for the current aim amount (the weapon's Aim Look Scale when fully aimed).
  float GetAimLookScale() const; // [ scriptable ]

  bool IsReloading() const { return m_State == plFpsWeaponState::Reloading; } // [ scriptable ]

  plInt32 GetStateInt() const { return (plInt32)m_State; } // [ scriptable ]

  /// \brief The current cone half angle in degrees: movement, aiming and bloom included.
  float GetCurrentSpread() const { return m_fCurrentSpread; } // [ scriptable ]

  /// \brief 0 to 1 while reloading.
  float GetReloadProgress() const; // [ scriptable ]

  /// \brief Shots fired since the weapon was equipped. The viewmodel uses it to detect new shots.
  plUInt32 GetShotCounter() const { return m_uiShotCounter; }

  /// \brief Seconds since the last shot.
  float GetTimeSinceShot() const { return m_fTimeSinceShot; }

  const plFpsWeaponDataResourceHandle& GetWeaponData() const { return m_hData; }

  /// \brief The loaded weapon data, or nullptr.
  const plFpsWeaponData* AcquireData() const;

  /// \brief Whether the weapon needs ammo at all (melee weapons do not).
  bool UsesAmmo() const;

private:
  const char* DummyGetter() const { return nullptr; }

  void Update();
  void FireShot(const plFpsWeaponData& data, bool bAltFire = false);
  void SpawnWeaponEffect(const plPrefabResourceHandle& hPrefab);
  void FinishReload(const plFpsWeaponData& data);
  plFpsInventoryComponent* FindInventory() const;
  const plFpsCharacterComponent* FindCharacter() const;
  void UpdateCameraZoom(const plFpsWeaponData* pData, bool bZoomed);
  plUInt32 TakeReserve(const plFpsWeaponData& data, plUInt32 uiWanted);

  plFpsWeaponDataResourceHandle m_hData;
  plGameObjectHandle m_hAimObject;
  plGameObjectHandle m_hShooter;
  plGameObjectHandle m_hMuzzle;

  plFpsWeaponState::Enum m_State = plFpsWeaponState::Holstered;
  plUInt32 m_uiMagazine = 0;
  plUInt32 m_uiShotCounter = 0;
  plUInt32 m_uiRecoilIndex = 0;
  plUInt8 m_uiBurstRemaining = 0;

  bool m_bTriggerDown = false;
  bool m_bAltTriggerDown = false;
  bool m_bAltNeedsRelease = false;
  bool m_bNeedsRelease = false;
  bool m_bHasTriggerModeOverride = false;
  plEnum<plFpsTriggerMode> m_TriggerModeOverride;
  bool m_bAimInput = false;
  bool m_bAiming = false;
  bool m_bLowered = false;
  bool m_bReloadAfterEquip = false;
  bool m_bCameraZoomDriven = false;
  bool m_bPrefabsPreloaded = false;

  float m_fCooldown = 0.0f;
  float m_fStateTimer = 0.0f;
  float m_fStateDuration = 0.0f;
  float m_fBloom = 0.0f;
  float m_fAimAmount = 0.0f;
  float m_fTimeSinceShot = 1000.0f;
  float m_fCurrentSpread = 0.0f;
  plInt32 m_iPendingMagazine = -1;

  plRandom m_Random;
};
