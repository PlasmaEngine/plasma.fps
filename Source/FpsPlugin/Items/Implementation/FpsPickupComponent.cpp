#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>
#include <FpsPlugin/Items/FpsPickupComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>
#include <Foundation/Serialization/ReflectionSerializer.h>

// clang-format off
PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsPickupType, 1)
  PL_ENUM_CONSTANTS(plFpsPickupType::Weapon, plFpsPickupType::Ammo, plFpsPickupType::Health, plFpsPickupType::Armor, plFpsPickupType::Item)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsPickupGrant, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGrantWeapon, 1, plRTTIDefaultAllocator<plFpsGrantWeapon>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Weapon", m_sWeapon)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsWeapon", plDependencyFlags::Package)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGrantAmmo, 1, plRTTIDefaultAllocator<plFpsGrantAmmo>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("AmmoType", m_sAmmoType),
    PL_MEMBER_PROPERTY("Amount", m_uiAmount)->AddAttributes(new plDefaultValueAttribute(30), new plClampValueAttribute(1, 100000)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGrantHealth, 1, plRTTIDefaultAllocator<plFpsGrantHealth>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Amount", m_fAmount)->AddAttributes(new plDefaultValueAttribute(25.0f), new plClampValueAttribute(0.0f, 100000.0f)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGrantArmor, 1, plRTTIDefaultAllocator<plFpsGrantArmor>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Amount", m_fAmount)->AddAttributes(new plDefaultValueAttribute(25.0f), new plClampValueAttribute(0.0f, 100000.0f)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGrantItem, 1, plRTTIDefaultAllocator<plFpsGrantItem>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Item", m_sItem),
    PL_MEMBER_PROPERTY("Amount", m_uiAmount)->AddAttributes(new plDefaultValueAttribute(1), new plClampValueAttribute(1, 100000)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsPickupComponent, 4, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Grants", m_Grants)->AddFlags(plPropertyFlags::PointerOwner),
    PL_ENUM_MEMBER_PROPERTY("Type", plFpsPickupType, m_Type),
    PL_MEMBER_PROPERTY("Item", m_sItem),
    PL_MEMBER_PROPERTY("Amount", m_uiAmount)->AddAttributes(new plDefaultValueAttribute(30), new plClampValueAttribute(0, 100000)),
    PL_MEMBER_PROPERTY("Radius", m_fRadius)->AddAttributes(new plDefaultValueAttribute(0.8f), new plClampValueAttribute(0.05f, 20.0f)),
    PL_MEMBER_PROPERTY("RespawnTime", m_RespawnTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(20.0))),
    PL_MEMBER_PROPERTY("SpinSpeed", m_fSpinSpeed)->AddAttributes(new plDefaultValueAttribute(90.0f)),
    PL_MEMBER_PROPERTY("AutoSpawnWeaponVisual", m_bAutoSpawnWeaponVisual)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_ACCESSOR_PROPERTY("TakenPrefab", GetTakenPrefabFile, SetTakenPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plSphereVisualizerAttribute("Radius", plColorScheme::LightUI(plColorScheme::Lime)),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(IsAvailable),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

//////////////////////////////////////////////////////////////////////////
// grants

bool plFpsPickupGrant::Give(const Target& target) const
{
  PL_IGNORE_UNUSED(target);
  return false;
}

bool plFpsGrantWeapon::Give(const Target& target) const
{
  return target.m_pInventory != nullptr && !m_sWeapon.IsEmpty() && target.m_pInventory->GiveWeapon(m_sWeapon);
}

bool plFpsGrantAmmo::Give(const Target& target) const
{
  return target.m_pInventory != nullptr && target.m_pInventory->GiveAmmo(m_sAmmoType, m_uiAmount) > 0;
}

bool plFpsGrantHealth::Give(const Target& target) const
{
  return target.m_pHealth != nullptr && target.m_pHealth->Heal(m_fAmount, 0.0f) > 0.0f;
}

bool plFpsGrantArmor::Give(const Target& target) const
{
  if (target.m_pHealth == nullptr)
    return false;

  const float fBefore = target.m_pHealth->GetArmor();
  target.m_pHealth->Heal(0.0f, m_fAmount);
  return target.m_pHealth->GetArmor() > fBefore;
}

bool plFpsGrantItem::Give(const Target& target) const
{
  if (target.m_pInventory == nullptr || m_sItem.IsEmpty())
    return false;

  target.m_pInventory->GiveItem(m_sItem, m_uiAmount);
  return true;
}

//////////////////////////////////////////////////////////////////////////
// plFpsPickupComponent

plFpsPickupComponent::plFpsPickupComponent() = default;

plFpsPickupComponent::~plFpsPickupComponent()
{
  ClearGrants();
}

void plFpsPickupComponent::ClearGrants()
{
  for (plFpsPickupGrant* pGrant : m_Grants)
  {
    if (pGrant != nullptr)
      pGrant->GetDynamicRTTI()->GetAllocator()->Deallocate(pGrant);
  }

  m_Grants.Clear();
}

void plFpsPickupComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_Type;
  s << m_sItem;
  s << m_uiAmount;
  s << m_fRadius;
  s << m_RespawnTime;
  s << m_fSpinSpeed;
  s << m_hTakenPrefab;

  // version 3: the grants, each with its type
  s << m_Grants.GetCount();
  for (const plFpsPickupGrant* pGrant : m_Grants)
  {
    const bool bValid = pGrant != nullptr;
    s << bValid;
    if (bValid)
      plReflectionSerializer::WriteObjectToBinary(s, pGrant->GetDynamicRTTI(), pGrant);
  }

  s << m_bAutoSpawnWeaponVisual;
}

void plFpsPickupComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_Type;
  s >> m_sItem;
  s >> m_uiAmount;
  s >> m_fRadius;
  s >> m_RespawnTime;
  s >> m_fSpinSpeed;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    s >> m_hTakenPrefab;

  ClearGrants();
  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 3)
  {
    plUInt32 uiCount = 0;
    s >> uiCount;

    for (plUInt32 i = 0; i < uiCount; ++i)
    {
      bool bValid = false;
      s >> bValid;
      if (!bValid)
        continue;

      const plRTTI* pType = nullptr;
      void* pObject = plReflectionSerializer::ReadObjectFromBinary(s, pType);
      if (pObject != nullptr && pType != nullptr && pType->IsDerivedFrom<plFpsPickupGrant>())
        m_Grants.PushBack(static_cast<plFpsPickupGrant*>(pObject));
      else if (pObject != nullptr && pType != nullptr)
        pType->GetAllocator()->Deallocate(pObject);
    }
  }

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 4)
    s >> m_bAutoSpawnWeaponVisual;
}

