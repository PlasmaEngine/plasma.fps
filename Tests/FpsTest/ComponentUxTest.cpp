#include <FpsTest/FpsTestPCH.h>

#include <Core/ResourceManager/ResourceManager.h>
#include <Core/ResourceManager/ResourceTypeLoader.h>
#include <Core/World/World.h>
#include <Foundation/IO/MemoryStream.h>
#include <Foundation/Serialization/BinarySerializer.h>
#include <Foundation/Serialization/RttiConverter.h>
#include <Foundation/Utilities/AssetFileHeader.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/GameMode/FpsGameModeData.h>
#include <FpsPlugin/GameMode/FpsGameSession.h>
#include <FpsPlugin/GameMode/FpsLevelComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Items/FpsPickupComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>

// The component UX pass: pickup grants, shared profiles (AI, health, controls) and spawn points kept for some modes.
// Profiles and modes come from memory, like the game mode tests.

namespace
{
  using CheckFunc = void (*)(bool, const char*, double);

  /// Serves custom data assets of type T by resource id from objects the test owns.
  template <typename T>
  class MemoryLoader : public plResourceTypeLoader
  {
  public:
    plMap<plString, const T*> m_Assets;

    struct Data
    {
      plDefaultMemoryStreamStorage m_Storage;
      plMemoryStreamReader m_Reader{&m_Storage};
    };

    plResourceLoadData OpenDataStream(const plResource* pResource) override
    {
      plResourceLoadData result;
      auto it = m_Assets.Find(pResource->GetResourceID());
      if (!it.IsValid())
        return result;

      plAbstractObjectGraph graph;
      plRttiConverterContext context;
      plRttiConverterWriter conv(&graph, &context, false, true);
      context.RegisterObject(plUuid::MakeUuid(), plGetStaticRTTI<T>(), const_cast<T*>(it.Value()));
      conv.AddObjectToGraph(plGetStaticRTTI<T>(), const_cast<T*>(it.Value()), "root");

      Data* pData = PL_DEFAULT_NEW(Data);
      plMemoryStreamWriter writer(&pData->m_Storage);
      writer << plString(pResource->GetResourceID());
      plAssetFileHeader header;
      header.Write(writer).IgnoreResult();
      plAbstractGraphBinarySerializer::Write(writer, &graph);

      result.m_pDataStream = &pData->m_Reader;
      result.m_pCustomLoaderData = pData;
      return result;
    }

    void CloseDataStream(const plResource* pResource, const plResourceLoadData& loaderData) override
    {
      PL_IGNORE_UNUSED(pResource);
      Data* pData = static_cast<Data*>(loaderData.m_pCustomLoaderData);
      if (pData != nullptr)
        PL_DEFAULT_DELETE(pData);
    }
  };

  plGameObject* CreateObject(plWorld& world, const char* szName)
  {
    plGameObjectDesc desc;
    desc.m_sName.Assign(szName);
    desc.m_bDynamic = true;
    plGameObject* pObject = nullptr;
    world.CreateObject(desc, pObject);
    return pObject;
  }

  struct TestWorld
  {
    plWorldDesc m_Desc{"FpsComponentUxTest"};
    plWorld m_World{m_Desc};

    TestWorld()
    {
      m_World.GetWriteMarker().Lock();
      m_World.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
      m_World.SetWorldSimulationEnabled(true);
    }

    ~TestWorld() { m_World.GetWriteMarker().Unlock(); }
  };

