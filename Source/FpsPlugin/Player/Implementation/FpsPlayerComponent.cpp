#include <FpsPlugin/FpsPCH.h>

#include <Core/Input/DeviceTypes/MouseKeyboard.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <Core/Interfaces/PhysicsWorldModule.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Items/FpsInteractableComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <GameEngine/Configuration/InputBindings.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <GameEngine/Gameplay/InputComponent.h>
#include <Foundation/Configuration/CVar.h>

#include <Foundation/Utilities/Stats.h>
#include <FpsPlugin/GameMode/FpsGameModeComponent.h>

static plCVarBool cvar_FpsDebugReload("Fps.Debug.Reload", false, plCVarFlags::Default, "Set to reload the local player's weapon once (even when its magazine is full).");
static plCVarString cvar_FpsDebugInput("Fps.Debug.Input", "", plCVarFlags::Default, "Input held for the players, for scripted play tests. Words: forward back left right jump sprint crouch aim fire reload use autoaim (face the nearest living character) slot1..slot9 turn=<degrees per second, positive left>.");
static plCVarBool cvar_FpsDebugFreeMouse("Fps.Debug.FreeMouse", false, plCVarFlags::Default, "Players never hide or lock the mouse cursor (for scripted play tests on a machine someone is using).");
plCVarBool cvar_FpsDebugIgnoreDevices("Fps.Debug.IgnoreDevices", false, plCVarFlags::Default, "Players ignore the keyboard, mouse and gamepad; only Fps.Debug.Input drives them, and menus do not follow the mouse pointer (so a scripted play test is not disturbed by someone using the machine).");
plCVarBool cvar_FpsDebugStats("Fps.Debug.Stats", false, plCVarFlags::Default, "Writes the player's state (position, movement state, health, weapon, ammo, score) to the stats under Fps/Player/.");

plFpsPlayerComponent::ScriptedInput plFpsPlayerComponent::ReadScriptedInput()
{
  ScriptedInput in;

  const plStringView sInput = cvar_FpsDebugInput.GetValue().GetView();
  if (sInput.IsEmpty())
    return in;

  plHybridArray<plStringView, 16> words;
  sInput.Split(false, words, " ");

  for (plStringView w : words)
  {
    if (w == "forward")
      in.m_fForward += 1.0f;
    else if (w == "back")
      in.m_fForward -= 1.0f;
    else if (w == "right")
      in.m_fRight += 1.0f;
    else if (w == "left")
      in.m_fRight -= 1.0f;
    else if (w == "jump")
      in.m_bJump = true;
    else if (w == "sprint")
      in.m_bSprint = true;
    else if (w == "crouch")
      in.m_bCrouch = true;
    else if (w == "aim")
      in.m_bAim = true;
    else if (w == "fire")
      in.m_bFire = true;
    else if (w == "reload")
      in.m_bReload = true;
    else if (w == "use")
      in.m_bUse = true;
    else if (w == "autoaim")
      in.m_bAutoAim = true;
    else if (w.StartsWith("slot") && w.GetElementCount() == 5)
      in.m_uiSlot = static_cast<plUInt8>(w.GetStartPointer()[4] - '0');
    else if (w.StartsWith("turn="))
    {
      plStringBuilder sValue = w;
      sValue.Shrink(5, 0);
      double fValue = 0.0;
      if (plConversionUtils::StringToFloat(sValue, fValue).Succeeded())
        in.m_fTurnDegreesPerSecond = static_cast<float>(fValue);
    }
  }

  return in;
}

