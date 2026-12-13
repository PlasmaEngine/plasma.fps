#include <FpsPlugin/FpsPCH.h>

#include <Core/Prefabs/PrefabResource.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Foundation/Math/Random.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Weapons/FpsEquipmentComponent.h>
#include <FpsPlugin/Weapons/FpsProjectileComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsEquipmentComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("MeleeDamage", m_fMeleeDamage)->AddAttributes(new plDefaultValueAttribute(45.0f), new plClampValueAttribute(0.0f, 1000.0f), new plGroupAttribute("Quick Melee")),
    PL_MEMBER_PROPERTY("MeleeRange", m_fMeleeRange)->AddAttributes(new plDefaultValueAttribute(2.0f), new plClampValueAttribute(0.2f, 10.0f), new plGroupAttribute("Quick Melee")),
    PL_MEMBER_PROPERTY("MeleeCooldown", m_fMeleeCooldown)->AddAttributes(new plDefaultValueAttribute(0.65f), new plClampValueAttribute(0.05f, 5.0f), new plGroupAttribute("Quick Melee")),
    // damage types are named, as on the movement profile: an asset browser here would make the default name a missing asset
    PL_MEMBER_PROPERTY("MeleeDamageType", m_sMeleeDamageType)->AddAttributes(new plDefaultValueAttribute(plStringView("Melee")), new plGroupAttribute("Quick Melee")),
    PL_MEMBER_PROPERTY("ThrowProjectilePrefab", m_sThrowProjectilePrefab)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Throw")),
    PL_MEMBER_PROPERTY("ThrowAmmoItem", m_sThrowAmmoItem)->AddAttributes(new plGroupAttribute("Throw")),
    PL_MEMBER_PROPERTY("ThrowSpeed", m_fThrowSpeed)->AddAttributes(new plDefaultValueAttribute(18.0f), new plClampValueAttribute(1.0f, 100.0f), new plGroupAttribute("Throw")),
    PL_MEMBER_PROPERTY("ThrowFuseSeconds", m_fThrowFuseSeconds)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 30.0f), new plGroupAttribute("Throw")),
    PL_MEMBER_PROPERTY("ThrowDamage", m_fThrowDamage)->AddAttributes(new plDefaultValueAttribute(110.0f), new plClampValueAttribute(0.0f, 2000.0f), new plGroupAttribute("Throw")),
    PL_MEMBER_PROPERTY("ThrowRadius", m_fThrowRadius)->AddAttributes(new plDefaultValueAttribute(5.5f), new plClampValueAttribute(0.0f, 50.0f), new plGroupAttribute("Throw")),
    PL_MEMBER_PROPERTY("ThrowCooldown", m_fThrowCooldown)->AddAttributes(new plDefaultValueAttribute(0.75f), new plClampValueAttribute(0.05f, 10.0f), new plGroupAttribute("Throw")),
    PL_MEMBER_PROPERTY("ThrowDamageType", m_sThrowDamageType)->AddAttributes(new plDefaultValueAttribute(plStringView("Explosive")), new plGroupAttribute("Throw")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(QuickMelee),
    PL_SCRIPT_FUNCTION_PROPERTY(StartThrow),
    PL_SCRIPT_FUNCTION_PROPERTY(ReleaseThrow),
    PL_SCRIPT_FUNCTION_PROPERTY(ThrowNow, In, "CookedSeconds"),
    PL_SCRIPT_FUNCTION_PROPERTY(IsMeleeReady),
    PL_SCRIPT_FUNCTION_PROPERTY(IsCookingThrow),
    PL_SCRIPT_FUNCTION_PROPERTY(HasThrowable),
    PL_SCRIPT_FUNCTION_PROPERTY(GetThrowCookProgress),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsEquipmentComponent::plFpsEquipmentComponent() = default;
plFpsEquipmentComponent::~plFpsEquipmentComponent() = default;

void plFpsEquipmentComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_fMeleeDamage << m_fMeleeRange << m_fMeleeCooldown << m_sMeleeDamageType;
  s << m_sThrowProjectilePrefab << m_sThrowAmmoItem << m_fThrowSpeed << m_fThrowFuseSeconds << m_fThrowDamage << m_fThrowRadius << m_fThrowCooldown << m_sThrowDamageType;
}

void plFpsEquipmentComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_fMeleeDamage >> m_fMeleeRange >> m_fMeleeCooldown >> m_sMeleeDamageType;
  s >> m_sThrowProjectilePrefab >> m_sThrowAmmoItem >> m_fThrowSpeed >> m_fThrowFuseSeconds >> m_fThrowDamage >> m_fThrowRadius >> m_fThrowCooldown >> m_sThrowDamageType;
}

void plFpsEquipmentComponent::Update()
{
  const float fDelta = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds();
  m_fMeleeTimer = plMath::Max(0.0f, m_fMeleeTimer - fDelta);
  m_fThrowTimer = plMath::Max(0.0f, m_fThrowTimer - fDelta);

  if (m_bCooking)
  {
    m_fCookTime += fDelta;

    // held past the fuse: it goes off in the hand's place, thrown at once
    if (m_fThrowFuseSeconds > 0.0f && m_fCookTime >= m_fThrowFuseSeconds)
      ReleaseThrow();
  }
}

bool plFpsEquipmentComponent::QuickMelee()
{
  if (m_fMeleeTimer > 0.0f)
    return false;

  m_fMeleeTimer = plMath::Max(0.05f, m_fMeleeCooldown);

  const plFpsActorComponent* pActor = plFpsActorComponent::FindActor(GetOwner());
  const plGameObject* pEye = pActor ? pActor->GetViewObjectOrSelf() : GetOwner();
  plGameObject* pRoot = pActor ? const_cast<plGameObject*>(pActor->GetOwner()) : GetOwner();

  plMsgFpsMeleeSwing swing;
  pRoot->SendMessageRecursive(swing);

  plFpsWeaponData meleeData;
  meleeData.m_fDamage = m_fMeleeDamage;
  meleeData.m_sDamageType = m_sMeleeDamageType;

  plFpsMeleeFireMode meleeMode;
  meleeMode.m_fRange = m_fMeleeRange;
  meleeMode.m_fRadius = 0.35f;

  plRandom rng;
  plFpsFireContext ctx;
  ctx.m_pWorld = GetWorld();
  ctx.m_pData = &meleeData;
  ctx.m_pWeapon = pActor ? pActor->GetWeapon() : nullptr;
  ctx.m_pShooter = pRoot;
  ctx.m_vOrigin = pEye->GetGlobalPosition();
  ctx.m_vDirection = pEye->GetGlobalDirForwards().GetNormalized();
  ctx.m_vMuzzle = ctx.m_vOrigin;
  ctx.m_pRandom = &rng;
  meleeMode.Fire(ctx);
  return true;
}

bool plFpsEquipmentComponent::HasThrowable() const
{
  if (m_sThrowAmmoItem.IsEmpty())
    return true;

  const plFpsInventoryComponent* pInventory = nullptr;
  if (!GetOwner()->TryGetComponentOfBaseType(pInventory))
    return false;

  return pInventory->GetItemCount(m_sThrowAmmoItem) > 0 || pInventory->GetAmmo(m_sThrowAmmoItem) > 0;
}

bool plFpsEquipmentComponent::StartThrow()
{
  if (m_bCooking || m_fThrowTimer > 0.0f || !HasThrowable())
    return false;

  m_bCooking = true;
  m_fCookTime = 0.0f;
  return true;
}

bool plFpsEquipmentComponent::ReleaseThrow()
{
  if (!m_bCooking)
    return false;

  const float fCooked = m_fCookTime;
  m_bCooking = false;
  m_fCookTime = 0.0f;
  return ThrowNow(fCooked);
}

float plFpsEquipmentComponent::GetThrowCookProgress() const
{
  if (!m_bCooking || m_fThrowFuseSeconds <= 0.0f)
    return 0.0f;

  return plMath::Clamp(m_fCookTime / m_fThrowFuseSeconds, 0.0f, 1.0f);
}

