#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Items/FpsPickupComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>

// clang-format off
PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsItemAmount, plNoBase, 1, plRTTIDefaultAllocator<plFpsItemAmount>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Name", m_sName),
    PL_MEMBER_PROPERTY("Amount", m_uiAmount),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsInventoryComponent, 2, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("StartWeapons", m_StartWeapons)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsWeapon")),
    PL_ARRAY_MEMBER_PROPERTY("StartAmmo", m_StartAmmo),
    PL_ARRAY_MEMBER_PROPERTY("StartItems", m_StartItems),
    PL_MEMBER_PROPERTY("MaxWeapons", m_uiMaxWeapons)->AddAttributes(new plDefaultValueAttribute((plUInt8)0), new plClampValueAttribute((plUInt8)0, (plUInt8)16)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(GiveWeapon, In, "WeaponData", In, "Magazine"),
    PL_SCRIPT_FUNCTION_PROPERTY(HasWeapon, In, "WeaponData"),
    PL_SCRIPT_FUNCTION_PROPERTY(Clear),
    PL_SCRIPT_FUNCTION_PROPERTY(ResetToStart),
    PL_SCRIPT_FUNCTION_PROPERTY(GetWeaponCount),
    PL_SCRIPT_FUNCTION_PROPERTY(GetCurrentWeaponIndex),
    PL_SCRIPT_FUNCTION_PROPERTY(SelectWeapon, In, "Index"),
    PL_SCRIPT_FUNCTION_PROPERTY(SelectSlot, In, "Slot"),
    PL_SCRIPT_FUNCTION_PROPERTY(NextWeapon),
    PL_SCRIPT_FUNCTION_PROPERTY(PreviousWeapon),
    PL_SCRIPT_FUNCTION_PROPERTY(LastWeapon),
    PL_SCRIPT_FUNCTION_PROPERTY(DropCurrentWeapon),
    PL_SCRIPT_FUNCTION_PROPERTY(DropWeapon, In, "Index"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetAmmo, In, "AmmoType"),
    PL_SCRIPT_FUNCTION_PROPERTY(GiveAmmo, In, "AmmoType", In, "Amount"),
    PL_SCRIPT_FUNCTION_PROPERTY(TakeAmmo, In, "AmmoType", In, "Amount"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetItemCount, In, "Item"),
    PL_SCRIPT_FUNCTION_PROPERTY(GiveItem, In, "Item", In, "Count"),
    PL_SCRIPT_FUNCTION_PROPERTY(TakeItem, In, "Item", In, "Count"),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsInventoryComponent::plFpsInventoryComponent() = default;
plFpsInventoryComponent::~plFpsInventoryComponent() = default;

void plFpsInventoryComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_StartWeapons.GetCount();
  for (const plString& w : m_StartWeapons)
    s << w;

  s << m_StartAmmo.GetCount();
  for (const plFpsItemAmount& a : m_StartAmmo)
  {
    s << a.m_sName;
    s << a.m_uiAmount;
  }

  s << m_StartItems.GetCount();
  for (const plFpsItemAmount& a : m_StartItems)
  {
    s << a.m_sName;
    s << a.m_uiAmount;
  }

  s << m_uiMaxWeapons;
}

void plFpsInventoryComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  plUInt32 uiCount = 0;
  s >> uiCount;
  m_StartWeapons.SetCount(uiCount);
  for (plString& w : m_StartWeapons)
    s >> w;

  s >> uiCount;
  m_StartAmmo.SetCount(uiCount);
  for (plFpsItemAmount& a : m_StartAmmo)
  {
    s >> a.m_sName;
    s >> a.m_uiAmount;
  }

  s >> uiCount;
  m_StartItems.SetCount(uiCount);
  for (plFpsItemAmount& a : m_StartItems)
  {
    s >> a.m_sName;
    s >> a.m_uiAmount;
  }

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    s >> m_uiMaxWeapons;
}

void plFpsInventoryComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();
  ResetToStart();
}

void plFpsInventoryComponent::Clear()
{
  m_Weapons.Clear();
  m_Ammo.Clear();
  m_Items.Clear();
  m_iCurrent = -1;
  m_iPrevious = -1;

  if (plFpsWeaponComponent* pWeapon = FindWeaponComponent())
    pWeapon->Holster();
}