void plFpsPlayerComponent::PublishDebugStats() const
{
  const plVec3 vPos = GetOwner()->GetGlobalPosition();
  plStats::SetStat("Fps/Player/X", vPos.x);
  plStats::SetStat("Fps/Player/Y", vPos.y);
  plStats::SetStat("Fps/Player/Z", vPos.z);
  const plVec3 vForward = GetOwner()->GetGlobalDirForwards();
  plStats::SetStat("Fps/Player/Yaw", plMath::ATan2(vForward.y, vForward.x).GetDegree());
  plStats::SetStat("Fps/Player/Score", m_iScore);
  plStats::SetStat("Fps/Player/Kills", m_iKills);
  plStats::SetStat("Fps/Player/Deaths", m_iDeaths);
  plStats::SetStat("Fps/Player/Prompt", m_sPrompt);

  if (const plFpsCharacterComponent* pCharacter = GetCharacter())
  {
    plStats::SetStat("Fps/Player/State", plFpsMovementState::GetName(pCharacter->GetMovementState()));
    plStats::SetStat("Fps/Player/Speed", pCharacter->GetHorizontalSpeed());
    plStats::SetStat("Fps/Player/Breath", pCharacter->GetBreath());
  }

  if (const plFpsHealthComponent* pHealth = GetHealth())
  {
    plStats::SetStat("Fps/Player/Health", pHealth->GetHealth());
    plStats::SetStat("Fps/Player/Armor", pHealth->GetArmor());
    plStats::SetStat("Fps/Player/Dead", pHealth->IsDead());
  }

  if (const plFpsWeaponComponent* pWeapon = GetWeapon())
  {
    const plFpsWeaponData* pData = pWeapon->AcquireData();
    plStats::SetStat("Fps/Player/Weapon", pData ? pData->m_sDisplayName : plString());
    plStats::SetStat("Fps/Player/WeaponState", static_cast<plInt32>(pWeapon->GetState()));
    plStats::SetStat("Fps/Player/Magazine", pWeapon->GetAmmoInMagazine());
    plStats::SetStat("Fps/Player/Reserve", pWeapon->GetReserveAmmo());
    plStats::SetStat("Fps/Player/Shots", pWeapon->GetShotCounter());

    // the muzzle relative to the camera (x forward, y right, z up), or "none" while the weapon has no muzzle object
    plStringBuilder sMuzzle = "none";
    const plGameObject* pMuzzle = nullptr;
    const plGameObject* pEye = nullptr;
    if (GetWorld()->TryGetObject(pWeapon->GetMuzzleObject(), pMuzzle) && GetWorld()->TryGetObject(m_hCamera, pEye))
    {
      const plVec3 vLocal = pEye->GetGlobalRotation().GetInverse() * (pMuzzle->GetGlobalPosition() - pEye->GetGlobalPosition());
      sMuzzle.SetFormat("{}, {}, {}", plArgF(vLocal.x, 2), plArgF(vLocal.y, 2), plArgF(vLocal.z, 2));
    }
    plStats::SetStat("Fps/Player/Muzzle", sMuzzle.GetData());
  }

  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  if (const plFpsGameMode* pMode = pModule ? pModule->GetActiveMode() : nullptr)
  {
    plStats::SetStat("Fps/Mode/Name", pMode->m_sDisplayName.GetData());
    plStats::SetStat("Fps/Mode/Phase", (int)pMode->GetPhase());
    plStats::SetStat("Fps/Mode/EnemiesAlive", pMode->GetEnemiesAlive());
    plStats::SetStat("Fps/Mode/Objective", pMode->GetObjectiveText());
  }
}