bool plFpsEquipmentComponent::ThrowNow(float fCookedSeconds)
{
  if (m_fThrowTimer > 0.0f)
    return false;

  if (!m_sThrowAmmoItem.IsEmpty())
  {
    plFpsInventoryComponent* pInventory = nullptr;
    if (!GetOwner()->TryGetComponentOfBaseType(pInventory))
      return false;

    if (pInventory->GetItemCount(m_sThrowAmmoItem) > 0)
      pInventory->TakeItem(m_sThrowAmmoItem, 1);
    else if (pInventory->GetAmmo(m_sThrowAmmoItem) > 0)
      pInventory->TakeAmmo(m_sThrowAmmoItem, 1);
    else
      return false;
  }

  m_fThrowTimer = plMath::Max(0.05f, m_fThrowCooldown);

  plWorld* pWorld = GetWorld();
  const plFpsActorComponent* pActor = plFpsActorComponent::FindActor(GetOwner());
  const plGameObject* pEye = pActor ? pActor->GetViewObjectOrSelf() : GetOwner();
  const plGameObject* pShooter = pActor ? pActor->GetOwner() : GetOwner();

  const plVec3 vDir = pEye->GetGlobalDirForwards().GetNormalized();
  const plVec3 vSpawn = pEye->GetGlobalPosition() + vDir * 0.65f;
  const plQuat qRot = plQuat::MakeShortestRotation(plVec3::MakeAxisX(), vDir);
  const float fRemainingFuse = m_fThrowFuseSeconds > 0.0f ? plMath::Max(0.05f, m_fThrowFuseSeconds - fCookedSeconds) : 0.0f;

  plGameObject* pProjObj = nullptr;
  if (!m_sThrowProjectilePrefab.IsEmpty())
  {
    const plPrefabResourceHandle hPrefab = plResourceManager::LoadResource<plPrefabResource>(m_sThrowProjectilePrefab);
    plPrefabInstantiationOptions opts;
    plHybridArray<plGameObject*, 4> created;
    opts.m_pCreatedRootObjectsOut = &created;
    plPrefabResource::InstantiatePrefab(hPrefab, true, *pWorld, plTransform(vSpawn, qRot), opts);
    if (!created.IsEmpty())
      pProjObj = created[0];
  }

  if (pProjObj == nullptr)
  {
    plGameObjectDesc desc;
    desc.m_bDynamic = true;
    desc.m_sName.Assign("ThrownEquipment");
    desc.m_LocalPosition = vSpawn;
    desc.m_LocalRotation = qRot;
    pWorld->CreateObject(desc, pProjObj);
  }

  plFpsProjectileComponent* pProj = nullptr;
  if (!pProjObj->TryGetComponentOfBaseType(pProj))
    plFpsProjectileComponent::CreateComponent(pProjObj, pProj);

  pProj->m_vVelocity = vDir * m_fThrowSpeed;
  pProj->m_fGravityScale = 1.0f;
  pProj->m_fDamage = m_fThrowDamage;
  pProj->m_fExplosionRadius = m_fThrowRadius;
  pProj->m_fImpulse = 180.0f;
  pProj->m_bBounce = true;
  pProj->m_fRestitution = 0.45f;
  pProj->m_fBounceDamping = 0.8f;
  pProj->m_FuseTime = plTime::MakeFromSeconds(fRemainingFuse);
  pProj->m_LifeTime = plTime::MakeFromSeconds(plMath::Max(5.0f, fRemainingFuse + 2.0f));
  pProj->m_sDamageType = m_sThrowDamageType;
  pProj->m_sSourceName = "Grenade";
  pProj->m_vStartPosition = vSpawn;
  pProj->m_hShooter = pShooter->GetHandle();

  plMsgFpsThrown thrown;
  thrown.m_hProjectile = pProjObj->GetHandle();
  GetOwner()->SendMessage(thrown);
  return true;
}
