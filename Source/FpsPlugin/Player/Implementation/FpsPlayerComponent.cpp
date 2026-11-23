#include <FpsPlugin/FpsPCH.h>

#include <Core/Input/InputManager.h>

#include <CamerasPlugin/Core/CameraDirectorComponent.h>
#include <CamerasPlugin/Core/CameraWorldModule.h>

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
#include <FpsPlugin/Weapons/FpsProjectileComponent.h>
#include <FpsPlugin/Player/FpsViewmodelComponent.h>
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
    PL_MEMBER_PROPERTY("LastWeapon", m_sLastWeapon)->AddAttributes(new plDefaultValueAttribute(plStringView("LastWeapon"))),
    PL_MEMBER_PROPERTY("QuickMelee", m_sQuickMelee)->AddAttributes(new plDefaultValueAttribute(plStringView("QuickMelee"))),
    PL_MEMBER_PROPERTY("FireMode", m_sFireMode)->AddAttributes(new plDefaultValueAttribute(plStringView("FireMode"))),
    PL_MEMBER_PROPERTY("AltFire", m_sAltFire)->AddAttributes(new plDefaultValueAttribute(plStringView("AltFire"))),
    PL_MEMBER_PROPERTY("DropWeapon", m_sDropWeapon)->AddAttributes(new plDefaultValueAttribute(plStringView("DropWeapon"))),
    PL_MEMBER_PROPERTY("Throw", m_sThrow)->AddAttributes(new plDefaultValueAttribute(plStringView("Throw"))),
    PL_MEMBER_PROPERTY("LeanLeft", m_sLeanLeft)->AddAttributes(new plDefaultValueAttribute(plStringView("LeanLeft"))),
    PL_MEMBER_PROPERTY("LeanRight", m_sLeanRight)->AddAttributes(new plDefaultValueAttribute(plStringView("LeanRight"))),
    PL_MEMBER_PROPERTY("Scoreboard", m_sScoreboard)->AddAttributes(new plDefaultValueAttribute(plStringView("Scoreboard"))),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsPlayerComponent, 6, plComponentMode::Dynamic)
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
    PL_MEMBER_PROPERTY("InteractionLayer", m_uiInteractionLayer)->AddAttributes(new plDynamicEnumAttribute("PhysicsCollisionLayer")),
    PL_MEMBER_PROPERTY("SprintCancelOnFire", m_bSprintCancelOnFire)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Combat")),
    PL_MEMBER_PROPERTY("SprintCancelOnAim", m_bSprintCancelOnAim)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Combat")),
    PL_MEMBER_PROPERTY("AllowFireWhileSliding", m_bAllowFireWhileSliding)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Combat")),
    PL_MEMBER_PROPERTY("QuickMeleeDamage", m_fQuickMeleeDamage)->AddAttributes(new plDefaultValueAttribute(45.0f), new plClampValueAttribute(0.0f, 1000.0f), new plGroupAttribute("Combat")),
    PL_MEMBER_PROPERTY("QuickMeleeRange", m_fQuickMeleeRange)->AddAttributes(new plDefaultValueAttribute(2.0f), new plClampValueAttribute(0.2f, 10.0f), new plGroupAttribute("Combat")),
    PL_MEMBER_PROPERTY("QuickMeleeCooldown", m_fQuickMeleeCooldown)->AddAttributes(new plDefaultValueAttribute(0.65f), new plClampValueAttribute(0.05f, 5.0f), new plGroupAttribute("Combat")),
    PL_MEMBER_PROPERTY("QuickMeleeDamageType", m_sQuickMeleeDamageType)->AddAttributes(new plDefaultValueAttribute(plStringView("Melee")), new plGroupAttribute("Combat")),
    PL_MEMBER_PROPERTY("ThrowProjectilePrefab", m_sThrowProjectilePrefab)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Equipment")),
    PL_MEMBER_PROPERTY("ThrowAmmoItem", m_sThrowAmmoItem)->AddAttributes(new plGroupAttribute("Equipment")),
    PL_MEMBER_PROPERTY("ThrowSpeed", m_fThrowSpeed)->AddAttributes(new plDefaultValueAttribute(18.0f), new plClampValueAttribute(1.0f, 100.0f), new plGroupAttribute("Equipment")),
    PL_MEMBER_PROPERTY("ThrowFuseSeconds", m_fThrowFuseSeconds)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 30.0f), new plGroupAttribute("Equipment")),
    PL_MEMBER_PROPERTY("ThrowDamage", m_fThrowDamage)->AddAttributes(new plDefaultValueAttribute(110.0f), new plClampValueAttribute(0.0f, 2000.0f), new plGroupAttribute("Equipment")),
    PL_MEMBER_PROPERTY("ThrowRadius", m_fThrowRadius)->AddAttributes(new plDefaultValueAttribute(5.5f), new plClampValueAttribute(0.0f, 50.0f), new plGroupAttribute("Equipment")),
    PL_MEMBER_PROPERTY("ThrowCooldown", m_fThrowCooldown)->AddAttributes(new plDefaultValueAttribute(0.75f), new plClampValueAttribute(0.05f, 10.0f), new plGroupAttribute("Equipment")),
    PL_MEMBER_PROPERTY("GamepadAimAssist", m_bGamepadAimAssist)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Aim Assist")),
    PL_MEMBER_PROPERTY("AimAssistSlowdown", m_fAimAssistSlowdown)->AddAttributes(new plDefaultValueAttribute(0.55f), new plClampValueAttribute(0.1f, 1.0f), new plGroupAttribute("Aim Assist")),
    PL_MEMBER_PROPERTY("AimAssistMagnetism", m_fAimAssistMagnetism)->AddAttributes(new plDefaultValueAttribute(35.0f), new plClampValueAttribute(0.0f, 180.0f), new plGroupAttribute("Aim Assist")),
    PL_MEMBER_PROPERTY("AimAssistRange", m_fAimAssistRange)->AddAttributes(new plDefaultValueAttribute(35.0f), new plClampValueAttribute(1.0f, 200.0f), new plGroupAttribute("Aim Assist")),
    PL_MEMBER_PROPERTY("AimAssistConeDegrees", m_fAimAssistConeDegrees)->AddAttributes(new plDefaultValueAttribute(8.0f), new plClampValueAttribute(0.5f, 45.0f), new plGroupAttribute("Aim Assist")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(TriggerQuickMelee),
    PL_SCRIPT_FUNCTION_PROPERTY(ThrowEquipment, In, "CookedSeconds"),
  }
  PL_END_FUNCTIONS;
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
  s << m_uiInteractionLayer;

  // version 5: extended actions, combat polish, quick melee & throwables
  s << a.m_sLastWeapon << a.m_sQuickMelee << a.m_sFireMode << a.m_sAltFire << a.m_sDropWeapon << a.m_sThrow << a.m_sLeanLeft << a.m_sLeanRight;
  s << m_bSprintCancelOnFire << m_bSprintCancelOnAim << m_bAllowFireWhileSliding;
  s << m_fQuickMeleeDamage << m_fQuickMeleeRange << m_fQuickMeleeCooldown << m_sQuickMeleeDamageType;
  s << m_sThrowProjectilePrefab << m_sThrowAmmoItem << m_fThrowSpeed << m_fThrowFuseSeconds << m_fThrowDamage << m_fThrowRadius << m_fThrowCooldown;

  // version 6: scoreboard action + gamepad aim assist
  s << a.m_sScoreboard;
  s << m_bGamepadAimAssist << m_fAimAssistSlowdown << m_fAimAssistMagnetism << m_fAimAssistRange << m_fAimAssistConeDegrees;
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

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 4)
    s >> m_uiInteractionLayer;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 5)
  {
    s >> a.m_sLastWeapon >> a.m_sQuickMelee >> a.m_sFireMode >> a.m_sAltFire >> a.m_sDropWeapon >> a.m_sThrow >> a.m_sLeanLeft >> a.m_sLeanRight;
    s >> m_bSprintCancelOnFire >> m_bSprintCancelOnAim >> m_bAllowFireWhileSliding;
    s >> m_fQuickMeleeDamage >> m_fQuickMeleeRange >> m_fQuickMeleeCooldown >> m_sQuickMeleeDamageType;
    s >> m_sThrowProjectilePrefab >> m_sThrowAmmoItem >> m_fThrowSpeed >> m_fThrowFuseSeconds >> m_fThrowDamage >> m_fThrowRadius >> m_fThrowCooldown;
  }

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 6)
  {
    s >> a.m_sScoreboard;
    s >> m_bGamepadAimAssist >> m_fAimAssistSlowdown >> m_fAimAssistMagnetism >> m_fAimAssistRange >> m_fAimAssistConeDegrees;
  }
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
  const bool bLastWeapon = Read(pInput, a.m_sLastWeapon) > 0.5f;
  const bool bQuickMelee = Read(pInput, a.m_sQuickMelee) > 0.5f;
  const bool bFireMode = Read(pInput, a.m_sFireMode) > 0.5f;
  const bool bAltFire = Read(pInput, a.m_sAltFire) > 0.5f;
  const bool bDropWeapon = Read(pInput, a.m_sDropWeapon) > 0.5f;
  const bool bThrow = Read(pInput, a.m_sThrow) > 0.5f;
  const float fLean = plMath::Clamp(Read(pInput, a.m_sLeanRight) - Read(pInput, a.m_sLeanLeft), -1.0f, 1.0f);

  m_fQuickMeleeTimer = plMath::Max(0.0f, m_fQuickMeleeTimer - fDelta);
  m_fThrowCooldownTimer = plMath::Max(0.0f, m_fThrowCooldownTimer - fDelta);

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
    const bool bCancelSprint = (m_bSprintCancelOnFire && (bFire || bAltFire)) || (m_bSprintCancelOnAim && bAim);
    pCharacter->SetSprint(bSprint && !bCancelSprint);
    pCharacter->SetCrouch(bCrouch);
    pCharacter->SetLeanInput(fLean);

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
    float fLookScale = 1.0f;
    if (const plCameraWorldModule* pCamMod = GetWorld()->GetModule<plCameraWorldModule>())
    {
      if (const plCameraDirectorComponent* pDirector = pCamMod->FindDirector(m_uiPlayerIndex))
        fLookScale = pDirector->GetLookScale();
    }
    if (fLookScale >= 0.999f && pWeapon != nullptr && pWeapon->GetAimAmount() > 0.001f)
    {
      if (const plFpsWeaponData* pWData = pWeapon->AcquireData())
        fLookScale = plMath::Lerp(1.0f, pWData->m_fAimLookScale, pWeapon->GetAimAmount());
    }
    plVec2 vLook = bDevices ? m_LookInput.Read(pInput, settings.m_fLookSensitivity * fLookScale) : plVec2::MakeZero();
    float fAimAssistPull = 0.0f;
    if (bDevices && m_bGamepadAimAssist)
    {
      float fStickX = 0.0f, fStickY = 0.0f;
      plKeyState::Enum st;
      float fPos = 0.0f, fNeg = 0.0f;
      if (plInputManager::TryGetInputSlotState(plInputSlot_Controller0_RightStick_PosX, st, fPos)) fStickX += fPos;
      if (plInputManager::TryGetInputSlotState(plInputSlot_Controller0_RightStick_NegX, st, fNeg)) fStickX -= fNeg;
      if (plInputManager::TryGetInputSlotState(plInputSlot_Controller0_RightStick_PosY, st, fPos)) fStickY += fPos;
      if (plInputManager::TryGetInputSlotState(plInputSlot_Controller0_RightStick_NegY, st, fNeg)) fStickY -= fNeg;
      const float fStickMag = plVec2(fStickX, fStickY).GetLength();
      if (fStickMag > 0.05f)
      {
        const plGameObject* pCam = nullptr;
        if (!GetWorld()->TryGetObject(m_hCamera, pCam))
          pCam = GetOwner();
        const plVec3 vViewPos = pCam->GetGlobalPosition();
        const plVec3 vViewFwd = pCam->GetGlobalDirForwards();
        plFpsWorldModule* pFpsMod = GetWorld()->GetModule<plFpsWorldModule>();
        float fBestSlowdown = 1.0f;
        float fBestPull = 0.0f;
        float fBestDistSq = plMath::MaxValue<float>();
        if (pFpsMod != nullptr)
        {
          for (const plComponentHandle& hHealth : pFpsMod->GetHealthComponents())
          {
            const plFpsHealthComponent* pOther = nullptr;
            if (!GetWorld()->TryGetComponent(hHealth, pOther) || pOther->IsDead() || pOther->GetOwner() == GetOwner())
              continue;
            if (!pFpsMod->CanDamage(pOther->GetOwner(), GetOwner()))
              continue;
            const plVec3 vTargetPos = pOther->GetOwner()->GetGlobalPosition() + plVec3(0.0f, 0.0f, 1.1f);
            const AimAssistResult res = ComputeAimAssist(vViewPos, vViewFwd, vTargetPos,
              m_fAimAssistRange, m_fAimAssistConeDegrees, m_fAimAssistSlowdown, m_fAimAssistMagnetism, fStickMag, fDelta);
            if (res.m_bTargetInCone)
            {
              const float fDistSq = (vTargetPos - vViewPos).GetLengthSquared();
              if (fDistSq < fBestDistSq)
              {
                fBestDistSq = fDistSq;
                fBestSlowdown = res.m_fSlowdownScale;
                fBestPull = res.m_fYawPullRadians;
              }
            }
          }
        }
        vLook.x *= fBestSlowdown;
        fAimAssistPull = fBestPull;
      }
    }
    if (vLook.x != 0.0f || fAimAssistPull != 0.0f)
      pCharacter->AddYaw(plAngle::MakeFromRadian(-vLook.x + fAimAssistPull));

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
    const bool bSlideLowers = !m_bAllowFireWhileSliding && state == plFpsMovementState::Slide;
    const bool bLowered = state == plFpsMovementState::Sprint || bSlideLowers || state == plFpsMovementState::Ladder || state == plFpsMovementState::Mantle || plFpsMovementState::IsInWater(state);

    pWeapon->SetLowered(bLowered);
    pWeapon->SetAiming(bAim);
    pWeapon->SetTriggerDown(bFire);
    pWeapon->SetAltTriggerDown(bAltFire);

    if (bReload && !m_bPrevReload)
      pWeapon->Reload();
    if (bFireMode && !m_bPrevFireMode)
      pWeapon->CycleFireMode();
  }

  if (bQuickMelee && !m_bPrevQuickMelee)
    TriggerQuickMelee();

  // Quick-throw with cook-on-hold.
  if (bThrow && !m_bPrevThrow && m_fThrowCooldownTimer <= 0.0f)
  {
    const bool bHasThrow = m_sThrowAmmoItem.IsEmpty() || (pInventory != nullptr && (pInventory->GetItemCount(m_sThrowAmmoItem) > 0 || pInventory->GetAmmo(m_sThrowAmmoItem) > 0));
    if (bHasThrow)
    {
      m_bCookingThrow = true;
      m_fThrowCookTime = 0.0f;
    }
  }
  if (m_bCookingThrow)
  {
    m_fThrowCookTime += fDelta;
    const bool bCookExpired = m_fThrowFuseSeconds > 0.0f && m_fThrowCookTime >= m_fThrowFuseSeconds;
    if (!bThrow || bCookExpired)
    {
      ThrowEquipment(m_fThrowCookTime);
      m_bCookingThrow = false;
      m_fThrowCookTime = 0.0f;
    }
  }

  if (pInventory != nullptr)
  {
    if (bNext && !m_bPrevNext)
      pInventory->NextWeapon();
    if (bPrevious && !m_bPrevPrevious)
      pInventory->PreviousWeapon();
    if (bLastWeapon && !m_bPrevLastWeapon)
      pInventory->LastWeapon();
    if (bDropWeapon && !m_bPrevDropWeapon)
      pInventory->DropCurrentWeapon();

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
  m_bPrevLastWeapon = bLastWeapon;
  m_bPrevQuickMelee = bQuickMelee;
  m_bPrevFireMode = bFireMode;
  m_bPrevDropWeapon = bDropWeapon;
  m_bPrevThrow = bThrow;
}