// clang-format off
PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsPlayerActions, plNoBase, 1, plRTTIDefaultAllocator<plFpsPlayerActions>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("MoveForward", m_sMoveForward)->AddAttributes(new plDefaultValueAttribute(plStringView("MoveForward"))),
    PL_MEMBER_PROPERTY("MoveBackward", m_sMoveBackward)->AddAttributes(new plDefaultValueAttribute(plStringView("MoveBackward"))),
    PL_MEMBER_PROPERTY("StrafeLeft", m_sStrafeLeft)->AddAttributes(new plDefaultValueAttribute(plStringView("StrafeLeft"))),
    PL_MEMBER_PROPERTY("StrafeRight", m_sStrafeRight)->AddAttributes(new plDefaultValueAttribute(plStringView("StrafeRight"))),
    PL_MEMBER_PROPERTY("Move", m_sMove)->AddAttributes(new plDefaultValueAttribute(plStringView("Move"))),
    PL_MEMBER_PROPERTY("Jump", m_sJump)->AddAttributes(new plDefaultValueAttribute(plStringView("Jump"))),
    PL_MEMBER_PROPERTY("Sprint", m_sSprint)->AddAttributes(new plDefaultValueAttribute(plStringView("Sprint"))),
    PL_MEMBER_PROPERTY("Crouch", m_sCrouch)->AddAttributes(new plDefaultValueAttribute(plStringView("Crouch"))),
    PL_MEMBER_PROPERTY("Fire", m_sFire)->AddAttributes(new plDefaultValueAttribute(plStringView("Fire"))),
    PL_MEMBER_PROPERTY("Aim", m_sAim)->AddAttributes(new plDefaultValueAttribute(plStringView("Aim"))),
    PL_MEMBER_PROPERTY("Reload", m_sReload)->AddAttributes(new plDefaultValueAttribute(plStringView("Reload"))),
    PL_MEMBER_PROPERTY("Use", m_sUse)->AddAttributes(new plDefaultValueAttribute(plStringView("Use"))),
    PL_MEMBER_PROPERTY("NextWeapon", m_sNextWeapon)->AddAttributes(new plDefaultValueAttribute(plStringView("NextWeapon"))),
    PL_MEMBER_PROPERTY("PreviousWeapon", m_sPreviousWeapon)->AddAttributes(new plDefaultValueAttribute(plStringView("PreviousWeapon"))),
    PL_MEMBER_PROPERTY("WeaponSlotPrefix", m_sWeaponSlotPrefix)->AddAttributes(new plDefaultValueAttribute(plStringView("Weapon"))),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsPlayerComponent, 3, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("PlayerIndex", m_uiPlayerIndex)->AddAttributes(new plClampValueAttribute(0, 7)),
    PL_ACCESSOR_PROPERTY("CameraObject", DummyGetter, SetCameraObjectReference)->AddAttributes(new plGameObjectReferenceAttribute()),
    PL_MEMBER_PROPERTY("Controls", m_sControls)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsControls", plDependencyFlags::Package), new plGroupAttribute("Input")),
    PL_MEMBER_PROPERTY("Actions", m_Actions)->AddAttributes(new plGroupAttribute("Input")),
    PL_MEMBER_PROPERTY("LookInput", m_LookInput)->AddAttributes(new plGroupAttribute("Input")),
    PL_MEMBER_PROPERTY("ToggleCrouch", m_bToggleCrouch)->AddAttributes(new plGroupAttribute("Input")),
    PL_MEMBER_PROPERTY("ToggleAim", m_bToggleAim)->AddAttributes(new plGroupAttribute("Input")),
    PL_MEMBER_PROPERTY("InputEnabled", m_bInputEnabled)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Input")),
    PL_MEMBER_PROPERTY("LockMouse", m_bLockMouse)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Input")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgFpsDied, OnMsgDied),
    PL_MESSAGE_HANDLER(plMsgFpsRevived, OnMsgRevived),
  }
  PL_END_MESSAGEHANDLERS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsPlayerComponent::plFpsPlayerComponent()
{
  m_LookInput.m_sLookAction = "Look";
}

plFpsPlayerComponent::~plFpsPlayerComponent() = default;

void plFpsPlayerComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_uiPlayerIndex;
  inout_stream.WriteGameObjectHandle(m_hCamera);

  const plFpsPlayerActions& a = m_Actions;
  s << a.m_sMoveForward << a.m_sMoveBackward << a.m_sStrafeLeft << a.m_sStrafeRight << a.m_sMove;
  s << a.m_sJump << a.m_sSprint << a.m_sCrouch << a.m_sFire << a.m_sAim << a.m_sReload << a.m_sUse;
  s << a.m_sNextWeapon << a.m_sPreviousWeapon << a.m_sWeaponSlotPrefix;

  s << m_LookInput.m_sLookAction;
  s << m_LookInput.m_sTurnLeftAction;
  s << m_LookInput.m_sTurnRightAction;
  s << m_LookInput.m_sLookUpAction;
  s << m_LookInput.m_sLookDownAction;
  s << m_LookInput.m_fSensitivity;
  s << m_LookInput.m_bInvertY;

  s << m_bToggleCrouch;
  s << m_bToggleAim;
  s << m_bInputEnabled;
  s << m_bLockMouse;
  s << m_sControls;
}

void plFpsPlayerComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_uiPlayerIndex;
  m_hCamera = inout_stream.ReadGameObjectHandle();

  plFpsPlayerActions& a = m_Actions;
  s >> a.m_sMoveForward >> a.m_sMoveBackward >> a.m_sStrafeLeft >> a.m_sStrafeRight >> a.m_sMove;
  s >> a.m_sJump >> a.m_sSprint >> a.m_sCrouch >> a.m_sFire >> a.m_sAim >> a.m_sReload >> a.m_sUse;
  s >> a.m_sNextWeapon >> a.m_sPreviousWeapon >> a.m_sWeaponSlotPrefix;

  s >> m_LookInput.m_sLookAction;
  s >> m_LookInput.m_sTurnLeftAction;
  s >> m_LookInput.m_sTurnRightAction;
  s >> m_LookInput.m_sLookUpAction;
  s >> m_LookInput.m_sLookDownAction;
  s >> m_LookInput.m_fSensitivity;
  s >> m_LookInput.m_bInvertY;

  s >> m_bToggleCrouch;
  s >> m_bToggleAim;
  s >> m_bInputEnabled;

  // version 2: Lock Mouse
  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    s >> m_bLockMouse;

  // version 3: Controls
  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 3)
    s >> m_sControls;
}

void plFpsPlayerComponent::SetMouseLocked(bool bLocked)
{
  m_bMouseLocked = bLocked;

  for (plInputDevice* pDevice = plInputDevice::GetFirstInstance(); pDevice != nullptr; pDevice = pDevice->GetNextInstance())
  {
    if (plInputDeviceMouseKeyboard* pMouse = plDynamicCast<plInputDeviceMouseKeyboard*>(pDevice))
    {
      pMouse->SetShowMouseCursor(!bLocked);
      pMouse->SetClipMouseCursor(bLocked ? plMouseCursorClipMode::ClipToPosition : plMouseCursorClipMode::NoClip);
    }
  }
}

void plFpsPlayerComponent::SetCameraObjectReference(const char* szReference)
{
  auto resolver = GetWorld()->GetGameObjectReferenceResolver();

  if (!resolver.IsValid())
    return;

  m_hCamera = resolver(szReference, GetHandle(), "CameraObject");
}

void plFpsPlayerComponent::OnActivated()
{
  SUPER::OnActivated();
  GetWorld()->GetOrCreateModule<plFpsWorldModule>()->RegisterPlayer(this);
}

void plFpsPlayerComponent::OnDeactivated()
{
  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    pModule->UnregisterPlayer(this);

  if (m_bMouseLocked)
    SetMouseLocked(false);

  SUPER::OnDeactivated();
}

void plFpsPlayerComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  // a Controls asset replaces the action names set here
  plFpsProfiles::LoadAndApply<plFpsControlsResource, plFpsControls>(m_sControls, this, [](const plFpsControls& controls, plReflectedClass* pTarget)
    { static_cast<plFpsPlayerComponent*>(pTarget)->m_Actions = controls.m_Actions; });

  m_bDead = false;

  if (plFpsWeaponComponent* pWeapon = GetWeapon())
  {
    pWeapon->SetShooter(GetOwner()->GetHandle());
  }
}

plFpsCharacterComponent* plFpsPlayerComponent::GetCharacter() const
{
  plFpsCharacterComponent* p = nullptr;
  const_cast<plGameObject*>(GetOwner())->TryGetComponentOfBaseType(p);
  return p;
}

plFpsWeaponComponent* plFpsPlayerComponent::GetWeapon() const
{
  // asked several times a frame: the weapon found last time, while it still exists
  plFpsWeaponComponent* pWeapon = nullptr;
  if (!m_hCachedWeapon.IsInvalidated() && const_cast<plWorld*>(GetWorld())->TryGetComponent(m_hCachedWeapon, pWeapon) && pWeapon->IsActive())
    return pWeapon;

  pWeapon = plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(const_cast<plGameObject*>(GetOwner()));
  m_hCachedWeapon = pWeapon ? pWeapon->GetHandle() : plComponentHandle();
  return pWeapon;
}

plFpsHealthComponent* plFpsPlayerComponent::GetHealth() const
{
  plFpsHealthComponent* p = nullptr;
  const_cast<plGameObject*>(GetOwner())->TryGetComponentOfBaseType(p);
  return p;
}