  void TestGrants(CheckFunc check)
  {
    TestWorld w;

    plGameObject* pPlayerObject = CreateObject(w.m_World, "Player");
    plFpsHealthComponent* pHealth = nullptr;
    plFpsHealthComponent::CreateComponent(pPlayerObject, pHealth);
    pHealth->m_fStartHealth = 50.0f;
    plFpsInventoryComponent* pInventory = nullptr;
    plFpsInventoryComponent::CreateComponent(pPlayerObject, pInventory);

    plFpsPickupComponent* pPickup = nullptr;
    plFpsPickupComponent::CreateComponent(CreateObject(w.m_World, "Medkit"), pPickup);
    pPickup->m_RespawnTime = plTime::MakeFromSeconds(10.0);

    plFpsGrantHealth* pHeal = PL_DEFAULT_NEW(plFpsGrantHealth);
    pHeal->m_fAmount = 30.0f;
    plFpsGrantArmor* pArmor = PL_DEFAULT_NEW(plFpsGrantArmor);
    pArmor->m_fAmount = 20.0f;
    plFpsGrantItem* pKey = PL_DEFAULT_NEW(plFpsGrantItem);
    pKey->m_sItem = "Key";
    pPickup->m_Grants.PushBack(pHeal);
    pPickup->m_Grants.PushBack(pArmor);
    pPickup->m_Grants.PushBack(pKey);

    w.m_World.Update();

    check(pPickup->TryGiveTo(pPlayerObject), "a pickup with several grants is taken", 0);
    check(pHealth->GetHealth() == 80.0f && pHealth->GetArmor() == 20.0f, "it gives health and armour at once", pHealth->GetHealth());
    check(pInventory->GetItemCount("Key") == 1, "and the item", pInventory->GetItemCount("Key"));

    // a grant that is of no use: full health; the pickup is still taken for the key
    plFpsPickupComponent* pSecond = nullptr;
    plFpsPickupComponent::CreateComponent(CreateObject(w.m_World, "Second"), pSecond);
    plFpsGrantHealth* pHeal2 = PL_DEFAULT_NEW(plFpsGrantHealth);
    pHeal2->m_fAmount = 500.0f;
    pSecond->m_Grants.PushBack(pHeal2);
    w.m_World.Update();
    check(pSecond->TryGiveTo(pPlayerObject), "health beyond full still heals to full", pHealth->GetHealth());
    check(!pSecond->TryGiveTo(pPlayerObject), "a used pickup is not taken again", 0);

    // the dead take nothing
    plMsgFpsDamage kill;
    kill.m_fDamage = 1000.0f;
    pPlayerObject->SendEventMessage(kill, nullptr);

    plFpsPickupComponent* pAmmo = nullptr;
    plFpsPickupComponent::CreateComponent(CreateObject(w.m_World, "Ammo"), pAmmo);
    pAmmo->m_Type = plFpsPickupType::Item;
    pAmmo->m_sItem = "Grenade";
    pAmmo->m_uiAmount = 2;
    w.m_World.Update();
    check(pHealth->IsDead() && !pAmmo->TryGiveTo(pPlayerObject), "a dead player takes no pickup (an item one either)", 0);
  }

  void TestProfiles(CheckFunc check)
  {
    MemoryLoader<plFpsAiProfile> aiLoader;
    MemoryLoader<plFpsHealthProfile> healthLoader;
    MemoryLoader<plFpsControls> controlsLoader;
    plResourceManager::SetResourceTypeLoader<plFpsAiProfileResource>(&aiLoader);
    plResourceManager::SetResourceTypeLoader<plFpsHealthProfileResource>(&healthLoader);
    plResourceManager::SetResourceTypeLoader<plFpsControlsResource>(&controlsLoader);

    plFpsAiProfile elite;
    elite.m_fAimError = 0.5f;
    elite.m_ReactionTime = plTime::MakeFromSeconds(0.15);
    elite.m_uiBurstMax = 9;
    aiLoader.m_Assets["Test/Elite"] = &elite;

    plFpsHealthProfile tough;
    tough.m_fMaxHealth = 300.0f;
    tough.m_fStartHealth = 250.0f;
    tough.m_Resistances.ExpandAndGetRef().m_sDamageType = "Explosive";
    healthLoader.m_Assets["Test/Tough"] = &tough;

    plFpsControls controls;
    controls.m_Actions.m_sFire = "Shoot";
    controlsLoader.m_Assets["Test/Controls"] = &controls;

    {
      TestWorld w;
      plGameObject* pGrunt = CreateObject(w.m_World, "Grunt");

      plFpsAiShooterComponent* pAi = nullptr;
      plFpsAiShooterComponent::CreateComponent(pGrunt, pAi);
      pAi->m_sProfile = "Test/Elite";
      pAi->m_fAimError = 7.0f;

      plFpsHealthComponent* pHealth = nullptr;
      plFpsHealthComponent::CreateComponent(pGrunt, pHealth);
      pHealth->m_sProfile = "Test/Tough";

      plGameObject* pPlayerObject = CreateObject(w.m_World, "Player");
      plFpsPlayerComponent* pPlayer = nullptr;
      plFpsPlayerComponent::CreateComponent(pPlayerObject, pPlayer);
      pPlayer->m_sControls = "Test/Controls";

      plFpsAiShooterComponent* pPlain = nullptr;
      plFpsAiShooterComponent::CreateComponent(CreateObject(w.m_World, "Plain"), pPlain);
      pPlain->m_fAimError = 7.0f;

      w.m_World.Update();

      check(pAi->m_fAimError == 0.5f && pAi->m_uiBurstMax == 9, "an AI Profile replaces the AI's tuning when it starts", pAi->m_fAimError);
      check(pAi->m_ReactionTime == plTime::MakeFromSeconds(0.15), "every value of it", pAi->m_ReactionTime.GetSeconds());
      check(pPlain->m_fAimError == 7.0f, "an AI without a profile keeps its own", pPlain->m_fAimError);
      check(pHealth->GetHealth() == 250.0f && pHealth->m_fMaxHealth == 300.0f, "a Health Profile sets the start and maximum health", pHealth->GetHealth());
      check(pHealth->m_Resistances.GetCount() == 1 && pHealth->m_Resistances[0].m_sDamageType == "Explosive", "and its resistances", pHealth->m_Resistances.GetCount());
      check(pPlayer->m_Actions.m_sFire == "Shoot", "a Controls asset sets the player's action names", 0);
    }

    {
      // a missing profile: a warning, the component keeps its values
      TestWorld w;
      plFpsAiShooterComponent* pAi = nullptr;
      plFpsAiShooterComponent::CreateComponent(CreateObject(w.m_World, "Lost"), pAi);
      pAi->m_sProfile = "Test/Missing";
      pAi->m_fAimError = 4.0f;
      w.m_World.Update();
      check(pAi->m_fAimError == 4.0f, "a missing profile leaves the component's own values", pAi->m_fAimError);
    }

    plResourceManager::FreeAllUnusedResources();
    plResourceManager::SetResourceTypeLoader<plFpsAiProfileResource>(nullptr);
    plResourceManager::SetResourceTypeLoader<plFpsHealthProfileResource>(nullptr);
    plResourceManager::SetResourceTypeLoader<plFpsControlsResource>(nullptr);
  }

