#include <FpsTest/FpsTestPCH.h>

#include <Core/ResourceManager/ResourceManager.h>
#include <Core/ResourceManager/ResourceTypeLoader.h>
#include <Core/World/World.h>
#include <Foundation/Configuration/CVar.h>
#include <Foundation/IO/MemoryStream.h>
#include <Foundation/Serialization/BinarySerializer.h>
#include <Foundation/Serialization/RttiConverter.h>
#include <Foundation/Utilities/AssetFileHeader.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/GameMode/FpsGameModeComponent.h>
#include <FpsPlugin/GameMode/FpsGameModeData.h>
#include <FpsPlugin/GameMode/FpsGameSession.h>
#include <FpsPlugin/GameMode/FpsLevelComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>

// The game session, Game Mode assets with Based On, and the rules of the built-in modes, in real worlds. The assets
// come from memory: a resource loader serves plFpsGameModeData objects the test builds.

namespace
{
  using CheckFunc = void (*)(bool, const char*, double);

  /// Serves Game Mode assets by resource id from objects the test owns.
  class ModeAssetLoader : public plResourceTypeLoader
  {
  public:
    plMap<plString, const plFpsGameModeData*> m_Assets;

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
      context.RegisterObject(plUuid::MakeUuid(), plGetStaticRTTI<plFpsGameModeData>(), const_cast<plFpsGameModeData*>(it.Value()));
      conv.AddObjectToGraph(plGetStaticRTTI<plFpsGameModeData>(), const_cast<plFpsGameModeData*>(it.Value()), "root");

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

  /// Installs the loader for the scope of a test and forgets the session and the loaded assets afterwards.
  struct AssetScope
  {
    ModeAssetLoader m_Loader;

    AssetScope()
    {
      plFpsGameSession::Get().Reset();
      plResourceManager::SetResourceTypeLoader<plFpsGameModeDataResource>(&m_Loader);
    }

    ~AssetScope()
    {
      plFpsGameSession::Get().Reset();
      plResourceManager::FreeAllUnusedResources();
      plResourceManager::SetResourceTypeLoader<plFpsGameModeDataResource>(nullptr);
    }
  };

  template <typename MODE>
  MODE* SetMode(plFpsGameModeData& data)
  {
    MODE* pMode = PL_DEFAULT_NEW(MODE);
    data.m_pMode = pMode;
    return pMode;
  }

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
    plWorldDesc m_Desc{"FpsGameModeTest"};
    plWorld m_World{m_Desc};

    TestWorld()
    {
      m_World.GetWriteMarker().Lock();
      m_World.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
      m_World.SetWorldSimulationEnabled(true);
    }

    ~TestWorld() { m_World.GetWriteMarker().Unlock(); }

    void Update(int iFrames = 1)
    {
      for (int i = 0; i < iFrames; ++i)
        m_World.Update();
    }

    plFpsLevelComponent* AddLevel(plStringView sOverride, std::initializer_list<const char*> supported = {})
    {
      plFpsLevelComponent* pLevel = nullptr;
      plFpsLevelComponent::CreateComponent(CreateObject(m_World, "Level"), pLevel);
      pLevel->m_sGameModeOverride = sOverride;
      for (const char* sz : supported)
        pLevel->m_SupportedModes.PushBack(sz);
      return pLevel;
    }

    plFpsPlayerComponent* AddPlayer(const char* szName, plUInt8 uiIndex, plFpsHealthComponent** out_pHealth = nullptr)
    {
      plGameObject* pObject = CreateObject(m_World, szName);
      plFpsPlayerComponent* pPlayer = nullptr;
      plFpsPlayerComponent::CreateComponent(pObject, pPlayer);
      pPlayer->m_uiPlayerIndex = uiIndex;

      plFpsHealthComponent* pHealth = nullptr;
      plFpsHealthComponent::CreateComponent(pObject, pHealth);
      if (out_pHealth)
        *out_pHealth = pHealth;
      return pPlayer;
    }

    void Kill(plFpsPlayerComponent* pVictim, plFpsPlayerComponent* pKiller)
    {
      plMsgFpsDamage msg;
      msg.m_fDamage = 1000.0f;
      if (pKiller)
        msg.m_hInstigator = pKiller->GetOwner()->GetHandle();
      pVictim->GetOwner()->SendEventMessage(msg, nullptr);
    }
  };

  //////////////////////////////////////////////////////////////////////////

