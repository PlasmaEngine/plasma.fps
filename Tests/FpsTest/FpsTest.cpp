#include <FpsTest/FpsTestPCH.h>

#include <Core/World/World.h>
#include <Foundation/Configuration/Startup.h>
#include <Foundation/Math/Random.h>
#include <Foundation/System/CrashHandler.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsDamage.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Damage/FpsHitZoneComponent.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>
#include <FpsGameFramework/Hud/FpsHudComponent.h>
#include <FpsPlugin/Items/FpsInteractableComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Items/FpsPickupComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>
#include <GameEngine/Messages/DamageMessage.h>

#include <cstdio>
#include <cstdlib>

// Headless checks for the FPS framework: damage maths, hit zones, spread and recoil, health and inventory rules in a
// real world. Prints one line per check and returns the number of failures.

namespace
{
  plUInt32 s_uiFailures = 0;
  plUInt32 s_uiChecks = 0;

  void Check(bool bOk, const char* szWhat, double fValue = 0.0)
  {
    ++s_uiChecks;

    if (!bOk)
      ++s_uiFailures;

    std::printf("%s  %s (%.4f)\n", bOk ? "PASS" : "FAIL", szWhat, fValue);
  }

  //////////////////////////////////////////////////////////////////////////
  // Damage maths

  void TestFalloff()
  {
    Check(plFpsDamage::ComputeFalloff(5, 20, 60, 0.6f) == 1.0f, "full damage before falloff start");
    Check(plMath::IsEqual(plFpsDamage::ComputeFalloff(100, 20, 60, 0.6f), 0.6f, 0.0001f), "min fraction after falloff end");
    Check(plMath::IsEqual(plFpsDamage::ComputeFalloff(40, 20, 60, 0.6f), 0.8f, 0.0001f), "half way is half way (smooth step is symmetric)", plFpsDamage::ComputeFalloff(40, 20, 60, 0.6f));
    Check(plFpsDamage::ComputeFalloff(500, 60, 20, 0.1f) == 1.0f, "end before start turns falloff off");

    bool bMonotone = true;
    float fPrev = 1.0f;
    for (float d = 0; d < 100; d += 0.5f)
    {
      const float f = plFpsDamage::ComputeFalloff(d, 20, 60, 0.6f);
      bMonotone &= f <= fPrev + 0.00001f;
      fPrev = f;
    }
    Check(bMonotone, "falloff never rises with distance");
  }

  void TestDamagePipeline()
  {
    // the plan's mockup: assault rifle, 28 damage, torso, 50 armour, absorb 60%
    plFpsDamageInput in;
    in.m_fBaseDamage = 28.0f;
    in.m_fArmor = 50.0f;
    in.m_fArmorAbsorb = 0.6f;

    plFpsDamageTrace trace;
    const plFpsDamageResult res = plFpsDamage::Compute(in, &trace);
    Check(plMath::IsEqual(res.m_fArmorDamage, 16.8f, 0.001f), "armour takes absorb share", res.m_fArmorDamage);
    Check(plMath::IsEqual(res.m_fHealthDamage, 11.2f, 0.001f), "health takes the rest", res.m_fHealthDamage);
    Check(trace.m_Steps.GetCount() >= 4, "trace records each step", trace.m_Steps.GetCount());

    in.m_fArmorPenetration = 1.0f;
    Check(plMath::IsEqual(plFpsDamage::Compute(in).m_fHealthDamage, 28.0f, 0.001f), "full penetration ignores armour");

    in.m_fArmorPenetration = 0.0f;
    in.m_fArmor = 5.0f;
    Check(plMath::IsEqual(plFpsDamage::Compute(in).m_fArmorDamage, 5.0f, 0.001f), "armour cannot absorb more than it has");

    in.m_fArmor = 0.0f;
    in.m_fZoneMultiplier = 2.0f;
    in.m_fResistance = 0.5f;
    Check(plMath::IsEqual(plFpsDamage::Compute(in).m_fHealthDamage, 28.0f, 0.001f), "zone x2 and resistance x0.5 cancel");

    plFpsDamageInput kill;
    kill.m_fBaseDamage = 28.0f;
    Check(plFpsDamage::ComputeHitsToKill(kill, 100.0f) == 4, "4 body shots of 28 kill 100 hp", plFpsDamage::ComputeHitsToKill(kill, 100.0f));

    kill.m_fArmor = 50.0f;
    const plUInt32 uiWithArmor = plFpsDamage::ComputeHitsToKill(kill, 100.0f);
    Check(uiWithArmor == 6, "armour adds hits to kill", uiWithArmor);

    kill.m_fBaseDamage = 0.0f;
    Check(plFpsDamage::ComputeHitsToKill(kill, 100.0f) == 999, "zero damage never kills");
  }

