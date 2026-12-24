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
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>
#include <FpsGameFramework/GameMode/FpsGameModeData.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/GameMode/FpsLevelComponent.h>
#include <FpsGameFramework/GameMode/FpsMission.h>
#include <FpsPlugin/Items/FpsInteractableComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>

// the C++ starter objective, built as the user's copy is
#include "../../Samples/FpsStarter/Cpp/FpsStarterObjectiveComponent.cpp"
#include "../../Samples/FpsStarter/Cpp/FpsStarterRulesComponent.cpp"
#include <FpsGameFramework/GameMode/FpsRulesComponent.h>

// The game session, Game Mode assets with Based On, and the rules of the built-in modes, in real worlds. The assets
// come from memory: a resource loader serves plFpsGameModeData objects the test builds.

using plFpsTestMissionListenerComponentManager = plComponentManager<class plFpsTestMissionListenerComponent>;

/// \brief Records the mission events that reach its object, as a script on the mission's object would get them.
class plFpsTestMissionListenerComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsTestMissionListenerComponent, plComponent, plFpsTestMissionListenerComponentManager);

public:
  void OnStarted(plMsgFpsObjectiveStarted& msg)
  {
    ++m_uiStarted;
    m_sLastStarted = msg.m_sTitle;
  }

  void OnFinished(plMsgFpsObjectiveFinished& msg)
  {
    ++m_uiFinished;
    m_iLastFinishedIndex = msg.m_iIndex;
  }

  void OnMissionFinished(plMsgFpsMissionFinished& msg)
  {
    ++m_uiMissionFinished;
    m_bMissionCompleted = msg.m_bCompleted;
    m_sMissionReason = msg.m_sReason;
  }

  plUInt32 m_uiStarted = 0;
  plString m_sLastStarted;
  plUInt32 m_uiFinished = 0;
  plInt32 m_iLastFinishedIndex = -1;
  plUInt32 m_uiMissionFinished = 0;
  bool m_bMissionCompleted = false;
  plString m_sMissionReason;
};

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsTestMissionListenerComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgFpsObjectiveStarted, OnStarted),
    PL_MESSAGE_HANDLER(plMsgFpsObjectiveFinished, OnFinished),
    PL_MESSAGE_HANDLER(plMsgFpsMissionFinished, OnMissionFinished),
  }
  PL_END_MESSAGEHANDLERS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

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

    plFpsActorComponent* AddPlayer(const char* szName, plUInt8 uiIndex, plFpsHealthComponent** out_pHealth = nullptr)
    {
      plGameObject* pObject = CreateObject(m_World, szName);
      plFpsActorComponent* pPlayer = nullptr;
      plFpsActorComponent::CreateComponent(pObject, pPlayer);
      pPlayer->m_uiPlayerIndex = uiIndex;

      plFpsHealthComponent* pHealth = nullptr;
      plFpsHealthComponent::CreateComponent(pObject, pHealth);
      if (out_pHealth)
        *out_pHealth = pHealth;
      return pPlayer;
    }

    void Kill(plFpsActorComponent* pVictim, plFpsActorComponent* pKiller)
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

  /// The next level starts while the previous one still exists: behind a loading screen, and in the editor, where the
  /// open scene stays. Nobody holds the previous world's write marker then.
  void TestNextLevelBesidePrevious(CheckFunc check)
  {
    AssetScope scope;

    plFpsGameModeData waves;
    SetMode<plFpsWavesMode>(waves);
    plFpsGameModeData dm;
    SetMode<plFpsDeathmatchMode>(dm);
    scope.m_Loader.m_Assets["Test/Waves"] = &waves;
    scope.m_Loader.m_Assets["Test/Deathmatch"] = &dm;

    plFpsGameSession& session = plFpsGameSession::Get();

    // the previous world goes on after the next level has started
    {
      TestWorld previous;
      previous.AddLevel("Test/Deathmatch");
      previous.Update();

      plFpsWorldModule* pPreviousModule = previous.m_World.GetModule<plFpsWorldModule>();
      check(pPreviousModule != nullptr && pPreviousModule->m_CanDamage.IsValid(), "a running mode decides about damage in its world", 0);

      previous.m_World.GetWriteMarker().Unlock();

      {
        TestWorld next;
        next.AddLevel("Test/Waves");
        next.Update();

        check(plDynamicCast<plFpsWavesMode*>(session.GetMode(&next.m_World)) != nullptr, "the next level runs its mode beside the previous level", 0);
        check(session.GetMode(&previous.m_World) == nullptr, "the previous level has no mode any more", 0);
        check(pPreviousModule->m_CanDamage.IsValid(), "nothing was written to the previous world", 0);

        previous.m_World.GetWriteMarker().Lock();
        previous.Update();
        check(!pPreviousModule->m_CanDamage.IsValid(), "the previous mode leaves in the next update of its own world", 0);
        check(session.GetMode(&next.m_World) != nullptr, "and the next level's mode stays", 0);
      }

      check(session.GetActiveMode() == nullptr, "the next level's mode ends with its world", 0);
    }

    // the previous world is destroyed without another update
    {
      TestWorld next;

      {
        TestWorld previous;
        previous.AddLevel("Test/Deathmatch");
        previous.Update();
        previous.m_World.GetWriteMarker().Unlock();

        next.AddLevel("Test/Waves");
        next.Update();

        previous.m_World.GetWriteMarker().Lock();
      }

      next.Update();
      check(plDynamicCast<plFpsWavesMode*>(session.GetMode(&next.m_World)) != nullptr, "a previous world that goes away takes only its own mode along", 0);
    }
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
      plFpsActorComponent* pA = w.AddPlayer("Alice", 0);
      plFpsActorComponent* pB = w.AddPlayer("Bob", 1);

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
      plFpsActorComponent* pA = w.AddPlayer("Alice", 0);
      plFpsActorComponent* pB = w.AddPlayer("Bob", 1);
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
      plFpsActorComponent* pA = w.AddPlayer("Alice", 0);
      plFpsActorComponent* pB = w.AddPlayer("Bob", 1);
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
      plFpsActorComponent* pA = w.AddPlayer("Alice", 0);
      plFpsActorComponent* pB = w.AddPlayer("Bob", 1);
      plFpsActorComponent* pC = w.AddPlayer("Cleo", 2);
      w.Update(2);

      const plUInt16 uiA = pA->GetOwner()->GetTeamID();
      const plUInt16 uiB = pB->GetOwner()->GetTeamID();
      check(pC->GetOwner()->GetTeamID() == 0, "a preferred team is kept", pC->GetOwner()->GetTeamID());
      check(uiA != uiB && (uiA == 1 || uiB == 1), "auto balance fills the smaller team", uiA * 10 + uiB);

      plFpsActorComponent* pTeam1 = uiA == 1 ? pA : pB;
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
      plFpsActorComponent* pPlayer = w.AddPlayer("Alice", 0, &pHealth);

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

namespace
{
  plGameObject* CreateKeyed(plWorld& world, const char* szName, const plVec3& vPos, plGameObject* pParent = nullptr)
  {
    plGameObjectDesc desc;
    desc.m_sName.Assign(szName);
    desc.m_bDynamic = true;
    desc.m_LocalPosition = vPos;
    desc.m_hParent = pParent ? pParent->GetHandle() : plGameObjectHandle();
    plGameObject* pObject = nullptr;
    world.CreateObject(desc, pObject);
    pObject->SetGlobalKey(szName);
    return pObject;
  }

  template <typename T>
  T* AddObjective(plFpsMissionComponent* pMission, const char* szTitle)
  {
    T* pObjective = PL_DEFAULT_NEW(T);
    pObjective->m_sTitle = szTitle;
    pMission->m_Objectives.PushBack(pObjective);
    return pObjective;
  }

  /// A story mission end to end: each objective type completes from its condition, encounters sleep until their
  /// objective, a checkpoint takes over the respawn, the player keeps what it carried, and the last objective wins.
  void TestMission(CheckFunc check)
  {
    AssetScope scope;

    plFpsGameModeData campaign;
    campaign.m_sDisplayName = "Campaign";
    auto* pSp = SetMode<plFpsSinglePlayerMode>(campaign);
    pSp->m_bSpawnPlayers = false;
    pSp->m_RespawnDelay = plTime::MakeFromSeconds(0.5);
    scope.m_Loader.m_Assets["Test/Campaign"] = &campaign;

    TestWorld w;
    plWorld& world = w.m_World;
    w.AddLevel("Test/Campaign");

    plFpsActorComponent* pPlayer = w.AddPlayer("Hero", 0);
    plFpsInventoryComponent* pInventory = nullptr;
    plFpsInventoryComponent::CreateComponent(pPlayer->GetOwner(), pInventory);

    // the start spawn and a checkpoint far away
    plFpsSpawnPointComponent* pStart = nullptr;
    plFpsSpawnPointComponent::CreateComponent(CreateKeyed(world, "Start", plVec3(0, 0, 0)), pStart);
    pStart->m_Use = plFpsSpawnUse::Players;

    plGameObject* pCpObj = CreateKeyed(world, "CP1", plVec3(40, 0, 0));
    plFpsSpawnPointComponent* pCpSpawn = nullptr;
    plFpsSpawnPointComponent::CreateComponent(pCpObj, pCpSpawn);
    pCpSpawn->m_Use = plFpsSpawnUse::Players;
    plFpsCheckpointComponent* pCheckpoint = nullptr;
    plFpsCheckpointComponent::CreateComponent(pCpObj, pCheckpoint);
    pCheckpoint->m_sName = "Gate";

    CreateKeyed(world, "Gate", plVec3(40, 0, 0));
    CreateKeyed(world, "Uplink", plVec3(80, 0, 0));

    // two guards that sleep until their objective
    plGameObject* pGuards = CreateKeyed(world, "Guards", plVec3(60, 0, 0));
    plFpsEncounterComponent* pEncounter = nullptr;
    plFpsEncounterComponent::CreateComponent(pGuards, pEncounter);
    plFpsAiShooterComponent* pAi[2] = {};
    plGameObject* pGuard[2] = {};
    for (int i = 0; i < 2; ++i)
    {
      pGuard[i] = CreateKeyed(world, i == 0 ? "GuardA" : "GuardB", plVec3(0, (float)i * 3.0f, 0), pGuards);
      pGuard[i]->SetTeamID(1);
      plFpsHealthComponent* pH = nullptr;
      plFpsHealthComponent::CreateComponent(pGuard[i], pH);
      plFpsAiShooterComponent::CreateComponent(pGuard[i], pAi[i]);
    }

    // two generators, switched off until their objective
    plFpsInteractableComponent* pGen[2] = {};
    for (int i = 0; i < 2; ++i)
    {
      plFpsInteractableComponent::CreateComponent(CreateKeyed(world, i == 0 ? "GenA" : "GenB", plVec3(70, (float)i * 10.0f, 0)), pGen[i]);
      pGen[i]->m_bEnabled = false;
      pGen[i]->m_bSingleUse = true;
    }

    plFpsMissionComponent* pMission = nullptr;
    plFpsMissionComponent::CreateComponent(CreateObject(world, "Mission"), pMission);
    pMission->m_sCompleteText = "Out alive";
    auto* pReach = AddObjective<plFpsReachObjective>(pMission, "Reach the gate");
    pReach->m_sTarget = "Gate";
    pReach->m_fRadius = 2.0f;
    pReach->m_sCheckpoint = "CP1";
    pReach->m_sRadioLine = "Gate ahead.";
    auto* pElim = AddObjective<plFpsEliminateObjective>(pMission, "Clear the yard");
    pElim->m_Encounters.PushBack("Guards");
    auto* pInteract = AddObjective<plFpsInteractObjective>(pMission, "Restore power");
    pInteract->m_Interactables.PushBack("GenA");
    pInteract->m_Interactables.PushBack("GenB");
    pInteract->m_sNoun = "generators";
    auto* pCollect = AddObjective<plFpsCollectObjective>(pMission, "Find the keycard");
    pCollect->m_sItem = "Keycard";
    auto* pDefend = AddObjective<plFpsDefendObjective>(pMission, "Defend the uplink");
    pDefend->m_sZone = "Uplink";
    pDefend->m_fRadius = 5.0f;
    pDefend->m_Duration = plTime::MakeFromSeconds(2.0);

    w.Update(3);

    // hand-placed AI keep team 0 like the player: the Single Player mode still lets them fight
    {
      const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(&world);
      plGameObject* pLoner = CreateObject(world, "LonerAi");
      check(pMode != nullptr && pMode->CanDamage(pPlayer->GetOwner(), pLoner) && pMode->CanDamage(pLoner, pPlayer->GetOwner()), "single player: the player and a team-0 AI hurt each other", 0);
      check(pMode != nullptr && !pMode->CanDamage(pGuard[0], pLoner), "single player: AI do not hurt AI", 0);
      world.DeleteObjectNow(pLoner->GetHandle());
    }

    check(pMission->GetCurrentIndex() == 0, "the mission starts at its first objective", pMission->GetCurrentIndex());
    check(!pAi[0]->GetActiveFlag() && !pAi[1]->GetActiveFlag(), "an encounter's AI sleep until it wakes", 0);
    check(!pCpSpawn->GetActiveFlag(), "a checkpoint is no spawn point until it saves", 0);
    plString sSpeaker, sLine;
    check(pMission->GetSubtitle(sSpeaker, sLine) && sLine == "Gate ahead.", "an objective's radio line shows as a subtitle", 0);

    // Reach
    pPlayer->GetOwner()->SetGlobalPosition(plVec3(39.5f, 0, 0));
    w.Update(2);
    check(pMission->GetCurrentIndex() == 1, "Reach: entering the radius completes it", pMission->GetCurrentIndex());
    check(pCheckpoint->IsSaved() && pCpSpawn->GetActiveFlag() && !pStart->GetActiveFlag(), "its checkpoint takes over from the start spawn", 0);
    check(pMission->IsCheckpointToastShown(), "and the HUD shows the checkpoint", 0);
    check(pAi[0]->GetActiveFlag() && pAi[1]->GetActiveFlag(), "Eliminate wakes its encounter", 0);

    // Eliminate
    check(pElim->GetProgressText(pMission->MakeContext()) == "2 enemies left", "Eliminate counts the living", 0);
    for (int i = 0; i < 2; ++i)
    {
      plMsgFpsDamage kill;
      kill.m_fDamage = 1000.0f;
      pGuard[i]->SendMessage(kill);
    }
    w.Update(2);
    check(pMission->GetCurrentIndex() == 2, "Eliminate: the last death completes it", pMission->GetCurrentIndex());
    check(pGen[0]->m_bEnabled && pGen[1]->m_bEnabled, "Interact switches its interactables on", 0);

    // Interact, any order
    pGen[1]->Use(pPlayer->GetOwner()->GetHandle());
    w.Update();
    check(pMission->GetCurrentIndex() == 2 && pInteract->GetProgressText(pMission->MakeContext()) == "1 / 2 generators", "Interact counts in any order", 0);
    pGen[0]->Use(pPlayer->GetOwner()->GetHandle());
    w.Update(2);
    check(pMission->GetCurrentIndex() == 3, "Interact: all of them complete it", pMission->GetCurrentIndex());

    // Collect
    pInventory->GiveItem("Keycard", 1);
    w.Update(2);
    check(pMission->GetCurrentIndex() == 4, "Collect: carrying the item completes it", pMission->GetCurrentIndex());

    // death at a checkpoint: back at the checkpoint, keeping what was carried
    w.Kill(pPlayer, nullptr);
    w.Update(60);
    check(!pPlayer->GetHealth()->IsDead(), "the player respawns", 0);
    check((pPlayer->GetOwner()->GetGlobalPosition() - plVec3(40, 0, 0)).GetLength() < 0.5f, "at the saved checkpoint", pPlayer->GetOwner()->GetGlobalPosition().x);
    check(pInventory->GetItemCount("Keycard") == 1, "the Single Player mode keeps the inventory over a respawn", pInventory->GetItemCount("Keycard"));

    // Defend: the timer only runs in the zone
    w.Update(150);
    check(pMission->GetCurrentIndex() == 4 && !pMission->IsComplete(), "Defend does not count outside its zone", pMission->GetCurrentIndex());
    pPlayer->GetOwner()->SetGlobalPosition(plVec3(80, 1, 0));
    w.Update(60);
    check(!pMission->IsComplete() && pDefend->GetProgress(pMission->MakeContext()) > 0.4f, "Defend counts while the player holds the zone", pDefend->GetProgress(pMission->MakeContext()));
    w.Update(80);
    check(pMission->IsComplete(), "Defend: holding for its duration completes the mission", pMission->GetCurrentIndex());

    const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(&world);
    check(pMode != nullptr && pMode->IsMatchOver() && pMode->HavePlayersWon(), "the last objective ends the match as a win", 0);
    check(pMode != nullptr && pMode->GetResultText() == "Out alive", "with the mission's Complete Text", 0);
  }

  /// A mission of Script objectives: the C++ starter objective counts terminal uses, a script skips an objective, and
  /// another fails the mission. Scripts on the mission's object hear of every step.
  void TestScriptMission(CheckFunc check)
  {
    AssetScope scope;

    plFpsGameModeData campaign;
    campaign.m_sDisplayName = "Campaign";
    auto* pSp = SetMode<plFpsSinglePlayerMode>(campaign);
    pSp->m_bSpawnPlayers = false;
    scope.m_Loader.m_Assets["Test/ScriptCampaign"] = &campaign;

    TestWorld w;
    plWorld& world = w.m_World;
    w.AddLevel("Test/ScriptCampaign");
    plFpsActorComponent* pPlayer = w.AddPlayer("Hero", 0);

    // the terminal: an interactable used again and again, the objective's script side and the starter script
    plGameObject* pTerminalObj = CreateKeyed(world, "Terminal", plVec3(5, 0, 0));
    plFpsInteractableComponent* pTerminal = nullptr;
    plFpsInteractableComponent::CreateComponent(pTerminalObj, pTerminal);
    pTerminal->m_bSingleUse = false;
    plFpsObjectiveComponent* pTerminalObjective = nullptr;
    plFpsObjectiveComponent::CreateComponent(pTerminalObj, pTerminalObjective);
    FpsStarterObjectiveComponent* pStarter = nullptr;
    FpsStarterObjectiveComponent::CreateComponent(pTerminalObj, pStarter);
    pStarter->m_uiUsesNeeded = 3;

    plFpsObjectiveComponent* pSkipped = nullptr;
    plFpsObjectiveComponent::CreateComponent(CreateKeyed(world, "Skipped", plVec3(10, 0, 0)), pSkipped);
    plFpsObjectiveComponent* pFailing = nullptr;
    plFpsObjectiveComponent::CreateComponent(CreateKeyed(world, "Failing", plVec3(15, 0, 0)), pFailing);

    plGameObject* pMissionObj = CreateObject(world, "Mission");
    plFpsMissionComponent* pMission = nullptr;
    plFpsMissionComponent::CreateComponent(pMissionObj, pMission);
    plFpsTestMissionListenerComponent* pListener = nullptr;
    plFpsTestMissionListenerComponent::CreateComponent(pMissionObj, pListener);

    AddObjective<plFpsScriptObjective>(pMission, "Upload the data")->m_sObject = "Terminal";
    AddObjective<plFpsScriptObjective>(pMission, "Wait for the lift")->m_sObject = "Skipped";
    AddObjective<plFpsScriptObjective>(pMission, "Stay hidden")->m_sObject = "Failing";

    // uses before the objective is current do not count
    w.Update(3);
    check(pMission->GetCurrentIndex() == 0 && pTerminalObjective->IsActive(), "Script objective: the script side is active while it is current", pMission->GetCurrentIndex());
    check(pListener->m_uiStarted == 1 && pListener->m_sLastStarted == "Upload the data", "Script objective: the mission's object hears it start", pListener->m_uiStarted);
    check(pMission->GetCurrentObjectiveTitle() == "Upload the data", "Script objective: scripts read the current title", 0);

    const plFpsObjective* pCurrent = pMission->GetCurrentObjective();
    check(pCurrent != nullptr && pCurrent->GetProgressText(pMission->MakeContext()) == "0 of 3 uploads", "Starter objective: the progress line starts at zero",
      0);

    pTerminal->Use(pPlayer->GetOwner()->GetHandle());
    w.Update();
    pTerminal->Use(pPlayer->GetOwner()->GetHandle());
    w.Update();
    check(pMission->GetCurrentIndex() == 0 && plMath::IsEqual(pCurrent->GetProgress(pMission->MakeContext()), 2.0f / 3.0f, 0.001f) &&
            pCurrent->GetProgressText(pMission->MakeContext()) == "2 of 3 uploads",
      "Starter objective: each use fills the bar", pCurrent->GetProgress(pMission->MakeContext()));

    pTerminal->Use(pPlayer->GetOwner()->GetHandle());
    w.Update(2);
    check(pMission->GetCurrentIndex() == 1 && pTerminalObjective->IsComplete() && !pTerminalObjective->IsActive(), "Starter objective: the last use completes it", pMission->GetCurrentIndex());
    check(pListener->m_uiFinished == 1 && pListener->m_iLastFinishedIndex == 0, "Script objective: the mission's object hears it finish", pListener->m_uiFinished);

    // a script skips the next one
    pMission->CompleteObjective();
    w.Update(2);
    check(pMission->GetCurrentIndex() == 2 && pListener->m_uiFinished == 2, "CompleteObjective finishes the current objective", pMission->GetCurrentIndex());

    // and the last one fails the mission
    pFailing->Fail("You were seen");
    w.Update(2);
    const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(&world);
    check(pMission->IsFailed() && pMission->IsComplete(), "Fail on the current objective fails the mission", 0);
    check(pMode != nullptr && pMode->IsMatchOver() && !pMode->HavePlayersWon() && pMode->GetResultText() == "You were seen", "a failed mission ends the match as a loss with its reason", 0);
    check(pListener->m_uiMissionFinished == 1 && !pListener->m_bMissionCompleted && pListener->m_sMissionReason == "You were seen", "the mission's object hears it fail", pListener->m_uiMissionFinished);
  }

  /// A rules script changes a built-in mode's rules; the C++ starter rules run a whole match of the Scripted Rules mode.
  void TestRules(CheckFunc check)
  {
    AssetScope scope;

    // a built-in mode asks the rules component
    plFpsGameModeData tdm;
    auto* pTdm = SetMode<plFpsTeamDeathmatchMode>(tdm);
    pTdm->m_uiScoreLimit = 0;
    pTdm->m_bAutoBalance = false;
    scope.m_Loader.m_Assets["Test/RulesTdm"] = &tdm;

    {
      TestWorld w;
      w.AddLevel("Test/RulesTdm");
      plFpsActorComponent* pA = w.AddPlayer("Alice", 0);
      plFpsActorComponent* pB = w.AddPlayer("Bob", 1);
      pA->GetOwner()->SetTeamID(1);
      pB->GetOwner()->SetTeamID(1);

      plFpsRulesComponent* pRules = nullptr;
      plFpsRulesComponent::CreateComponent(CreateObject(w.m_World, "Rules"), pRules);
      w.Update(2);

      plFpsGameMode* pMode = plFpsGameSession::Get().GetActiveMode();
      const plFpsWorldModule* pModule = w.m_World.GetModule<plFpsWorldModule>();
      check(pMode && !pMode->CanDamage(pB->GetOwner(), pA->GetOwner()), "rules: without a rule the mode's friendly fire (off) holds", 0);

      pRules->SetFriendlyFire(true);
      check(pMode && pMode->CanDamage(pB->GetOwner(), pA->GetOwner()), "rules: SetFriendlyFire overrides the mode's", 0);
      pRules->ClearFriendlyFire();
      check(pMode && !pMode->CanDamage(pB->GetOwner(), pA->GetOwner()), "rules: ClearFriendlyFire gives the mode's back", 0);

      pB->GetOwner()->SetTeamID(0);
      pRules->SetDamageEnabled(false);
      check(!pModule->CanDamage(pB->GetOwner(), pA->GetOwner()), "rules: SetDamageEnabled(false) stops all damage", 0);
      pRules->SetDamageEnabled(true);
      check(pModule->CanDamage(pB->GetOwner(), pA->GetOwner()), "rules: and true lets enemies hurt each other again", 0);

      plVec3 vGoal = plVec3::MakeZero();
      check(pMode && !pMode->QueryAiGoal(pA->GetOwner(), vGoal), "rules: no AI goal for a level AI by default", 0);
      pRules->SetAiGoal(1, plVec3(5, 6, 7));
      check(pMode && pMode->QueryAiGoal(pA->GetOwner(), vGoal) && vGoal == plVec3(5, 6, 7), "rules: SetAiGoal sends a team's AI there", vGoal.x);
      check(pMode && !pMode->QueryAiGoal(pB->GetOwner(), vGoal), "rules: and only that team's", 0);

      pRules->AddScore(pA->GetOwner()->GetHandle(), 25);
      check(pA->m_iScore == 25 && pRules->GetScore(pA->GetOwner()->GetHandle()) == 25, "rules: AddScore adds to a player's score", pA->m_iScore);

      pRules->SetObjectiveText("Hold the bridge");
      check(pMode && pMode->GetDisplayedObjectiveText() == "Hold the bridge", "rules: SetObjectiveText replaces the HUD line", 0);
    }

    // the Scripted Rules mode with the starter rules: a freeze, kills score, the target ends it
    plFpsGameModeData scripted;
    auto* pScripted = SetMode<plFpsScriptedRulesMode>(scripted);
    pScripted->m_RespawnDelay = plTime::MakeFromSeconds(0.1);
    scope.m_Loader.m_Assets["Test/Scripted"] = &scripted;

    {
      TestWorld w;
      w.AddLevel("Test/Scripted");
      plFpsActorComponent* pA = w.AddPlayer("Alice", 0);
      plFpsActorComponent* pB = w.AddPlayer("Bob", 1);

      // the rules object a Rules Prefab would spawn
      plGameObject* pRulesObj = CreateObject(w.m_World, "Rules");
      plFpsRulesComponent* pRules = nullptr;
      plFpsRulesComponent::CreateComponent(pRulesObj, pRules);
      FpsStarterRulesComponent* pStarter = nullptr;
      FpsStarterRulesComponent::CreateComponent(pRulesObj, pStarter);
      pStarter->m_fTimeLimit = 20.0f;
      pStarter->m_iScoreTarget = 200;
      pStarter->m_iKillPoints = 100;
      pStarter->m_fFreezeSeconds = 0.5f;

      w.Update(3);
      plFpsGameMode* pMode = plFpsGameSession::Get().GetActiveMode();
      check(pMode && pRules->IsMatchRunning(), "scripted rules: the match runs", 0);
      check(pMode && pMode->CanDamage(pB->GetOwner(), pA->GetOwner()) && !pMode->UsesTeams(), "scripted rules: one team is every player for themselves", 0);
      check(pMode && plStringView(pMode->GetDisplayedObjectiveText()).StartsWith("Fight in"), "starter rules: the HUD counts the freeze down", 0);
      check(!pRules->IsDamageEnabled(), "starter rules: nobody is hurt in the freeze", 0);

      w.Kill(pB, pA);
      check(!pB->GetHealth()->IsDead(), "starter rules: a shot in the freeze does nothing", 0);

      w.Update(40);
      check(pRules->IsDamageEnabled(), "starter rules: the fight starts after the freeze", 0);
      check(pMode && plStringView(pMode->GetDisplayedObjectiveText()).StartsWith("First to 200"), "starter rules: the HUD shows the target and the time", 0);
      check(pRules->GetTimeLeft() > 15.0 && pRules->GetTimeLeft() <= 20.0, "starter rules: the clock runs Time Limit after the freeze", pRules->GetTimeLeft());

      w.Kill(pB, pA);
      w.Update(2);
      check(pA->m_iScore == 100 && pMode && !pMode->IsMatchOver(), "starter rules: a kill scores Kill Points", pA->m_iScore);

      w.Update(20);
      check(!pB->GetHealth()->IsDead(), "scripted rules: the dead respawn", 0);
      w.Kill(pB, pA);
      w.Update(2);
      check(pMode && pMode->IsMatchOver() && pMode->HavePlayersWon(), "starter rules: reaching the target ends the match, won by a player", pA->m_iScore);
      check(pMode && pMode->GetResultText() == "Reached 200 points", "starter rules: with its reason", 0);
      check(pMode && pMode->GetDisplayedObjectiveText() == "Reached 200 points", "starter rules: the HUD shows the result", 0);
    }
  }
} // namespace

void RunGameModeTests(CheckFunc check)
{
  TestBasedOn(check);
  TestResolution(check);
  TestNextLevelBesidePrevious(check);
  TestMatchRules(check);
  TestDifficulty(check);
  TestMission(check);
  TestScriptMission(check);
  TestRules(check);
}