plFpsInventoryComponent* plFpsPlayerComponent::GetInventory() const
{
  plFpsInventoryComponent* p = nullptr;
  const_cast<plGameObject*>(GetOwner())->TryGetComponentOfBaseType(p);
  return p;
}

plFpsInteractableComponent* plFpsPlayerComponent::GetFocusedInteractable() const
{
  plFpsInteractableComponent* p = nullptr;
  if (!const_cast<plWorld*>(GetWorld())->TryGetComponent(m_hFocused, p))
    return nullptr;
  return p;
}

void plFpsPlayerComponent::OnMsgDied(plMsgFpsDied& msg)
{
  PL_IGNORE_UNUSED(msg);
  m_bDead = true;
  ++m_iDeaths;

  if (plFpsWeaponComponent* pWeapon = GetWeapon())
  {
    pWeapon->SetTriggerDown(false);
    pWeapon->SetAiming(false);
  }

  if (plFpsCharacterComponent* pCharacter = GetCharacter())
  {
    pCharacter->SetMoveInput(0, 0);
    pCharacter->SetSprint(false);
    pCharacter->SetCrouch(false);
  }
}

void plFpsPlayerComponent::OnMsgRevived(plMsgFpsRevived& msg)
{
  PL_IGNORE_UNUSED(msg);
  m_bDead = false;
}

float plFpsPlayerComponent::Read(const plInputComponent* pInput, const plString& sAction) const
{
  if (pInput == nullptr || sAction.IsEmpty() || cvar_FpsDebugIgnoreDevices)
    return 0.0f;

  return pInput->GetCurrentInputState(sAction);
}