  void TestHitZones()
  {
    plDynamicArray<plFpsHitZoneRule> rules;
    plFpsHitZoneComponent::MakeDefaultRules(rules);

    auto find = [&](plStringView sName)
    {
      for (const auto& r : rules)
        if (plFpsUtils::ContainsNoCase(sName, r.m_sNameContains))
          return r.m_Zone.GetValue();
      return (plFpsHitZone::StorageType)plFpsHitZone::Body;
    };

    Check(find("mixamorig:Head") == plFpsHitZone::Head, "mixamo head bone is the head");
    Check(find("neck_01") == plFpsHitZone::Head, "neck counts as head");
    Check(find("spine_02") == plFpsHitZone::Torso, "spine is torso");
    Check(find("pelvis") == plFpsHitZone::Stomach, "pelvis is stomach");
    Check(find("upperarm_l") == plFpsHitZone::Arm, "upper arm is arm");
    Check(find("hand_r") == plFpsHitZone::Arm, "hand is arm");
    Check(find("thigh_r") == plFpsHitZone::Leg, "thigh is leg");
    Check(find("Prop_Crate") == plFpsHitZone::Body, "unknown names are body");
  }

  //////////////////////////////////////////////////////////////////////////
  // Weapon maths

  void TestSpread()
  {
    plFpsWeaponData data;
    data.m_fHipSpread = 2.0f;
    data.m_fAimSpreadScale = 0.25f;
    data.m_fCrouchSpreadScale = 0.5f;
    data.m_fMovingSpreadScale = 1.5f;
    data.m_fAirSpreadScale = 3.0f;
    data.m_fMaxBloom = 1.0f;

    Check(plMath::IsEqual(data.ComputeSpread(plFpsMovementState::Idle, false, 0), 2.0f, 0.0001f), "idle hip spread");
    Check(plMath::IsEqual(data.ComputeSpread(plFpsMovementState::Idle, true, 0), 0.5f, 0.0001f), "aiming scales spread");
    Check(plMath::IsEqual(data.ComputeSpread(plFpsMovementState::Crouch, false, 0), 1.0f, 0.0001f), "crouching tightens spread");
    Check(plMath::IsEqual(data.ComputeSpread(plFpsMovementState::Walk, false, 0), 3.0f, 0.0001f), "moving widens spread");
    Check(plMath::IsEqual(data.ComputeSpread(plFpsMovementState::Fall, false, 0), 6.0f, 0.0001f), "airborne widens spread most");
    Check(plMath::IsEqual(data.ComputeSpread(plFpsMovementState::Idle, false, 5.0f), 3.0f, 0.0001f), "bloom is capped at max bloom");

    plRandom rng;
    rng.Initialize(7);

    float fWorst = 0.0f;
    float fSum = 0.0f;
    const plUInt32 uiSamples = 20000;
    const plVec3 vForward(0.3f, 0.9f, -0.2f);

    for (plUInt32 i = 0; i < uiSamples; ++i)
    {
      const plVec3 vDir = plFpsFireMode::ApplySpread(vForward.GetNormalized(), 3.0f, rng);
      const float fAngle = vDir.GetAngleBetween(vForward.GetNormalized()).GetDegree();
      fWorst = plMath::Max(fWorst, fAngle);
      fSum += fAngle;
    }

    Check(fWorst <= 3.001f, "spread never leaves its cone (worst degrees)", fWorst);
    Check(fSum / uiSamples < 1.7f, "shots cluster toward the centre (mean degrees)", fSum / uiSamples);
    Check(plFpsFireMode::ApplySpread(plVec3(1, 0, 0), 0.0f, rng) == plVec3(1, 0, 0), "zero spread is exact");
  }