  void TestBasedOn(CheckFunc check)
  {
    AssetScope scope;

    plFpsGameModeData base;
    base.m_sDisplayName = "Deathmatch";
    auto* pBase = SetMode<plFpsDeathmatchMode>(base);
    pBase->m_uiScoreLimit = 20;
    pBase->m_RespawnDelay = plTime::MakeFromSeconds(2.0);

    plFpsGameModeData rockets;
    rockets.m_sBasedOn = "Test/Deathmatch";
    auto* pRockets = SetMode<plFpsDeathmatchMode>(rockets);
    pRockets->m_uiScoreLimit = 30;
    pRockets->m_RespawnDelay = plTime::MakeFromSeconds(9.0); // stale: not overridden, the base decides
    rockets.m_OverriddenProperties.PushBack("ScoreLimit");

    plFpsGameModeData teams;
    teams.m_sBasedOn = "Test/Deathmatch";
    teams.m_sDisplayName = "Team Fight";
    auto* pTeams = SetMode<plFpsTeamDeathmatchMode>(teams);
    pTeams->m_uiTeams = 3;

    scope.m_Loader.m_Assets["Test/Deathmatch"] = &base;
    scope.m_Loader.m_Assets["Test/Rockets"] = &rockets;
    scope.m_Loader.m_Assets["Test/Teams"] = &teams;

    plString sName;
    plUniquePtr<plFpsGameMode> pMode = plFpsGameModes::CreateMode("Test/Rockets", &sName);
    const auto* pDm = plDynamicCast<const plFpsDeathmatchMode*>(pMode.Borrow());
    check(pDm != nullptr, "a Game Mode asset makes a mode of its class", 0);
    check(pDm && pDm->m_uiScoreLimit == 30, "an overridden value comes from the asset", pDm ? pDm->m_uiScoreLimit : 0);
    check(pDm && pDm->m_RespawnDelay == plTime::MakeFromSeconds(2.0), "a value it does not override comes from the base", pDm ? pDm->m_RespawnDelay.GetSeconds() : 0);
    check(sName == "Deathmatch", "without a display name of its own it shows the base's", 0);

    // a base edit reaches the variant
    pBase->m_RespawnDelay = plTime::MakeFromSeconds(1.0);
    plResourceManager::ReloadResourcesOfType<plFpsGameModeDataResource>(true);
    pMode = plFpsGameModes::CreateMode("Test/Rockets");
    pDm = plDynamicCast<const plFpsDeathmatchMode*>(pMode.Borrow());
    check(pDm && pDm->m_RespawnDelay == plTime::MakeFromSeconds(1.0), "changing the base changes every mode built on it", pDm ? pDm->m_RespawnDelay.GetSeconds() : 0);

    // a derived class on a base: the base's properties from the base, the class's own from the asset
    pMode = plFpsGameModes::CreateMode("Test/Teams", &sName);
    const auto* pTdm = plDynamicCast<const plFpsTeamDeathmatchMode*>(pMode.Borrow());
    check(pTdm != nullptr && pTdm->m_uiTeams == 3, "a variant may use a class derived from its base's", pTdm ? pTdm->m_uiTeams : 0);
    check(pTdm && pTdm->m_uiScoreLimit == 20 && pTdm->m_RespawnDelay == plTime::MakeFromSeconds(1.0), "and still inherits the base's values", pTdm ? pTdm->m_uiScoreLimit : 0);
    check(sName == "Team Fight", "its own display name wins", 0);

    // a loop does not hang
    plFpsGameModeData loopA;
    loopA.m_sBasedOn = "Test/LoopB";
    SetMode<plFpsDeathmatchMode>(loopA);
    plFpsGameModeData loopB;
    loopB.m_sBasedOn = "Test/LoopA";
    SetMode<plFpsDeathmatchMode>(loopB);
    scope.m_Loader.m_Assets["Test/LoopA"] = &loopA;
    scope.m_Loader.m_Assets["Test/LoopB"] = &loopB;
    check(plFpsGameModes::CreateMode("Test/LoopA") != nullptr, "a Based On loop stops after 8 steps", 0);

    check(plFpsGameModes::CreateMode("Test/Missing") == nullptr, "a missing asset makes no mode", 0);
    check(plFpsGameModes::MakeDisplayName(plGetStaticRTTI<plFpsTeamDeathmatchMode>()) == "Team Deathmatch", "class names read as display names", 0);
  }

