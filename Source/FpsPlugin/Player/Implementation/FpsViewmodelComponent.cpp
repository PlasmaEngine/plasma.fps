#include <FpsPlugin/FpsPCH.h>

#include <Core/Messages/CommonMessages.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>
#include <FpsPlugin/Player/FpsViewmodelComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsViewmodelComponent, 2, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("SwayAmount", m_fSwayAmount)->AddAttributes(new plDefaultValueAttribute(0.02f), new plClampValueAttribute(0.0f, 1.0f)),
    PL_MEMBER_PROPERTY("BobAmount", m_fBobAmount)->AddAttributes(new plDefaultValueAttribute(0.012f), new plClampValueAttribute(0.0f, 0.5f)),
    PL_MEMBER_PROPERTY("KickBack", m_fKickBack)->AddAttributes(new plDefaultValueAttribute(0.025f), new plClampValueAttribute(0.0f, 0.5f)),
    PL_MEMBER_PROPERTY("KickPitch", m_KickPitch)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(2.5f))),
    PL_MEMBER_PROPERTY("LoweredPitch", m_LoweredPitch)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(25.0f))),
    PL_MEMBER_PROPERTY("LoweredYaw", m_LoweredYaw)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(20.0f))),
    PL_MEMBER_PROPERTY("ReloadRoll", m_ReloadRoll)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(32.0f))),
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

namespace
{
  float Smooth(float t, float a, float b)
  {
    const float x = plMath::Saturate((t - a) / (b - a));
    return x * x * (3.0f - 2.0f * x);
  }

  /// 0 outside [a, b], rising to 1 in the middle and back.
  float Pulse(float t, float a, float b)
  {
    const float x = plMath::Saturate((t - a) / (b - a));
    return plMath::Sin(plAngle::MakeFromRadian(x * plMath::Pi<float>()));
  }
} // namespace

plFpsViewmodelComponent::ReloadPose plFpsViewmodelComponent::ComputeReloadPose(float fProgress, float fWeight, bool bPerRound, plAngle roll)
{
  ReloadPose pose;
  const float t = plMath::Saturate(fProgress);
  const float w = plMath::Saturate(fWeight);

  // tilted over, lower and toward the middle of the screen, nose a little up
  float fTilt = w;
  plVec3 vOffset(0.0f, -0.03f, -0.05f);
  float fRoll = 1.0f;
  plAngle pitch = plAngle::MakeFromDegree(-10.0f);

  if (bPerRound)
  {
    // one round per cycle: push it in, the weapon nods with it
    const float fPush = Pulse(t, 0.35f, 0.75f);
    vOffset += plVec3(0.02f, 0.0f, 0.015f) * fPush;
    pitch += plAngle::MakeFromDegree(-6.0f) * fPush;
  }
  else
  {
    // in and out of the tilted pose inside the reload itself
    fTilt *= Smooth(t, 0.0f, 0.18f) * (1.0f - Smooth(t, 0.82f, 1.0f));

    const float fMagOut = Pulse(t, 0.18f, 0.32f);
    const float fMagIn = Pulse(t, 0.52f, 0.64f);
    const float fRack = Pulse(t, 0.70f, 0.84f);

    vOffset += plVec3(0.0f, 0.0f, -0.025f) * fMagOut;
    vOffset += plVec3(0.0f, 0.0f, 0.03f) * fMagIn;
    vOffset += plVec3(-0.045f, 0.0f, 0.0f) * fRack;
    fRoll += 0.3f * fMagIn - 0.25f * fRack;
    pitch += plAngle::MakeFromDegree(-5.0f) * fMagIn;

    // the magazine is out between pulling it and seating the new one
    pose.m_fMagazineDrop = Smooth(t, 0.2f, 0.32f) * (1.0f - Smooth(t, 0.45f, 0.6f)) * w;
  }

  pose.m_vOffset = vOffset * fTilt;
  pose.m_Roll = roll * (fRoll * fTilt);
  pose.m_Pitch = pitch * fTilt;
  return pose;
}

