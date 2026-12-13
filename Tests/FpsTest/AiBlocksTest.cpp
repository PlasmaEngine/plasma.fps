#include <FpsTest/FpsTestPCH.h>

#include <Core/World/World.h>
#include <Core/Utils/Blackboard.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/AI/FpsAiStates.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsMission.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>

// the C++ starter enemy brain, built as the user's copy is
#include "../../Samples/FpsStarter/Cpp/FpsStarterEnemyComponent.cpp"

// An enemy built from the AI blocks alone, the way a script brain uses them: the senses find a hostile and raise their
// events, the gunner takes commands and the difficulty, the ready-made brain adds the blocks it is missing, and an
// encounter puts every block to sleep. No physics engine: line of sight is open.

using plFpsTestAiListenerComponentManager = plComponentManager<class plFpsTestAiListenerComponent, plBlockStorageType::Compact>;

/// \brief Counts the AI block events that reach its object, as a script brain on the object would get them.
class plFpsTestAiListenerComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsTestAiListenerComponent, plComponent, plFpsTestAiListenerComponentManager);

public:
  void OnSpotted(plMsgFpsAiTargetSpotted& msg)
  {
    ++m_uiSpotted;
    m_hSpotted = msg.m_hTarget;
  }

  void OnHeard(plMsgFpsAiHeardNoise& msg)
  {
    ++m_uiHeard;
    m_vHeard = msg.m_vPosition;
  }

  void OnSleep(plMsgFpsAiSleepChanged& msg)
  {
    ++m_uiSleepChanges;
    m_bAsleep = msg.m_bAsleep;
  }

  plUInt32 m_uiSpotted = 0;
  plGameObjectHandle m_hSpotted;
  plUInt32 m_uiHeard = 0;
  plVec3 m_vHeard = plVec3::MakeZero();
  plUInt32 m_uiSleepChanges = 0;
  bool m_bAsleep = false;
};

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsTestAiListenerComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgFpsAiTargetSpotted, OnSpotted),
    PL_MESSAGE_HANDLER(plMsgFpsAiHeardNoise, OnHeard),
    PL_MESSAGE_HANDLER(plMsgFpsAiSleepChanged, OnSleep),
  }
  PL_END_MESSAGEHANDLERS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

namespace
{
  using CheckFunc = void (*)(bool, const char*, double);

  plGameObject* CreateActor(plWorld& ref_world, const plVec3& vPos, plUInt16 uiTeam, plGameObject* pParent = nullptr)
  {
    plGameObjectDesc d;
    d.m_bDynamic = true;
    d.m_LocalPosition = vPos;
    d.m_hParent = pParent != nullptr ? pParent->GetHandle() : plGameObjectHandle();

    plGameObject* pObj = nullptr;
    ref_world.CreateObject(d, pObj);
    pObj->SetTeamID(uiTeam);

    plFpsHealthComponent* pHealth = nullptr;
    plFpsHealthComponent::CreateComponent(pObj, pHealth);
    return pObj;
  }

  void Step(plWorld& ref_world, plUInt32 uiFrames)
  {
    for (plUInt32 i = 0; i < uiFrames; ++i)
      ref_world.Update();
  }