  void TestRecoil()
  {
    plFpsWeaponData data;
    Check(data.GetRecoil(5) == plVec2(0.0f, 0.6f), "no pattern kicks straight up");

    data.m_RecoilPattern.PushBack(plVec2(0.0f, 1.0f));
    data.m_RecoilPattern.PushBack(plVec2(0.2f, 0.8f));
    Check(data.GetRecoil(0) == plVec2(0.0f, 1.0f), "first shot uses the first entry");
    Check(data.GetRecoil(40) == plVec2(0.2f, 0.8f), "the last entry repeats");

    data.m_fRoundsPerMinute = 600.0f;
    Check(plMath::IsEqual(data.GetShotInterval(), 0.1f, 0.0001f), "600 rpm is a shot every 0.1 s", data.GetShotInterval());
  }

  //////////////////////////////////////////////////////////////////////////
  // Components in a real world (no physics)

  struct EventLog
  {
    plUInt32 m_uiDamaged = 0;
    plUInt32 m_uiDied = 0;
    plUInt32 m_uiRevived = 0;
    plEnum<plFpsHitZone> m_LastZone;

    void OnEvent(const plFpsGameEvent& e)
    {
      if (e.m_Type == plFpsGameEvent::Type::Damaged)
      {
        ++m_uiDamaged;
        m_LastZone = e.m_Zone;
      }
      else if (e.m_Type == plFpsGameEvent::Type::Died)
        ++m_uiDied;
      else if (e.m_Type == plFpsGameEvent::Type::Revived)
        ++m_uiRevived;
    }
  };

  plGameObject* CreateObject(plWorld& world, const char* szName, plGameObject* pParent = nullptr)
  {
    plGameObjectDesc desc;
    desc.m_sName.Assign(szName);
    desc.m_bDynamic = true;
    if (pParent)
      desc.m_hParent = pParent->GetHandle();

    plGameObject* pObject = nullptr;
    world.CreateObject(desc, pObject);
    return pObject;
  }