plFpsViewmodelComponent::plFpsViewmodelComponent() = default;
plFpsViewmodelComponent::~plFpsViewmodelComponent() = default;

void plFpsViewmodelComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_fSwayAmount;
  s << m_fBobAmount;
  s << m_fKickBack;
  s << m_KickPitch;
  s << m_LoweredPitch;
  s << m_LoweredYaw;
  s << m_ReloadRoll;
}

void plFpsViewmodelComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_fSwayAmount;
  s >> m_fBobAmount;
  s >> m_fKickBack;
  s >> m_KickPitch;
  s >> m_LoweredPitch;
  s >> m_LoweredYaw;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    s >> m_ReloadRoll;
}

void plFpsViewmodelComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  m_HipTransform = GetOwner()->GetLocalTransform();
  m_bHasHip = true;
  m_bHasCamera = false;
  m_vLastOwnerPos = GetOwner()->GetParent() ? GetOwner()->GetParent()->GetGlobalPosition() : GetOwner()->GetGlobalPosition();
}

void plFpsViewmodelComponent::OnDeactivated()
{
  if (!m_hSpawned.IsInvalidated())
  {
    GetWorld()->DeleteObjectDelayed(m_hSpawned);
    m_hSpawned.Invalidate();
  }

  m_hShownData.Invalidate();

  SUPER::OnDeactivated();
}

plFpsWeaponComponent* plFpsViewmodelComponent::FindWeapon() const
{
  // the weapon of the player this viewmodel belongs to: the player component's object (not the scene root, which may
  // hold several players)
  plGameObject* pOwner = const_cast<plGameObject*>(GetOwner());
  if (plFpsPlayerComponent* pPlayer = plFpsUtils::FindComponentInParents<plFpsPlayerComponent>(pOwner))
  {
    if (plFpsWeaponComponent* pWeapon = pPlayer->GetWeapon())
      return pWeapon;
  }

  plGameObject* pRoot = pOwner;
  while (pRoot->GetParent() != nullptr)
    pRoot = pRoot->GetParent();

  return plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(pRoot);
}

void plFpsViewmodelComponent::SendToViewmodel(const char* szEvent)
{
  plGameObject* pSpawned = nullptr;
  if (!GetWorld()->TryGetObject(m_hSpawned, pSpawned))
    return;

  plMsgGenericEvent msg;
  msg.m_sMessage.Assign(szEvent);
  pSpawned->SendMessageRecursive(msg);
}

void plFpsViewmodelComponent::Respawn(const plFpsWeaponData* pData)
{
  plWorld* pWorld = GetWorld();

  if (!m_hSpawned.IsInvalidated())
  {
    pWorld->DeleteObjectDelayed(m_hSpawned);
    m_hSpawned.Invalidate();
  }

  plFpsWeaponComponent* pWeapon = FindWeapon();

  if (pData == nullptr || !pData->m_hViewmodelPrefab.IsValid())
  {
    if (pWeapon)
      pWeapon->SetMuzzleObject(plGameObjectHandle());
    return;
  }

  plGameObjectDesc desc;
  desc.m_bDynamic = true;
  desc.m_sName.Assign("Viewmodel");
  desc.m_hParent = GetOwner()->GetHandle();

  plGameObject* pSpawned = nullptr;
  m_hSpawned = pWorld->CreateObject(desc, pSpawned);

  plPrefabInstantiationOptions options;
  options.m_hParent = m_hSpawned;
  options.m_pOverrideTeamID = &GetOwner()->GetTeamID();
  plPrefabResource::InstantiatePrefab(pData->m_hViewmodelPrefab, true, *pWorld, plTransform::MakeIdentity(), options);

  if (pWeapon)
  {
    plGameObject* pMuzzle = pSpawned->FindChildByName(plTempHashedString("Muzzle"), true);
    pWeapon->SetMuzzleObject(pMuzzle ? pMuzzle->GetHandle() : plGameObjectHandle());
  }

  // an optional separate magazine part drops out during reloads
  m_hMagazine.Invalidate();
  if (plGameObject* pMagazine = pSpawned->FindChildByName(plTempHashedString("Magazine"), true))
  {
    m_hMagazine = pMagazine->GetHandle();
    m_vMagazineRest = pMagazine->GetLocalPosition();
  }

  SendToViewmodel("Equip");
}