  void TestSensesAndGunner(CheckFunc check)
  {
    plWorldDesc desc("AiBlocks_Senses");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetOrCreateModule<plFpsWorldModule>();

    // a bot on team 1 looking down +X, an enemy 8 m ahead and an ally beside it
    plGameObject* pBot = CreateActor(world, plVec3(0, 0, 0), 1);
    plGameObject* pEnemy = CreateActor(world, plVec3(8, 0, 0), 2);
    plGameObject* pAlly = CreateActor(world, plVec3(4, 1, 0), 1);

    plFpsAiSensesComponent* pSenses = nullptr;
    plFpsAiSensesComponent::CreateComponent(pBot, pSenses);

    plFpsAiGunnerComponent* pGunner = nullptr;
    plFpsAiGunnerComponent::CreateComponent(pBot, pGunner);
    pGunner->m_fAimError = 4.0f;

    plFpsTestAiListenerComponent* pListener = nullptr;
    plFpsTestAiListenerComponent::CreateComponent(pBot, pListener);

    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    Step(world, 3);

    // the senses step themselves when no brain drives them
    check(pSenses->GetTarget() == pEnemy->GetHandle(), "AI blocks: senses find the hostile actor on their own", 1.0);
    check(pSenses->CanSeeTarget(), "AI blocks: senses see the target", pSenses->CanSeeTarget() ? 1.0 : 0.0);
    check(pSenses->HasThreat() && pSenses->GetThreatPosition().IsEqual(pEnemy->GetGlobalPosition(), 0.01f), "AI blocks: the seen target is the threat", pSenses->GetThreatPosition().x);
    check(pListener->m_uiSpotted == 1 && pListener->m_hSpotted == pEnemy->GetHandle(), "AI blocks: TargetSpotted reaches the object once", pListener->m_uiSpotted);
    check(pSenses->IsFriendly(pAlly->GetHandle()) && !pSenses->IsFriendly(pEnemy->GetHandle()), "AI blocks: IsFriendly tells the ally from the enemy", 1.0);

    // a script alerts the bot to a noise
    pSenses->Alert(plVec3(-5, 3, 0));
    check(pListener->m_uiHeard == 1 && pListener->m_vHeard.IsEqual(plVec3(-5, 3, 0), 0.01f), "AI blocks: Alert raises HeardNoise", pListener->m_uiHeard);

    // gunner commands
    pGunner->AimAtObject(pEnemy->GetHandle());
    pGunner->SetEngaging(true);
    Step(world, 2);
    check(pGunner->IsAiming() && pGunner->IsEngaging(), "AI blocks: the gunner aims and engages on command", 1.0);
    check(!pGunner->IsFiring(), "AI blocks: a gunner without a weapon never fires", pGunner->IsFiring() ? 1.0 : 0.0);

    pGunner->HoldFire();
    pGunner->StopAiming();
    check(!pGunner->IsEngaging() && !pGunner->IsAiming(), "AI blocks: HoldFire and StopAiming end it", 1.0);

    // the difficulty scales a script brain's gunner from its own tuning, never stacking
    plFpsDifficulty easy;
    easy.m_fEnemyAimErrorScale = 2.0f;
    pGunner->ApplyDifficulty(easy);
    check(plMath::IsEqual(pGunner->GetAimError(), 8.0f, 0.001f), "AI blocks: the difficulty scales the gunner's aim error", pGunner->GetAimError());
    pGunner->ApplyDifficulty(easy);
    check(plMath::IsEqual(pGunner->GetAimError(), 8.0f, 0.001f), "AI blocks: a second difficulty does not stack", pGunner->GetAimError());

    // the enemy leaves the field of view: lost, with a last known position
    pEnemy->SetGlobalPosition(plVec3(-30, 0, 0));
    Step(world, 2);
    check(!pSenses->CanSeeTarget() && pSenses->HasLastKnownPosition(), "AI blocks: a target out of sight leaves a last known position", 1.0);
    pSenses->ClearLastKnownPosition();
    check(!pSenses->HasLastKnownPosition(), "AI blocks: ClearLastKnownPosition forgets it", 1.0);
  }

  void TestShooterAddsBlocks(CheckFunc check)
  {
    plWorldDesc desc("AiBlocks_Shooter");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetOrCreateModule<plFpsWorldModule>();

    plGameObject* pBot = CreateActor(world, plVec3(0, 0, 0), 1);
    plGameObject* pEnemy = CreateActor(world, plVec3(10, 0, 0), 2);

    plFpsAiShooterComponent* pShooter = nullptr;
    plFpsAiShooterComponent::CreateComponent(pBot, pShooter);
    pShooter->m_fSightRange = 25.0f;

    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    Step(world, 3);

    plFpsAiSensesComponent* pSenses = nullptr;
    plFpsAiMoverComponent* pMover = nullptr;
    plFpsAiGunnerComponent* pGunner = nullptr;
    plFpsAiCoverComponent* pCover = nullptr;
    const bool bAll = pBot->TryGetComponentOfBaseType(pSenses) && pBot->TryGetComponentOfBaseType(pMover) && pBot->TryGetComponentOfBaseType(pGunner) && pBot->TryGetComponentOfBaseType(pCover);
    check(bAll, "AI blocks: the ready-made brain adds the four blocks it is missing", bAll ? 1.0 : 0.0);

    if (!bAll)
      return;

    check(pGunner->IsDrivenByBrain(), "AI blocks: the brain drives the blocks it uses", 1.0);
    check(plMath::IsEqual(pSenses->m_fSightRange, 25.0f, 0.001f), "AI blocks: the brain gives its tuning to the blocks it added", pSenses->m_fSightRange);
    check(pShooter->GetTarget() == pEnemy->GetHandle(), "AI blocks: the brain's target is its senses' target", 1.0);
    check(pGunner->IsEngaging(), "AI blocks: the brain engages the target it sees", pGunner->IsEngaging() ? 1.0 : 0.0);
  }