void plFpsInventoryComponent::ResetToStart()
{
  Clear();

  for (const plString& sWeapon : m_StartWeapons)
  {
    if (sWeapon.IsEmpty())
      continue;

    auto& w = m_Weapons.ExpandAndGetRef();
    w.m_hData = plResourceManager::LoadResource<plFpsWeaponDataResource>(sWeapon);
  }

  // ammo after weapons, so the caps are known
  for (const plFpsItemAmount& a : m_StartAmmo)
    GiveAmmo(a.m_sName, a.m_uiAmount);

  for (const plFpsItemAmount& a : m_StartItems)
    GiveItem(a.m_sName, a.m_uiAmount);

  if (!m_Weapons.IsEmpty())
    SelectWeapon(0);
}

plFpsWeaponComponent* plFpsInventoryComponent::FindWeaponComponent() const
{
  return plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(const_cast<plGameObject*>(GetOwner()));
}

const plFpsWeaponData* plFpsInventoryComponent::GetData(plUInt32 uiIndex) const
{
  if (uiIndex >= m_Weapons.GetCount())
    return nullptr;

  plResourceLock<plFpsWeaponDataResource> pRes(m_Weapons[uiIndex].m_hData, plResourceAcquireMode::BlockTillLoaded_NeverFail);
  return pRes.GetAcquireResult() == plResourceAcquireResult::Final ? pRes->GetData() : nullptr;
}

plStringView plFpsInventoryComponent::GetWeaponDataFile(plUInt32 uiIndex) const
{
  return uiIndex < m_Weapons.GetCount() ? plStringView(m_Weapons[uiIndex].m_hData.GetResourceID()) : plStringView();
}

plString plFpsInventoryComponent::GetWeaponName(plUInt32 uiIndex) const
{
  const plFpsWeaponData* pData = GetData(uiIndex);
  return pData ? pData->m_sDisplayName : plString();
}

bool plFpsInventoryComponent::HasWeaponHandle(const plFpsWeaponDataResourceHandle& hData) const
{
  if (!hData.IsValid())
    return false;

  for (const Weapon& w : m_Weapons)
  {
    if (w.m_hData == hData)
      return true;
  }

  return false;
}

bool plFpsInventoryComponent::HasWeapon(plStringView sWeaponData) const
{
  if (sWeaponData.IsEmpty())
    return false;

  for (const Weapon& w : m_Weapons)
  {
    if (w.m_hData.GetResourceID() == sWeaponData)
      return true;
  }

  const plFpsWeaponDataResourceHandle hData = plResourceManager::LoadResource<plFpsWeaponDataResource>(sWeaponData);
  return HasWeaponHandle(hData);
}

bool plFpsInventoryComponent::GiveWeapon(plStringView sWeaponData, plInt32 iMagazine)
{
  if (!plFpsWorldModule::IsWorldAuthority(GetWorld()))
    return false;

  if (sWeaponData.IsEmpty())
    return false;

  const plFpsWeaponDataResourceHandle hData = plResourceManager::LoadResource<plFpsWeaponDataResource>(sWeaponData);
  if (HasWeaponHandle(hData))
  {
    plResourceLock<plFpsWeaponDataResource> pRes(hData, plResourceAcquireMode::BlockTillLoaded_NeverFail);

    if (pRes.GetAcquireResult() != plResourceAcquireResult::Final || pRes->GetData() == nullptr || pRes->GetData()->m_sAmmoType.IsEmpty())
      return false;

    const plUInt32 uiAmount = iMagazine < 0 ? pRes->GetData()->m_uiMagazineSize : (plUInt32)iMagazine;
    return GiveAmmo(pRes->GetData()->m_sAmmoType, uiAmount) > 0;
  }

  const bool bSwappedFull = (m_uiMaxWeapons > 0 && m_Weapons.GetCount() >= m_uiMaxWeapons);
  if (bSwappedFull)
  {
    const plInt32 iDropIdx = m_iCurrent >= 0 ? m_iCurrent : 0;
    DropWeapon(iDropIdx);
  }

  auto& w = m_Weapons.ExpandAndGetRef();
  w.m_hData = hData;
  w.m_iMagazine = iMagazine;

  if (m_iCurrent < 0 || bSwappedFull)
    SelectWeapon(m_Weapons.GetCount() - 1);

  return true;
}

bool plFpsInventoryComponent::DropCurrentWeapon()
{
  return DropWeapon(m_iCurrent);
}

