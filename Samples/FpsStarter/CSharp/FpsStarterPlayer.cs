using Plasma;

namespace Game.Scripts;

/// <summary>
/// The starter player controller in C#: reads the input map's actions and drives the FPS building blocks.
///
/// Create FPS Player copied it into your project. It is yours: rename it, change what the keys do, or replace it.
/// Put it on the player's root object next to an Input component, an Fps Actor component and the blocks it drives
/// (character, inventory, equipment, interactor, aim assist, lean ability). A block that is missing is skipped.
///
/// It does the same as the C++, AngelScript and Visual Script starters, so you can switch languages and keep the
/// behaviour.
/// </summary>
[PlasmaScript(Id = "{5f0c7a1e-3b2d-4c86-9e41-0d7a2b6c8f13}")]
public sealed partial class FpsStarterPlayer : ComponentScript
{
    /// <summary>Radians of turn per unit of the turn actions, before the player's own look sensitivity.</summary>
    [Expose]
    public float LookSensitivity { get; set; } = 1.0f;

    /// <summary>Crouch latches on a press. The player's setting (Fps.ToggleCrouch) wins.</summary>
    [Expose]
    public bool ToggleCrouch { get; set; } = false;

    /// <summary>Aim latches on a press. The player's setting (Fps.ToggleAim) wins.</summary>
    [Expose]
    public bool ToggleAim { get; set; } = false;

    /// <summary>Firing stops a sprint.</summary>
    [Expose]
    public bool SprintCancelOnFire { get; set; } = true;

    /// <summary>Aiming stops a sprint.</summary>
    [Expose]
    public bool SprintCancelOnAim { get; set; } = true;

    /// <summary>The child object that holds the weapon component, when it is not on the player's own object.</summary>
    [Expose]
    public string WeaponObject { get; set; } = "Weapon";

    // the weapon slot actions of the starter input map (FpsStarterInput)
    private static readonly string[] s_WeaponSlots = { "Weapon1", "Weapon2", "Weapon3", "Weapon4", "Weapon5" };

    // movement states the weapon is lowered in (plFpsMovementState): Sprint, Ladder, Mantle, Swim, Dive
    private const int StateSprint = 2;
    private const int StateLadder = 7;
    private const int StateMantle = 8;
    private const int StateSwim = 9;
    private const int StateDive = 10;

    private const float RadiansToDegrees = 57.29578f;

    // components are handles: a missing one stays default and is never alive
    private InputComponent m_Input;
    private FpsActorComponent m_Actor;
    private FpsCharacterComponent m_Character;
    private FpsWeaponComponent m_Weapon;
    private FpsInventoryComponent m_Inventory;
    private FpsEquipmentComponent m_Equipment;
    private FpsInteractorComponent m_Interactor;
    private FpsAimAssistComponent m_AimAssist;
    private FpsLeanAbilityComponent m_Lean;

    private readonly HashSet<string> m_Held = new();
    private readonly HashSet<string> m_HeldBefore = new();
    private bool m_CrouchLatched;
    private bool m_AimLatched;

    public override void OnSimulationStarted()
    {
        Owner.TryGetComponent(out m_Input);
        Owner.TryGetComponent(out m_Actor);
        Owner.TryGetComponent(out m_Character);
        Owner.TryGetComponent(out m_Inventory);
        Owner.TryGetComponent(out m_Equipment);
        Owner.TryGetComponent(out m_Interactor);
        Owner.TryGetComponent(out m_AimAssist);
        Owner.TryGetComponent(out m_Lean);

        // the weapon sits on the player's object, or on a child object with the viewmodel
        if (!Owner.TryGetComponent(out m_Weapon))
        {
            GameObject weaponObject = Owner.FindChildByName(WeaponObject, true);
            if (weaponObject.IsAlive)
                weaponObject.TryGetComponent(out m_Weapon);
        }

        if (!m_Actor.Native.IsAlive)
            Log.Warning("FpsStarterPlayer needs an Fps Actor component on its object.");
    }

