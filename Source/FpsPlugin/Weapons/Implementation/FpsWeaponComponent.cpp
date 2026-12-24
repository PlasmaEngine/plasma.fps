#include <FpsPlugin/FpsPCH.h>

#include <CamerasPlugin/Core/CameraMessages.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsWeaponComponent, 1, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ACCESSOR_PROPERTY("WeaponData", GetWeaponDataFile, SetWeaponDataFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsWeapon")),
    PL_ACCESSOR_PROPERTY("AimObject", DummyGetter, SetAimObjectReference)->AddAttributes(new plGameObjectReferenceAttribute()),
    PL_MEMBER_PROPERTY("InfiniteReserve", m_bInfiniteReserve)->AddAttributes(new plDefaultValueAttribute(true)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(SetTriggerDown, In, "Down"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetAltTriggerDown, In, "Down"),
    PL_SCRIPT_FUNCTION_PROPERTY(CycleFireMode),
    PL_SCRIPT_FUNCTION_PROPERTY(SetAiming, In, "Aiming"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetLowered, In, "Lowered"),
    PL_SCRIPT_FUNCTION_PROPERTY(Reload),
    PL_SCRIPT_FUNCTION_PROPERTY(FireOnce),
    PL_SCRIPT_FUNCTION_PROPERTY(GetAmmoInMagazine),
    PL_SCRIPT_FUNCTION_PROPERTY(GetReserveAmmo),
    PL_SCRIPT_FUNCTION_PROPERTY(IsAiming),
    PL_SCRIPT_FUNCTION_PROPERTY(GetCurrentSpread),
    PL_SCRIPT_FUNCTION_PROPERTY(GetAimAmount),
    PL_SCRIPT_FUNCTION_PROPERTY(GetAimMoveScale),
    PL_SCRIPT_FUNCTION_PROPERTY(GetAimLookScale),
    PL_SCRIPT_FUNCTION_PROPERTY(IsReloading),
    PL_SCRIPT_FUNCTION_PROPERTY(GetStateInt),
    PL_SCRIPT_FUNCTION_PROPERTY(GetReloadProgress),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsWeaponComponent::plFpsWeaponComponent() = default;
plFpsWeaponComponent::~plFpsWeaponComponent() = default;

void plFpsWeaponComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_hData;
  inout_stream.WriteGameObjectHandle(m_hAimObject);
  s << m_bInfiniteReserve;
}

void plFpsWeaponComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_hData;
  m_hAimObject = inout_stream.ReadGameObjectHandle();
  s >> m_bInfiniteReserve;
}

void plFpsWeaponComponent::SetWeaponDataFile(plStringView sFile)
{
  m_hData = sFile.IsEmpty() ? plFpsWeaponDataResourceHandle() : plResourceManager::LoadResource<plFpsWeaponDataResource>(sFile);
}

plStringView plFpsWeaponComponent::GetWeaponDataFile() const
{
  return plFpsUtils::GetResourceId(m_hData);
}

void plFpsWeaponComponent::SetAimObjectReference(const char* szReference)
{
  auto resolver = GetWorld()->GetGameObjectReferenceResolver();

  if (!resolver.IsValid())
    return;

  m_hAimObject = resolver(szReference, GetHandle(), "AimObject");
}

void plFpsWeaponComponent::OnDeactivated()
{
  if (m_bCameraZoomDriven)
    UpdateCameraZoom(nullptr, false);

  SUPER::OnDeactivated();
}

void plFpsWeaponComponent::UpdateCameraZoom(const plFpsWeaponData* pData, bool bZoomed)
{
  // the weapon decides when the view zooms (aim, reload, sprint), with the weapon's own field of view and look scale
  plMsgFpsViewFeedback msg;
  msg.m_Type = plFpsViewFeedbackType::Zoom;
  msg.m_bZoomed = bZoomed;
  if (pData != nullptr)
  {
    msg.m_fFovScale = pData->m_fAimFovScale;
    msg.m_fLookScale = pData->m_fAimLookScale;
    msg.m_BlendTime = pData->m_AimTime;
  }

  m_bCameraZoomDriven = true;
  plFpsActorComponent::SendViewFeedback(GetOwner(), msg);
}

void plFpsWeaponComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  m_Random.Initialize(0x9E3779B97F4A7C15ull ^ (plUInt64)(GetOwner()->GetHandle().GetInternalID().m_Data));

  if (m_hShooter.IsInvalidated())
  {
    // the character holding the weapon: the nearest object up the hierarchy with health (a player or an AI), so a
    // shared parent of several characters is never the shooter; without one, the root
    if (const plFpsHealthComponent* pHealth = plFpsUtils::FindComponentInParents<plFpsHealthComponent>(GetOwner()))
    {
      m_hShooter = pHealth->GetOwner()->GetHandle();
    }
    else
    {
      const plGameObject* pRoot = GetOwner();
      while (pRoot->GetParent() != nullptr)
        pRoot = pRoot->GetParent();

      m_hShooter = pRoot->GetHandle();
    }
  }

  // a character with a world model (an AI) marks where its shots leave the gun with a child named "Muzzle"; a first
  // person viewmodel sets its own when it spawns
  if (m_hMuzzle.IsInvalidated())
  {
    plGameObject* pShooter = nullptr;
    if (GetWorld()->TryGetObject(m_hShooter, pShooter))
    {
      if (plGameObject* pMuzzle = pShooter->FindChildByName(plTempHashedString("Muzzle"), true))
        SetMuzzleObject(pMuzzle->GetHandle());
    }
  }

  if (m_hData.IsValid() && m_State == plFpsWeaponState::Holstered)
    Equip(m_hData);
}

void plFpsWeaponComponent::SetMuzzleObject(plGameObjectHandle hMuzzle)
{
  m_hMuzzle = hMuzzle;

  plGameObject* pMuzzle = nullptr;
  if (!GetWorld()->TryGetObject(hMuzzle, pMuzzle) || !pMuzzle->GetComponents().IsEmpty())
    return;

  // Muzzle effects and weapon sounds are children of the muzzle. When one ends, plWorld::DeleteObjectDelayed also deletes
  // the parents that hold nothing else, and the weapon would go on firing from its aim object.
  if (pMuzzle->FindChildByName(plTempHashedString("KeepsMuzzle"), false) == nullptr)
  {
    plGameObjectDesc desc;
    desc.m_sName.Assign("KeepsMuzzle");
    desc.m_hParent = hMuzzle;
    GetWorld()->CreateObject(desc);
  }
}

const plFpsWeaponData* plFpsWeaponComponent::AcquireData() const
{
  if (!m_hData.IsValid())
    return nullptr;

  plResourceLock<plFpsWeaponDataResource> pRes(m_hData, plResourceAcquireMode::AllowLoadingFallback);
  return pRes.GetAcquireResult() == plResourceAcquireResult::Final ? pRes->GetData() : nullptr;
}

bool plFpsWeaponComponent::UsesAmmo() const
{
  const plFpsWeaponData* pData = AcquireData();
  return pData != nullptr && !pData->m_sAmmoType.IsEmpty() && pData->m_uiMagazineSize > 0;
}

void plFpsWeaponComponent::Equip(const plFpsWeaponDataResourceHandle& hData, plInt32 iMagazine)
{
  // hData may be m_hData itself (a weapon equipping the data it was given), and a resource handle assigned to itself
  // ends up empty: keep the resource alive through a copy
  const plFpsWeaponDataResourceHandle hKeep = hData;
  m_hData = hKeep;
  m_uiShotCounter = 0;
  m_uiRecoilIndex = 0;
  m_fBloom = 0.0f;
  m_fCooldown = 0.0f;
  m_bNeedsRelease = m_bTriggerDown;
  m_bAltNeedsRelease = m_bAltTriggerDown;
  m_uiBurstRemaining = 0;
  m_bHasTriggerModeOverride = false;

  if (!m_hData.IsValid())
  {
    m_State = plFpsWeaponState::Holstered;
    return;
  }

  m_bPrefabsPreloaded = false;

  // the data may still be loading: Update finishes the equip once it is there
  m_iPendingMagazine = iMagazine;
  m_State = plFpsWeaponState::Equipping;
  m_fStateTimer = 0.0f;
  m_fStateDuration = -1.0f;
}