  void TestSpawnModes(CheckFunc check)
  {
    plFpsGameSession::Get().Reset();

    MemoryLoader<plFpsGameModeData> modeLoader;
    plResourceManager::SetResourceTypeLoader<plFpsGameModeDataResource>(&modeLoader);

    plFpsGameModeData dm;
    dm.m_pMode = PL_DEFAULT_NEW(plFpsDeathmatchMode);
    modeLoader.m_Assets["Test/Dm"] = &dm;

    {
      TestWorld w;

      plFpsLevelComponent* pLevel = nullptr;
      plFpsLevelComponent::CreateComponent(CreateObject(w.m_World, "Level"), pLevel);
      pLevel->m_sGameModeOverride = "Test/Dm";

      // the first point is kept for another mode, so the player spawns at the second
      plGameObject* pOther = CreateObject(w.m_World, "OtherModeSpawn");
      pOther->SetGlobalPosition(plVec3(5, 0, 0));
      plFpsSpawnPointComponent* pOtherPoint = nullptr;
      plFpsSpawnPointComponent::CreateComponent(pOther, pOtherPoint);
      pOtherPoint->m_Modes.PushBack("Test/Waves");

      plGameObject* pMine = CreateObject(w.m_World, "DeathmatchSpawn");
      pMine->SetGlobalPosition(plVec3(-7, 2, 0));
      plFpsSpawnPointComponent* pMinePoint = nullptr;
      plFpsSpawnPointComponent::CreateComponent(pMine, pMinePoint);
      pMinePoint->m_Modes.PushBack("Test/Dm");

      plGameObject* pPlayerObject = CreateObject(w.m_World, "Player");
      plFpsPlayerComponent* pPlayer = nullptr;
      plFpsPlayerComponent::CreateComponent(pPlayerObject, pPlayer);

      w.m_World.Update();
      w.m_World.Update();

      check(pPlayerObject->GetGlobalPosition().IsEqual(plVec3(-7, 2, 0), 0.001f), "a spawn point kept for other modes is not used", pPlayerObject->GetGlobalPosition().x);
      check(pOtherPoint->IsUsedBy("Test/Waves") && !pOtherPoint->IsUsedBy("Test/Dm") && pOtherPoint->IsUsedBy({}), "Modes filters by Game Mode asset; a mode made in code uses every point", 0);
    }

    plFpsGameSession::Get().Reset();
    plResourceManager::FreeAllUnusedResources();
    plResourceManager::SetResourceTypeLoader<plFpsGameModeDataResource>(nullptr);
  }
} // namespace

void RunComponentUxTests(CheckFunc check)
{
  TestGrants(check);
  TestProfiles(check);
  TestSpawnModes(check);
}