float plFpsPlayerComponent::GetThrowCookProgress() const
{
  if (!m_bCookingThrow || m_fThrowFuseSeconds <= 0.0f)
    return 0.0f;
  return plMath::Clamp(m_fThrowCookTime / m_fThrowFuseSeconds, 0.0f, 1.0f);
}

bool plFpsPlayerComponent::TriggerQuickMelee()
{
  if (m_fQuickMeleeTimer > 0.0f)
    return false;

  m_fQuickMeleeTimer = plMath::Max(0.05f, m_fQuickMeleeCooldown);

  plWorld* pWorld = GetWorld();
  const plGameObject* pEye = nullptr;
  if (!pWorld->TryGetObject(m_hCamera, pEye))
    pEye = GetOwner();

  // Trigger melee swing visual on any child viewmodel.
  plFpsViewmodelComponent* pViewmodel = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pViewmodel))
    pViewmodel->TriggerMeleeSwing();
  else
  {
    for (auto it = GetOwner()->GetChildren(); it.IsValid(); ++it)
    {
      if (it->TryGetComponentOfBaseType(pViewmodel))
      {
        pViewmodel->TriggerMeleeSwing();
        break;
      }
      for (auto it2 = it->GetChildren(); it2.IsValid(); ++it2)
      {
        if (it2->TryGetComponentOfBaseType(pViewmodel))
        {
          pViewmodel->TriggerMeleeSwing();
          break;
        }
      }
    }
  }

  plFpsWeaponData meleeData;
  meleeData.m_fDamage = m_fQuickMeleeDamage;
  meleeData.m_sDamageType = m_sQuickMeleeDamageType;

  plFpsMeleeFireMode meleeMode;
  meleeMode.m_fRange = m_fQuickMeleeRange;
  meleeMode.m_fRadius = 0.35f;

  plRandom rng;
  plFpsFireContext ctx;
  ctx.m_pWorld = pWorld;
  ctx.m_pData = &meleeData;
  ctx.m_pWeapon = GetWeapon();
  ctx.m_pShooter = GetOwner();
  ctx.m_vOrigin = pEye->GetGlobalPosition();
  ctx.m_vDirection = pEye->GetGlobalDirForwards().GetNormalized();
  ctx.m_vMuzzle = ctx.m_vOrigin;
  ctx.m_pRandom = &rng;
  meleeMode.Fire(ctx);
  return true;
}