  void TestResolution(CheckFunc check)
  {
    AssetScope scope;

    plFpsGameModeData waves;
    waves.m_sDisplayName = "Waves";
    SetMode<plFpsWavesMode>(waves);
    plFpsGameModeData dm;
    dm.m_sDisplayName = "Deathmatch";
    SetMode<plFpsDeathmatchMode>(dm);
    plFpsGameModeData menu;
    menu.m_sDisplayName = "Menu";
    SetMode<plFpsMenuGameMode>(menu);

    scope.m_Loader.m_Assets["Test/Waves"] = &waves;
    scope.m_Loader.m_Assets["Test/Deathmatch"] = &dm;
    scope.m_Loader.m_Assets["Test/Menu"] = &menu;

    plFpsGameSession& session = plFpsGameSession::Get();

    {
      TestWorld w;
      w.AddLevel("Test/Waves", {"Test/Deathmatch"});
      w.Update();
      check(session.GetMode(&w.m_World) != nullptr && session.GetMode(&w.m_World)->m_sDisplayName == "Waves", "a level runs its Game Mode Override", 0);
      check(session.GetActiveModeSource() == plFpsModeSource::LevelOverride, "and the session says why", (double)session.GetActiveModeSource());

      plUInt32 uiChanged = 0;
      auto id = w.m_World.GetOrCreateModule<plFpsWorldModule>()->m_Events.AddEventHandler([&](const plFpsGameEvent& e)
        { uiChanged += e.m_Type == plFpsGameEvent::Type::ModeChanged; });

      check(session.SetMode("Test/Deathmatch").Succeeded() && plDynamicCast<plFpsDeathmatchMode*>(session.GetMode(&w.m_World)) != nullptr, "SetMode switches the mode without reloading the level", 0);
      check(uiChanged == 1, "and raises ModeChanged", uiChanged);
      check(session.GetActiveModeSource() == plFpsModeSource::SetMode, "the source is now SetMode", 0);

      w.m_World.GetOrCreateModule<plFpsWorldModule>()->m_Events.RemoveEventHandler(id);
    }

    check(session.GetActiveMode() == nullptr, "the mode stops when its level's world goes", 0);

    {
      TestWorld w;
      w.AddLevel({}, {"Test/Missing", "Test/Deathmatch"});
      w.Update();
      check(plDynamicCast<plFpsDeathmatchMode*>(session.GetMode(&w.m_World)) != nullptr, "without an override the first Supported Mode that loads runs", 0);
      check(session.GetActiveModeSource() == plFpsModeSource::LevelSupported, "source: the level's supported modes", 0);
    }

    {
      plCVarString* pPlayAs = static_cast<plCVarString*>(plCVar::FindCVarByName("Fps.PlayAs"));
      check(pPlayAs != nullptr, "the Play As cvar exists", 0);
      if (pPlayAs)
        *pPlayAs = "Test/Menu";

      TestWorld w;
      w.AddLevel("Test/Waves");
      w.Update();
      check(plDynamicCast<plFpsMenuGameMode*>(session.GetMode(&w.m_World)) != nullptr, "Play As wins over the level's override", 0);
      check(session.GetActiveModeSource() == plFpsModeSource::PlayAs, "source: Play As", 0);
      check(session.GetMode(&w.m_World)->GetPhase() == plFpsMatchPhase::None, "the menu mode has no match", 0);

      if (pPlayAs)
        *pPlayAs = "";
    }

    {
      TestWorld w;
      w.AddLevel({});
      w.Update();
      check(session.GetActiveMode() == nullptr && session.GetActiveModeSource() == plFpsModeSource::None, "a level that names no mode runs none", 0);
    }

    {
      TestWorld w;
      plFpsGameModeComponent* pOld = nullptr;
      plFpsGameModeComponent::CreateComponent(CreateObject(w.m_World, "OldMode"), pOld);
      pOld->m_Rules = plFpsGameRules::Deathmatch;
      pOld->m_uiScoreLimit = 7;
      w.Update();
      const auto* pDm = plDynamicCast<const plFpsDeathmatchMode*>(session.GetMode(&w.m_World));
      check(pDm != nullptr && pDm->m_uiScoreLimit == 7, "the deprecated component still runs its rules with its settings", pDm ? pDm->m_uiScoreLimit : 0);
      check(session.GetActiveModeSource() == plFpsModeSource::LevelComponent, "source: the level's game mode component", 0);
    }

    check(session.Travel("Scenes/Nowhere.plScene", "Test/Deathmatch").Failed(), "Travel needs a running game (none in this test)", 0);
  }

