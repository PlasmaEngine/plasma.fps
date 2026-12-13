// The starter enemy brain in AngelScript: decides what the enemy does and tells the FPS AI blocks.
//
// Create FPS Player (Enemy) copied it into your project. It is yours: add states, change when it fights, or replace
// it. Put it on the enemy's root object next to an FPS character, a health component, a weapon and the AI blocks it
// commands: plFpsAiSensesComponent, plFpsAiMoverComponent, plFpsAiGunnerComponent and (to fight from cover)
// plFpsAiCoverComponent. Leave the ready-made plFpsAiShooterComponent off: this script is the brain instead.
//
// It has three states. Idle: walk to the game mode's goal (the nearest player in Waves, a zone to capture) or stand
// still when there is none. Investigate: walk to where a target was last seen or a noise was heard.
// Fight: aim at the target, fire bursts and hold the preferred distance, or a cover point. The blocks' events switch
// between them. It does the same as the C++, C# and Visual Script starters.

enum FpsStarterEnemyState
{
  Idle,
  Investigate,
  Fight
}

class FpsStarterEnemy : plAngelScriptClass
{
  // How close it walks to a target it fights in the open (metres).
  float PreferredDistance = 10.0f;

  // Fights from cover points when the enemy has a cover block.
  bool UseCover = true;

  // Walking speed while investigating (0 to 1).
  float InvestigateSpeed = 0.6f;

  private FpsStarterEnemyState m_State = FpsStarterEnemyState::Idle;

  void OnSimulationStarted()
  {
    // Update only runs once an interval is set; zero is every frame
    SetUpdateInterval(plTime::MakeZero());
  }

  // the senses' events switch the state; Update acts on it every frame

  void OnMsgTargetSpotted(plMsgFpsAiTargetSpotted@ msg)
  {
    m_State = FpsStarterEnemyState::Fight;
  }

  void OnMsgTargetLost(plMsgFpsAiTargetLost@ msg)
  {
    // walk to where it was last seen
    m_State = FpsStarterEnemyState::Investigate;
  }

  void OnMsgHeardNoise(plMsgFpsAiHeardNoise@ msg)
  {
    // the senses keep the noise as the last known position
    if (m_State != FpsStarterEnemyState::Fight)
      m_State = FpsStarterEnemyState::Investigate;
  }

  void OnMsgArrived(plMsgFpsAiArrived@ msg)
  {
    if (m_State != FpsStarterEnemyState::Investigate)
      return;

    // nothing here: forget the place and wait
    plFpsAiSensesComponent@ senses;
    if (GetOwner().TryGetComponentOfBaseType(@senses))
      senses.ClearLastKnownPosition();

    m_State = FpsStarterEnemyState::Idle;
  }

  void Update()
  {
    plFpsAiSensesComponent@ senses;
    plFpsAiMoverComponent@ mover;
    plFpsAiGunnerComponent@ gunner;
    if (!GetOwner().TryGetComponentOfBaseType(@senses) || !GetOwner().TryGetComponentOfBaseType(@mover) || !GetOwner().TryGetComponentOfBaseType(@gunner))
      return;

    plFpsAiCoverComponent@ cover;
    if (UseCover)
      GetOwner().TryGetComponentOfBaseType(@cover);

    if (m_State == FpsStarterEnemyState::Fight)
    {
      gunner.AimAtObject(senses.GetTarget());
      gunner.SetEngaging(true);
      mover.FaceTowards(senses.GetAimPoint());

      if (cover !is null)
        cover.FindCover(senses.GetThreatPosition());

      if (cover !is null && cover.HasCover())
      {
        // behind cover: duck while the gun rests or reloads, stand to fire over it
        mover.MoveTo(cover.GetStandPosition(), 0.35f, 1.0f);
        cover.SetCrouched(cover.IsAtCover() && gunner.IsResting());
      }
      else
      {
        // in the open: close in to the preferred distance and hold it
        mover.MoveTo(senses.GetThreatPosition(), PreferredDistance, 1.0f);
      }

      return;
    }

    // not fighting: the gun rests and cover is given up
    gunner.SetEngaging(false);
    gunner.StopAiming();
    mover.ClearFacing();

    if (cover !is null)
    {
      cover.ReleaseCover();
      cover.SetCrouched(false);
    }

    if (m_State == FpsStarterEnemyState::Investigate && senses.HasLastKnownPosition())
      mover.MoveTo(senses.GetLastKnownPosition(), 1.2f, InvestigateSpeed);
    else if (senses.HasGameGoal())
      mover.MoveTo(senses.GetGameGoal(), 2.0f, 1.0f); // the game mode's goal: hunt or capture
    else
      mover.Stop();
  }
}
