// FPS-STARTER-PCH (Create FPS Player puts your plugin's precompiled header here)

#include "FpsStarterPlayerComponent.h"

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Character/FpsMovementAbilities.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Items/FpsInteractorComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Player/FpsAimAssistComponent.h>
#include <FpsPlugin/Weapons/FpsEquipmentComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <GameEngine/Gameplay/InputComponent.h>

// The action names of the starter input map (FpsStarterInput). Rename them here when you rename them there.
namespace FpsStarterActions
{
  constexpr const char* MoveForward = "MoveForward";
  constexpr const char* MoveBackward = "MoveBackward";
  constexpr const char* StrafeLeft = "StrafeLeft";
  constexpr const char* StrafeRight = "StrafeRight";
  constexpr const char* TurnLeft = "TurnLeft";
  constexpr const char* TurnRight = "TurnRight";
  constexpr const char* PadTurnLeft = "PadTurnLeft";
  constexpr const char* PadTurnRight = "PadTurnRight";
  constexpr const char* PadLookUp = "PadLookUp";
  constexpr const char* PadLookDown = "PadLookDown";
  constexpr const char* Jump = "Jump";
  constexpr const char* Sprint = "Sprint";
  constexpr const char* Crouch = "Crouch";
  constexpr const char* Fire = "Fire";
  constexpr const char* AltFire = "AltFire";
  constexpr const char* Aim = "Aim";
  constexpr const char* Reload = "Reload";
  constexpr const char* FireMode = "FireMode";
  constexpr const char* Use = "Use";
  constexpr const char* NextWeapon = "NextWeapon";
  constexpr const char* PreviousWeapon = "PreviousWeapon";
  constexpr const char* LastWeapon = "LastWeapon";
  constexpr const char* DropWeapon = "DropWeapon";
  constexpr const char* QuickMelee = "QuickMelee";
  constexpr const char* Throw = "Throw";
  constexpr const char* LeanLeft = "LeanLeft";
  constexpr const char* LeanRight = "LeanRight";
  constexpr const char* WeaponSlots[] = {"Weapon1", "Weapon2", "Weapon3", "Weapon4", "Weapon5"};
} // namespace FpsStarterActions

namespace
{
  // one bit per action that does something when it goes down
  enum PressBit : plUInt32
  {
    BitJump = PL_BIT(0),
    BitCrouch = PL_BIT(1),
    BitAim = PL_BIT(2),
    BitReload = PL_BIT(3),
    BitFireMode = PL_BIT(4),
    BitNext = PL_BIT(5),
    BitPrevious = PL_BIT(6),
    BitLast = PL_BIT(7),
    BitDrop = PL_BIT(8),
    BitMelee = PL_BIT(9),
    BitThrow = PL_BIT(10),
    BitFirstSlot = 11, // the weapon slots take the bits from here on
  };

  constexpr float s_fRadiansToDegrees = 57.29578f;
} // namespace

// clang-format off
PL_BEGIN_COMPONENT_TYPE(FpsStarterPlayerComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("LookSensitivity", m_fLookSensitivity)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.01f, 20.0f)),
    PL_MEMBER_PROPERTY("ToggleCrouch", m_bToggleCrouch),
    PL_MEMBER_PROPERTY("ToggleAim", m_bToggleAim),
    PL_MEMBER_PROPERTY("SprintCancelOnFire", m_bSprintCancelOnFire)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("SprintCancelOnAim", m_bSprintCancelOnAim)->AddAttributes(new plDefaultValueAttribute(true)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS Starter"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE
// clang-format on

FpsStarterPlayerComponent::FpsStarterPlayerComponent() = default;
FpsStarterPlayerComponent::~FpsStarterPlayerComponent() = default;

void FpsStarterPlayerComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_fLookSensitivity;
  s << m_bToggleCrouch;
  s << m_bToggleAim;
  s << m_bSprintCancelOnFire;
  s << m_bSprintCancelOnAim;
}

void FpsStarterPlayerComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_fLookSensitivity;
  s >> m_bToggleCrouch;
  s >> m_bToggleAim;
  s >> m_bSprintCancelOnFire;
  s >> m_bSprintCancelOnAim;
}

float FpsStarterPlayerComponent::Read(const plInputComponent* pInput, const char* szAction) const
{
  return pInput != nullptr ? pInput->GetCurrentInputState(szAction) : 0.0f;
}