  void TestHealthInWorld()
  {
    plWorldDesc desc("FpsHealthTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());

    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plFpsWorldModule* pModule = world.GetOrCreateModule<plFpsWorldModule>();
    EventLog log;
    pModule->m_Events.AddEventHandler(plMakeDelegate(&EventLog::OnEvent, &log));

    plGameObject* pEnemy = CreateObject(world, "Enemy");
    plGameObject* pHead = CreateObject(world, "mixamorig:Head", pEnemy);
    plGameObject* pShooter = CreateObject(world, "Shooter");

    plFpsHealthComponent* pHealth = nullptr;
    plFpsHealthComponent::CreateComponent(pEnemy, pHealth);
    pHealth->m_fStartArmor = 0.0f;
    pHealth->m_fRegenRate = 50.0f;
    pHealth->m_RegenDelay = plTime::MakeFromSeconds(1.0);

    plFpsHitZoneComponent* pZones = nullptr;
    plFpsHitZoneComponent::CreateComponent(pEnemy, pZones);

    world.Update();
    Check(pHealth->GetHealth() == 100.0f, "health starts at Start Health", pHealth->GetHealth());

    // a headshot arrives as an event on the bone object and bubbles up to the health component
    plMsgFpsDamage msg;
    msg.m_fDamage = 20.0f;
    msg.m_sHitObjectName = pHead->GetName();
    msg.m_hInstigator = pShooter->GetHandle();
    pHead->SendEventMessage(msg, nullptr);

    Check(plMath::IsEqual(pHealth->GetHealth(), 60.0f, 0.001f), "headshot doubles damage", pHealth->GetHealth());
    Check(log.m_uiDamaged == 1 && log.m_LastZone == plFpsHitZone::Head, "damaged event reports the head zone");

    // a plain damage message from a projectile or area damage also lands
    plMsgDamage plain;
    plain.m_fDamage = 10.0;
    pEnemy->SendEventMessage(plain, nullptr);
    Check(plMath::IsEqual(pHealth->GetHealth(), 50.0f, 0.001f), "plMsgDamage is accepted as untyped damage", pHealth->GetHealth());

    // regeneration after the delay
    for (int i = 0; i < 90; ++i)
      world.Update();
    Check(pHealth->GetHealth() > 70.0f, "health regenerates after the delay", pHealth->GetHealth());

    // friendly fire rule from the game mode hook
    pModule->m_CanDamage = [&](const plGameObject*, const plGameObject* pInstigator) { return pInstigator != pShooter; };
    const float fBefore = pHealth->GetHealth();
    pHead->SendEventMessage(msg, nullptr);
    Check(pHealth->GetHealth() == fBefore, "the damage rule can block an instigator", pHealth->GetHealth());
    pModule->m_CanDamage = {};

    // killing
    msg.m_fDamage = 500.0f;
    pHead->SendEventMessage(msg, nullptr);
    Check(pHealth->IsDead() && pHealth->GetHealth() == 0.0f, "lethal damage kills");
    Check(log.m_uiDied == 1, "died event raised once", log.m_uiDied);

    pHead->SendEventMessage(msg, nullptr);
    Check(log.m_uiDied == 1 && log.m_uiDamaged == 3, "the dead take no more damage");
    Check(pHealth->Heal(50, 0) == 0.0f, "the dead cannot be healed");

    pHealth->Revive();
    Check(!pHealth->IsDead() && pHealth->GetHealth() == 100.0f && log.m_uiRevived == 1, "revive restores start health");

    // heal message caps at max
    pHealth->ApplyDamage(30.0f);
    plMsgFpsHeal heal;
    heal.m_fHealth = 100.0f;
    heal.m_fArmor = 25.0f;
    pEnemy->SendMessage(heal);
    Check(plMath::IsEqual(heal.m_fHealthAdded, 30.0f, 0.001f) && heal.m_fArmorAdded == 25.0f, "heal reports what it added, capped at max", heal.m_fHealthAdded);

    // invulnerability after spawning
    pHealth->m_SpawnInvulnerability = plTime::MakeFromSeconds(2.0);
    pHealth->Revive();
    pHealth->ApplyDamage(30.0f);
    Check(pHealth->GetHealth() == 100.0f, "spawn invulnerability ignores damage");

    pModule->m_Events.RemoveEventHandler(plMakeDelegate(&EventLog::OnEvent, &log));
  }

  void TestInventoryInWorld()
  {
    plWorldDesc desc("FpsInventoryTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.SetWorldSimulationEnabled(true);

    plGameObject* pPlayer = CreateObject(world, "Player");
    plFpsInventoryComponent* pInventory = nullptr;
    plFpsInventoryComponent::CreateComponent(pPlayer, pInventory);

    auto& item = pInventory->m_StartItems.ExpandAndGetRef();
    item.m_sName = "Grenade";
    item.m_uiAmount = 2;

    world.Update();

    Check(pInventory->GetItemCount("Grenade") == 2, "start items are given on simulation start");
    Check(pInventory->TakeItem("Grenade", 5) == 2 && pInventory->GetItemCount("Grenade") == 0, "taking more items than carried takes what is there");

    Check(pInventory->GiveAmmo("Rifle", 90) == 90, "ammo without a weapon has no cap");
    Check(pInventory->TakeAmmo("Rifle", 30) == 30 && pInventory->GetAmmo("Rifle") == 60, "taking ammo reduces the pool");
    Check(pInventory->TakeAmmo("Shells", 4) == 0, "an empty pool gives nothing");

    pInventory->GiveItem("RedKey", 1);

    plGameObject* pDoor = CreateObject(world, "Door");
    plFpsInteractableComponent* pInteractable = nullptr;
    plFpsInteractableComponent::CreateComponent(pDoor, pInteractable);
    pInteractable->m_sRequiredItem = "BlueKey";
    world.Update();

    Check(!pInteractable->Use(pPlayer->GetHandle()), "a locked interactable needs its item");
    pInteractable->m_sRequiredItem = "RedKey";
    pInteractable->m_bSingleUse = true;
    Check(pInteractable->Use(pPlayer->GetHandle()), "carrying the item unlocks it");
    Check(!pInteractable->IsUsable(), "single use is used up");
  }
  //////////////////////////////////////////////////////////////////////////
  // Pickups, game mode, HUD

  void TestPickupsInWorld()
  {
    plWorldDesc desc("FpsPickupTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plGameObject* pPlayerObject = CreateObject(world, "Player");
    plFpsActorComponent* pPlayer = nullptr;
    plFpsActorComponent::CreateComponent(pPlayerObject, pPlayer);
    plFpsHealthComponent* pHealth = nullptr;
    plFpsHealthComponent::CreateComponent(pPlayerObject, pHealth);
    plFpsInventoryComponent* pInventory = nullptr;
    plFpsInventoryComponent::CreateComponent(pPlayerObject, pInventory);

    auto makePickup = [&](const char* szName, plFpsPickupType::Enum type, const char* szItem, plUInt32 uiAmount, const plVec3& vPos, double fRespawn)
    {
      plGameObject* pObject = CreateObject(world, szName);
      pObject->SetGlobalPosition(vPos);
      CreateObject(world, "Visual", pObject);

      plFpsPickupComponent* pPickup = nullptr;
      plFpsPickupComponent::CreateComponent(pObject, pPickup);
      pPickup->m_Type = type;
      pPickup->m_sItem = szItem;
      pPickup->m_uiAmount = uiAmount;
      pPickup->m_RespawnTime = plTime::MakeFromSeconds(fRespawn);
      return pPickup;
    };

    plFpsPickupComponent* pMedkit = makePickup("Medkit", plFpsPickupType::Health, "", 25, plVec3(5, 0, 0), 1.0);
    plFpsPickupComponent* pAmmo = makePickup("Ammo", plFpsPickupType::Ammo, "Rifle", 60, plVec3(10, 0, 0), 0.0);

    world.Update();

    // full health: the medkit stays
    pPlayerObject->SetGlobalPosition(plVec3(5, 0, 0));
    world.Update();
    Check(pMedkit->IsAvailable(), "a full-health player leaves a medkit");

    pHealth->ApplyDamage(40.0f);
    world.Update();
    Check(!pMedkit->IsAvailable() && plMath::IsEqual(pHealth->GetHealth(), 85.0f, 0.01f), "a hurt player takes the medkit", pHealth->GetHealth());

    // step away, or the still-hurt player takes it again the moment it is back
    pPlayerObject->SetGlobalPosition(plVec3(-20, 0, 0));
    for (int i = 0; i < 70; ++i)
      world.Update();
    Check(pMedkit->IsAvailable(), "the medkit respawns after its respawn time");

    pPlayerObject->SetGlobalPosition(plVec3(10, 0, 0.5f));
    world.Update();
    world.Update();
    Check(pInventory->GetAmmo("Rifle") == 60, "walking over ammo fills the pool", pInventory->GetAmmo("Rifle"));
    Check(!pAmmo->IsAvailable(), "a pickup without respawn is used up");
  }

  void TestGameModeInWorld()
  {
    plWorldDesc desc("FpsGameModeTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plFpsWorldModule* pModule = world.GetOrCreateModule<plFpsWorldModule>();

    plGameObject* pSpawn = CreateObject(world, "Spawn");
    pSpawn->SetGlobalPosition(plVec3(20, 5, 0));
    plFpsSpawnPointComponent* pSpawnPoint = nullptr;
    plFpsSpawnPointComponent::CreateComponent(pSpawn, pSpawnPoint);

    plGameObject* pModeObject = CreateObject(world, "GameMode");
    plFpsGameModeComponent* pMode = nullptr;
    plFpsGameModeComponent::CreateComponent(pModeObject, pMode);
    pMode->m_Rules = plFpsGameRules::Deathmatch;
    pMode->m_uiScoreLimit = 2;
    pMode->m_RespawnDelay = plTime::MakeFromSeconds(0.5);

    plGameObject* pA = CreateObject(world, "Alice");
    plGameObject* pB = CreateObject(world, "Bob");
    plFpsActorComponent* pPlayerA = nullptr;
    plFpsActorComponent* pPlayerB = nullptr;
    plFpsActorComponent::CreateComponent(pA, pPlayerA);
    plFpsActorComponent::CreateComponent(pB, pPlayerB);
    pPlayerB->m_uiPlayerIndex = 1;
    plFpsHealthComponent* pHealthB = nullptr;
    plFpsHealthComponent::CreateComponent(pB, pHealthB);

    world.Update();
    world.Update();
    Check(pB->GetGlobalPosition().IsEqual(plVec3(20, 5, 0), 0.001f), "players are placed at a spawn point when the match starts");
    Check(pModule->FindPlayer(1) == pPlayerB, "players are found by index");

    // Alice kills Bob with a headshot
    plMsgFpsDamage msg;
    msg.m_fDamage = 500.0f;
    msg.m_hInstigator = pA->GetHandle();
    pB->SendEventMessage(msg, nullptr);
    Check(pHealthB->IsDead() && pPlayerA->m_iKills == 1 && pPlayerA->m_iScore == 100, "a kill gives the killer kill score", pPlayerA->m_iScore);
    Check(pPlayerB->m_iDeaths == 1, "the victim counts a death");

    pB->SetGlobalPosition(plVec3(-50, 0, 0));
    for (int i = 0; i < 40; ++i)
      world.Update();
    Check(!pHealthB->IsDead() && pB->GetGlobalPosition().IsEqual(plVec3(20, 5, 0), 0.001f), "the dead respawn at a spawn point after the delay");

    pB->SendEventMessage(msg, nullptr);
    Check(pMode->IsMatchOver(), "reaching the score limit ends the match");
    Check(pMode->GetObjectiveText() == "Alice wins", "the objective shows the winner");

    Check(pModule->CanDamage(pB, pA), "deathmatch: everyone can hurt everyone");

    // friendly fire: same team, team rules
    plFpsTeamDeathmatchMode tdm;
    Check(!tdm.CanDamage(pB, pA), "team mates cannot hurt each other without friendly fire");
    pB->SetTeamID(2);
    Check(tdm.CanDamage(pB, pA), "other teams can");
    Check(tdm.CanDamage(pA, pA), "you can hurt yourself");
  }

  void TestWavesInWorld()
  {
    plWorldDesc desc("FpsWavesTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plFpsWorldModule* pModule = world.GetOrCreateModule<plFpsWorldModule>();
    plUInt32 uiStarted = 0;
    plUInt32 uiCleared = 0;
    plUInt32 uiEnded = 0;
    auto handler = [&](const plFpsGameEvent& e)
    {
      uiStarted += e.m_Type == plFpsGameEvent::Type::WaveStarted;
      uiCleared += e.m_Type == plFpsGameEvent::Type::WaveCleared;
      uiEnded += e.m_Type == plFpsGameEvent::Type::MatchEnded;
    };
    auto id = pModule->m_Events.AddEventHandler(handler);

    plGameObject* pModeObject = CreateObject(world, "GameMode");
    plFpsGameModeComponent* pMode = nullptr;
    plFpsGameModeComponent::CreateComponent(pModeObject, pMode);
    pMode->m_Rules = plFpsGameRules::Waves;
    pMode->m_WaveDelay = plTime::MakeFromSeconds(0.25);
    pMode->m_Waves.SetCount(3); // no enemy prefab: each wave is empty and clears at once

    world.Update();
    Check(plStringView(pMode->GetObjectiveText()).StartsWith("Wave 1 in"), "before the first wave the HUD counts down");

    for (int i = 0; i < 120; ++i)
      world.Update();

    Check(uiStarted == 3 && uiCleared == 3, "three waves start and clear in order", uiCleared);
    Check(uiEnded == 1 && pMode->IsMatchOver(), "clearing the last wave ends the match");

    pModule->m_Events.RemoveEventHandler(id);
  }

  void TestHud()
  {
    // 3 degrees of spread at a 60 degree vertical field of view on 1080 lines
    const float fPx = plFpsHudComponent::SpreadToPixels(3.0f, 60.0f);
    Check(plMath::IsEqual(fPx, 49.04f, 0.1f), "spread converts to crosshair pixels", fPx);
    Check(plFpsHudComponent::SpreadToPixels(0.0f, 60.0f) == 0.0f, "no spread, no gap");
    Check(plFpsHudComponent::SpreadToPixels(3.0f, 40.0f) > fPx, "a narrower field of view (aiming) shows the same spread bigger");
  }
} // namespace

void RunToolsTestsA(void (*check)(bool, const char*, double)); // Tests/FpsTest/ToolsTestA.cpp
void RunToolsTestsB(void (*check)(bool, const char*, double)); // Tests/FpsTest/ToolsTestB.cpp
void RunMovementTests(void (*check)(bool, const char*, double)); // Tests/FpsTest/MovementTest.cpp
void RunMenuTests(void (*check)(bool, const char*, double));     // Tests/FpsTest/MenuTest.cpp
void RunGameModeTests(void (*check)(bool, const char*, double)); // Tests/FpsTest/GameModeTest.cpp
void RunComponentUxTests(void (*check)(bool, const char*, double)); // Tests/FpsTest/ComponentUxTest.cpp
void RunPlanPhaseTests(void (*check)(bool, const char*, double));   // Tests/FpsTest/PlanPhaseTests.cpp
void RunAiNavigationTests(void (*check)(bool, const char*, double)); // Tests/FpsTest/AiNavigationTest.cpp
void RunBuildingBlocksTests(void (*check)(bool, const char*, double)); // Tests/FpsTest/BuildingBlocksTest.cpp
void RunStarterControllerTests(void (*check)(bool, const char*, double)); // Tests/FpsTest/StarterControllerTest.cpp
void RunAiBlocksTests(void (*check)(bool, const char*, double));          // Tests/FpsTest/AiBlocksTest.cpp

namespace
{
  /// This test runs headless, often while someone uses the machine: an assertion is printed and fails the run, it
  /// never opens a dialog.
  bool PrintAssertAndExit(const char* szSourceFile, plUInt32 uiLine, const char* szFunction, const char* szExpression, const char* szAssertMsg)
  {
    std::printf("\nFAIL  assertion in %s (%s:%u)\n      %s\n      %s\n", szFunction, szSourceFile, uiLine, szExpression, szAssertMsg);
    std::fflush(stdout);
    std::_Exit(3);
    return false;
  }
} // namespace

int main(int argc, const char** argv)
{
  PL_IGNORE_UNUSED(argc);
  PL_IGNORE_UNUSED(argv);

  plSetAssertHandler(PrintAssertAndExit);

  // unbuffered: a crash leaves the last check passed in the log, followed by its call stack
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  plCrashHandler::SetCrashHandler(&plCrashHandler_WriteMiniDump::g_Instance);

  plStartup::StartupCoreSystems();

  TestFalloff();
  TestDamagePipeline();
  TestHitZones();
  TestSpread();
  TestRecoil();
  TestHealthInWorld();
  TestInventoryInWorld();
  TestPickupsInWorld();
  TestGameModeInWorld();
  TestWavesInWorld();
  TestHud();
  RunToolsTestsA(Check);
  RunToolsTestsB(Check);
  RunMovementTests(Check);
  RunMenuTests(Check);
  RunGameModeTests(Check);
  RunComponentUxTests(Check);
  RunPlanPhaseTests(Check);
  RunAiNavigationTests(Check);
  RunBuildingBlocksTests(Check);
  RunStarterControllerTests(Check);
  RunAiBlocksTests(Check);

  std::printf("\n%u checks, %u failed\n", s_uiChecks, s_uiFailures);

  plStartup::ShutdownCoreSystems();
  return static_cast<int>(s_uiFailures);
}