bool plFpsInventoryComponent::DropWeapon(plInt32 iIndex)
{
  if (!plFpsWorldModule::IsWorldAuthority(GetWorld()))
    return false;

  if (iIndex < 0 || iIndex >= (plInt32)m_Weapons.GetCount())
    return false;

  StoreCurrentMagazine();

  const Weapon dropped = m_Weapons[iIndex];
  const plString sWeaponId = dropped.m_hData.IsValid() ? plString(dropped.m_hData.GetResourceID()) : plString();

  m_Weapons.RemoveAtAndCopy((plUInt32)iIndex);

  // Spawn a world pickup slightly in front of the owner preserving remaining magazine ammo.
  if (!sWeaponId.IsEmpty() && GetWorld() != nullptr)
  {
    plWorld* pWorld = GetWorld();
    const plVec3 vFwd = GetOwner()->GetGlobalDirForwards();
    plGameObjectDesc desc;
    desc.m_bDynamic = true;
    desc.m_sName.Assign("DroppedWeapon");
    desc.m_LocalPosition = GetOwner()->GetGlobalPosition() + vFwd * 1.4f + plVec3(0.0f, 0.0f, 0.35f);
    desc.m_LocalRotation = GetOwner()->GetGlobalRotation();

    plGameObject* pDroppedObj = nullptr;
    pWorld->CreateObject(desc, pDroppedObj);

    plFpsPickupComponent* pPickup = nullptr;
    plFpsPickupComponent::CreateComponent(pDroppedObj, pPickup);
    pPickup->m_Type = plFpsPickupType::Weapon;
    pPickup->m_sItem = sWeaponId;
    pPickup->m_iSavedMagazine = dropped.m_iMagazine;
    pPickup->m_RespawnTime = plTime::MakeZero();
    pPickup->m_fSpinSpeed = 0.0f;
    pPickup->m_bAutoSpawnWeaponVisual = true;
  }

  // Re-index current/previous selection cleanly.
  if (m_Weapons.IsEmpty())
  {
    m_iCurrent = -1;
    m_iPrevious = -1;
    if (plFpsWeaponComponent* pWeapon = FindWeaponComponent())
      pWeapon->Holster();
  }
  else
  {
    if (m_iPrevious == iIndex)
      m_iPrevious = -1;
    else if (m_iPrevious > iIndex)
      --m_iPrevious;

    if (m_iCurrent == iIndex)
    {
      const plInt32 iNext = (m_iPrevious >= 0 && m_iPrevious < (plInt32)m_Weapons.GetCount()) ? m_iPrevious : plMath::Min(iIndex, (plInt32)m_Weapons.GetCount() - 1);
      m_iCurrent = -1;
      SelectWeapon(iNext);
    }
    else if (m_iCurrent > iIndex)
    {
      --m_iCurrent;
    }
  }

  return true;
}

void plFpsInventoryComponent::StoreCurrentMagazine()
{
  if (m_iCurrent < 0 || m_iCurrent >= (plInt32)m_Weapons.GetCount())
    return;

  const plFpsWeaponComponent* pWeapon = FindWeaponComponent();
  if (pWeapon != nullptr && pWeapon->GetWeaponData() == m_Weapons[m_iCurrent].m_hData && pWeapon->GetState() != plFpsWeaponState::Equipping)
  {
    m_Weapons[m_iCurrent].m_iMagazine = (plInt32)pWeapon->GetAmmoInMagazine();
  }
}

void plFpsInventoryComponent::SelectWeapon(plInt32 iIndex)
{
  if (iIndex < 0 || iIndex >= (plInt32)m_Weapons.GetCount() || iIndex == m_iCurrent)
    return;

  StoreCurrentMagazine();

  m_iPrevious = m_iCurrent;
  m_iCurrent = iIndex;

  if (plFpsWeaponComponent* pWeapon = FindWeaponComponent())
    pWeapon->Equip(m_Weapons[iIndex].m_hData, m_Weapons[iIndex].m_iMagazine);

  plMsgFpsWeaponEquipped equipped;
  equipped.m_iIndex = iIndex;
  equipped.m_sWeaponData = plFpsUtils::GetResourceId(m_Weapons[iIndex].m_hData);
  plFpsActorComponent::SendToActor(GetOwner(), equipped);
}

void plFpsInventoryComponent::SelectSlot(plUInt8 uiSlot)
{
  const plUInt32 uiCount = m_Weapons.GetCount();
  if (uiCount == 0)
    return;

  // start after the current weapon so repeated presses cycle through the slot
  const plUInt32 uiStart = m_iCurrent < 0 ? 0 : (plUInt32)m_iCurrent + 1;

  for (plUInt32 i = 0; i < uiCount; ++i)
  {
    const plUInt32 uiIndex = (uiStart + i) % uiCount;
    const plFpsWeaponData* pData = GetData(uiIndex);

    if (pData != nullptr && pData->m_uiSlot == uiSlot)
    {
      SelectWeapon((plInt32)uiIndex);
      return;
    }
  }
}

