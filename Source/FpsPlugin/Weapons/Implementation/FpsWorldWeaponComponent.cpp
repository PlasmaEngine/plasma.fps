#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <FpsPlugin/Weapons/FpsWorldWeaponComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsWorldWeaponComponent, 1, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("LocalOffset", m_vLocalOffset),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsWorldWeaponComponent::plFpsWorldWeaponComponent() = default;
plFpsWorldWeaponComponent::~plFpsWorldWeaponComponent() = default;

void plFpsWorldWeaponComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  inout_stream.GetStream() << m_vLocalOffset;
}

void plFpsWorldWeaponComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  inout_stream.GetStream() >> m_vLocalOffset;
}

void plFpsWorldWeaponComponent::OnDeactivated()
{
  if (!m_hSpawned.IsInvalidated())
  {
    GetWorld()->DeleteObjectDelayed(m_hSpawned);
    m_hSpawned.Invalidate();
  }
  m_hShownData.Invalidate();
  SUPER::OnDeactivated();
}

plFpsWeaponComponent* plFpsWorldWeaponComponent::FindWeapon() const
{
  if (plFpsWeaponComponent* pW = plFpsUtils::FindComponentInParents<plFpsWeaponComponent>(const_cast<plGameObject*>(GetOwner())))
    return pW;

  // Walk up to top-level character root and search children
  plGameObject* pRoot = const_cast<plGameObject*>(GetOwner());
  while (pRoot->GetParent() != nullptr)
    pRoot = pRoot->GetParent();
  return plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(pRoot);
}

void plFpsWorldWeaponComponent::Respawn(const plFpsWeaponData* pData)
{
  plWorld* pWorld = GetWorld();

  if (!m_hSpawned.IsInvalidated())
  {
    pWorld->DeleteObjectDelayed(m_hSpawned);
    m_hSpawned.Invalidate();
  }

  if (pData == nullptr || !pData->m_hWorldPrefab.IsValid())
    return;

  plGameObjectDesc desc;
  desc.m_bDynamic = true;
  desc.m_sName.Assign("WorldWeapon");
  desc.m_hParent = GetOwner()->GetHandle();
  desc.m_LocalPosition = m_vLocalOffset;

  plGameObject* pSpawned = nullptr;
  m_hSpawned = pWorld->CreateObject(desc, pSpawned);

  plPrefabInstantiationOptions options;
  options.m_hParent = m_hSpawned;
  const plUInt16 uiTeam = GetOwner()->GetTeamID();
  options.m_pOverrideTeamID = &uiTeam;
  plPrefabResource::InstantiatePrefab(pData->m_hWorldPrefab, true, *pWorld, plTransform::MakeIdentity(), options);
}

void plFpsWorldWeaponComponent::Update()
{
  plFpsWeaponComponent* pWeapon = FindWeapon();
  const plFpsWeaponData* pData = pWeapon ? pWeapon->AcquireData() : nullptr;

  const plFpsWeaponDataResourceHandle hData = (pWeapon && pWeapon->GetState() != plFpsWeaponState::Holstered) ? pWeapon->GetWeaponData() : plFpsWeaponDataResourceHandle();
  if (hData != m_hShownData && (pData != nullptr || !hData.IsValid()))
  {
    m_hShownData = hData;
    Respawn(hData.IsValid() ? pData : nullptr);
  }
}
