#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/FpsDLL.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

class plFpsWeaponComponent;

using plFpsWorldWeaponComponentManager = plComponentManagerSimple<class plFpsWorldWeaponComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Attaches the equipped weapon's World Prefab (m_hWorldPrefab) to this object (e.g. a third-person hand bone
/// socket on an AI or remote player). Automatically swaps the child visual whenever plFpsWeaponComponent equips or
/// holsters a weapon.
class PL_FPS_DLL plFpsWorldWeaponComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsWorldWeaponComponent, plComponent, plFpsWorldWeaponComponentManager);

public:
  plFpsWorldWeaponComponent();
  ~plFpsWorldWeaponComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnDeactivated() override;

public:
  /// Local offset applied to the spawned World Prefab inside this socket.
  plVec3 m_vLocalOffset = plVec3::MakeZero(); // [ property ]

  /// Returns the handle of the currently instantiated third-person weapon root object, if any.
  plGameObjectHandle GetSpawnedWeaponObject() const { return m_hSpawned; }

private:
  void Update();
  void Respawn(const plFpsWeaponData* pData);
  plFpsWeaponComponent* FindWeapon() const;

  plFpsWeaponDataResourceHandle m_hShownData;
  plGameObjectHandle m_hSpawned;
};
