using Plasma;

namespace Game.Scripts;

/// <summary>
/// The starter objective in C#: a terminal the player uses a number of times to finish a mission step.
///
/// Create FPS Objective copied it into your project. It is yours: change what counts, or replace it. Put it on an
/// object with an Fps Interactable (Single Use off, so it can be used again) and an Fps Objective component, give the
/// object a Global Key, and add a Script objective naming that key to the mission. Each use fills the HUD bar; the last
/// one completes the objective. It does the same as the C++, AngelScript and Visual Script starters.
/// </summary>
[PlasmaScript(Id = "{2b7f9c04-61e3-4d1a-8c5e-f04a93d2b6e1}")]
public sealed partial class FpsStarterObjective : ComponentScript
{
    /// <summary>How many uses finish the objective.</summary>
    [Expose, Range(1.0, 100.0)]
    public int UsesNeeded { get; set; } = 3;

    /// <summary>The noun of the progress line: "1 of 3 uploads".</summary>
    [Expose]
    public string Noun { get; set; } = "uploads";

    private FpsObjectiveComponent m_Objective;
    private int m_Uses;

    public override void OnSimulationStarted()
    {
        if (!Owner.TryGetComponent(out m_Objective))
            Log.Warning("FpsStarterObjective needs an Fps Objective component on its object.");
    }

    [MessageHandler]
    private void OnStarted(in MsgFpsObjectiveStarted message)
    {
        // the mission made this objective current: show where the player stands
        ShowProgress();
    }

    [MessageHandler]
    private void OnUse(in MsgFpsUse message)
    {
        if (!m_Objective.Native.IsAlive)
            return;

        // uses before the objective is current do not count
        if (!m_Objective.IsActive() || m_Objective.IsComplete())
            return;

        ++m_Uses;
        ShowProgress();

        if (m_Uses >= UsesNeeded)
            m_Objective.Complete();
    }

    private void ShowProgress()
    {
        if (!m_Objective.Native.IsAlive)
            return;

        int needed = Math.Max(UsesNeeded, 1);
        m_Objective.SetProgress((float)m_Uses / needed);
        m_Objective.SetProgressText($"{m_Uses} of {needed} {Noun}");
    }
}