    public override void Update(Time deltaTime)
    {
        if (!m_Actor.Native.IsAlive)
            return;

        // dead, a menu open, input turned off, or the scripted test input (Fps.Debug.Input) driving the blocks
        if (!m_Actor.IsInputAllowed())
        {
            ReleaseAll();
            return;
        }

        m_HeldBefore.Clear();
        m_HeldBefore.UnionWith(m_Held);
        m_Held.Clear();

        bool fire = Down("Fire");
        bool altFire = Down("AltFire");
        bool crouchHeld = Down("Crouch");
        bool aimHeld = Down("Aim");

        // the player's own choice from the settings screen wins over the script's
        bool toggleCrouch = m_Actor.GetInputSetting("Fps.ToggleCrouch", ToggleCrouch ? 1.0f : 0.0f) > 0.5f;
        bool toggleAim = m_Actor.GetInputSetting("Fps.ToggleAim", ToggleAim ? 1.0f : 0.0f) > 0.5f;

        if (Pressed("Crouch") && toggleCrouch)
            m_CrouchLatched = !m_CrouchLatched;
        if (Pressed("Aim") && toggleAim)
            m_AimLatched = !m_AimLatched;

        bool crouch = toggleCrouch ? m_CrouchLatched : crouchHeld;
        bool aim = toggleAim ? m_AimLatched : aimHeld;
        bool hasWeapon = m_Weapon.Native.IsAlive;
        bool hasCharacter = m_Character.Native.IsAlive;

        // movement
        if (hasCharacter)
        {
            float moveScale = hasWeapon ? m_Weapon.GetAimMoveScale() : 1.0f;
            float forward = Math.Clamp(Read("MoveForward") - Read("MoveBackward"), -1.0f, 1.0f);
            float right = Math.Clamp(Read("StrafeRight") - Read("StrafeLeft"), -1.0f, 1.0f);
            m_Character.SetMoveInput(forward * moveScale, right * moveScale);

            bool cancelSprint = (SprintCancelOnFire && (fire || altFire)) || (SprintCancelOnAim && aim);
            m_Character.SetSprint(Down("Sprint") && !cancelSprint);
            m_Character.SetCrouch(crouch);

            bool jumpHeld = Down("Jump");
            if (Pressed("Jump"))
                m_Character.RequestJump();

            // in water the character swims where the player looks; Jump and Crouch held rise and sink
            m_Character.SetSwimInput(m_Actor.GetViewDirection(), jumpHeld, crouchHeld);

            // turning: the body yaws, the camera pitches by itself
            float stickX = Read("PadTurnRight") - Read("PadTurnLeft");
            float stickY = Read("PadLookUp") - Read("PadLookDown");

            float lookScale = LookSensitivity * m_Actor.GetInputSetting("Camera.LookSensitivity", 1.0f);
            if (hasWeapon)
                lookScale *= m_Weapon.GetAimLookScale();

            float yawPull = 0.0f;
            if (m_AimAssist.Native.IsAlive && m_AimAssist.Compute(Math.Min(1.0f, MathF.Sqrt(stickX * stickX + stickY * stickY))))
            {
                lookScale *= m_AimAssist.GetSensitivityScale();
                yawPull = m_AimAssist.GetYawPull();
            }

            // positive yaw turns right; the aim assist pull is already signed
            float yaw = (Read("TurnRight") - Read("TurnLeft") + stickX) * lookScale + yawPull;
            if (yaw != 0.0f)
                m_Character.AddYawDegrees(yaw * RadiansToDegrees);
        }

        if (m_Lean.Native.IsAlive)
            m_Lean.SetLeanInput(Math.Clamp(Read("LeanRight") - Read("LeanLeft"), -1.0f, 1.0f));

        // the weapon
        if (hasWeapon)
        {
            int state = hasCharacter ? m_Character.GetMovementStateInt() : 0;
            bool lowered = state == StateSprint || state == StateLadder || state == StateMantle || state == StateSwim || state == StateDive;

            m_Weapon.SetLowered(lowered);
            m_Weapon.SetAiming(aim);
            m_Weapon.SetTriggerDown(fire);
            m_Weapon.SetAltTriggerDown(altFire);

            if (Pressed("Reload"))
                m_Weapon.Reload();
            if (Pressed("FireMode"))
                m_Weapon.CycleFireMode();
        }

        // quick melee and throwables: a throw cooks while the key is held and flies when it is let go
        if (m_Equipment.Native.IsAlive)
        {
            if (Pressed("QuickMelee"))
                m_Equipment.QuickMelee();

            if (Pressed("Throw"))
                m_Equipment.StartThrow();
            else if (!Down("Throw") && m_Equipment.IsCookingThrow())
                m_Equipment.ReleaseThrow();
        }

        // weapon choice
        if (m_Inventory.Native.IsAlive)
        {
            if (Pressed("NextWeapon"))
                m_Inventory.NextWeapon();
            if (Pressed("PreviousWeapon"))
                m_Inventory.PreviousWeapon();
            if (Pressed("LastWeapon"))
                m_Inventory.LastWeapon();
            if (Pressed("DropWeapon"))
                m_Inventory.DropCurrentWeapon();

            for (int i = 0; i < s_WeaponSlots.Length; ++i)
            {
                if (Pressed(s_WeaponSlots[i]))
                    m_Inventory.SelectSlot((byte)(i + 1));
            }
        }

        // Use: the interactor uses what is in focus when the key goes down, and fills a hold-to-use interactable while
        // it stays down
        if (m_Interactor.Native.IsAlive)
            m_Interactor.SetUseHeld(Down("Use"));
    }

    /// <summary>The value of an input action, 0 without an input component.</summary>
    private float Read(string action)
    {
        return m_Input.Native.IsAlive ? m_Input.GetCurrentInputState(action, false) : 0.0f;
    }

    /// <summary>Whether an action is down; remembers it for <see cref="Pressed"/>.</summary>
    private bool Down(string action)
    {
        if (Read(action) <= 0.5f)
            return false;

        m_Held.Add(action);
        return true;
    }

    /// <summary>Whether an action went down this frame.</summary>
    private bool Pressed(string action)
    {
        return Down(action) && !m_HeldBefore.Contains(action);
    }

    /// <summary>Stops everything the controller holds down.</summary>
    private void ReleaseAll()
    {
        if (m_Character.Native.IsAlive)
        {
            m_Character.SetMoveInput(0.0f, 0.0f);
            m_Character.SetSprint(false);
        }

        if (m_Weapon.Native.IsAlive)
        {
            m_Weapon.SetTriggerDown(false);
            m_Weapon.SetAltTriggerDown(false);
        }

        m_Held.Clear();
        m_HeldBefore.Clear();
    }
}