  void TestMatchRules(CheckFunc check)
  {
    AssetScope scope;

    // warmup: kills do not score, the match starts after it
    plFpsGameModeData warm;
    auto* pWarmDm = SetMode<plFpsDeathmatchMode>(warm);
    pWarmDm->m_Warmup = plTime::MakeFromSeconds(0.5);
    pWarmDm->m_RespawnDelay = plTime::MakeFromSeconds(0.1);
    pWarmDm->m_uiScoreLimit = 1;
    scope.m_Loader.m_Assets["Test/Warm"] = &warm;

    {
      TestWorld w;
      w.AddLevel("Test/Warm");
      plFpsPlayerComponent* pA = w.AddPlayer("Alice", 0);
      plFpsPlayerComponent* pB = w.AddPlayer("Bob", 1);

      plUInt32 uiPhases = 0;
      auto id = w.m_World.GetOrCreateModule<plFpsWorldModule>()->m_Events.AddEventHandler([&](const plFpsGameEvent& e)
        { uiPhases += e.m_Type == plFpsGameEvent::Type::PhaseChanged; });

      w.Update(2);
      plFpsGameMode* pMode = plFpsGameSession::Get().GetActiveMode();
      check(pMode && pMode->GetPhase() == plFpsMatchPhase::Warmup, "a mode with a warmup starts in it", pMode ? (double)pMode->GetPhase() : -1);
      check(pMode && plStringView(pMode->GetObjectiveText()).StartsWith("Match starts in"), "the HUD counts the warmup down", 0);

      w.Kill(pB, pA);
      check(pA->m_iKills == 0 && pMode && !pMode->IsMatchOver(), "a kill in the warmup does not score", pA->m_iKills);

      w.Update(40);
      check(pMode && pMode->GetPhase() == plFpsMatchPhase::InProgress, "the match starts when the warmup is over", pMode ? (double)pMode->GetPhase() : -1);

      w.Kill(pB, pA);
      check(pMode && pMode->IsMatchOver() && pMode->GetPhase() == plFpsMatchPhase::PostMatch, "then a kill counts and the limit of 1 ends it", pA->m_iKills);
      check(uiPhases >= 2, "phase changes are game events", uiPhases);

      const plFpsSessionPlayer& alice = plFpsGameSession::Get().GetPlayer(0);
      check(alice.m_iCareerKills == 1 && alice.m_uiMatchesPlayed == 1, "the session adds the match to the player's career", alice.m_iCareerKills);

      w.m_World.GetOrCreateModule<plFpsWorldModule>()->m_Events.RemoveEventHandler(id);
    }

    // co-op lives: a team mate waiting to respawn keeps the match going
    plFpsGameModeData coop;
    auto* pCoop = SetMode<plFpsSinglePlayerMode>(coop);
    pCoop->m_uiLives = 1;
    pCoop->m_RespawnDelay = plTime::MakeFromSeconds(1.0);
    scope.m_Loader.m_Assets["Test/Coop"] = &coop;

    {
      TestWorld w;
      w.AddLevel("Test/Coop");
      plFpsPlayerComponent* pA = w.AddPlayer("Alice", 0);
      plFpsPlayerComponent* pB = w.AddPlayer("Bob", 1);
      w.Update(2);

      plFpsGameMode* pMode = plFpsGameSession::Get().GetActiveMode();
      w.Kill(pB, nullptr); // Bob uses his life and waits to respawn
      w.Kill(pA, nullptr); // Alice uses hers
      w.Kill(pA, nullptr); // dead already: nothing
      w.Update(70);
      w.Kill(pA, nullptr); // Alice is out of lives, Bob is back
      check(pMode && !pMode->IsMatchOver(), "out of lives while a team mate still plays: the match goes on", 0);
      w.Kill(pB, nullptr);
      check(pMode && pMode->IsMatchOver() && pMode->GetResultText() == "Out of lives", "when the last one is out too, it is lost", 0);
    }

    // team kills: no score, even with friendly fire on
    plFpsGameModeData ff;
    auto* pFf = SetMode<plFpsSinglePlayerMode>(ff);
    pFf->m_bFriendlyFire = true;
    scope.m_Loader.m_Assets["Test/FriendlyFire"] = &ff;

    {
      TestWorld w;
      w.AddLevel("Test/FriendlyFire");
      plFpsPlayerComponent* pA = w.AddPlayer("Alice", 0);
      plFpsPlayerComponent* pB = w.AddPlayer("Bob", 1);
      w.Update(2);

      w.Kill(pB, pA);
      check(pA->m_iKills == 0 && pA->m_iScore == 0, "killing a team mate with friendly fire on scores nothing", pA->m_iScore);
    }

    // team deathmatch: auto balance, preferred teams, and the winner's side
    plFpsGameModeData tdm;
    auto* pTdm = SetMode<plFpsTeamDeathmatchMode>(tdm);
    pTdm->m_uiScoreLimit = 1;
    scope.m_Loader.m_Assets["Test/Tdm"] = &tdm;

    {
      plFpsGameSession::Get().GetPlayer(2).m_iPreferredTeam = 0;

      TestWorld w;
      w.AddLevel("Test/Tdm");
      plFpsPlayerComponent* pA = w.AddPlayer("Alice", 0);
      plFpsPlayerComponent* pB = w.AddPlayer("Bob", 1);
      plFpsPlayerComponent* pC = w.AddPlayer("Cleo", 2);
      w.Update(2);

      const plUInt16 uiA = pA->GetOwner()->GetTeamID();
      const plUInt16 uiB = pB->GetOwner()->GetTeamID();
      check(pC->GetOwner()->GetTeamID() == 0, "a preferred team is kept", pC->GetOwner()->GetTeamID());
      check(uiA != uiB && (uiA == 1 || uiB == 1), "auto balance fills the smaller team", uiA * 10 + uiB);

      plFpsPlayerComponent* pTeam1 = uiA == 1 ? pA : pB;
      w.Kill(pC, pTeam1);
      plFpsGameMode* pMode = plFpsGameSession::Get().GetActiveMode();
      check(pMode && pMode->IsMatchOver() && pMode->GetResultText() == "Team 1 wins", "the first team to the limit wins", 0);
      check(pMode && pMode->HavePlayersWon() == (pA->GetOwner()->GetTeamID() == 1), "it is a win for the local player only on the winning team", 0);
    }
  }
} // namespace