void plFpsPlayerComponent::Update()
{
  const float fDelta = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds();

  const plInputComponent* pInput = nullptr;
  GetOwner()->TryGetComponentOfBaseType(pInput);

  plFpsCharacterComponent* pCharacter = GetCharacter();
  plFpsWeaponComponent* pWeapon = GetWeapon();
  plFpsInventoryComponent* pInventory = GetInventory();

  // debug: reload once on request, even with a full magazine
  if (cvar_FpsDebugReload && pWeapon != nullptr)
  {
    cvar_FpsDebugReload = false;
    pWeapon->ForceReload();
  }

  if (cvar_FpsDebugStats)
    PublishDebugStats();

  // a menu over the game (a result screen, the pause menu) takes the input and the mouse
  const plFpsWorldModule* pFpsModule = GetWorld()->GetModule<plFpsWorldModule>();
  const bool bMenu = pFpsModule != nullptr && pFpsModule->IsInputBlocked();

  // only on changes, so a host that gives the mouse back (the editor's Shift+F1) is not fought every frame
  const bool bWantLocked = m_bLockMouse && m_bInputEnabled && !bMenu && !cvar_FpsDebugFreeMouse;
  if (bWantLocked != m_bMouseLocked)
    SetMouseLocked(bWantLocked);

  if (m_bDead || !m_bInputEnabled || bMenu || pInput == nullptr)
  {
    if (pCharacter)
      pCharacter->SetMoveInput(0, 0);
    if (pWeapon)
      pWeapon->SetTriggerDown(false);

    m_sPrompt.Clear();
    m_hFocused.Invalidate();
    return;
  }

  const plFpsPlayerActions& a = m_Actions;

  // movement
  const bool bDevices = !cvar_FpsDebugIgnoreDevices;
  const plVec3 vMove = (a.m_sMove.IsEmpty() || !bDevices) ? plVec3::MakeZero() : pInput->GetActionVector(a.m_sMove);
  const ScriptedInput scripted = ReadScriptedInput();

  const float fForward = plMath::Clamp(Read(pInput, a.m_sMoveForward) - Read(pInput, a.m_sMoveBackward) + vMove.y + scripted.m_fForward, -1.0f, 1.0f);
  const float fRight = plMath::Clamp(Read(pInput, a.m_sStrafeRight) - Read(pInput, a.m_sStrafeLeft) + vMove.x + scripted.m_fRight, -1.0f, 1.0f);

  const bool bJump = scripted.m_bJump || Read(pInput, a.m_sJump) > 0.5f;
  const bool bSprint = scripted.m_bSprint || Read(pInput, a.m_sSprint) > 0.5f;
  const bool bCrouchHeld = scripted.m_bCrouch || Read(pInput, a.m_sCrouch) > 0.5f;
  const bool bAimHeld = scripted.m_bAim || Read(pInput, a.m_sAim) > 0.5f;
  const bool bFire = scripted.m_bFire || Read(pInput, a.m_sFire) > 0.5f;
  const bool bReload = scripted.m_bReload || Read(pInput, a.m_sReload) > 0.5f;
  const bool bUse = scripted.m_bUse || Read(pInput, a.m_sUse) > 0.5f;
  const bool bNext = Read(pInput, a.m_sNextWeapon) > 0.5f;
  const bool bPrevious = Read(pInput, a.m_sPreviousWeapon) > 0.5f;

  // the player's own choice (the settings screen stores it with the input bindings) wins over the prefab's
  bool bToggleCrouch = m_bToggleCrouch;
  bool bToggleAim = m_bToggleAim;
  if (plGameApplication* pApp = plGameApplication::GetGameApplicationInstance())
  {
    const plInputBindings& bindings = pApp->GetInputBindings();
    bToggleCrouch = bindings.GetValue("Fps.ToggleCrouch", bToggleCrouch ? 1.0f : 0.0f) > 0.5f;
    bToggleAim = bindings.GetValue("Fps.ToggleAim", bToggleAim ? 1.0f : 0.0f) > 0.5f;
  }

  if (bToggleCrouch && bCrouchHeld && !m_bPrevCrouch)
    m_bCrouchToggled = !m_bCrouchToggled;
  if (bToggleAim && bAimHeld && !m_bPrevAim)
    m_bAimToggled = !m_bAimToggled;

  const bool bCrouch = bToggleCrouch ? m_bCrouchToggled : bCrouchHeld;
  const bool bAim = bToggleAim ? m_bAimToggled : bAimHeld;

  if (pCharacter != nullptr)
  {
    const float fAimScale = (pWeapon != nullptr && pWeapon->IsAiming()) ? (pWeapon->AcquireData() ? pWeapon->AcquireData()->m_fAimMoveScale : 1.0f) : 1.0f;
    pCharacter->SetMoveInput(fForward * fAimScale, fRight * fAimScale);
    pCharacter->SetSprint(bSprint && !bAim);
    pCharacter->SetCrouch(bCrouch);

    if (bJump && !m_bPrevJump)
      pCharacter->RequestJump();

    // in water the character swims where the camera looks; Jump and Crouch held rise and sink
    plVec3 vLookDir = plVec3::MakeZero();
    const plGameObject* pEye = nullptr;
    if (GetWorld()->TryGetObject(m_hCamera, pEye))
      vLookDir = pEye->GetGlobalDirForwards();
    pCharacter->SetSwimInput(vLookDir, bJump, bCrouchHeld);

    // turn the body; the camera pitches by itself. The look input's +x turns left, a +Z rotation turns right.
    const plCameraPlayerSettings settings = plCameraPlayerSettings::Get();
    const plVec2 vLook = bDevices ? m_LookInput.Read(pInput, settings.m_fLookSensitivity) : plVec2::MakeZero();
    if (vLook.x != 0.0f)
      pCharacter->AddYaw(plAngle::MakeFromRadian(-vLook.x));

    if (scripted.m_fTurnDegreesPerSecond != 0.0f)
      pCharacter->AddYaw(plAngle::MakeFromDegree(scripted.m_fTurnDegreesPerSecond * fDelta));

    if (scripted.m_bAutoAim)
    {
      // face the nearest living character that is not this player
      const plVec3 vOwn = GetOwner()->GetGlobalPosition();
      const plGameObject* pNearest = nullptr;
      float fNearest = plMath::MaxValue<float>();

      for (const plComponentHandle& hHealth : GetWorld()->GetOrCreateModule<plFpsWorldModule>()->GetHealthComponents())
      {
        const plFpsHealthComponent* pOther = nullptr;
        if (!GetWorld()->TryGetComponent(hHealth, pOther) || pOther->IsDead() || pOther->GetOwner() == GetOwner())
          continue;

        const float fDistance = (pOther->GetOwner()->GetGlobalPosition() - vOwn).GetLengthSquared();
        if (fDistance < fNearest)
        {
          fNearest = fDistance;
          pNearest = pOther->GetOwner();
        }
      }

      if (pNearest != nullptr)
      {
        plVec3 vTo = pNearest->GetGlobalPosition() - vOwn;
        plVec3 vForward = GetOwner()->GetGlobalDirForwards();
        vTo.z = 0.0f;
        vForward.z = 0.0f;

        if (!vTo.IsZero(0.01f) && !vForward.IsZero(0.01f))
        {
          const plAngle angle = plMath::ATan2(vForward.x * vTo.y - vForward.y * vTo.x, vForward.Dot(vTo));
          const plAngle maxTurn = plAngle::MakeFromDegree(360.0f * fDelta);
          pCharacter->AddYaw(plMath::Clamp(angle, -maxTurn, maxTurn));
        }
      }
    }
  }

  if (pWeapon != nullptr)
  {
    const plFpsMovementState::Enum state = pCharacter ? pCharacter->GetMovementState() : plFpsMovementState::Idle;
    const bool bLowered = state == plFpsMovementState::Sprint || state == plFpsMovementState::Slide || state == plFpsMovementState::Ladder || state == plFpsMovementState::Mantle || plFpsMovementState::IsInWater(state);

    pWeapon->SetLowered(bLowered);
    pWeapon->SetAiming(bAim);
    pWeapon->SetTriggerDown(bFire);

    if (bReload && !m_bPrevReload)
      pWeapon->Reload();
  }

  if (pInventory != nullptr)
  {
    if (bNext && !m_bPrevNext)
      pInventory->NextWeapon();
    if (bPrevious && !m_bPrevPrevious)
      pInventory->PreviousWeapon();

    plUInt16 uiSlots = 0;
    if (!a.m_sWeaponSlotPrefix.IsEmpty())
    {
      // the nine slot action names, built when the prefix changes rather than every frame
      if (m_sSlotActionPrefix != a.m_sWeaponSlotPrefix)
      {
        m_sSlotActionPrefix = a.m_sWeaponSlotPrefix;
        plStringBuilder sAction;
        for (plUInt8 i = 1; i <= 9; ++i)
        {
          sAction.SetFormat("{}{}", a.m_sWeaponSlotPrefix, i);
          m_SlotActions[i - 1] = sAction;
        }
      }

      for (plUInt8 i = 1; i <= 9; ++i)
      {
        const plString& sAction = m_SlotActions[i - 1];
        if ((bDevices && pInput->GetCurrentInputState(sAction) > 0.5f) || scripted.m_uiSlot == i)
        {
          uiSlots |= (1u << i);
          if ((m_uiPrevSlots & (1u << i)) == 0)
            pInventory->SelectSlot(i);
        }
      }
    }
    m_uiPrevSlots = uiSlots;
  }

  UpdateInteraction(pInput, bUse && !m_bPrevUse, bUse, fDelta);

  m_bPrevJump = bJump;
  m_bPrevCrouch = bCrouchHeld;
  m_bPrevAim = bAimHeld;
  m_bPrevReload = bReload;
  m_bPrevUse = bUse;
  m_bPrevNext = bNext;
  m_bPrevPrevious = bPrevious;
}

