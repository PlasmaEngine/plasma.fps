#pragma once

#include <Foundation/Containers/HashTable.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

class plFpsWeaponComponent;

/// \brief An amount of something, for the inventory's starting lists.
struct PL_FPS_DLL plFpsItemAmount
{
  /// Ammo type or item name.
  plString m_sName;
  plUInt32 m_uiAmount = 0;

  bool operator==(const plFpsItemAmount& rhs) const { return m_sName == rhs.m_sName && m_uiAmount == rhs.m_uiAmount; }
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsItemAmount);

using plFpsInventoryComponentManager = plComponentManager<class plFpsInventoryComponent, plBlockStorageType::Compact>;

/// \brief What a character carries: weapons (by slot), ammo pools shared between weapons of the same ammo type, and
/// counted items (grenades, medkits, keys).
///
/// Drives a plFpsWeaponComponent on this object or a child: selecting a weapon equips it there, keeping each weapon's
/// magazine while it is put away.
class PL_FPS_DLL plFpsInventoryComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsInventoryComponent, plComponent, plFpsInventoryComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsInventoryComponent

public:
  plFpsInventoryComponent();
  ~plFpsInventoryComponent();

  /// Weapon assets carried at the start. The first one is selected.
  plDynamicArray<plString> m_StartWeapons; // [ property ]

  /// Reserve ammo at the start, per ammo type.
  plDynamicArray<plFpsItemAmount> m_StartAmmo; // [ property ]

  /// Items at the start.
  plDynamicArray<plFpsItemAmount> m_StartItems; // [ property ]

  /// Maximum weapons carried simultaneously. Zero = unlimited. Picking up a weapon when full drops the active one.
  plUInt8 m_uiMaxWeapons = 0; // [ property ]

  /// \brief Adds a weapon. Owning it already gives a magazine of its ammo instead. Returns true if anything was added.
  bool GiveWeapon(plStringView sWeaponData, plInt32 iMagazine = -1); // [ scriptable ]
  bool HasWeapon(plStringView sWeaponData) const;                   // [ scriptable ]
  bool HasWeaponHandle(const plFpsWeaponDataResourceHandle& hData) const;

  /// \brief Removes everything: weapons, ammo and items.
  void Clear(); // [ scriptable ]

  /// \brief Back to the starting weapons, ammo and items (respawn).
  void ResetToStart(); // [ scriptable ]

  plUInt32 GetWeaponCount() const { return m_Weapons.GetCount(); } // [ scriptable ]
  plInt32 GetCurrentWeaponIndex() const { return m_iCurrent; }     // [ scriptable ]
  plStringView GetWeaponDataFile(plUInt32 uiIndex) const;

  /// \brief The display name of the weapon at \a uiIndex.
  plString GetWeaponName(plUInt32 uiIndex) const;

  void SelectWeapon(plInt32 iIndex); // [ scriptable ]

  /// \brief Selects the next weapon in slot \a uiSlot (1-9), cycling through weapons sharing it.
  void SelectSlot(plUInt8 uiSlot); // [ scriptable ]

  void NextWeapon();     // [ scriptable ]
  void PreviousWeapon(); // [ scriptable ]

  /// \brief Back to the weapon selected before the current one.
  void LastWeapon(); // [ scriptable ]

  /// \brief Drops the currently equipped weapon into the world as a pickup preserving its magazine ammo.
  bool DropCurrentWeapon(); // [ scriptable ]

  /// \brief Drops the weapon at \a iIndex into the world as a pickup preserving its magazine ammo.
  bool DropWeapon(plInt32 iIndex); // [ scriptable ]

  plUInt32 GetAmmo(plStringView sAmmoType) const; // [ scriptable ]

  /// \brief Adds ammo, capped at the largest Max Reserve of the carried weapons using it. Returns what was added.
  plUInt32 GiveAmmo(plStringView sAmmoType, plUInt32 uiAmount); // [ scriptable ]

  /// \brief Removes up to \a uiAmount. Returns what was removed.
  plUInt32 TakeAmmo(plStringView sAmmoType, plUInt32 uiAmount);

  /// \brief Sets ammo reserve directly from authoritative network replication.
  void ApplyReplicatedAmmo(plStringView sAmmoType, plUInt32 uiAmount); // [ scriptable ]

  plUInt32 GetItemCount(plStringView sItem) const;           // [ scriptable ]
  void GiveItem(plStringView sItem, plUInt32 uiCount);       // [ scriptable ]
  plUInt32 TakeItem(plStringView sItem, plUInt32 uiCount);   // [ scriptable ]

  /// \brief The largest reserve allowed for an ammo type. Without a weapon using it there is no cap.
  plUInt32 GetMaxAmmo(plStringView sAmmoType) const;

  /// \brief The weapon component this inventory drives.
  plFpsWeaponComponent* FindWeaponComponent() const;

private:
  struct Weapon
  {
    plFpsWeaponDataResourceHandle m_hData;
    plInt32 m_iMagazine = -1;
  };

  const plFpsWeaponData* GetData(plUInt32 uiIndex) const;
  void StoreCurrentMagazine();

  plDynamicArray<Weapon> m_Weapons;
  plInt32 m_iCurrent = -1;
  plInt32 m_iPrevious = -1;
  plHashTable<plHashedString, plUInt32> m_Ammo;
  plHashTable<plHashedString, plUInt32> m_Items;
};