void plFpsViewmodelComponent::Update()
{
  if (!m_bHasHip)
    return;

  const float fDelta = plMath::Max(0.0001f, (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds());

  plFpsWeaponComponent* pWeapon = FindWeapon();
  const plFpsWeaponData* pData = pWeapon ? pWeapon->AcquireData() : nullptr;

  // the shown weapon follows the equipped one
  const plFpsWeaponDataResourceHandle hData = (pWeapon && pWeapon->GetState() != plFpsWeaponState::Holstered) ? pWeapon->GetWeaponData() : plFpsWeaponDataResourceHandle();
  if (hData != m_hShownData && (pData != nullptr || !hData.IsValid()))
  {
    m_hShownData = hData;
    Respawn(hData.IsValid() ? pData : nullptr);
    m_uiLastShotCounter = pWeapon ? pWeapon->GetShotCounter() : 0;
  }

  if (pWeapon != nullptr)
  {
    if (pWeapon->GetShotCounter() != m_uiLastShotCounter)
    {
      m_uiLastShotCounter = pWeapon->GetShotCounter();
      m_fKickVelocity += 18.0f;
      SendToViewmodel("Fire");
    }

    if (pWeapon->GetState() == plFpsWeaponState::Reloading && m_LastState != plFpsWeaponState::Reloading)
      SendToViewmodel("Reload");

    m_LastState = pWeapon->GetState();
  }

  const plFpsWeaponState::Enum state = pWeapon ? pWeapon->GetState() : plFpsWeaponState::Holstered;
  const float fAim = pWeapon ? pWeapon->GetAimAmount() : 0.0f;
  const float fAimSmooth = fAim * fAim * (3.0f - 2.0f * fAim);

  // sway: lag behind camera rotation, measured in the camera's own frame
  {
    const plGameObject* pCamera = GetOwner()->GetParent();
    const plQuat qCamera = pCamera ? pCamera->GetGlobalRotation() : GetOwner()->GetGlobalRotation();

    if (m_bHasCamera)
    {
      const plQuat qDelta = m_qLastCamera.GetInverse() * qCamera;
      const plVec3 vFwd = qDelta * plVec3::MakeAxisX();
      // yaw right moves the weapon left (y), pitch up moves it down (z)
      m_vSway.x -= vFwd.y * m_fSwayAmount * 2.0f;
      m_vSway.y -= vFwd.z * m_fSwayAmount * 2.0f;
    }

    m_qLastCamera = qCamera;
    m_bHasCamera = true;

    const float fReturn = 1.0f - plMath::Pow(0.0005f, fDelta);
    m_vSway = plMath::Lerp(m_vSway, plVec2::MakeZero(), fReturn);
    m_vSway.x = plMath::Clamp(m_vSway.x, -0.06f, 0.06f);
    m_vSway.y = plMath::Clamp(m_vSway.y, -0.06f, 0.06f);
  }

  // bob from how fast the player moves
  {
    // the parent (camera) moves with the player; this object also moves by its own bob and sway
    const plGameObject* pParent = GetOwner()->GetParent();
    const plVec3 vPos = pParent ? pParent->GetGlobalPosition() : GetOwner()->GetGlobalPosition();
    plVec3 vMove = (vPos - m_vLastOwnerPos) / fDelta;
    m_vLastOwnerPos = vPos;

    const float fSpeed = plMath::Min(vMove.GetAsVec2().GetLength(), 12.0f);
    const float fGrounded = plMath::Abs(vMove.z) < 1.5f ? 1.0f : 0.0f;
    m_fBobWeight = plMath::Lerp(m_fBobWeight, plMath::Min(1.0f, fSpeed / 4.0f) * fGrounded, 1.0f - plMath::Pow(0.01f, fDelta));
    m_fBobPhase += fSpeed * fDelta * 1.8f;
  }

  // lowered pose, equip dip and reload pose
  {
    const float fTargetLowered = state == plFpsWeaponState::Lowered ? 1.0f : 0.0f;
    const float fTargetDip = (state == plFpsWeaponState::Equipping || state == plFpsWeaponState::Holstered) ? 1.0f : 0.0f;
    const float fTargetReload = state == plFpsWeaponState::Reloading ? 1.0f : 0.0f;
    const float fBlend = 1.0f - plMath::Pow(0.0001f, fDelta);
    m_fLowered = plMath::Lerp(m_fLowered, fTargetLowered, fBlend);
    m_fDip = plMath::Lerp(m_fDip, fTargetDip, fBlend);
    m_fReloadWeight = plMath::Lerp(m_fReloadWeight, fTargetReload, 1.0f - plMath::Pow(0.002f, fDelta));
  }

  const bool bPerRound = pData != nullptr && pData->m_bReloadPerRound;
  const ReloadPose reload = ComputeReloadPose(pWeapon ? pWeapon->GetReloadProgress() : 0.0f, m_fReloadWeight, bPerRound, m_ReloadRoll);

  plGameObject* pMagazine = nullptr;
  if (GetWorld()->TryGetObject(m_hMagazine, pMagazine))
    pMagazine->SetLocalPosition(m_vMagazineRest + plVec3(0.0f, 0.0f, -0.25f) * reload.m_fMagazineDrop);

  // kick: damped spring, in steps of at most 1/120 s so a long frame (a hitch) cannot make it blow up
  {
    const float fStiffness = 260.0f;
    const float fDamping = 24.0f;
    const plUInt32 uiSteps = plMath::Clamp<plUInt32>((plUInt32)plMath::Ceil(fDelta * 120.0f), 1u, 30u);
    const float fStep = plMath::Min(fDelta, 0.25f) / (float)uiSteps;

    for (plUInt32 i = 0; i < uiSteps; ++i)
    {
      m_fKickVelocity += (-fStiffness * m_fKick - fDamping * m_fKickVelocity) * fStep;
      m_fKick += m_fKickVelocity * fStep;
    }
  }

  const float fBobScale = m_fBobAmount * m_fBobWeight * (1.0f - 0.8f * fAimSmooth);
  const plVec3 vBob(0.0f, plMath::Sin(plAngle::MakeFromRadian(m_fBobPhase)) * fBobScale, plMath::Abs(plMath::Sin(plAngle::MakeFromRadian(m_fBobPhase))) * fBobScale);
  const plVec3 vAim = pData ? pData->m_vAimOffset * fAimSmooth : plVec3::MakeZero();
  const plVec3 vSway(0.0f, m_vSway.x * (1.0f - 0.7f * fAimSmooth), m_vSway.y * (1.0f - 0.7f * fAimSmooth));
  const plVec3 vKick(-m_fKick * m_fKickBack, 0.0f, 0.0f);
  const plVec3 vDip(0.0f, 0.0f, -0.12f * m_fDip);

  plTransform t = m_HipTransform;
  t.m_vPosition += vAim + vBob + vSway + vKick + vDip + reload.m_vOffset + plVec3(0.0f, 0.03f, -0.05f) * m_fLowered;

  const plQuat qLowered = plQuat::MakeFromEulerAngles(plAngle(), m_LoweredPitch * m_fLowered, m_LoweredYaw * m_fLowered);
  const plQuat qKick = plQuat::MakeFromAxisAndAngle(plVec3::MakeAxisY(), -m_KickPitch * m_fKick);
  const plQuat qReload = plQuat::MakeFromEulerAngles(reload.m_Roll, reload.m_Pitch, plAngle());
  t.m_qRotation = m_HipTransform.m_qRotation * qLowered * qReload * qKick;

  GetOwner()->SetLocalPosition(t.m_vPosition);
  GetOwner()->SetLocalRotation(t.m_qRotation);
}
