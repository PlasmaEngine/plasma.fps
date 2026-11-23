#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/FpsDLL.h>

/// \brief What a pickup gives.
struct PL_FPS_DLL plFpsPickupType
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    Weapon, ///< A Weapon asset (Item); owning it already gives a magazine of ammo.
    Ammo,   ///< Amount rounds of the ammo type Item.
    Health, ///< Amount health.
    Armor,  ///< Amount armour.
    Item,   ///< Amount of the inventory item Item (grenades, keys).

    Default = Ammo
  };
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsPickupType);

class plFpsInventoryComponent;
class plFpsHealthComponent;

/// \brief One thing a pickup gives. A pickup gives all of its Grants; it is taken when at least one of them is of use.
///
/// Projects add their own grants by deriving from this class: the pickup's Grants list offers every reflected type
/// derived from it.
class PL_FPS_DLL plFpsPickupGrant : public plReflectedClass
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsPickupGrant, plReflectedClass);

public:
  struct Target
  {
    plGameObject* m_pPlayer = nullptr;
    plFpsInventoryComponent* m_pInventory = nullptr;
    plFpsHealthComponent* m_pHealth = nullptr;
  };

  /// \brief Gives this grant to the player. Returns whether it was of use.
  virtual bool Give(const Target& target) const;

  /// \brief What the ItemPickedUp event names (the item or ammo type), and how much.
  virtual plStringView GetItemName() const { return {}; }
  virtual plUInt32 GetAmount() const { return 0; }
};

/// \brief A weapon (a Weapon asset). Owning it already gives a magazine of ammo.
class PL_FPS_DLL plFpsGrantWeapon : public plFpsPickupGrant
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGrantWeapon, plFpsPickupGrant);

public:
  plString m_sWeapon; // [ property ]

  virtual bool Give(const Target& target) const override;
  virtual plStringView GetItemName() const override { return m_sWeapon; }
  virtual plUInt32 GetAmount() const override { return 1; }
};

/// \brief Rounds of an ammo type.
class PL_FPS_DLL plFpsGrantAmmo : public plFpsPickupGrant
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGrantAmmo, plFpsPickupGrant);

public:
  plString m_sAmmoType;     // [ property ]
  plUInt32 m_uiAmount = 30; // [ property ]

  virtual bool Give(const Target& target) const override;
  virtual plStringView GetItemName() const override { return m_sAmmoType; }
  virtual plUInt32 GetAmount() const override { return m_uiAmount; }
};

/// \brief Health, up to the player's maximum.
class PL_FPS_DLL plFpsGrantHealth : public plFpsPickupGrant
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGrantHealth, plFpsPickupGrant);

public:
  float m_fAmount = 25.0f; // [ property ]

  virtual bool Give(const Target& target) const override;
  virtual plStringView GetItemName() const override { return "Health"; }
  virtual plUInt32 GetAmount() const override { return (plUInt32)m_fAmount; }
};

/// \brief Armour, up to the player's maximum.
class PL_FPS_DLL plFpsGrantArmor : public plFpsPickupGrant
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGrantArmor, plFpsPickupGrant);

public:
  float m_fAmount = 25.0f; // [ property ]

  virtual bool Give(const Target& target) const override;
  virtual plStringView GetItemName() const override { return "Armor"; }
  virtual plUInt32 GetAmount() const override { return (plUInt32)m_fAmount; }
};

/// \brief A counted inventory item (grenades, keys).
class PL_FPS_DLL plFpsGrantItem : public plFpsPickupGrant
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsGrantItem, plFpsPickupGrant);

public:
  plString m_sItem;        // [ property ]
  plUInt32 m_uiAmount = 1; // [ property ]

  virtual bool Give(const Target& target) const override;
  virtual plStringView GetItemName() const override { return m_sItem; }
  virtual plUInt32 GetAmount() const override { return m_uiAmount; }
};

using plFpsPickupComponentManager = plComponentManagerSimple<class plFpsPickupComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Something a player picks up by walking over it: a weapon, ammo, health, armour or an item.
///
/// Players (plFpsPlayerComponent) within Radius take it when it is of use to them: a full-health player leaves a medkit
/// where it is. Afterwards the pickup hides its children and comes back after Respawn Time, or is deleted when Respawn
/// Time is zero. Raises an ItemPickedUp game event.
class PL_FPS_DLL plFpsPickupComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsPickupComponent, plComponent, plFpsPickupComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsPickupComponent

public:
  plFpsPickupComponent();
  ~plFpsPickupComponent();

  /// What the pickup gives. Empty: the single Type, Item and Amount below.
  plDynamicArray<plFpsPickupGrant*> m_Grants; // [ property ]

  plEnum<plFpsPickupType> m_Type; // [ property ]

  /// The weapon asset, ammo type or item name.
  plString m_sItem; // [ property ]

  plUInt32 m_uiAmount = 30; // [ property ]

  float m_fRadius = 0.8f; // [ property ]

  /// Zero: picked up once, then deleted.
  plTime m_RespawnTime = plTime::MakeFromSeconds(20.0); // [ property ]

  /// Spins the pickup around Z, in degrees per second.
  float m_fSpinSpeed = 90.0f; // [ property ]

  /// Saved magazine count for dropped weapons (< 0 fills the magazine on pickup).
  plInt32 m_iSavedMagazine = -1;

  /// When true and this is a weapon pickup with no child meshes yet, instantiates the weapon's World Prefab as a child.
  bool m_bAutoSpawnWeaponVisual = true; // [ property ]

  /// Spawned where the pickup is when a player takes it (a sound, a sparkle).
  plPrefabResourceHandle m_hTakenPrefab;

  void SetTakenPrefabFile(plStringView sFile) { m_hTakenPrefab = plFpsUtils::LoadEffectPrefab(sFile); } // [ property ]
  plStringView GetTakenPrefabFile() const { return plFpsUtils::GetResourceId(m_hTakenPrefab); }           // [ property ]

  bool IsAvailable() const { return m_bAvailable; } // [ scriptable ]

  /// \brief Gives the pickup to \a pPlayer's object if it is of use. Returns whether it was taken.
  bool TryGiveTo(plGameObject* pPlayerObject);

private:
  void Update();
  void SetAvailable(bool bAvailable);
  void ClearGrants();

  /// The grant that stands in for Type, Item and Amount when there are no Grants.
  bool GiveLegacy(const plFpsPickupGrant::Target& target) const;

  bool m_bAvailable = true;
  plTime m_RespawnAt;
};
