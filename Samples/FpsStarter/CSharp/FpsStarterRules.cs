using Plasma;

namespace Game.Scripts;

/// <summary>
/// The starter game mode rules in C#: a timed kill race.
///
/// Create FPS Rules copied it into your project. It is yours: change how players score and when the match ends, or
/// replace it. Put it on the root of a prefab with an Fps Rules component, and name the prefab as Rules Prefab in a
/// Game Mode asset of class Fps Scripted Rules Mode.
///
/// When the match starts nobody can be hurt for FreezeSeconds. Then every kill scores KillPoints, the first player or
/// bot to reach ScoreTarget wins, and when TimeLimit runs out the mode ends the match. The HUD's objective line shows
/// the countdown, the target and the time left. It does the same as the C++, AngelScript and Visual Script starters.
/// </summary>
[PlasmaScript(Id = "{5e0c7a19-3b84-4f62-9d1e-a27f6c08b453}")]
public sealed partial class FpsStarterRules : ComponentScript
{
    /// <summary>Length of the match after the freeze (seconds).</summary>
    [Expose, Range(10.0, 3600.0)]
    public float TimeLimit { get; set; } = 300.0f;

    /// <summary>Points that win the match.</summary>
    [Expose, Range(1.0, 1000000.0)]
    public int ScoreTarget { get; set; } = 1500;

    /// <summary>Points for a kill.</summary>
    [Expose]
    public int KillPoints { get; set; } = 100;

    /// <summary>Seconds at the start in which nobody can be hurt.</summary>
    [Expose, Range(0.0, 60.0)]
    public float FreezeSeconds { get; set; } = 3.0f;

    private FpsRulesComponent m_Rules;
    private bool m_Running;
    private bool m_Frozen;

    public override void OnSimulationStarted()
    {
        if (!Owner.TryGetComponent(out m_Rules))
            Log.Warning("FpsStarterRules needs an Fps Rules component on its object.");
    }

    [MessageHandler]
    private void OnMatchStarted(in MsgFpsMatchStarted message)
    {
        if (!m_Rules.Native.IsAlive)
            return;

        // the freeze counts against the clock: the match runs TimeLimit after it
        m_Running = true;
        m_Frozen = FreezeSeconds > 0.0f;
        m_Rules.SetTimeLimit(TimeLimit + FreezeSeconds);
        m_Rules.SetDamageEnabled(!m_Frozen);
    }

    [MessageHandler]
    private void OnMatchEnded(in MsgFpsMatchEnded message)
    {
        m_Running = false;

        // the mode shows the result
        if (m_Rules.Native.IsAlive)
            m_Rules.SetObjectiveText("");
    }

    [MessageHandler]
    private void OnGameEvent(in MsgFpsGameEvent message)
    {
        if (!m_Running || message.Type != FpsGameEventType.Died || !m_Rules.Native.IsAlive)
            return;

        // no points for falling off the map or killing yourself
        if (!message.Instigator.IsValid || message.Instigator == message.Object)
            return;

        m_Rules.AddScore(message.Instigator, KillPoints);

        if (m_Rules.GetScore(message.Instigator) >= ScoreTarget)
            m_Rules.EndMatch(message.Instigator, $"Reached {ScoreTarget} points");
    }

    public override void Update(Time deltaTime)
    {
        if (!m_Running || !m_Rules.Native.IsAlive)
            return;

        double timeLeft = m_Rules.GetTimeLeft();

        if (m_Frozen)
        {
            // the freeze is the first FreezeSeconds of the clock
            double fight = timeLeft - TimeLimit;
            if (fight > 0.0)
            {
                m_Rules.SetObjectiveText($"Fight in {(int)Math.Ceiling(fight)}");
                return;
            }

            m_Frozen = false;
            m_Rules.SetDamageEnabled(true);
        }

        int seconds = (int)Math.Ceiling(Math.Max(0.0, timeLeft));
        m_Rules.SetObjectiveText($"First to {ScoreTarget}  -  {seconds / 60}:{seconds % 60:00} left");
    }
}