bool plFpsPickupComponent::GiveLegacy(const plFpsPickupGrant::Target& target) const
{
  switch (m_Type)
  {
    case plFpsPickupType::Weapon:
    {
      if (target.m_pInventory == nullptr || m_sItem.IsEmpty())
        return false;
      return target.m_pInventory->GiveWeapon(m_sItem, m_iSavedMagazine);
    }

    case plFpsPickupType::Ammo:
    {
      plFpsGrantAmmo grant;
      grant.m_sAmmoType = m_sItem;
      grant.m_uiAmount = m_uiAmount;
      return grant.Give(target);
    }

    case plFpsPickupType::Health:
    {
      plFpsGrantHealth grant;
      grant.m_fAmount = (float)m_uiAmount;
      return grant.Give(target);
    }

    case plFpsPickupType::Armor:
    {
      plFpsGrantArmor grant;
      grant.m_fAmount = (float)m_uiAmount;
      return grant.Give(target);
    }

    case plFpsPickupType::Item:
    {
      plFpsGrantItem grant;
      grant.m_sItem = m_sItem;
      grant.m_uiAmount = m_uiAmount;
      return grant.Give(target);
    }
  }

  return false;
}

void plFpsPickupComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  plFpsUtils::PreloadEffectPrefab(m_hTakenPrefab);

  // D-02: Auto-instantiate m_hWorldPrefab for weapon pickups that have no custom child mesh yet.
  if (m_bAutoSpawnWeaponVisual && GetOwner()->GetChildCount() == 0)
  {
    plStringView sWeaponAsset;
    if (!m_Grants.IsEmpty())
    {
      for (const plFpsPickupGrant* pGrant : m_Grants)
      {
        if (const auto* pW = plDynamicCast<const plFpsGrantWeapon*>(pGrant); pW != nullptr && !pW->m_sWeapon.IsEmpty())
        {
          sWeaponAsset = pW->m_sWeapon;
          break;
        }
      }
    }
    else if (m_Type == plFpsPickupType::Weapon && !m_sItem.IsEmpty())
    {
      sWeaponAsset = m_sItem;
    }

    if (!sWeaponAsset.IsEmpty())
    {
      const auto hWeapon = plResourceManager::LoadResource<plFpsWeaponDataResource>(sWeaponAsset);
      plResourceLock<plFpsWeaponDataResource> pRes(hWeapon, plResourceAcquireMode::BlockTillLoaded_NeverFail);
      if (pRes.GetAcquireResult() == plResourceAcquireResult::Final && pRes->GetData() != nullptr && pRes->GetData()->m_hWorldPrefab.IsValid())
      {
        plPrefabInstantiationOptions options;
        options.m_hParent = GetOwner()->GetHandle();
        plPrefabResource::InstantiatePrefab(pRes->GetData()->m_hWorldPrefab, true, *GetWorld(), plTransform::MakeIdentity(), options);
      }
    }
  }

  SetAvailable(true);
}

