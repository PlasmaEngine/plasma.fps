#include <FpsTest/FpsTestPCH.h>

#include <Core/World/World.h>
#include <Foundation/IO/MemoryStream.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsDamage.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Damage/FpsHitZoneComponent.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>

// The editor tools' maths (Waves editor, Damage Trace panel) is UI free; the program compiles those files directly.
#include <EditorPluginFps/DamageTrace/FpsDamageWhatIf.cpp>
#include <EditorPluginFps/WavesEditor/FpsWaveTimeline.cpp>

// Checks for the Waves editor's timeline simulation and spawn check and the Damage Trace panel's records and what-if.

namespace ToolsTestB
{
  using CheckFunc = void (*)(bool, const char*, double);

  plGameObject* CreateTestObject(plWorld& world, const char* szName, plGameObject* pParent = nullptr)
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

  plFpsWaveTimelineSettings MakeWaves(plUInt32 uiWaves, plUInt32 uiCount)
  {
    plFpsWaveTimelineSettings s;
    s.m_Waves.SetCount(uiWaves);
    for (plFpsWave& w : s.m_Waves)
    {
      w.m_sEnemyPrefab = "Enemy";
      w.m_uiCount = uiCount;
    }
    return s;
  }

  void TestWaveTimeline(CheckFunc check)
  {
    // one wave of 3, plenty of room: spawns are Spawn Interval apart from the wave start
    {
      plFpsWaveTimelineSettings s = MakeWaves(1, 3);
      s.m_fWaveDelay = 2.0;
      s.m_fSpawnInterval = 0.5;
      s.m_fKillInterval = 1.0;

      plFpsWaveTimeline tl;
      plFpsWaveSimulation::Simulate(s, tl);

      check(tl.m_Objectives.GetCount() > 0 && tl.m_Objectives[0].m_sText == "Wave 1 in 2", "waves: the HUD counts down to the first wave", 0);
      check(plMath::IsEqual(tl.m_Waves[0].m_fStart, 2.0, 1e-6), "waves: the first wave starts after Wave Delay", tl.m_Waves[0].m_fStart);
      check(tl.m_Enemies.GetCount() == 3, "waves: every enemy of the wave spawns", tl.m_Enemies.GetCount());
      check(tl.m_Enemies.GetCount() == 3 && plMath::IsEqual(tl.m_Enemies[1].m_fSpawn - tl.m_Enemies[0].m_fSpawn, 0.5, 1e-6), "waves: spawns are Spawn Interval apart", tl.m_Enemies.GetCount() == 3 ? tl.m_Enemies[1].m_fSpawn - tl.m_Enemies[0].m_fSpawn : 0.0);
      check(tl.m_bMatchOver && tl.m_sResult == "All waves cleared", "waves: killing everything clears the match", tl.m_fEnd);
      check(tl.GetObjectiveAt(tl.m_fEnd) == "All waves cleared", "waves: the last objective is the result", 0);
      check(tl.m_Held.IsEmpty(), "waves: nothing is held back below Max Alive", tl.m_Held.GetCount());

      bool bFormat = false;
      for (const auto& o : tl.m_Objectives)
        bFormat |= o.m_sText == "Wave 1 / 1  -  3 left";
      check(bFormat, "waves: the objective uses the runtime's 'Wave N / M  -  K left' format", 0);
    }

    // Max Alive holds spawns back; the peak never passes it
    {
      plFpsWaveTimelineSettings s = MakeWaves(2, 10);
      s.m_fWaveDelay = 1.0;
      s.m_fSpawnInterval = 0.25;
      s.m_uiMaxAlive = 3;
      s.m_fKillInterval = 2.0;

      plFpsWaveTimeline tl;
      plFpsWaveSimulation::Simulate(s, tl);

      check(tl.m_uiPeakAlive == 3, "waves: Max Alive caps the enemies alive", tl.m_uiPeakAlive);
      check(!tl.m_Held.IsEmpty() && tl.GetHeldSeconds() > 1.0, "waves: spawns held back by Max Alive are recorded", tl.GetHeldSeconds());
      check(tl.m_Waves[1].m_fStart > tl.m_Waves[0].m_fEnd && plMath::IsEqual(tl.m_Waves[1].m_fStart - tl.m_Waves[0].m_fEnd, 1.0, 1e-6), "waves: the next wave starts Wave Delay after the last one is cleared", tl.m_Waves[1].m_fStart - tl.m_Waves[0].m_fEnd);

      bool bCountdown = false;
      for (const auto& o : tl.m_Objectives)
        bCountdown |= o.m_sText == "Wave 2 in 1";
      check(bCountdown, "waves: between waves the HUD counts down to the next", 0);

      // a constant kill rate sets the pace: 20 kills, 2 s apart, after the first spawn
      check(tl.m_bMatchOver && tl.m_fEnd > 40.0 && tl.m_fEnd < 46.0, "waves: the match lasts about kills x kill interval", tl.m_fEnd);
    }

    // a time limit ends the match with the runtime's result text
    {
      plFpsWaveTimelineSettings s = MakeWaves(1, 50);
      s.m_fKillInterval = 5.0;
      s.m_fTimeLimit = 10.0;

      plFpsWaveTimeline tl;
      plFpsWaveSimulation::Simulate(s, tl);
      check(tl.m_bMatchOver && tl.m_sResult == "Out of time" && plMath::IsEqual(tl.m_fEnd, 10.0, 0.06), "waves: Time Limit ends the match 'Out of time'", tl.m_fEnd);
    }

    // no spawn point for enemies: the waves spawn nothing and clear at once, as at runtime
    {
      plFpsWaveTimelineSettings s = MakeWaves(2, 5);
      s.m_uiEnemySpawnPoints = 0;

      plFpsWaveTimeline tl;
      plFpsWaveSimulation::Simulate(s, tl);
      check(tl.m_bNoEnemySpawnPoint && tl.m_Enemies.IsEmpty() && tl.m_bMatchOver, "waves: without an enemy spawn point nothing spawns", tl.m_fEnd);
    }

    // other rules do not use the waves
    {
      plFpsWaveTimelineSettings s = MakeWaves(2, 5);
      s.m_Rules = plFpsGameRules::Deathmatch;

      plFpsWaveTimeline tl;
      plFpsWaveSimulation::Simulate(s, tl);
      check(tl.m_bWavesUnused && tl.m_Samples.IsEmpty(), "waves: Deathmatch rules leave the waves unused", 0);
    }

    // nobody kills: the simulation stops at its limit instead of running forever
    {
      plFpsWaveTimelineSettings s = MakeWaves(1, 4);
      s.m_fKillInterval = 0.0;
      s.m_fMaxDuration = 30.0;

      plFpsWaveTimeline tl;
      plFpsWaveSimulation::Simulate(s, tl);
      check(tl.m_bCutOff && !tl.m_bMatchOver && tl.GetAliveAt(29.0) == 4, "waves: without kills the simulation is cut off at its limit", tl.m_fEnd);
    }
  }