void plFpsWeaponComponent::Holster()
{
  m_hData.Invalidate();
  m_State = plFpsWeaponState::Holstered;
  m_bAiming = false;
  m_fAimAmount = 0.0f;
  m_bPrefabsPreloaded = false;
  if (m_bCameraZoomDriven)
    UpdateCameraZoom(nullptr, false);
}

void plFpsWeaponComponent::SetTriggerDown(bool bDown)
{
  if (!bDown)
    m_bNeedsRelease = false;

  m_bTriggerDown = bDown;
}

void plFpsWeaponComponent::SetAltTriggerDown(bool bDown)
{
  if (!bDown)
    m_bAltNeedsRelease = false;

  m_bAltTriggerDown = bDown;
}

plFpsTriggerMode::Enum plFpsWeaponComponent::GetActiveTriggerMode() const
{
  if (m_bHasTriggerModeOverride)
    return m_TriggerModeOverride;
  if (const plFpsWeaponData* pData = AcquireData())
    return pData->m_TriggerMode;
  return plFpsTriggerMode::Automatic;
}

bool plFpsWeaponComponent::CycleFireMode()
{
  const plFpsWeaponData* pData = AcquireData();
  if (pData == nullptr || pData->m_AllowedTriggerModes.GetValue() == 0)
    return false;

  plFpsTriggerMode::Enum modes[3];
  plUInt32 uiModeCount = 0;
  if (pData->m_AllowedTriggerModes.IsSet(plFpsTriggerModeFlags::Automatic))
    modes[uiModeCount++] = plFpsTriggerMode::Automatic;
  if (pData->m_AllowedTriggerModes.IsSet(plFpsTriggerModeFlags::SemiAuto))
    modes[uiModeCount++] = plFpsTriggerMode::SemiAuto;
  if (pData->m_AllowedTriggerModes.IsSet(plFpsTriggerModeFlags::Burst))
    modes[uiModeCount++] = plFpsTriggerMode::Burst;

  if (uiModeCount < 2)
    return false;

  const plFpsTriggerMode::Enum current = GetActiveTriggerMode();
  plUInt32 uiIndex = 0;
  for (plUInt32 i = 0; i < uiModeCount; ++i)
  {
    if (modes[i] == current)
    {
      uiIndex = (i + 1) % uiModeCount;
      break;
    }
  }

  m_TriggerModeOverride = modes[uiIndex];
  m_bHasTriggerModeOverride = true;
  m_uiBurstRemaining = 0;
  return m_TriggerModeOverride != current;
}

void plFpsWeaponComponent::SetAiming(bool bAiming)
{
  m_bAimInput = bAiming;
}

void plFpsWeaponComponent::SetLowered(bool bLowered)
{
  m_bLowered = bLowered;
}

plFpsInventoryComponent* plFpsWeaponComponent::FindInventory() const
{
  return plFpsUtils::FindComponentInParents<plFpsInventoryComponent>(const_cast<plGameObject*>(GetOwner()));
}

const plFpsCharacterComponent* plFpsWeaponComponent::FindCharacter() const
{
  return plFpsUtils::FindComponentInParents<plFpsCharacterComponent>(const_cast<plGameObject*>(GetOwner()));
}

plUInt32 plFpsWeaponComponent::GetReserveAmmo() const
{
  const plFpsWeaponData* pData = AcquireData();
  if (pData == nullptr || pData->m_sAmmoType.IsEmpty())
    return 0;

  if (const plFpsInventoryComponent* pInventory = FindInventory())
    return pInventory->GetAmmo(pData->m_sAmmoType);

  return m_bInfiniteReserve ? pData->m_uiMaxReserve : 0;
}

plUInt32 plFpsWeaponComponent::TakeReserve(const plFpsWeaponData& data, plUInt32 uiWanted)
{
  if (plFpsInventoryComponent* pInventory = FindInventory())
    return pInventory->TakeAmmo(data.m_sAmmoType, uiWanted);

  return m_bInfiniteReserve ? uiWanted : 0;
}