bool plFpsPlayerComponent::ThrowEquipment(float fCookedSeconds)
{
  if (m_fThrowCooldownTimer > 0.0f)
    return false;

  if (!m_sThrowAmmoItem.IsEmpty())
  {
    plFpsInventoryComponent* pInventory = GetInventory();
    if (pInventory == nullptr)
      return false;

    if (pInventory->GetItemCount(m_sThrowAmmoItem) > 0)
      pInventory->TakeItem(m_sThrowAmmoItem, 1);
    else if (pInventory->GetAmmo(m_sThrowAmmoItem) > 0)
      pInventory->TakeAmmo(m_sThrowAmmoItem, 1);
    else
      return false;
  }

  m_fThrowCooldownTimer = plMath::Max(0.05f, m_fThrowCooldown);

  plWorld* pWorld = GetWorld();
  const plGameObject* pEye = nullptr;
  if (!pWorld->TryGetObject(m_hCamera, pEye))
    pEye = GetOwner();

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
  pProj->m_sDamageType = "Explosive";
  pProj->m_sSourceName = "Grenade";
  pProj->m_vStartPosition = vSpawn;
  pProj->m_hShooter = GetOwner()->GetHandle();

  return true;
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

  if (!bUseHeld)
    m_bUseReleaseRequired = false;

  float fMaxUseRay = 5.0f;
  for (const plComponentHandle& h : pWorld->GetOrCreateModule<plFpsWorldModule>()->GetInteractables())
  {
    const plFpsInteractableComponent* pInteractable = nullptr;
    if (pWorld->TryGetComponent(h, pInteractable) && pInteractable->IsActiveAndSimulating())
      fMaxUseRay = plMath::Max(fMaxUseRay, plMath::Min(pInteractable->m_fUseDistance, 50.0f));
  }

  // 1. what the player looks at
  if (const plPhysicsWorldModuleInterface* pPhysics = pWorld->GetModule<plPhysicsWorldModuleInterface>())
  {
    plPhysicsQueryParameters params(m_uiInteractionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic | plPhysicsShapeType::Query | plPhysicsShapeType::Trigger);
    params.m_bIgnoreInitialOverlap = true;

    plPhysicsCastResultArray hits;
    pPhysics->RaycastAll(hits, vEye, vDir, fMaxUseRay, params);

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

      plPhysicsQueryParameters params(m_uiInteractionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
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
    if (bUseHeld && !m_bUseReleaseRequired)
    {
      m_fUseProgress += fDelta / pBest->m_HoldTime.AsFloatInSeconds();
      if (m_fUseProgress >= 1.0f)
      {
        pBest->Use(GetOwner()->GetHandle());
        m_fUseProgress = 0.0f;
        m_bUseReleaseRequired = true;
      }
    }
    else if (!bUseHeld)
    {
      m_fUseProgress = 0.0f;
    }
  }
  else if (bUsePressed)
  {
    pBest->Use(GetOwner()->GetHandle());
  }
}


plFpsPlayerComponent::AimAssistResult plFpsPlayerComponent::ComputeAimAssist(const plVec3& vViewPos, const plVec3& vViewForward, const plVec3& vTargetPos,
  float fRange, float fConeDegrees, float fSlowdown, float fMagnetismDegPerSec, float fStickMagnitude, float fDelta)
{
  AimAssistResult out;
  if (fRange <= 0.0f || fConeDegrees <= 0.0f || fStickMagnitude <= 0.01f)
    return out;

  const plVec3 vTo = vTargetPos - vViewPos;
  const float fDist = vTo.GetLength();
  if (fDist < 0.25f || fDist > fRange)
    return out;

  plVec3 vFwd = vViewForward;
  if (vFwd.NormalizeIfNotZero().Failed())
    return out;

  const plVec3 vDir = vTo / fDist;
  const float fDot = plMath::Clamp(vFwd.Dot(vDir), -1.0f, 1.0f);
  const float fAngleDeg = plMath::ACos(fDot).GetDegree();
  if (fAngleDeg > fConeDegrees)
    return out;

  out.m_bTargetInCone = true;
  const float fCenterFactor = 1.0f - plMath::Clamp(fAngleDeg / fConeDegrees, 0.0f, 1.0f);
  out.m_fSlowdownScale = plMath::Lerp(1.0f, plMath::Clamp(fSlowdown, 0.1f, 1.0f), fCenterFactor);

  // Horizontal signed angle from view forward toward target (positive turns left / +Z yaw).
  plVec2 vFwd2(vFwd.x, vFwd.y);
  plVec2 vDir2(vDir.x, vDir.y);
  if (vFwd2.NormalizeIfNotZero().Succeeded() && vDir2.NormalizeIfNotZero().Succeeded())
  {
    const float fYawErr = plMath::ATan2(vFwd2.x * vDir2.y - vFwd2.y * vDir2.x, vFwd2.Dot(vDir2)).GetRadian();
    const float fMaxStep = plAngle::MakeFromDegree(fMagnetismDegPerSec * plMath::Clamp(fStickMagnitude, 0.0f, 1.0f) * fCenterFactor * plMath::Max(0.0f, fDelta)).GetRadian();
    out.m_fYawPullRadians = plMath::Clamp(fYawErr, -fMaxStep, fMaxStep);
  }

  return out;
}

bool plFpsPlayerComponent::IsScoreboardHeld() const
{
  if (!m_bInputEnabled)
    return false;

  const plInputComponent* pInput = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pInput) && !m_Actions.m_sScoreboard.IsEmpty())
  {
    if (pInput->GetCurrentInputState(m_Actions.m_sScoreboard, true) > 0.5f)
      return true;
  }

  plKeyState::Enum st = plKeyState::Up;
  float fVal = 0.0f;
  if (plInputManager::TryGetInputSlotState(plInputSlot_KeyTab, st, fVal) && (st == plKeyState::Down || st == plKeyState::Pressed))
    return true;

  return false;
}
