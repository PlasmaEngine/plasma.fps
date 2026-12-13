#include <FpsTest/FpsTestPCH.h>

#include <Core/World/World.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsScriptedInput.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsGameFramework/Core/FpsGameWorldModule.h>
#include <FpsGameFramework/Hud/FpsHudComponent.h>
#include <FpsPlugin/Items/FpsInteractorComponent.h>
#include <FpsPlugin/Weapons/FpsEquipmentComponent.h>

// The building blocks: the actor and its registry, the damage scale hook, the scripted test input and the defaults of
// the blocks a controller drives.

namespace
{
  using CheckFunc = void (*)(bool, const char*, double);

  plGameObject* CreateObject(plWorld& world, const char* szName, plGameObject* pParent = nullptr)
  {
    plGameObjectDesc desc;
    desc.m_bDynamic = true;
    desc.m_sName.Assign(szName);
    if (pParent != nullptr)
      desc.m_hParent = pParent->GetHandle();
    plGameObject* pObject = nullptr;
    world.CreateObject(desc, pObject);
    return pObject;
  }

  struct TestWorld
  {
    plWorldDesc m_Desc{"FpsBuildingBlocksTest"};
    plWorld m_World{m_Desc};

    TestWorld()
    {
      m_World.GetWriteMarker().Lock();
      m_World.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
      m_World.SetWorldSimulationEnabled(true);
    }

    ~TestWorld() { m_World.GetWriteMarker().Unlock(); }
  };

  void TestActorRegistry(CheckFunc check)
  {
    TestWorld w;

    plGameObject* pHero = CreateObject(w.m_World, "Hero");
    plFpsActorComponent* pHeroActor = nullptr;
    plFpsActorComponent::CreateComponent(pHero, pHeroActor);
    pHeroActor->m_uiPlayerIndex = 2;

    plGameObject* pGrunt = CreateObject(w.m_World, "Grunt");
    plFpsActorComponent* pGruntActor = nullptr;
    plFpsActorComponent::CreateComponent(pGrunt, pGruntActor);
    pGruntActor->m_bIsPlayer = false;

    // OnActivated registers, so set IsPlayer before the first update by re-activating
    pGruntActor->SetActiveFlag(false);
    pGruntActor->SetActiveFlag(true);

    w.m_World.Update();

    const plFpsWorldModule* pModule = w.m_World.GetModule<plFpsWorldModule>();
    check(pModule != nullptr && pModule->GetActors().GetCount() == 2, "every actor registers with the world module", pModule ? pModule->GetActors().GetCount() : 0);
    check(pModule != nullptr && pModule->GetPlayers().GetCount() == 1, "only player actors count as players", pModule ? pModule->GetPlayers().GetCount() : 0);
    check(pModule != nullptr && pModule->FindPlayer(2) == pHeroActor && pModule->FindPlayer(0) == nullptr, "players are found by their index", 0);
    check(pGruntActor->GetPlayerIndex() == -1 && pHeroActor->GetPlayerIndex() == 2, "a non-player has no player index", pGruntActor->GetPlayerIndex());

    plGameObject* pGun = CreateObject(w.m_World, "Gun", pHero);
    check(plFpsActorComponent::FindActor(pGun) == pHeroActor, "a block below the actor finds it", 0);
    check(plFpsActorComponent::FindPlayerActor(pGrunt) == nullptr && plFpsActorComponent::FindPlayerActor(pGun) == pHeroActor, "FindPlayerActor skips actors that are not players", 0);
    check(pHeroActor->GetViewObjectOrSelf() == pHero, "without a view object the actor sees through its own object", 0);

    pGruntActor->SetActiveFlag(false);
    check(pModule != nullptr && pModule->GetActors().GetCount() == 1, "a deactivated actor leaves the registry", pModule ? pModule->GetActors().GetCount() : 0);
  }

  void TestDamageScaleAndDeaths(CheckFunc check)
  {
    TestWorld w;

    plGameObject* pHero = CreateObject(w.m_World, "Hero");
    plFpsActorComponent* pActor = nullptr;
    plFpsActorComponent::CreateComponent(pHero, pActor);
    plFpsHealthComponent* pHealth = nullptr;
    plFpsHealthComponent::CreateComponent(pHero, pHealth);
    pHealth->m_fMaxHealth = 100.0f;
    pHealth->m_fStartHealth = 100.0f;
    pHealth->m_fMaxArmor = 0.0f;

    w.m_World.Update();

    plFpsWorldModule* pModule = w.m_World.GetOrCreateModule<plFpsWorldModule>();
    check(pModule->GetDamageScale(pHero) == 1.0f, "without game rules damage is not scaled", pModule->GetDamageScale(pHero));

    pModule->m_DamageScale = [](const plGameObject*) { return 0.5f; };

    plMsgFpsDamage msg;
    msg.m_fDamage = 40.0f;
    pHero->SendEventMessage(msg, nullptr);
    check(plMath::IsEqual(pHealth->GetHealth(), 80.0f, 0.01f), "the game rules' damage scale applies to every hit", pHealth->GetHealth());

    pModule->m_DamageScale = {};
    msg.m_fDamage = 500.0f;
    pHero->SendEventMessage(msg, nullptr);
    check(pHealth->IsDead() && pActor->IsDead(), "the actor reports its health's death", 0);
    check(pActor->GetDeaths() == 1, "the actor counts its deaths", pActor->GetDeaths());
    check(!pActor->IsInputAllowed(), "a dead actor allows no input", 0);
  }