float plFpsWeaponComponent::GetAimMoveScale() const
{
  const plFpsWeaponData* pData = m_bAiming ? AcquireData() : nullptr;
  return pData ? pData->m_fAimMoveScale : 1.0f;
}

float plFpsWeaponComponent::GetAimLookScale() const
{
  const plFpsWeaponData* pData = m_fAimAmount > 0.001f ? AcquireData() : nullptr;
  return pData ? plMath::Lerp(1.0f, pData->m_fAimLookScale, m_fAimAmount) : 1.0f;
}

float plFpsWeaponComponent::GetReloadProgress() const
{
  if (m_State != plFpsWeaponState::Reloading || m_fStateDuration <= 0.0f)
    return 0.0f;

  return plMath::Clamp(m_fStateTimer / m_fStateDuration, 0.0f, 1.0f);
}

bool plFpsWeaponComponent::Reload()
{
  const plFpsWeaponData* pData = AcquireData();
  if (pData == nullptr || pData->m_sAmmoType.IsEmpty())
    return false;

  if (m_State != plFpsWeaponState::Ready && m_State != plFpsWeaponState::Lowered)
    return false;

  if (m_uiMagazine >= pData->m_uiMagazineSize || GetReserveAmmo() == 0)
    return false;

  return ForceReload();
}

bool plFpsWeaponComponent::ForceReload()
{
  const plFpsWeaponData* pData = AcquireData();
  if (pData == nullptr || pData->m_sAmmoType.IsEmpty())
    return false;

  if (m_State != plFpsWeaponState::Ready && m_State != plFpsWeaponState::Lowered)
    return false;

  m_State = plFpsWeaponState::Reloading;
  m_fStateTimer = 0.0f;
  m_fStateDuration = (m_uiMagazine == 0 && !pData->m_bReloadPerRound && pData->m_EmptyReloadTime.IsPositive() ?
    pData->m_EmptyReloadTime : pData->m_ReloadTime).AsFloatInSeconds();
  m_uiBurstRemaining = 0;
  SpawnWeaponEffect(pData->m_hReloadPrefab);
  return true;
}

void plFpsWeaponComponent::SpawnWeaponEffect(const plPrefabResourceHandle& hPrefab)
{
  if (!hPrefab.IsValid())
    return;

  // at the muzzle when there is one, otherwise where the weapon aims from; attached, so a sound follows the weapon
  const plGameObject* pAt = nullptr;
  if (!GetWorld()->TryGetObject(m_hMuzzle, pAt) && !GetWorld()->TryGetObject(m_hAimObject, pAt))
    pAt = GetOwner();

  const plGameObject* pShooter = nullptr;
  GetWorld()->TryGetObject(m_hShooter, pShooter);

  plFpsUtils::SpawnEffect(GetWorld(), hPrefab, plTransform::MakeIdentity(), pShooter, pAt);
}

void plFpsWeaponComponent::FinishReload(const plFpsWeaponData& data)
{
  if (data.m_bReloadPerRound)
  {
    // a full magazine (a forced reload, or a weapon whose data shrank) takes no round
    if (m_uiMagazine < data.m_uiMagazineSize)
      m_uiMagazine += TakeReserve(data, 1);

    if (m_uiMagazine < data.m_uiMagazineSize && GetReserveAmmo() > 0)
    {
      // the next round: the reload effect plays once per round
      m_fStateTimer = 0.0f;
      SpawnWeaponEffect(data.m_hReloadPrefab);
      return;
    }
  }
  else if (m_uiMagazine < data.m_uiMagazineSize)
  {
    m_uiMagazine += TakeReserve(data, data.m_uiMagazineSize - m_uiMagazine);
  }

  // data hot-reloaded with a smaller magazine: what does not fit goes back to the reserve
  if (m_uiMagazine > data.m_uiMagazineSize)
    m_uiMagazine = data.m_uiMagazineSize;

  m_State = m_bLowered ? plFpsWeaponState::Lowered : plFpsWeaponState::Ready;

  plMsgFpsReloaded reloaded;
  reloaded.m_uiAmmoInMagazine = m_uiMagazine;
  reloaded.m_uiReserveAmmo = GetReserveAmmo();
  plFpsActorComponent::SendToActor(GetOwner(), reloaded);
}