void plFpsInventoryComponent::NextWeapon()
{
  if (m_Weapons.GetCount() > 1)
    SelectWeapon((m_iCurrent + 1) % (plInt32)m_Weapons.GetCount());
}

void plFpsInventoryComponent::PreviousWeapon()
{
  if (m_Weapons.GetCount() > 1)
    SelectWeapon((m_iCurrent + (plInt32)m_Weapons.GetCount() - 1) % (plInt32)m_Weapons.GetCount());
}

void plFpsInventoryComponent::LastWeapon()
{
  SelectWeapon(m_iPrevious);
}

plUInt32 plFpsInventoryComponent::GetMaxAmmo(plStringView sAmmoType) const
{
  plUInt32 uiMax = 0;
  bool bAny = false;

  for (plUInt32 i = 0; i < m_Weapons.GetCount(); ++i)
  {
    const plFpsWeaponData* pData = GetData(i);
    if (pData != nullptr && pData->m_sAmmoType == sAmmoType)
    {
      uiMax = plMath::Max(uiMax, pData->m_uiMaxReserve);
      bAny = true;
    }
  }

  return bAny ? uiMax : plMath::MaxValue<plUInt32>();
}

plUInt32 plFpsInventoryComponent::GetAmmo(plStringView sAmmoType) const
{
  plUInt32 uiAmount = 0;
  m_Ammo.TryGetValue(plTempHashedString(sAmmoType), uiAmount);
  return uiAmount;
}

plUInt32 plFpsInventoryComponent::GiveAmmo(plStringView sAmmoType, plUInt32 uiAmount)
{
  if (sAmmoType.IsEmpty() || uiAmount == 0)
    return 0;

  const plUInt32 uiMax = GetMaxAmmo(sAmmoType);
  plUInt32* pCurrent = nullptr;
  if (!m_Ammo.TryGetValue(plTempHashedString(sAmmoType), pCurrent))
  {
    plHashedString sKey;
    sKey.Assign(sAmmoType);
    pCurrent = &m_Ammo[sKey];
  }

  const plUInt32 uiRoom = uiMax > *pCurrent ? uiMax - *pCurrent : 0;
  const plUInt32 uiAdded = plMath::Min(uiRoom, uiAmount);
  *pCurrent += uiAdded;
  return uiAdded;
}

void plFpsInventoryComponent::ApplyReplicatedAmmo(plStringView sAmmoType, plUInt32 uiAmount)
{
  if (sAmmoType.IsEmpty())
    return;
  plHashedString sKey;
  sKey.Assign(sAmmoType);
  m_Ammo[sKey] = uiAmount;
}

plUInt32 plFpsInventoryComponent::TakeAmmo(plStringView sAmmoType, plUInt32 uiAmount)
{
  plUInt32* pCurrent = nullptr;
  if (!m_Ammo.TryGetValue(plTempHashedString(sAmmoType), pCurrent))
    return 0;

  const plUInt32 uiTaken = plMath::Min(*pCurrent, uiAmount);
  *pCurrent -= uiTaken;
  return uiTaken;
}

plUInt32 plFpsInventoryComponent::GetItemCount(plStringView sItem) const
{
  plUInt32 uiCount = 0;
  m_Items.TryGetValue(plTempHashedString(sItem), uiCount);
  return uiCount;
}

void plFpsInventoryComponent::GiveItem(plStringView sItem, plUInt32 uiCount)
{
  if (sItem.IsEmpty() || uiCount == 0)
    return;

  plUInt32* pCurrent = nullptr;
  if (!m_Items.TryGetValue(plTempHashedString(sItem), pCurrent))
  {
    plHashedString sKey;
    sKey.Assign(sItem);
    pCurrent = &m_Items[sKey];
  }

  *pCurrent += uiCount;
}

plUInt32 plFpsInventoryComponent::TakeItem(plStringView sItem, plUInt32 uiCount)
{
  plUInt32* pCurrent = nullptr;
  if (!m_Items.TryGetValue(plTempHashedString(sItem), pCurrent))
    return 0;

  const plUInt32 uiTaken = plMath::Min(*pCurrent, uiCount);
  *pCurrent -= uiTaken;
  return uiTaken;
}
