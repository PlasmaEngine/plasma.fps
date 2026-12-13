// The starter objective in AngelScript: a terminal the player uses a number of times to finish a mission step.
//
// Create FPS Objective copied it into your project. It is yours: change what counts, or replace it. Put it on an object
// with an Fps Interactable (Single Use off, so it can be used again) and an Fps Objective component, give the object a
// Global Key, and add a Script objective naming that key to the mission. Each use fills the HUD bar; the last one
// completes the objective. It does the same as the C++, C# and Visual Script starters.

class FpsStarterObjective : plAngelScriptClass
{
  // How many uses finish the objective.
  int UsesNeeded = 3;

  // The noun of the progress line: "1 of 3 uploads".
  plString Noun = "uploads";

  private int m_Uses = 0;

  void OnMsgStarted(plMsgFpsObjectiveStarted@ msg)
  {
    // the mission made this objective current: show where the player stands
    ShowProgress();
  }

  void OnMsgUse(plMsgFpsUse@ msg)
  {
    plFpsObjectiveComponent@ objective;
    if (!GetOwner().TryGetComponentOfBaseType(@objective))
      return;

    // uses before the objective is current do not count
    if (!objective.IsActive() || objective.IsComplete())
      return;

    ++m_Uses;
    ShowProgress();

    if (m_Uses >= UsesNeeded)
      objective.Complete();
  }

  private void ShowProgress()
  {
    plFpsObjectiveComponent@ objective;
    if (!GetOwner().TryGetComponentOfBaseType(@objective))
      return;

    int needed = UsesNeeded < 1 ? 1 : UsesNeeded;
    objective.SetProgress(float(m_Uses) / float(needed));

    plStringBuilder text;
    text.SetFormat("{} of {} {}", m_Uses, needed, Noun);
    objective.SetProgressText(text);
  }
}
