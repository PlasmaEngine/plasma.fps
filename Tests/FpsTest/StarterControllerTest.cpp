#include <FpsTest/FpsTestPCH.h>

// The C++ starter controller is compiled here exactly as Create FPS Player copies it into a project.
#include "../../Samples/FpsStarter/Cpp/FpsStarterPlayerComponent.cpp"

#include <Core/World/World.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>

namespace
{
  using CheckFunc = void (*)(bool, const char*, double);

  void TestStarterReleasesInput(CheckFunc check)
  {
    plWorldDesc desc("FpsStarterControllerTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));

    plGameObjectDesc objDesc;
    objDesc.m_bDynamic = true;
    objDesc.m_sName.Assign("Player");
    plGameObject* pPlayer = nullptr;
    world.CreateObject(objDesc, pPlayer);

    plFpsActorComponent* pActor = nullptr;
    plFpsActorComponent::CreateComponent(pPlayer, pActor);
    pActor->m_bLockMouse = false;
    plFpsWeaponComponent* pWeapon = nullptr;
    plFpsWeaponComponent::CreateComponent(pPlayer, pWeapon);
    FpsStarterPlayerComponent* pStarter = nullptr;
    FpsStarterPlayerComponent::CreateComponent(pPlayer, pStarter);

    world.Update();
    check(pActor->GetWeapon() == pWeapon, "Starter: the actor finds the weapon the starter drives", 0);

    // no input component: every action reads 0, so the starter holds nothing down
    pWeapon->SetAiming(true);
    world.Update();
    check(!pWeapon->IsAiming(), "Starter: with no key down the weapon is not aimed", 0);

    // input off (a cut scene): the starter lets go of the trigger and the movement
    pActor->SetInputEnabled(false);
    pWeapon->SetTriggerDown(true);
    world.Update();
    check(!pActor->IsInputAllowed(), "Starter: the actor reports input off", 0);
    check(pStarter->m_fLookSensitivity == 1.0f && !pStarter->m_bToggleCrouch && pStarter->m_bSprintCancelOnFire, "Starter: default tuning", 0);
  }
} // namespace

void RunStarterControllerTests(CheckFunc check)
{
  TestStarterReleasesInput(check);
}