bool plFpsWeaponComponent::FireOnce()
{
  const plFpsWeaponData* pData = AcquireData();
  if (pData == nullptr || (m_State != plFpsWeaponState::Ready))
    return false;

  const bool bUsesAmmo = !pData->m_sAmmoType.IsEmpty() && pData->m_uiMagazineSize > 0;
  if (bUsesAmmo && m_uiMagazine < pData->m_uiAmmoPerShot)
    return false;

  FireShot(*pData);
  return true;
}

void plFpsWeaponComponent::FireShot(const plFpsWeaponData& data, bool bAltFire)
{
  plWorld* pWorld = GetWorld();

  const plGameObject* pAim = nullptr;
  if (!pWorld->TryGetObject(m_hAimObject, pAim))
    pAim = GetOwner();

  plGameObject* pShooter = nullptr;
  pWorld->TryGetObject(m_hShooter, pShooter);

  const plGameObject* pMuzzle = nullptr;
  pWorld->TryGetObject(m_hMuzzle, pMuzzle);

  const plFpsCharacterComponent* pCharacter = FindCharacter();
  const plFpsMovementState::Enum movement = pCharacter ? pCharacter->GetMovementState() : plFpsMovementState::Idle;

  plFpsFireContext ctx;
  ctx.m_pWorld = pWorld;
  ctx.m_pData = &data;
  ctx.m_pWeapon = this;
  ctx.m_pShooter = pShooter;
  ctx.m_vOrigin = pAim->GetGlobalPosition();
  ctx.m_vDirection = pAim->GetGlobalDirForwards().GetNormalized();
  ctx.m_vMuzzle = pMuzzle ? pMuzzle->GetGlobalPosition() : ctx.m_vOrigin;
  ctx.m_fSpreadDegrees = data.ComputeSpread(movement, m_bAiming, m_fBloom);
  ctx.m_pRandom = &m_Random;

  plFpsWorldModule* pModule = pWorld->GetOrCreateModule<plFpsWorldModule>();
  const bool bAuthority = pModule == nullptr || pModule->IsAuthority();

  const plFpsFireMode* pMode = (bAltFire && data.m_pAltFireMode != nullptr) ? data.m_pAltFireMode : data.m_pFireMode;
  if (bAuthority && pMode != nullptr)
    pMode->Fire(ctx);

  const bool bUsesAmmo = !data.m_sAmmoType.IsEmpty() && data.m_uiMagazineSize > 0;
  if (bUsesAmmo)
    m_uiMagazine -= plMath::Min<plUInt32>(m_uiMagazine, data.m_uiAmmoPerShot);

  m_fBloom = plMath::Min(data.m_fMaxBloom, m_fBloom + data.m_fBloomPerShot);
  m_fTimeSinceShot = 0.0f;
  ++m_uiShotCounter;

  // camera kick
  {
    const plVec2 vKick = data.GetRecoil(m_uiRecoilIndex) * data.m_fRecoilScale * (m_bAiming ? data.m_fAimRecoilScale : 1.0f);
    ++m_uiRecoilIndex;

    plMsgCameraImpulse impulse;
    impulse.m_Type = plCameraImpulseType::Recoil;
    impulse.m_Pitch = plAngle::MakeFromDegree(vKick.y);
    impulse.m_Yaw = plAngle::MakeFromDegree(-vKick.x);
    const_cast<plGameObject*>(pAim)->SendMessage(impulse);
  }

  if (data.m_hMuzzlePrefab.IsValid())
  {
    plPrefabInstantiationOptions options;
    options.m_hParent = pMuzzle ? pMuzzle->GetHandle() : plGameObjectHandle();
    if (pShooter)
      options.m_pOverrideTeamID = &pShooter->GetTeamID();

    const plTransform t = pMuzzle ? plTransform::MakeIdentity() : plTransform(ctx.m_vMuzzle, plQuat::MakeShortestRotation(plVec3::MakeAxisX(), ctx.m_vDirection));
    plPrefabResource::InstantiatePrefab(data.m_hMuzzlePrefab, true, *pWorld, t, options);
  }

  {
    plMsgFpsWeaponFired msg;
    msg.m_uiAmmoInMagazine = m_uiMagazine;
    msg.m_vMuzzlePosition = ctx.m_vMuzzle;
    msg.m_vDirection = ctx.m_vDirection;
    GetOwner()->SendMessage(msg);
  }

  {
    plFpsGameEvent e;
    e.m_Type = plFpsGameEvent::Type::WeaponFired;
    e.m_hObject = m_hShooter;
    e.m_fValue = data.m_fLoudness;
    e.m_sText = data.m_sDisplayName;
    e.m_vPosition = ctx.m_vOrigin;
    e.m_vDirection = ctx.m_vDirection;
    if (pModule != nullptr)
      pModule->RaiseEvent(e);
  }

  if (pModule != nullptr && pModule->m_OnWeaponFiredRequest.IsValid())
  {
    plFpsFireReplicationEvent rep;
    rep.m_hWeapon = GetOwner()->GetHandle();
    rep.m_hShooter = m_hShooter;
    rep.m_vOrigin = ctx.m_vOrigin;
    rep.m_vDirection = ctx.m_vDirection;
    rep.m_vMuzzle = ctx.m_vMuzzle;
    rep.m_fSpreadDegrees = ctx.m_fSpreadDegrees;
    rep.m_bAltFire = bAltFire;
    rep.m_uiShotCounter = m_uiShotCounter;
    pModule->m_OnWeaponFiredRequest(rep);
  }
}