void plFpsPlayerComponent::UpdateInteraction(const plInputComponent* pInput, bool bUsePressed, bool bUseHeld, float fDelta)
{
  PL_IGNORE_UNUSED(pInput);

  plWorld* pWorld = GetWorld();

  const plGameObject* pEye = nullptr;
  if (!pWorld->TryGetObject(m_hCamera, pEye))
    pEye = GetOwner();

  const plVec3 vEye = pEye->GetGlobalPosition();
  const plVec3 vDir = pEye->GetGlobalDirForwards().GetNormalized();

  plFpsInteractableComponent* pBest = nullptr;

  // 1. what the player looks at
  if (const plPhysicsWorldModuleInterface* pPhysics = pWorld->GetModule<plPhysicsWorldModuleInterface>())
  {
    plPhysicsQueryParameters params(0, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic | plPhysicsShapeType::Query | plPhysicsShapeType::Trigger);
    params.m_bIgnoreInitialOverlap = true;

    plPhysicsCastResultArray hits;
    pPhysics->RaycastAll(hits, vEye, vDir, 5.0f, params);

    float fBest = plMath::MaxValue<float>();
    for (const plPhysicsCastResult& hit : hits.m_Results)
    {
      plGameObject* pObject = nullptr;
      if (hit.m_fDistance >= fBest || !pWorld->TryGetObject(hit.m_hShapeObject, pObject))
        continue;

      // skip our own shapes
      bool bOwn = false;
      for (const plGameObject* p = pObject; p != nullptr; p = p->GetParent())
        bOwn |= (p == GetOwner());
      if (bOwn)
        continue;

      plFpsInteractableComponent* pInteractable = plFpsUtils::FindComponentInParents<plFpsInteractableComponent>(pObject);
      fBest = hit.m_fDistance;
      pBest = (pInteractable != nullptr && pInteractable->IsActiveAndSimulating() && hit.m_fDistance <= pInteractable->m_fUseDistance) ? pInteractable : nullptr;
    }
  }

  // 2. without a shape: the interactable closest to the view direction within its distance, if nothing is in between
  if (pBest == nullptr)
  {
    const plPhysicsWorldModuleInterface* pPhysics = pWorld->GetModule<plPhysicsWorldModuleInterface>();

    auto IsVisible = [&](const plFpsInteractableComponent* pInteractable, const plVec3& vToDir, float fDist) -> bool
    {
      if (pPhysics == nullptr)
        return true;

      plPhysicsQueryParameters params(0, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
      params.m_bIgnoreInitialOverlap = true;

      plPhysicsCastResultArray hits;
      pPhysics->RaycastAll(hits, vEye, vToDir, fDist, params);

      for (const plPhysicsCastResult& hit : hits.m_Results)
      {
        const plGameObject* pObject = nullptr;
        if (!pWorld->TryGetObject(hit.m_hShapeObject, pObject))
          continue;

        // our own shapes and the interactable's own shapes do not block it
        bool bIgnore = false;
        for (const plGameObject* p = pObject; p != nullptr; p = p->GetParent())
          bIgnore |= (p == GetOwner() || p == pInteractable->GetOwner());

        if (!bIgnore)
          return false;
      }

      return true;
    };

    float fBestAngle = 0.95f;
    for (const plComponentHandle& h : pWorld->GetOrCreateModule<plFpsWorldModule>()->GetInteractables())
    {
      plFpsInteractableComponent* pInteractable = nullptr;
      if (!pWorld->TryGetComponent(h, pInteractable) || !pInteractable->IsActiveAndSimulating())
        continue;

      plVec3 vTo = pInteractable->GetOwner()->GetGlobalPosition() - vEye;
      const float fDist = vTo.GetLengthAndNormalize();
      const float fDot = vTo.Dot(vDir);

      if (fDist <= pInteractable->m_fUseDistance && fDot > fBestAngle && IsVisible(pInteractable, vTo, fDist))
      {
        fBestAngle = fDot;
        pBest = pInteractable;
      }
    }
  }

  if (pBest == nullptr || !pBest->IsUsable())
  {
    m_hFocused.Invalidate();
    m_sPrompt.Clear();
    m_fUseProgress = 0.0f;
    return;
  }

  if (pBest->GetHandle() != m_hFocused)
    m_fUseProgress = 0.0f;

  m_hFocused = pBest->GetHandle();

  const bool bHasItem = pBest->HasRequiredItem(GetOwner());
  m_sPrompt = bHasItem ? pBest->m_sPrompt : pBest->m_sMissingItemPrompt;

  if (!bHasItem)
    return;

  if (pBest->m_HoldTime.IsPositive())
  {
    if (bUseHeld)
    {
      m_fUseProgress += fDelta / pBest->m_HoldTime.AsFloatInSeconds();
      if (m_fUseProgress >= 1.0f)
      {
        pBest->Use(GetOwner()->GetHandle());
        m_fUseProgress = 0.0f;
      }
    }
    else
    {
      m_fUseProgress = 0.0f;
    }
  }
  else if (bUsePressed)
  {
    pBest->Use(GetOwner()->GetHandle());
  }
}
