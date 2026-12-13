// The starter game mode rules in AngelScript: a timed kill race.
//
// Create FPS Rules copied it into your project. It is yours: change how players score and when the match ends, or
// replace it. Put it on the root of a prefab with an Fps Rules component, and name the prefab as Rules Prefab in a Game
// Mode asset of class Fps Scripted Rules Mode.
//
// When the match starts nobody can be hurt for FreezeSeconds. Then every kill scores KillPoints, the first player or
// bot to reach ScoreTarget wins, and when TimeLimit runs out the mode ends the match. The HUD's objective line shows
// the countdown, the target and the time left. It does the same as the C++, C# and Visual Script starters.

class FpsStarterRules : plAngelScriptClass
{
  // Length of the match after the freeze (seconds).
  float TimeLimit = 300.0f;

  // Points that win the match.
  int ScoreTarget = 1500;

  // Points for a kill.
  int KillPoints = 100;

  // Seconds at the start in which nobody can be hurt.
  float FreezeSeconds = 3.0f;

  private bool m_Running = false;
  private bool m_Frozen = false;

  void OnSimulationStarted()
  {
    // Update only runs once an interval is set; zero is every frame
    SetUpdateInterval(plTime::MakeZero());
  }

  void OnMsgMatchStarted(plMsgFpsMatchStarted@ msg)
  {
    plFpsRulesComponent@ rules;
    if (!GetOwner().TryGetComponentOfBaseType(@rules))
      return;

    // the freeze counts against the clock: the match runs TimeLimit after it
    m_Running = true;
    m_Frozen = FreezeSeconds > 0.0f;
    rules.SetTimeLimit(TimeLimit + FreezeSeconds);
    rules.SetDamageEnabled(!m_Frozen);
  }

  void OnMsgMatchEnded(plMsgFpsMatchEnded@ msg)
  {
    m_Running = false;

    // the mode shows the result
    plFpsRulesComponent@ rules;
    if (GetOwner().TryGetComponentOfBaseType(@rules))
      rules.SetObjectiveText("");
  }

  void OnMsgGameEvent(plMsgFpsGameEvent@ msg)
  {
    if (!m_Running || msg.Type != plFpsGameEventType::Died)
      return;

    // no points for falling off the map or killing yourself
    if (msg.Instigator.IsInvalidated() || msg.Instigator == msg.Object)
      return;

    plFpsRulesComponent@ rules;
    if (!GetOwner().TryGetComponentOfBaseType(@rules))
      return;

    rules.AddScore(msg.Instigator, KillPoints);

    if (rules.GetScore(msg.Instigator) >= ScoreTarget)
    {
      plStringBuilder reason;
      reason.SetFormat("Reached {} points", ScoreTarget);
      rules.EndMatch(msg.Instigator, reason);
    }
  }

  void Update()
  {
    plFpsRulesComponent@ rules;
    if (!m_Running || !GetOwner().TryGetComponentOfBaseType(@rules))
      return;

    double timeLeft = rules.GetTimeLeft();
    plStringBuilder text;

    if (m_Frozen)
    {
      // the freeze is the first FreezeSeconds of the clock
      double fight = timeLeft - TimeLimit;
      if (fight > 0.0)
      {
        text.SetFormat("Fight in {}", int(plMath::Ceil(fight)));
        rules.SetObjectiveText(text);
        return;
      }

      m_Frozen = false;
      rules.SetDamageEnabled(true);
    }

    int seconds = int(plMath::Ceil(plMath::Max(0.0, timeLeft)));
    int rest = seconds % 60;
    text.SetFormat("First to {}  -  {}:{}{} left", ScoreTarget, seconds / 60, rest < 10 ? "0" : "", rest);
    rules.SetObjectiveText(text);
  }
}
