using Plasma;

namespace Game.Scripts;

/// <summary>
/// A movement ability written in a script: a second jump in mid air.
///
/// Put it on the player's object next to the Fps Character component. It listens to the character's Jumped and
/// Landed events and launches the character upwards when Jump is pressed again in the air, keeping its sideways
/// speed. The built-in abilities (slide, mantle, ladder, swim, lean, stamina) are components the same way.
/// </summary>
[PlasmaScript(Id = "{a4e1b9d2-6c37-4f08-b5a2-91e3c7d04f6b}")]
public sealed partial class FpsDoubleJump : ComponentScript
{
    /// <summary>Upward speed of the extra jump, in metres per second.</summary>
    [Expose]
    public float JumpSpeed { get; set; } = 5.5f;

    /// <summary>How many jumps in the air after leaving the ground.</summary>
    [Expose]
    public int AirJumps { get; set; } = 1;

    private InputComponent m_Input;
    private FpsActorComponent m_Actor;
    private FpsCharacterComponent m_Character;

    private int m_AirJumpsUsed;
    private bool m_InAir;
    private bool m_JumpWasDown;

    public override void OnSimulationStarted()
    {
        Owner.TryGetComponent(out m_Input);
        Owner.TryGetComponent(out m_Actor);
        Owner.TryGetComponent(out m_Character);
    }

    [MessageHandler]
    private void OnJumped(in MsgFpsJumped message)
    {
        m_InAir = true;
        m_AirJumpsUsed = 0;
    }

    [MessageHandler]
    private void OnLanded(in MsgFpsLanded message)
    {
        m_InAir = false;
        m_AirJumpsUsed = 0;
    }

    public override void Update(Time deltaTime)
    {
        if (!m_Character.Native.IsAlive || !m_Input.Native.IsAlive)
            return;

        bool jumpDown = m_Input.GetCurrentInputState("Jump", false) > 0.5f;
        bool pressed = jumpDown && !m_JumpWasDown;
        m_JumpWasDown = jumpDown;

        // walked off a ledge: in the air without a jump
        if (!m_Character.IsGrounded())
            m_InAir = true;

        bool allowed = !m_Actor.Native.IsAlive || m_Actor.IsInputAllowed();
        if (!pressed || !allowed || !m_InAir || m_Character.IsGrounded() || m_AirJumpsUsed >= AirJumps)
            return;

        Vec3 velocity = m_Character.GetVelocity();
        m_Character.Launch(new Vec3(velocity.X, velocity.Y, JumpSpeed));
        ++m_AirJumpsUsed;
    }
}
