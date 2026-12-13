using Plasma;

namespace Game.Scripts;

/// <summary>
/// The starter enemy brain in C#: decides what the enemy does and tells the FPS AI blocks.
///
/// Create FPS Player (Enemy) copied it into your project. It is yours: add states, change when it fights, or replace
/// it. Put it on the enemy's root object next to an FPS character, a health component, a weapon and the AI blocks it
/// commands: Fps Ai Senses, Fps Ai Mover, Fps Ai Gunner and (to fight from cover) Fps Ai Cover. Leave the ready-made
/// Fps Ai Shooter off: this script is the brain instead.
///
/// It has three states. Idle: walk to the game mode's goal (the nearest player in Waves, a zone to capture) or stand
/// still when there is none. Investigate: walk to where a target was last seen or a noise was heard.
/// Fight: aim at the target, fire bursts and hold the preferred distance, or a cover point. The blocks' events switch
/// between them. It does the same as the C++, AngelScript and Visual Script starters.
/// </summary>
[PlasmaScript(Id = "{8d3e51b2-7c40-4f9a-a2d6-3b1e9f0c4a75}")]
public sealed partial class FpsStarterEnemy : ComponentScript
{
    /// <summary>How close it walks to a target it fights in the open (metres).</summary>
    [Expose, Range(0.0, 100.0)]
    public float PreferredDistance { get; set; } = 10.0f;

    /// <summary>Fights from cover points when the enemy has a cover block.</summary>
    [Expose]
    public bool UseCover { get; set; } = true;

    /// <summary>Walking speed while investigating (0 to 1).</summary>
    [Expose, Range(0.0, 1.0)]
    public float InvestigateSpeed { get; set; } = 0.6f;

    private enum State
    {
        Idle,
        Investigate,
        Fight,
    }

    private State m_State = State.Idle;

    // components are handles: a missing one stays default and is never alive
    private FpsAiSensesComponent m_Senses;
    private FpsAiMoverComponent m_Mover;
    private FpsAiGunnerComponent m_Gunner;
    private FpsAiCoverComponent m_Cover;

    public override void OnSimulationStarted()
    {
        Owner.TryGetComponent(out m_Senses);
        Owner.TryGetComponent(out m_Mover);
        Owner.TryGetComponent(out m_Gunner);
        Owner.TryGetComponent(out m_Cover);

        if (!m_Senses.Native.IsAlive || !m_Mover.Native.IsAlive || !m_Gunner.Native.IsAlive)
            Log.Warning("FpsStarterEnemy needs the Fps Ai Senses, Mover and Gunner components on its object.");
    }

    // the senses' events switch the state; Update acts on it every frame

    [MessageHandler]
    private void OnTargetSpotted(in MsgFpsAiTargetSpotted message)
    {
        m_State = State.Fight;
    }

    [MessageHandler]
    private void OnTargetLost(in MsgFpsAiTargetLost message)
    {
        // walk to where it was last seen
        m_State = State.Investigate;
    }

    [MessageHandler]
    private void OnHeardNoise(in MsgFpsAiHeardNoise message)
    {
        // the senses keep the noise as the last known position
        if (m_State != State.Fight)
            m_State = State.Investigate;
    }

    [MessageHandler]
    private void OnArrived(in MsgFpsAiArrived message)
    {
        if (m_State != State.Investigate)
            return;

        // nothing here: forget the place and wait
        if (m_Senses.Native.IsAlive)
            m_Senses.ClearLastKnownPosition();

        m_State = State.Idle;
    }

    public override void Update(Time deltaTime)
    {
        if (!m_Senses.Native.IsAlive || !m_Mover.Native.IsAlive || !m_Gunner.Native.IsAlive)
            return;

        bool hasCover = UseCover && m_Cover.Native.IsAlive;

        if (m_State == State.Fight)
        {
            m_Gunner.AimAtObject(m_Senses.GetTarget());
            m_Gunner.SetEngaging(true);
            m_Mover.FaceTowards(m_Senses.GetAimPoint());

            if (hasCover)
                m_Cover.FindCover(m_Senses.GetThreatPosition());

            if (hasCover && m_Cover.HasCover())
            {
                // behind cover: duck while the gun rests or reloads, stand to fire over it
                m_Mover.MoveTo(m_Cover.GetStandPosition(), 0.35f, 1.0f);
                m_Cover.SetCrouched(m_Cover.IsAtCover() && m_Gunner.IsResting());
            }
            else
            {
                // in the open: close in to the preferred distance and hold it
                m_Mover.MoveTo(m_Senses.GetThreatPosition(), PreferredDistance, 1.0f);
            }

            return;
        }

        // not fighting: the gun rests and cover is given up
        m_Gunner.SetEngaging(false);
        m_Gunner.StopAiming();
        m_Mover.ClearFacing();

        if (hasCover)
        {
            m_Cover.ReleaseCover();
            m_Cover.SetCrouched(false);
        }

        if (m_State == State.Investigate && m_Senses.HasLastKnownPosition())
            m_Mover.MoveTo(m_Senses.GetLastKnownPosition(), 1.2f, InvestigateSpeed);
        else if (m_Senses.HasGameGoal())
            m_Mover.MoveTo(m_Senses.GetGameGoal(), 2.0f, 1.0f); // the game mode's goal: hunt or capture
        else
            m_Mover.Stop();
    }
}