void plFpsWeaponComponent::Update()
{
  const float fDelta = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds();
  m_fTimeSinceShot += fDelta;

  // a shot interval that ends inside this frame leaves a remainder below zero that the next shot uses, so the fire rate
  // does not depend on the frame rate. A weapon at rest stays at zero: the first shot of a pull fires alone.
  if (m_fCooldown > 0.0f)
    m_fCooldown -= fDelta;

  // a weapon given its data before simulation started (a spawned prefab's) equips it now; Holster clears the data
  if (m_State == plFpsWeaponState::Holstered && m_hData.IsValid())
    Equip(m_hData);

  if (m_State == plFpsWeaponState::Holstered)
  {
    m_fAimAmount = 0.0f;
    m_bAiming = false;
    if (m_bCameraZoomDriven)
      UpdateCameraZoom(nullptr, false);
    return;
  }

  const plFpsWeaponData* pData = AcquireData();
  if (pData == nullptr)
    return;

  const plFpsWeaponData& data = *pData;
  if (!m_bPrefabsPreloaded)
  {
    data.PreloadPrefabs();
    m_bPrefabsPreloaded = true;
  }
  const bool bUsesAmmo = !data.m_sAmmoType.IsEmpty() && data.m_uiMagazineSize > 0;

  // equipping
  if (m_State == plFpsWeaponState::Equipping)
  {
    if (m_fStateDuration < 0.0f)
    {
      // first frame with loaded data
      m_uiMagazine = (m_iPendingMagazine < 0) ? data.m_uiMagazineSize : plMath::Min<plUInt32>((plUInt32)m_iPendingMagazine, data.m_uiMagazineSize);
      m_fStateDuration = data.m_EquipTime.AsFloatInSeconds();
      m_fStateTimer = 0.0f;
      SpawnWeaponEffect(data.m_hEquipPrefab);
    }

    m_fStateTimer += fDelta;
    if (m_fStateTimer >= m_fStateDuration)
      m_State = m_bLowered ? plFpsWeaponState::Lowered : plFpsWeaponState::Ready;
  }

  // lowering (sprinting etc.)
  if (m_State == plFpsWeaponState::Ready && m_bLowered)
    m_State = plFpsWeaponState::Lowered;
  else if (m_State == plFpsWeaponState::Lowered && !m_bLowered)
    m_State = plFpsWeaponState::Ready;

  // reloading
  if (m_State == plFpsWeaponState::Reloading)
  {
    // a per-round reload is interrupted by firing
    if (data.m_bReloadPerRound && m_bTriggerDown && !m_bNeedsRelease && m_uiMagazine > 0)
    {
      m_State = plFpsWeaponState::Ready;
    }
    else
    {
      m_fStateTimer += fDelta;
      if (m_fStateTimer >= m_fStateDuration)
        FinishReload(data);
    }
  }

  // aiming
  m_bAiming = m_bAimInput && (m_State == plFpsWeaponState::Ready || m_State == plFpsWeaponState::Equipping);
  {
    const float fAimSpeed = data.m_AimTime.IsPositive() ? fDelta / data.m_AimTime.AsFloatInSeconds() : 1.0f;
    m_fAimAmount = plMath::Clamp(m_fAimAmount + (m_bAiming ? fAimSpeed : -fAimSpeed), 0.0f, 1.0f);
  }
  UpdateCameraZoom(&data, m_bAiming);

  // bloom and recoil recover while not firing
  if (m_fTimeSinceShot > data.GetShotInterval() * 1.5f)
    m_fBloom = plMath::Max(0.0f, m_fBloom - data.m_fBloomRecovery * fDelta);

  if (m_fTimeSinceShot >= data.m_RecoilReset.AsFloatInSeconds())
    m_uiRecoilIndex = 0;

  // firing: a weapon faster than the frame rate fires several shots in one frame
  constexpr plUInt32 uiMaxShotsPerFrame = 8;
  plUInt32 uiShotsThisFrame = 0;

  const plFpsTriggerMode::Enum triggerMode = m_bHasTriggerModeOverride ? (plFpsTriggerMode::Enum)m_TriggerModeOverride.GetValue() : (plFpsTriggerMode::Enum)data.m_TriggerMode.GetValue();

  while (m_State == plFpsWeaponState::Ready && m_fCooldown <= 0.0f && uiShotsThisFrame < uiMaxShotsPerFrame)
  {
    const bool bWantsAlt = data.m_pAltFireMode != nullptr && m_bAltTriggerDown && !m_bAltNeedsRelease;
    const bool bWantsPrimary = (m_uiBurstRemaining > 0) || (m_bTriggerDown && !m_bNeedsRelease);
    const bool bWantsShot = bWantsPrimary || bWantsAlt;

    if (!bWantsShot)
      break;

    const bool bUseAlt = !bWantsPrimary && bWantsAlt;

    if (bUsesAmmo && m_uiMagazine < data.m_uiAmmoPerShot)
    {
      m_uiBurstRemaining = 0;
      m_bNeedsRelease = triggerMode != plFpsTriggerMode::Automatic;
      m_bAltNeedsRelease = true;

      if (!Reload())
      {
        m_bNeedsRelease = true;
        SpawnWeaponEffect(data.m_hEmptyPrefab);
      }

      break;
    }

    if (!bUseAlt && m_uiBurstRemaining == 0 && triggerMode == plFpsTriggerMode::Burst)
      m_uiBurstRemaining = data.m_uiBurstCount;

    FireShot(data, bUseAlt);
    m_fCooldown += data.GetShotInterval();
    ++uiShotsThisFrame;

    if (bUseAlt)
    {
      m_bAltNeedsRelease = true;
    }
    else
    {
      if (m_uiBurstRemaining > 0)
        --m_uiBurstRemaining;

      if (triggerMode != plFpsTriggerMode::Automatic && m_uiBurstRemaining == 0)
        m_bNeedsRelease = true;
    }

    // the last round reloads by itself
    if (bUsesAmmo && m_uiMagazine < data.m_uiAmmoPerShot)
    {
      m_uiBurstRemaining = 0;
      Reload();
    }
  }

  // a weapon that is not firing keeps no credit for the time it waited
  if (uiShotsThisFrame == 0)
    m_fCooldown = plMath::Max(0.0f, m_fCooldown);

  const plFpsCharacterComponent* pCharacter = FindCharacter();
  m_fCurrentSpread = data.ComputeSpread(pCharacter ? pCharacter->GetMovementState() : plFpsMovementState::Idle, m_bAiming, m_fBloom);
}
