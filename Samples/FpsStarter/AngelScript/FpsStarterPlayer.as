// The starter player controller in AngelScript: reads the input map's actions and drives the FPS building blocks.
//
// Create FPS Player copied it into your project. It is yours: rename it, change what the keys do, or replace it. Put it
// on the player's root object next to an Input component, an Fps Actor component and the blocks it drives (character,
// inventory, equipment, interactor, aim assist, lean ability). A block that is missing is skipped.
//
// It does the same as the C++, C# and Visual Script starters, so you can switch languages and keep the behaviour.

class FpsStarterPlayer : plAngelScriptClass
{
  // Radians of turn per unit of the turn actions, before the player's own look sensitivity.
  float LookSensitivity = 1.0f;

  // Crouch and aim latch on a press. The player's settings (Fps.ToggleCrouch, Fps.ToggleAim) win.
  bool ToggleCrouch = false;
  bool ToggleAim = false;

  // Firing or aiming stops a sprint.
  bool SprintCancelOnFire = true;
  bool SprintCancelOnAim = true;

  // The child object that holds the weapon component, when it is not on the player's own object.
  plString WeaponObject = "Weapon";

  // the weapon slot actions of the starter input map (FpsStarterInput)
  private array<plString> m_WeaponSlots = {"Weapon1", "Weapon2", "Weapon3", "Weapon4", "Weapon5"};

  // one bit per action that does something when it goes down
  private uint m_Held = 0;
  private uint m_HeldBefore = 0;
  private bool m_CrouchLatched = false;
  private bool m_AimLatched = false;

  void OnSimulationStarted()
  {
    // Update only runs once an interval is set; zero is every frame
    SetUpdateInterval(plTime::MakeZero());
  }