  void TestTimelineMatchesRuntime(CheckFunc check)
  {
    // empty-prefab waves run the real game mode without assets; the simulation must show the same objective lines
    plWorldDesc desc("FpsToolsWavesTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plGameObject* pModeObject = CreateTestObject(world, "GameMode");
    plFpsGameModeComponent* pMode = nullptr;
    plFpsGameModeComponent::CreateComponent(pModeObject, pMode);
    pMode->m_Rules = plFpsGameRules::Waves;
    pMode->m_WaveDelay = plTime::MakeFromSeconds(1.5);
    pMode->m_Waves.SetCount(3);

    plDynamicArray<plString> runtime;
    for (int i = 0; i < 600 && !pMode->IsMatchOver(); ++i)
    {
      world.Update();

      plString sText = pMode->GetObjectiveText();
      if (runtime.IsEmpty() || runtime.PeekBack() != sText)
        runtime.PushBack(sText);
    }

    plFpsWaveTimelineSettings s;
    s.m_Waves = pMode->m_Waves;
    s.m_fWaveDelay = 1.5;
    s.m_fStep = 1.0 / 60.0;

    plFpsWaveTimeline tl;
    plFpsWaveSimulation::Simulate(s, tl);

    bool bSame = runtime.GetCount() == tl.m_Objectives.GetCount();
    for (plUInt32 i = 0; bSame && i < runtime.GetCount(); ++i)
      bSame = runtime[i] == tl.m_Objectives[i].m_sText;

    check(bSame, "waves: the simulation shows the runtime's objective lines in the same order", runtime.GetCount());

    if (!bSame)
    {
      for (const plString& sText : runtime)
        std::printf("    runtime: '%s'\n", sText.GetData());
      for (const auto& o : tl.m_Objectives)
        std::printf("    simulated %.3f: '%s'\n", o.m_fTime, o.m_sText.GetData());
    }
  }

  void TestSpawnCheck(CheckFunc check)
  {
    plFpsSpawnPointInfo points[4];
    points[0].m_vPosition = plVec3(0, 0, 0);
    points[0].m_Use = plFpsSpawnUse::Players;
    points[1].m_vPosition = plVec3(40, 0, 0);
    points[1].m_Use = plFpsSpawnUse::Enemies;
    points[2].m_vPosition = plVec3(8, 6, 0);
    points[2].m_Use = plFpsSpawnUse::Enemies;
    points[3].m_vPosition = plVec3(2, 0, 0);
    points[3].m_Use = plFpsSpawnUse::Players;

    plDynamicArray<plFpsSpawnDistance> d;
    plFpsSpawnCheck::Compute(plMakeArrayPtr(points), plFpsSpawnCheck::DefaultMinDistance, d);

    check(d[0].m_iNearest == 2 && plMath::IsEqual(d[0].m_fDistance, 10.0f, 0.001f), "spawns: a player spawn measures to the nearest enemy spawn", d[0].m_fDistance);
    check(d[0].m_bTooClose && d[2].m_bTooClose, "spawns: an enemy spawn 10 m from a player spawn is too close", d[2].m_fDistance);
    check(!d[1].m_bTooClose && d[1].m_iNearest == 3, "spawns: an enemy spawn 38 m away is fine", d[1].m_fDistance);
    check(d[3].m_iNearest != 0, "spawns: player spawns ignore each other", d[3].m_iNearest);

    // a Both spawn measures to every other point; alone it has nothing to measure against
    points[0].m_Use = plFpsSpawnUse::Both;
    plFpsSpawnCheck::Compute(plMakeArrayPtr(points, 1), plFpsSpawnCheck::DefaultMinDistance, d);
    check(d[0].m_iNearest == -1 && !d[0].m_bTooClose, "spawns: a lone spawn point has no warning", 0);
  }

  plFpsDamageRecord MakeRecord()
  {
    // a rifle head shot at 31.8 m on a Grunt with 50 armour (the mockup's hit)
    plFpsDamageRecord r;
    r.m_uiId = 7;
    r.m_Time = plTime::MakeFromSeconds(12.67);
    r.m_sTarget = "Grunt_02";
    r.m_sInstigator = "Player_1";
    r.m_Input.m_fBaseDamage = 28.0f;
    r.m_Input.m_bUseFalloff = true;
    r.m_Input.m_fDistance = 31.8f;
    r.m_Input.m_fFalloffStart = 20.0f;
    r.m_Input.m_fFalloffEnd = 55.0f;
    r.m_Input.m_fFalloffMinFraction = 0.6f;
    r.m_Input.m_Zone = plFpsHitZone::Head;
    r.m_Input.m_fZoneMultiplier = 2.0f;
    r.m_Input.m_fArmorAbsorb = 0.6f;
    r.m_Input.m_fArmor = 50.0f;
    r.m_Input.m_sDamageSource = "Assault Rifle";
    r.m_Input.m_sDamageTypeName = "Ballistic";
    r.m_Input.m_sZoneSource = "mixamorig:Head";
    r.m_Result = plFpsDamage::Compute(r.m_Input, &r.m_Trace);
    r.m_DamageType.m_sId = "{ballistic}";
    r.m_DamageType.m_sDisplayName = "Ballistic";
    r.m_bHasHitZones = true;
    r.m_ZoneMultipliers[plFpsHitZone::Head] = 2.0f;
    r.m_ZoneMultipliers[plFpsHitZone::Leg] = 0.7f;
    r.m_ResistanceTypes.PushBack("{explosive}");
    r.m_ResistanceMultipliers.PushBack(0.7f);
    r.m_fHealthBefore = 100.0f;
    r.m_fHealthAfter = 100.0f - r.m_Result.m_fHealthDamage;
    r.m_fStartHealth = 100.0f;
    r.m_fStartArmor = 50.0f;
    return r;
  }

  void TestWhatIf(CheckFunc check)
  {
    const plFpsDamageRecord rec = MakeRecord();

    {
      plFpsDamageWhatIf none;
      const plFpsDamageResult res = plFpsDamage::Compute(plFpsDamageWhatIfMath::MakeInput(rec, none));
      check(plMath::IsEqual(res.m_fHealthDamage, rec.m_Result.m_fHealthDamage, 0.0001f), "what if: without changes the hit recomputes to what happened", res.m_fHealthDamage);
    }

    {
      plFpsDamageWhatIf w;
      w.m_bDistance = true;
      w.m_fDistance = 10.0f;
      w.m_bArmor = true;
      w.m_fArmor = 0.0f;
      const plFpsDamageResult res = plFpsDamage::Compute(plFpsDamageWhatIfMath::MakeInput(rec, w));
      check(plMath::IsEqual(res.m_fHealthDamage, 56.0f, 0.001f), "what if: at 10 m without armour a head shot does 28 x 2", res.m_fHealthDamage);
      check(plFpsDamageWhatIfMath::HitsToKill(rec, w) == 2, "what if: hits to kill follow the what-if", plFpsDamageWhatIfMath::HitsToKill(rec, w));
    }

    {
      plFpsDamageWhatIf w;
      w.m_bZone = true;
      w.m_Zone = plFpsHitZone::Leg;
      const plFpsDamageInput in = plFpsDamageWhatIfMath::MakeInput(rec, w);
      check(in.m_fZoneMultiplier == 0.7f && in.m_sZoneSource == "what if", "what if: another zone takes the target's multiplier for it", in.m_fZoneMultiplier);
    }

    {
      plFpsDamageWhatIf w;
      w.m_bDamageType = true;
      w.m_DamageType.m_sId = "{explosive}";
      w.m_DamageType.m_sDisplayName = "Explosive";
      w.m_DamageType.m_fArmorAbsorb = 0.5f;
      w.m_DamageType.m_fArmorPenetration = 0.2f;
      w.m_DamageType.m_bUsesFalloff = false;
      w.m_DamageType.m_bUsesHitZones = false;
      const plFpsDamageInput in = plFpsDamageWhatIfMath::MakeInput(rec, w);
      check(!in.m_bUseFalloff && in.m_fZoneMultiplier == 1.0f && in.m_Zone == plFpsHitZone::Body, "what if: an explosive type skips falloff and hit zones", in.m_fZoneMultiplier);
      check(in.m_fResistance == 0.7f && in.m_fArmorAbsorb == 0.5f && in.m_fArmorPenetration == 0.2f, "what if: the type brings its armour rules and the target's resistance", in.m_fResistance);

      // 28 x 0.7 = 19.6; armour takes 19.6 x 0.5 x 0.8 = 7.84
      const plFpsDamageResult res = plFpsDamage::Compute(in);
      check(plMath::IsEqual(res.m_fHealthDamage, 11.76f, 0.001f), "what if: explosive damage on the Grunt", res.m_fHealthDamage);
    }

    {
      plFpsDamageRecord second = MakeRecord();
      second.m_DamageType.m_sId = "{fire}";
      const plFpsDamageRecord* records[] = {&rec, &second, &rec};
      plDynamicArray<plFpsDamageTypeInfo> types;
      plFpsDamageWhatIfMath::CollectDamageTypes(plMakeArrayPtr(records), types);
      check(types.GetCount() == 3 && types[0].m_sId.IsEmpty() && types[1].m_sId == "{ballistic}", "what if: the damage types on offer are untyped plus each recorded type once", types.GetCount());
    }

    {
      plDefaultMemoryStreamStorage storage;
      plMemoryStreamWriter writer(&storage);
      rec.Write(writer);

      plMemoryStreamReader reader(&storage);
      plFpsDamageRecord copy;
      const bool bRead = copy.Read(reader).Succeeded();
      check(bRead && copy.m_uiId == 7 && copy.m_sTarget == "Grunt_02" && copy.m_Trace.m_Steps.GetCount() == rec.m_Trace.m_Steps.GetCount() && copy.m_Input.m_Zone == plFpsHitZone::Head && copy.m_ZoneMultipliers[plFpsHitZone::Leg] == 0.7f && copy.GetResistance("{explosive}") == 0.7f,
        "records: a damage record survives the trip to the editor", copy.m_Trace.m_Steps.GetCount());
    }
  }

  void TestRecordsInWorld(CheckFunc check)
  {
    plWorldDesc desc("FpsToolsRecordTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plFpsWorldModule* pModule = world.GetOrCreateModule<plFpsWorldModule>();

    plGameObject* pEnemy = CreateTestObject(world, "Enemy");
    plGameObject* pHead = CreateTestObject(world, "mixamorig:Head", pEnemy);
    plGameObject* pShooter = CreateTestObject(world, "Shooter");

    plFpsHealthComponent* pHealth = nullptr;
    plFpsHealthComponent::CreateComponent(pEnemy, pHealth);
    pHealth->m_fStartArmor = 20.0f;

    plFpsHitZoneComponent* pZones = nullptr;
    plFpsHitZoneComponent::CreateComponent(pEnemy, pZones);

    world.Update();

    plMsgFpsDamage msg;
    msg.m_fDamage = 20.0f;
    msg.m_sHitObjectName = pHead->GetName();
    msg.m_hInstigator = pShooter->GetHandle();

    // without the cvar or a request nothing is recorded
    pHead->SendEventMessage(msg, nullptr);
    check(pModule->GetDamageRecords().IsEmpty(), "records: hits are not recorded unless asked", pModule->GetDamageRecords().GetCount());

    plFpsWorldModule::RequestDamageRecording(plTime::MakeFromSeconds(5.0));
    pHead->SendEventMessage(msg, nullptr);
    msg.m_fDamage = 500.0f;
    pHead->SendEventMessage(msg, nullptr);
    plFpsWorldModule::RequestDamageRecording(plTime::MakeZero());

    const auto& records = pModule->GetDamageRecords();
    check(records.GetCount() == 2, "records: a tool's request records hits", records.GetCount());

    if (records.GetCount() == 2)
    {
      const plFpsDamageRecord& a = records[0];
      const plFpsDamageRecord& b = records[1];
      check(b.m_uiId == a.m_uiId + 1 && a.m_uiId >= 1, "records: ids count up", b.m_uiId);
      check(a.m_Input.m_Zone == plFpsHitZone::Head && a.m_bHasHitZones && a.m_ZoneMultipliers[plFpsHitZone::Head] == pZones->m_fHeadMultiplier, "records: the input and the target's zone multipliers are kept", a.m_Input.m_fZoneMultiplier);
      check(plMath::IsEqual(a.m_fHealthBefore - a.m_fHealthAfter, a.m_Result.m_fHealthDamage, 0.001f) && a.m_sInstigator == "Shooter", "records: health before and after match the result", a.m_Result.m_fHealthDamage);
      check(b.m_bKilled && !a.m_bKilled && b.m_fHealthAfter == 0.0f, "records: the killing hit is marked", b.m_fHealthAfter);

      plFpsDamageWhatIf none;
      const plFpsDamageResult res = plFpsDamage::Compute(plFpsDamageWhatIfMath::MakeInput(a, none));
      check(plMath::IsEqual(res.m_fHealthDamage, a.m_Result.m_fHealthDamage, 0.0001f), "records: a recorded hit recomputes to the same damage", res.m_fHealthDamage);
    }
  }
  void TestLevelMap(CheckFunc check)
  {
    // about ten squares across, from the 1-2-3-4-5-6-8 series
    check(plFpsLevelMap::ChooseGridStep(60.0f) == 6.0f, "level map: 60 m gets 6 m squares", plFpsLevelMap::ChooseGridStep(60.0f));
    check(plFpsLevelMap::ChooseGridStep(40.0f) == 4.0f, "level map: 40 m gets 4 m squares", plFpsLevelMap::ChooseGridStep(40.0f));
    check(plFpsLevelMap::ChooseGridStep(130.0f) == 15.0f, "level map: 130 m gets 15 m squares", plFpsLevelMap::ChooseGridStep(130.0f));
    check(plFpsLevelMap::ChooseGridStep(3.0f) == 1.0f, "level map: squares are never below 1 m", plFpsLevelMap::ChooseGridStep(3.0f));

    // the level fills the map: the tighter axis decides
    const float fScale = plFpsLevelMap::FitScale(plVec2(-30, -20), plVec2(30, 20), plVec2(600, 400), 0.0f);
    check(plMath::IsEqual(fScale, 10.0f, 0.001f), "level map: 60 x 40 m fits 600 x 400 at 10 px/m", fScale);
    const float fSmall = plFpsLevelMap::FitScale(plVec2(0, 0), plVec2(2, 2), plVec2(200, 200), 0.0f);
    check(plMath::IsEqual(fSmall, 20.0f, 0.001f), "level map: tiny areas count as 10 m", fSmall);

    check(plFpsLevelMap::FormatScale(plVec2(60.2f, 39.8f), 6.0f) == "60 x 40 m \xC2\xB7 1 square = 6 m", "level map: the scale caption", 0);

    // a box rotated 90 degrees about Z, moved up: corners swap axes, heights follow
    plTransform t = plTransform::MakeIdentity();
    t.m_vPosition = plVec3(10, 0, 1);
    t.m_qRotation = plQuat::MakeFromAxisAndAngle(plVec3::MakeAxisZ(), plAngle::MakeFromDegree(90));
    const plFpsLevelBox box = plFpsLevelMap::MakeBox(t, plVec3(1, 0.5f, 0), plVec3(1, 0.5f, 2));
    float fMinX = 1e9f, fMaxX = -1e9f;
    for (const plVec2& v : box.m_vCorners)
    {
      fMinX = plMath::Min(fMinX, v.x);
      fMaxX = plMath::Max(fMaxX, v.x);
    }
    check(plMath::IsEqual(fMaxX - fMinX, 1.0f, 0.001f) && plMath::IsEqual(box.m_fBottom, 1.0f, 0.001f) && plMath::IsEqual(box.m_fTop, 3.0f, 0.001f), "level map: a rotated box's footprint and height range", fMaxX - fMinX);

    // kinds: walls stand 1.8 m above the ground, a thick slab under the ground is floor
    plFpsLevelBox slab;
    slab.m_fBottom = -2.0f;
    slab.m_fTop = 0.0f;
    check(slab.GetKind(0.1f) == plFpsLevelBox::Kind::Floor, "level map: a thick ground slab is floor", slab.m_fTop);
    plFpsLevelBox crate;
    crate.m_fBottom = 0.0f;
    crate.m_fTop = 1.0f;
    check(crate.GetKind(0.0f) == plFpsLevelBox::Kind::Obstacle, "level map: a 1 m crate is an obstacle", crate.m_fTop);
    plFpsLevelBox wall;
    wall.m_fBottom = 0.0f;
    wall.m_fTop = 3.0f;
    check(wall.GetKind(0.0f) == plFpsLevelBox::Kind::Wall, "level map: a 3 m wall is a wall", wall.m_fTop);
  }

  void TestDamageTraceDisplay(CheckFunc check)
  {
    using namespace plFpsDamageTraceDisplay;

    check(GetMarkerOpacity(1.0, 5.0, false) == 1.0f, "trace view: a new marker shows fully", GetMarkerOpacity(1.0, 5.0, false));
    check(plMath::IsEqual(GetMarkerOpacity(4.0, 5.0, false), 0.5f, 0.001f), "trace view: markers fade over the last 40 %", GetMarkerOpacity(4.0, 5.0, false));
    check(GetMarkerOpacity(6.0, 5.0, false) == 0.0f, "trace view: old markers are gone", GetMarkerOpacity(6.0, 5.0, false));
    check(GetMarkerOpacity(60.0, 5.0, true) == 1.0f, "trace view: the selected hit stays", GetMarkerOpacity(60.0, 5.0, true));

    check(FormatMarkerLabel(28.37f, false) == "-28.4", "trace view: the marker label", 0);
    check(FormatMarkerLabel(12.0f, true) == "-12.0 KILL", "trace view: the killing hit's label", 0);
    check(FormatHitCount(9, 2) == "9 hits - 2 kills" && FormatHitCount(1, 1) == "1 hit - 1 kill", "trace view: the hit count", 0);
    check(GetZoneOpacity(2.0f) > GetZoneOpacity(1.0f) && GetZoneOpacity(1.0f) > GetZoneOpacity(0.7f), "trace view: stronger zones outline stronger", GetZoneOpacity(2.0f));
  }
} // namespace ToolsTestB

void RunToolsTestsB(void (*check)(bool, const char*, double))
{
  ToolsTestB::TestLevelMap(check);
  ToolsTestB::TestDamageTraceDisplay(check);
  ToolsTestB::TestWaveTimeline(check);
  ToolsTestB::TestTimelineMatchesRuntime(check);
  ToolsTestB::TestSpawnCheck(check);
  ToolsTestB::TestWhatIf(check);
  ToolsTestB::TestRecordsInWorld(check);
}