namespace
{
  void TestDifficulty(CheckFunc check)
  {
    AssetScope scope;

    // a Waves mode with Easy / Normal / Hard, and a variant that only inherits them
    plFpsGameModeData base;
    auto* pWaves = SetMode<plFpsWavesMode>(base);
    pWaves->m_sDefaultDifficulty = "Normal";
    pWaves->m_uiLives = 3;
    pWaves->m_WaveDelay = plTime::MakeFromSeconds(0.1);
    {
      plFpsDifficulty& easy = pWaves->m_Difficulties.ExpandAndGetRef();
      easy.m_sName = "Easy";
      easy.m_fPlayerDamageScale = 0.5f;
      plFpsDifficulty& normal = pWaves->m_Difficulties.ExpandAndGetRef();
      normal.m_sName = "Normal";
      plFpsDifficulty& hard = pWaves->m_Difficulties.ExpandAndGetRef();
      hard.m_sName = "Hard";
      hard.m_fPlayerDamageScale = 2.0f;
      hard.m_fEnemyDamageScale = 0.5f;
      hard.m_fEnemyAimErrorScale = 0.5f;
      hard.m_fWaveSizeScale = 2.0f;
      hard.m_iLives = 1;
    }

    plFpsGameModeData variant;
    variant.m_sBasedOn = "Test/Waves";
    auto* pVariant = SetMode<plFpsWavesMode>(variant);
    pVariant->m_Difficulties.Clear(); // not overridden: the base's table applies

    plFpsGameModeData own;
    own.m_sBasedOn = "Test/Waves";
    auto* pOwn = SetMode<plFpsWavesMode>(own);
    pOwn->m_Difficulties.ExpandAndGetRef().m_sName = "Brutal";
    own.m_OverriddenProperties.PushBack("Difficulties");

    scope.m_Loader.m_Assets["Test/Waves"] = &base;
    scope.m_Loader.m_Assets["Test/Variant"] = &variant;
    scope.m_Loader.m_Assets["Test/Own"] = &own;

    plUniquePtr<plFpsGameMode> pInherited = plFpsGameModes::CreateMode("Test/Variant");
    check(pInherited && pInherited->m_Difficulties.GetCount() == 3, "a mode Based On another inherits its difficulty table", pInherited ? pInherited->m_Difficulties.GetCount() : 0);
    plUniquePtr<plFpsGameMode> pOwnTable = plFpsGameModes::CreateMode("Test/Own");
    check(pOwnTable && pOwnTable->m_Difficulties.GetCount() == 1 && pOwnTable->m_Difficulties[0].m_sName == "Brutal", "or overrides it as a whole", 0);

    check(pWaves->FindDifficulty("hard").m_iLives == 1, "difficulties are found by name, in any case", 0);
    check(pWaves->FindDifficulty("Nightmare").m_sName == "Normal", "an unknown name falls back to the Default Difficulty", 0);

    plFpsGameSession& session = plFpsGameSession::Get();
    session.SetDifficulty("Hard");

    {
      TestWorld w;
      w.AddLevel("Test/Waves");
      plFpsHealthComponent* pHealth = nullptr;
      plFpsPlayerComponent* pPlayer = w.AddPlayer("Alice", 0, &pHealth);

      plGameObject* pGrunt = CreateObject(w.m_World, "Grunt");
      pGrunt->SetTeamID(1);
      plFpsHealthComponent* pGruntHealth = nullptr;
      plFpsHealthComponent::CreateComponent(pGrunt, pGruntHealth);
      plFpsAiShooterComponent* pAi = nullptr;
      plFpsAiShooterComponent::CreateComponent(pGrunt, pAi);
      pAi->m_fAimError = 4.0f;

      plFpsWaveSpawnerComponent* pSpawner = nullptr;
      plFpsWaveSpawnerComponent::CreateComponent(CreateObject(w.m_World, "Waves"), pSpawner);
      pSpawner->m_Waves.ExpandAndGetRef().m_uiCount = 3;

      w.Update(2);

      plFpsGameMode* pMode = session.GetActiveMode();
      check(pMode && pMode->GetDifficulty().m_sName == "Hard", "the mode plays at the difficulty the session keeps", 0);

      plMsgFpsDamage hit;
      hit.m_fDamage = 10.0f;
      pPlayer->GetOwner()->SendEventMessage(hit, nullptr);
      check(plMath::IsEqual(pHealth->GetHealth(), 80.0f, 0.01f), "players take the difficulty's player damage (10 x 2)", pHealth->GetHealth());

      pGrunt->SendEventMessage(hit, nullptr);
      check(plMath::IsEqual(pGruntHealth->GetHealth(), 95.0f, 0.01f), "everything else takes the enemy damage (10 x 0.5)", pGruntHealth->GetHealth());

      check(plMath::IsEqual(pAi->m_fAimError, 2.0f, 0.001f), "the level's AI aims at the difficulty (4 x 0.5)", pAi->m_fAimError);

      // switching the difficulty while playing starts from the AI's own tuning, it does not stack
      session.SetDifficulty("Normal");
      check(plMath::IsEqual(pAi->m_fAimError, 4.0f, 0.001f) && pMode->GetDifficulty().m_sName == "Normal", "a new difficulty applies at once and never stacks", pAi->m_fAimError);
      session.SetDifficulty("Hard");

      // the first wave at twice its size, read on the frame it starts (the test wave has no prefab to spawn)
      auto* pWavesMode = plDynamicCast<plFpsWavesMode*>(pMode);
      for (plUInt32 i = 0; i < 200 && pWavesMode && pWavesMode->GetCurrentWave() == 0; ++i)
        w.Update(1);
      check(pWavesMode && pWavesMode->GetCurrentWave() == 1 && pWavesMode->GetEnemiesLeft() == 6, "waves are sized by the difficulty (3 x 2)", pWavesMode ? pWavesMode->GetEnemiesLeft() : 0);

      // one life at Hard instead of the mode's three
      w.Kill(pPlayer, nullptr);
      w.Update(400);
      w.Kill(pPlayer, nullptr);
      check(pMode->IsMatchOver(), "the difficulty's Lives replace the mode's", 0);
    }

    check(session.GetDifficulty() == "Hard", "the session keeps the difficulty after the level", 0);
  }
} // namespace

void RunGameModeTests(CheckFunc check)
{
  TestBasedOn(check);
  TestResolution(check);
  TestMatchRules(check);
  TestDifficulty(check);
}