bool FpsStarterPlayerComponent::Pressed(bool bDown, plUInt32 uiBit)
{
  if (bDown)
    m_uiHeld |= uiBit;

  return bDown && (m_uiHeldPrevious & uiBit) == 0;
}

void FpsStarterPlayerComponent::ReleaseAll(plFpsActorComponent& ref_actor)
{
  if (plFpsCharacterComponent* pCharacter = ref_actor.GetCharacter())
  {
    pCharacter->SetMoveInput(0.0f, 0.0f);
    pCharacter->SetSprint(false);
  }

  if (plFpsWeaponComponent* pWeapon = ref_actor.GetWeapon())
  {
    pWeapon->SetTriggerDown(false);
    pWeapon->SetAltTriggerDown(false);
  }

  m_uiHeld = 0;
  m_uiHeldPrevious = 0;
}

void FpsStarterPlayerComponent::Update()
{
  plFpsActorComponent* pActor = nullptr;
  if (!GetOwner()->TryGetComponentOfBaseType(pActor))
    return;

  // dead, a menu open, input turned off, or the scripted test input (Fps.Debug.Input) driving the blocks
  if (!pActor->IsInputAllowed())
  {
    ReleaseAll(*pActor);
    return;
  }

  using namespace FpsStarterActions;

  const plInputComponent* pInput = nullptr;
  GetOwner()->TryGetComponentOfBaseType(pInput);

  plFpsCharacterComponent* pCharacter = pActor->GetCharacter();
  plFpsWeaponComponent* pWeapon = pActor->GetWeapon();
  plFpsInventoryComponent* pInventory = pActor->GetInventory();

  plFpsEquipmentComponent* pEquipment = nullptr;
  plFpsInteractorComponent* pInteractor = nullptr;
  plFpsAimAssistComponent* pAimAssist = nullptr;
  plFpsLeanAbilityComponent* pLean = nullptr;
  GetOwner()->TryGetComponentOfBaseType(pEquipment);
  GetOwner()->TryGetComponentOfBaseType(pInteractor);
  GetOwner()->TryGetComponentOfBaseType(pAimAssist);
  GetOwner()->TryGetComponentOfBaseType(pLean);

  m_uiHeldPrevious = m_uiHeld;
  m_uiHeld = 0;

  const bool bFire = Read(pInput, Fire) > 0.5f;
  const bool bAltFire = Read(pInput, AltFire) > 0.5f;
  const bool bCrouchHeld = Read(pInput, Crouch) > 0.5f;
  const bool bAimHeld = Read(pInput, Aim) > 0.5f;

  // the player's own choice from the settings screen wins over the component's
  const bool bToggleCrouch = pActor->GetInputSetting("Fps.ToggleCrouch", m_bToggleCrouch ? 1.0f : 0.0f) > 0.5f;
  const bool bToggleAim = pActor->GetInputSetting("Fps.ToggleAim", m_bToggleAim ? 1.0f : 0.0f) > 0.5f;

  if (Pressed(bCrouchHeld, BitCrouch) && bToggleCrouch)
    m_bCrouchLatched = !m_bCrouchLatched;
  if (Pressed(bAimHeld, BitAim) && bToggleAim)
    m_bAimLatched = !m_bAimLatched;

  const bool bCrouch = bToggleCrouch ? m_bCrouchLatched : bCrouchHeld;
  const bool bAim = bToggleAim ? m_bAimLatched : bAimHeld;

  // movement
  if (pCharacter != nullptr)
  {
    const float fMoveScale = pWeapon != nullptr ? pWeapon->GetAimMoveScale() : 1.0f;
    const float fForward = plMath::Clamp(Read(pInput, MoveForward) - Read(pInput, MoveBackward), -1.0f, 1.0f);
    const float fRight = plMath::Clamp(Read(pInput, StrafeRight) - Read(pInput, StrafeLeft), -1.0f, 1.0f);
    pCharacter->SetMoveInput(fForward * fMoveScale, fRight * fMoveScale);

    const bool bCancelSprint = (m_bSprintCancelOnFire && (bFire || bAltFire)) || (m_bSprintCancelOnAim && bAim);
    pCharacter->SetSprint(Read(pInput, Sprint) > 0.5f && !bCancelSprint);
    pCharacter->SetCrouch(bCrouch);

    const bool bJumpHeld = Read(pInput, Jump) > 0.5f;
    if (Pressed(bJumpHeld, BitJump))
      pCharacter->RequestJump();

    // in water the character swims where the player looks; Jump and Crouch held rise and sink
    pCharacter->SetSwimInput(pActor->GetViewDirection(), bJumpHeld, bCrouchHeld);

    // turning: the body yaws, the camera pitches by itself
    const float fStickX = Read(pInput, PadTurnRight) - Read(pInput, PadTurnLeft);
    const float fStickY = Read(pInput, PadLookUp) - Read(pInput, PadLookDown);

    float fLookScale = m_fLookSensitivity * pActor->GetInputSetting("Camera.LookSensitivity", 1.0f);
    if (pWeapon != nullptr)
      fLookScale *= pWeapon->GetAimLookScale();

    float fYawPull = 0.0f;
    if (pAimAssist != nullptr && pAimAssist->Compute(plMath::Min(1.0f, plVec2(fStickX, fStickY).GetLength())))
    {
      fLookScale *= pAimAssist->GetSensitivityScale();
      fYawPull = pAimAssist->GetYawPull();
    }

    // positive yaw turns right; the aim assist pull is already signed
    const float fYaw = (Read(pInput, TurnRight) - Read(pInput, TurnLeft) + fStickX) * fLookScale + fYawPull;
    if (fYaw != 0.0f)
      pCharacter->AddYawDegrees(fYaw * s_fRadiansToDegrees);
  }

  if (pLean != nullptr)
    pLean->SetLeanInput(plMath::Clamp(Read(pInput, LeanRight) - Read(pInput, LeanLeft), -1.0f, 1.0f));

  // the weapon
  if (pWeapon != nullptr)
  {
    const plInt32 iState = pCharacter != nullptr ? pCharacter->GetMovementStateInt() : plFpsMovementState::Idle;
    const bool bLowered = iState == plFpsMovementState::Sprint || iState == plFpsMovementState::Ladder || iState == plFpsMovementState::Mantle ||
                          iState == plFpsMovementState::Swim || iState == plFpsMovementState::Dive;

    pWeapon->SetLowered(bLowered);
    pWeapon->SetAiming(bAim);
    pWeapon->SetTriggerDown(bFire);
    pWeapon->SetAltTriggerDown(bAltFire);

    if (Pressed(Read(pInput, Reload) > 0.5f, BitReload))
      pWeapon->Reload();
    if (Pressed(Read(pInput, FireMode) > 0.5f, BitFireMode))
      pWeapon->CycleFireMode();
  }

  // quick melee and throwables: a throw cooks while the key is held and flies when it is let go
  if (pEquipment != nullptr)
  {
    if (Pressed(Read(pInput, QuickMelee) > 0.5f, BitMelee))
      pEquipment->QuickMelee();

    const bool bThrowHeld = Read(pInput, Throw) > 0.5f;
    if (Pressed(bThrowHeld, BitThrow))
      pEquipment->StartThrow();
    else if (!bThrowHeld && pEquipment->IsCookingThrow())
      pEquipment->ReleaseThrow();
  }

  // weapon choice
  if (pInventory != nullptr)
  {
    if (Pressed(Read(pInput, NextWeapon) > 0.5f, BitNext))
      pInventory->NextWeapon();
    if (Pressed(Read(pInput, PreviousWeapon) > 0.5f, BitPrevious))
      pInventory->PreviousWeapon();
    if (Pressed(Read(pInput, LastWeapon) > 0.5f, BitLast))
      pInventory->LastWeapon();
    if (Pressed(Read(pInput, DropWeapon) > 0.5f, BitDrop))
      pInventory->DropCurrentWeapon();

    for (plUInt32 i = 0; i < PL_ARRAY_SIZE(WeaponSlots); ++i)
    {
      if (Pressed(Read(pInput, WeaponSlots[i]) > 0.5f, PL_BIT(BitFirstSlot + i)))
        pInventory->SelectSlot(static_cast<plUInt8>(i + 1));
    }
  }

  // Use: the interactor uses what is in focus when the key goes down, and fills a hold-to-use interactable while it
  // stays down
  if (pInteractor != nullptr)
    pInteractor->SetUseHeld(Read(pInput, Use) > 0.5f);
}