  void Update()
  {
    plFpsActorComponent@ actor;
    if (!GetOwner().TryGetComponentOfBaseType(@actor))
      return;

    plFpsCharacterComponent@ character;
    plFpsInventoryComponent@ inventory;
    plFpsEquipmentComponent@ equipment;
    plFpsInteractorComponent@ interactor;
    plFpsAimAssistComponent@ aimAssist;
    plFpsLeanAbilityComponent@ lean;
    plInputComponent@ input;
    GetOwner().TryGetComponentOfBaseType(@character);
    GetOwner().TryGetComponentOfBaseType(@inventory);
    GetOwner().TryGetComponentOfBaseType(@equipment);
    GetOwner().TryGetComponentOfBaseType(@interactor);
    GetOwner().TryGetComponentOfBaseType(@aimAssist);
    GetOwner().TryGetComponentOfBaseType(@lean);
    GetOwner().TryGetComponentOfBaseType(@input);
    plFpsWeaponComponent@ weapon = FindWeapon();

    // dead, a menu open, input turned off, or the scripted test input (Fps.Debug.Input) driving the blocks
    if (!actor.IsInputAllowed())
    {
      if (character !is null)
      {
        character.SetMoveInput(0, 0);
        character.SetSprint(false);
      }
      if (weapon !is null)
      {
        weapon.SetTriggerDown(false);
        weapon.SetAltTriggerDown(false);
      }
      m_Held = 0;
      m_HeldBefore = 0;
      return;
    }

    m_HeldBefore = m_Held;
    m_Held = 0;

    const bool fire = Read(input, "Fire") > 0.5f;
    const bool altFire = Read(input, "AltFire") > 0.5f;
    const bool crouchHeld = Read(input, "Crouch") > 0.5f;
    const bool aimHeld = Read(input, "Aim") > 0.5f;

    // the player's own choice from the settings screen wins over the script's
    const bool toggleCrouch = actor.GetInputSetting("Fps.ToggleCrouch", ToggleCrouch ? 1.0f : 0.0f) > 0.5f;
    const bool toggleAim = actor.GetInputSetting("Fps.ToggleAim", ToggleAim ? 1.0f : 0.0f) > 0.5f;

    if (Pressed(crouchHeld, 0) && toggleCrouch)
      m_CrouchLatched = !m_CrouchLatched;
    if (Pressed(aimHeld, 1) && toggleAim)
      m_AimLatched = !m_AimLatched;

    const bool crouch = toggleCrouch ? m_CrouchLatched : crouchHeld;
    const bool aim = toggleAim ? m_AimLatched : aimHeld;

    // movement
    if (character !is null)
    {
      const float moveScale = weapon !is null ? weapon.GetAimMoveScale() : 1.0f;
      const float forward = plMath::Clamp(Read(input, "MoveForward") - Read(input, "MoveBackward"), -1.0f, 1.0f);
      const float right = plMath::Clamp(Read(input, "StrafeRight") - Read(input, "StrafeLeft"), -1.0f, 1.0f);
      character.SetMoveInput(forward * moveScale, right * moveScale);

      const bool cancelSprint = (SprintCancelOnFire && (fire || altFire)) || (SprintCancelOnAim && aim);
      character.SetSprint(Read(input, "Sprint") > 0.5f && !cancelSprint);
      character.SetCrouch(crouch);

      const bool jumpHeld = Read(input, "Jump") > 0.5f;
      if (Pressed(jumpHeld, 2))
        character.RequestJump();

      // in water the character swims where the player looks; Jump and Crouch held rise and sink
      character.SetSwimInput(actor.GetViewDirection(), jumpHeld, crouchHeld);

      // turning: the body yaws, the camera pitches by itself
      const float stickX = Read(input, "PadTurnRight") - Read(input, "PadTurnLeft");
      const float stickY = Read(input, "PadLookUp") - Read(input, "PadLookDown");

      float lookScale = LookSensitivity * actor.GetInputSetting("Camera.LookSensitivity", 1.0f);
      if (weapon !is null)
        lookScale *= weapon.GetAimLookScale();

      float yawPull = 0.0f;
      if (aimAssist !is null && aimAssist.Compute(plMath::Min(1.0f, plMath::Sqrt(stickX * stickX + stickY * stickY))))
      {
        lookScale *= aimAssist.GetSensitivityScale();
        yawPull = aimAssist.GetYawPull();
      }

      // positive yaw turns right; the aim assist pull is already signed
      const float yaw = (Read(input, "TurnRight") - Read(input, "TurnLeft") + stickX) * lookScale + yawPull;
      if (yaw != 0.0f)
        character.AddYawDegrees(yaw * 57.29578f);
    }

    if (lean !is null)
      lean.SetLeanInput(plMath::Clamp(Read(input, "LeanRight") - Read(input, "LeanLeft"), -1.0f, 1.0f));

    // the weapon
    if (weapon !is null)
    {
      // lowered while sprinting, on a ladder, mantling or in water (plFpsMovementState 2, 7, 8, 9, 10)
      const int state = character !is null ? character.GetMovementStateInt() : 0;
      weapon.SetLowered(state == 2 || state == 7 || state == 8 || state == 9 || state == 10);
      weapon.SetAiming(aim);
      weapon.SetTriggerDown(fire);
      weapon.SetAltTriggerDown(altFire);

      if (Pressed(Read(input, "Reload") > 0.5f, 3))
        weapon.Reload();
      if (Pressed(Read(input, "FireMode") > 0.5f, 4))
        weapon.CycleFireMode();
    }

    // quick melee and throwables: a throw cooks while the key is held and flies when it is let go
    if (equipment !is null)
    {
      if (Pressed(Read(input, "QuickMelee") > 0.5f, 5))
        equipment.QuickMelee();

      const bool throwHeld = Read(input, "Throw") > 0.5f;
      if (Pressed(throwHeld, 6))
        equipment.StartThrow();
      else if (!throwHeld && equipment.IsCookingThrow())
        equipment.ReleaseThrow();
    }

    // weapon choice
    if (inventory !is null)
    {
      if (Pressed(Read(input, "NextWeapon") > 0.5f, 7))
        inventory.NextWeapon();
      if (Pressed(Read(input, "PreviousWeapon") > 0.5f, 8))
        inventory.PreviousWeapon();
      if (Pressed(Read(input, "LastWeapon") > 0.5f, 9))
        inventory.LastWeapon();
      if (Pressed(Read(input, "DropWeapon") > 0.5f, 10))
        inventory.DropCurrentWeapon();

      for (uint i = 0; i < m_WeaponSlots.GetCount(); ++i)
      {
        if (Pressed(Read(input, m_WeaponSlots[i]) > 0.5f, 11 + i))
          inventory.SelectSlot(i + 1);
      }
    }

    // Use: the interactor uses what is in focus when the key goes down, and fills a hold-to-use interactable while it
    // stays down
    if (interactor !is null)
      interactor.SetUseHeld(Read(input, "Use") > 0.5f);
  }

  // The value of an input action, 0 without an input component.
  private float Read(plInputComponent@ input, const plString& in action)
  {
    return input !is null ? input.GetCurrentInputState(action, false) : 0.0f;
  }

  // Whether an action went down this frame. bit is the action's bit in m_Held.
  private bool Pressed(bool down, uint bit)
  {
    const uint mask = uint(1) << bit;
    if (down)
      m_Held |= mask;

    return down && (m_HeldBefore & mask) == 0;
  }

  // The weapon on the player's object, or on the child object WeaponObject (with the viewmodel).
  private plFpsWeaponComponent@ FindWeapon()
  {
    plFpsWeaponComponent@ weapon;
    if (GetOwner().TryGetComponentOfBaseType(@weapon))
      return weapon;

    plGameObject@ child = GetOwner().FindChildByName(plTempHashedString(WeaponObject), true);
    if (child !is null)
      child.TryGetComponentOfBaseType(@weapon);

    return weapon;
  }
}