void plFpsPickupComponent::SetAvailable(bool bAvailable)
{
  m_bAvailable = bAvailable;

  // the visuals are children, so hiding them keeps this component running for the respawn
  for (auto it = GetOwner()->GetChildren(); it.IsValid(); ++it)
  {
    it->SetActiveFlag(bAvailable);
  }
}

bool plFpsPickupComponent::TryGiveTo(plGameObject* pPlayerObject)
{
  if (!m_bAvailable || pPlayerObject == nullptr)
    return false;

  plFpsPickupGrant::Target target;
  target.m_pPlayer = pPlayerObject;
  target.m_pInventory = plFpsUtils::FindComponentInParents<plFpsInventoryComponent>(pPlayerObject);
  target.m_pHealth = plFpsUtils::FindComponentInParents<plFpsHealthComponent>(pPlayerObject);

  // the dead take nothing
  if (target.m_pHealth != nullptr && target.m_pHealth->IsDead())
    return false;

  bool bTaken = false;
  plStringView sItem = m_sItem;
  plUInt32 uiAmount = m_uiAmount;

  if (m_Grants.IsEmpty())
  {
    bTaken = GiveLegacy(target);
  }
  else
  {
    // every grant gets its chance; the event names the first one that was of use
    for (const plFpsPickupGrant* pGrant : m_Grants)
    {
      if (pGrant == nullptr || !pGrant->Give(target))
        continue;

      if (!bTaken)
      {
        sItem = pGrant->GetItemName();
        uiAmount = pGrant->GetAmount();
      }

      bTaken = true;
    }
  }

  if (!bTaken)
    return false;

  plFpsGameEvent e;
  e.m_Type = plFpsGameEvent::Type::ItemPickedUp;
  e.m_hObject = pPlayerObject->GetHandle();
  e.m_fValue = (float)uiAmount;
  e.m_sText = sItem;
  e.m_vPosition = GetOwner()->GetGlobalPosition();
  GetWorld()->GetOrCreateModule<plFpsWorldModule>()->RaiseEvent(e);

  plFpsUtils::SpawnEffect(GetWorld(), m_hTakenPrefab, plTransform(GetOwner()->GetGlobalPosition()), pPlayerObject);

  if (m_RespawnTime.IsPositive())
  {
    SetAvailable(false);
    m_RespawnAt = GetWorld()->GetClock().GetAccumulatedTime() + m_RespawnTime;
  }
  else
  {
    m_bAvailable = false;
    GetWorld()->DeleteObjectDelayed(GetOwner()->GetHandle());
  }

  return true;
}

void plFpsPickupComponent::Update()
{
  plWorld* pWorld = GetWorld();

  if (!m_bAvailable)
  {
    if (m_RespawnTime.IsPositive() && pWorld->GetClock().GetAccumulatedTime() >= m_RespawnAt)
      SetAvailable(true);

    return;
  }

  if (m_fSpinSpeed != 0.0f)
  {
    const float fDelta = (float)pWorld->GetClock().GetTimeDiff().GetSeconds();
    const plQuat qSpin = plQuat::MakeFromAxisAndAngle(plVec3::MakeAxisZ(), plAngle::MakeFromDegree(m_fSpinSpeed * fDelta));
    GetOwner()->SetLocalRotation(qSpin * GetOwner()->GetLocalRotation());
  }

  const plFpsWorldModule* pModule = pWorld->GetModule<plFpsWorldModule>();
  if (pModule == nullptr)
    return;

  const plVec3 vPos = GetOwner()->GetGlobalPosition();

  for (const plComponentHandle& h : pModule->GetPlayers())
  {
    plFpsPlayerComponent* pPlayer = nullptr;
    if (!pWorld->TryGetComponent(h, pPlayer) || !pPlayer->IsActiveAndSimulating())
      continue;

    // measured to the capsule's middle, so a pickup on the floor is reached by the feet and the chest alike
    plVec3 vPlayer = pPlayer->GetOwner()->GetGlobalPosition();
    const float fDz = plMath::Clamp(vPos.z - vPlayer.z, 0.0f, 1.8f);
    vPlayer.z += fDz;

    if ((vPlayer - vPos).GetLengthSquared() <= m_fRadius * m_fRadius)
    {
      if (TryGiveTo(pPlayer->GetOwner()))
        return;
    }
  }
}