  void TestEncounterSleepsBlocks(CheckFunc check)
  {
    plWorldDesc desc("AiBlocks_Encounter");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetOrCreateModule<plFpsWorldModule>();

    plGameObject* pEncounterObj = nullptr;
    {
      plGameObjectDesc d;
      world.CreateObject(d, pEncounterObj);
    }

    plFpsEncounterComponent* pEncounter = nullptr;
    plFpsEncounterComponent::CreateComponent(pEncounterObj, pEncounter);
    pEncounter->m_bStartAwake = false;
    pEncounter->m_bWakeOnDamage = false;

    // a script-brained enemy: blocks only, no ready-made brain
    plGameObject* pBot = CreateActor(world, plVec3(0, 0, 0), 2, pEncounterObj);

    plFpsAiSensesComponent* pSenses = nullptr;
    plFpsAiSensesComponent::CreateComponent(pBot, pSenses);
    plFpsAiGunnerComponent* pGunner = nullptr;
    plFpsAiGunnerComponent::CreateComponent(pBot, pGunner);
    plFpsTestAiListenerComponent* pListener = nullptr;
    plFpsTestAiListenerComponent::CreateComponent(pBot, pListener);

    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    Step(world, 2);

    check(!pSenses->GetActiveFlag() && !pGunner->GetActiveFlag(), "AI blocks: a sleeping encounter puts a script enemy's blocks to sleep", 1.0);
    check(pListener->m_uiSleepChanges == 1 && pListener->m_bAsleep, "AI blocks: SleepChanged tells the script brain it sleeps", pListener->m_uiSleepChanges);

    pEncounter->Wake();
    check(pSenses->GetActiveFlag() && pGunner->GetActiveFlag(), "AI blocks: waking the encounter wakes the blocks", 1.0);
    check(pListener->m_uiSleepChanges == 2 && !pListener->m_bAsleep, "AI blocks: SleepChanged tells the script brain it woke", pListener->m_uiSleepChanges);
  }
  void TestStarterEnemy(CheckFunc check)
  {
    plWorldDesc desc("AiBlocks_StarterEnemy");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetOrCreateModule<plFpsWorldModule>();

    plGameObject* pBot = CreateActor(world, plVec3(0, 0, 0), 1);
    plGameObject* pEnemy = CreateActor(world, plVec3(-8, 0, 0), 2);

    plFpsAiSensesComponent* pSenses = nullptr;
    plFpsAiSensesComponent::CreateComponent(pBot, pSenses);
    plFpsAiMoverComponent* pMover = nullptr;
    plFpsAiMoverComponent::CreateComponent(pBot, pMover);
    plFpsAiGunnerComponent* pGunner = nullptr;
    plFpsAiGunnerComponent::CreateComponent(pBot, pGunner);
    FpsStarterEnemyComponent* pBrain = nullptr;
    FpsStarterEnemyComponent::CreateComponent(pBot, pBrain);

    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    Step(world, 3);

    // behind the bot: out of its field of view
    check(pBrain->GetState() == FpsStarterEnemyComponent::State::Idle && !pGunner->IsEngaging(), "Starter enemy: idle while nothing is seen", (double)pBrain->GetState());

    pSenses->Alert(plVec3(-6, 2, 0));
    Step(world, 2);
    check(pBrain->GetState() == FpsStarterEnemyComponent::State::Investigate && plMath::IsEqual(pMover->GetDistanceToGoal(), plVec3(-6, 2, 0).GetLength(), 0.1f),
      "Starter enemy: a noise sends it to investigate the place", pMover->GetDistanceToGoal());

    // in front of it
    pEnemy->SetGlobalPosition(plVec3(8, 0, 0));
    Step(world, 3);
    check(pBrain->GetState() == FpsStarterEnemyComponent::State::Fight && pGunner->IsEngaging() && pGunner->IsAiming(), "Starter enemy: a target in sight is fought", (double)pBrain->GetState());

    // gone again
    pEnemy->SetGlobalPosition(plVec3(-30, 0, 0));
    Step(world, 3);
    check(pBrain->GetState() == FpsStarterEnemyComponent::State::Investigate && !pGunner->IsEngaging(), "Starter enemy: a lost target is searched for where it was last seen", (double)pBrain->GetState());
  }
  void TestStateMachineStates(CheckFunc check)
  {
    plWorldDesc desc("AiBlocks_States");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetOrCreateModule<plFpsWorldModule>();

    plGameObject* pBot = CreateActor(world, plVec3(0, 0, 0), 1);
    plGameObject* pEnemy = CreateActor(world, plVec3(8, 0, 0), 2);

    plFpsAiSensesComponent* pSenses = nullptr;
    plFpsAiSensesComponent::CreateComponent(pBot, pSenses);
    plFpsAiMoverComponent* pMover = nullptr;
    plFpsAiMoverComponent::CreateComponent(pBot, pMover);
    plFpsAiGunnerComponent* pGunner = nullptr;
    plFpsAiGunnerComponent::CreateComponent(pBot, pGunner);

    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    Step(world, 3);

    // a state machine the way plasma.ai runs one: owned by a component of the enemy, with a blackboard
    plSharedPtr<plStateMachineDescription> pDesc = PL_DEFAULT_NEW(plStateMachineDescription);
    pDesc->AddState(PL_DEFAULT_NEW(plStateMachineState_FpsAiEngage, "Engage"));
    pDesc->AddState(PL_DEFAULT_NEW(plStateMachineState_FpsAiInvestigate, "Investigate"));

    plStateMachineInstance instance(*pSenses, pDesc);
    plSharedPtr<plBlackboard> pBlackboard = plBlackboard::Create();
    instance.SetBlackboard(pBlackboard);

    instance.SetState(plMakeHashedString("Engage")).IgnoreResult();
    instance.Update(plTime::MakeFromSeconds(1.0 / 60.0));
    check(pGunner->IsEngaging() && pGunner->IsAiming() && pBlackboard->GetEntryValue("Fps_EngageResult").ConvertTo<plInt32>() == 0,
      "AI states: Engage fights the target in sight", pBlackboard->GetEntryValue("Fps_EngageResult").ConvertTo<double>());
    check(pBlackboard->GetEntryValue("Fps_SeesTarget").ConvertTo<bool>(), "AI states: the states publish Fps_SeesTarget", 1.0);

    pEnemy->SetGlobalPosition(plVec3(-30, 0, 0));
    Step(world, 2);
    instance.Update(plTime::MakeFromSeconds(1.0 / 60.0));
    check(pBlackboard->GetEntryValue("Fps_EngageResult").ConvertTo<plInt32>() == 2 && !pBlackboard->GetEntryValue("Fps_SeesTarget").ConvertTo<bool>() && pBlackboard->GetEntryValue("Fps_HasLastKnown").ConvertTo<bool>(),
      "AI states: Engage reports a lost target, the last known place stays", pBlackboard->GetEntryValue("Fps_EngageResult").ConvertTo<double>());

    instance.SetState(plMakeHashedString("Investigate")).IgnoreResult();
    check(!pGunner->IsEngaging(), "AI states: leaving Engage stops firing", pGunner->IsEngaging() ? 1.0 : 0.0);
    instance.Update(plTime::MakeFromSeconds(1.0 / 60.0));
    check(pBlackboard->GetEntryValue("Fps_InvestigateResult").ConvertTo<plInt32>() == 0 && pMover->GetDistanceToGoal() > 1.0f,
      "AI states: Investigate walks to the last known place", pMover->GetDistanceToGoal());
  }
} // namespace

void RunAiBlocksTests(CheckFunc check)
{
  TestStateMachineStates(check);
  TestSensesAndGunner(check);
  TestShooterAddsBlocks(check);
  TestEncounterSleepsBlocks(check);
  TestStarterEnemy(check);
}