  void TestScriptedInput(CheckFunc check)
  {
    TestWorld w;

    plGameObject* pHero = CreateObject(w.m_World, "Hero");
    plFpsActorComponent* pActor = nullptr;
    plFpsActorComponent::CreateComponent(pHero, pActor);
    pActor->m_bLockMouse = false;
    w.m_World.Update();

    plCVarString* pInput = static_cast<plCVarString*>(plCVar::FindCVarByName("Fps.Debug.Input"));
    check(pInput != nullptr, "the scripted input cvar exists", 0);
    if (pInput == nullptr)
      return;

    const bool bWasActive = plFpsScriptedInput::IsActive();
    check(!bWasActive && pActor->IsInputAllowed(), "a living player allows input while no scripted input runs", 0);

    *pInput = "forward fire";
    check(plFpsScriptedInput::IsActive() && !pActor->IsInputAllowed(), "scripted input takes over: controllers see no input allowed", 0);

    *pInput = "";
    pActor->SetInputEnabled(false);
    check(!pActor->IsInputAllowed(), "input can be turned off (cut scenes)", 0);
    pActor->SetInputEnabled(true);
    check(pActor->IsInputAllowed(), "and on again", 0);
  }

  void TestBlockDefaults(CheckFunc check)
  {
    TestWorld w;

    plGameObject* pHero = CreateObject(w.m_World, "Hero");
    plFpsActorComponent* pActor = nullptr;
    plFpsActorComponent::CreateComponent(pHero, pActor);
    plFpsEquipmentComponent* pEquipment = nullptr;
    plFpsEquipmentComponent::CreateComponent(pHero, pEquipment);
    plFpsInteractorComponent* pInteractor = nullptr;
    plFpsInteractorComponent::CreateComponent(pHero, pInteractor);
    plFpsHudComponent* pHud = nullptr;
    plFpsHudComponent::CreateComponent(pHero, pHud);

    w.m_World.Update();

    check(pEquipment->IsMeleeReady() && !pEquipment->IsCookingThrow(), "equipment starts ready, with no throw cooking", 0);
    check(pEquipment->HasThrowable(), "without a throw ammo item throws are unlimited", 0);
    pEquipment->m_sThrowAmmoItem = "Frag";
    check(!pEquipment->HasThrowable(), "with one, a throw needs the item", 0);

    check(pInteractor->GetPrompt().IsEmpty() && pInteractor->GetUseProgress() == 0.0f && pInteractor->GetFocusedObject().IsInvalidated(),
      "an interactor with nothing in reach has no prompt and no focus", 0);
    check(!pInteractor->Use(), "Use with nothing in focus does nothing", 0);

    check(!pHud->IsScoreboardShown(), "the scoreboard starts hidden", 0);
    pHud->SetScoreboardShown(true);
    check(pHud->IsScoreboardShown(), "scripts can show the scoreboard", 0);
    check(pHud->m_sUseAction == "Use" && pHud->m_sReloadAction == "Reload", "the HUD names the input actions it shows glyphs for", 0);
  }

  void TestGameLayerHook(CheckFunc check)
  {
    {
      // the building blocks create the core module; the game layer comes with it and listens to its events
      TestWorld w;
      plFpsWorldModule* pCore = w.m_World.GetOrCreateModule<plFpsWorldModule>();
      check(w.m_World.GetModule<plFpsGameWorldModule>() != nullptr, "the game layer's module comes with the core module", 0);
      check(w.m_World.GetModule<plFpsWorldModule>() == pCore, "and the world keeps a single core module", 0);
      check(!pCore->m_Events.IsEmpty(), "the game layer listens to the core module's events", 0);
    }

    {
      // a game-layer component that arrives first still hears the core module once it exists
      TestWorld w;
      w.m_World.GetOrCreateModule<plFpsGameWorldModule>();
      plFpsWorldModule* pCore = w.m_World.GetOrCreateModule<plFpsWorldModule>();
      check(!pCore->m_Events.IsEmpty(), "a game layer created first subscribes when the core module arrives", 0);
    }
  }
} // namespace

void RunBuildingBlocksTests(CheckFunc check)
{
  TestActorRegistry(check);
  TestDamageScaleAndDeaths(check);
  TestScriptedInput(check);
  TestBlockDefaults(check);
  TestGameLayerHook(check);
}
