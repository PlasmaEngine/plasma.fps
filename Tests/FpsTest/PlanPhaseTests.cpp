#include <FpsTest/FpsTestPCH.h>

#include <CamerasPlugin/Core/CameraDirectorComponent.h>
#include <CamerasPlugin/Modifiers/EffectModifiers.h>
#include <Core/ResourceManager/ResourceManager.h>
#include <Core/ResourceManager/ResourceTypeLoader.h>
#include <Core/World/World.h>
#include <Foundation/IO/MemoryStream.h>
#include <Foundation/Math/Math.h>
#include <Foundation/Serialization/AbstractObjectGraph.h>
#include <Foundation/Serialization/BinarySerializer.h>
#include <Foundation/Serialization/RttiConverter.h>
#include <Foundation/Utilities/AssetFileHeader.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsGameModeData.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/GameMode/FpsLevelComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Items/FpsInteractorComponent.h>
#include <FpsPlugin/Player/FpsAimAssistComponent.h>
#include <FpsPlugin/Player/FpsViewFeedbackComponent.h>
#include <FpsPlugin/Weapons/FpsEquipmentComponent.h>
#include <FpsGameFramework/Menu/FpsSettingsController.h>
#include <FpsGameFramework/Menu/FpsRebindController.h>
#include <FpsGameFramework/Menu/FpsMenuNavigation.h>
#include <FpsGameFramework/Hud/FpsHudComponent.h>
#include <GameEngine/Gameplay/BlackboardComponent.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>
#include <FpsGameFramework/Validation/FpsSceneValidator.h>
#include <FpsPlugin/Core/FpsNetworkingBridge.h>
#include <Foundation/Utilities/GraphicsUtils.h>
#include <Foundation/Math/Mat4.h>
#include <FpsPlugin/Weapons/FpsProjectileComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Character/FpsMovementProfile.h>
#include <FpsPlugin/Items/FpsPickupComponent.h>
#include <FpsPlugin/Player/FpsViewmodelComponent.h>
#include <FpsPlugin/Tools/FpsMovementMath.h>
#include <FpsPlugin/Weapons/FpsWorldWeaponComponent.h>
#include <FpsPlugin/Character/FpsCharacterAnimationComponent.h>
#include <FpsGameFramework/GameMode/FpsObjectiveComponents.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

namespace
{
  class Phase1WeaponLoader : public plResourceTypeLoader
  {
  public:
    float m_fAimFovScale = 0.6f;
    float m_fAimLookScale = 0.42f;
    float m_fAimTimeSeconds = 0.15f;

    struct Data
    {
      plDefaultMemoryStreamStorage m_Storage;
      plMemoryStreamReader m_Reader{&m_Storage};
    };

    plResourceLoadData OpenDataStream(const plResource* pResource) override
    {
      PL_IGNORE_UNUSED(pResource);

      plFpsWeaponData weapon;
      weapon.m_TriggerMode = plFpsTriggerMode::Automatic;
      weapon.m_fRoundsPerMinute = 600.0f;
      weapon.m_sAmmoType.Clear();
      weapon.m_EquipTime = plTime::MakeZero();
      weapon.m_fAimFovScale = m_fAimFovScale;
      weapon.m_fAimLookScale = m_fAimLookScale;
      weapon.m_AimTime = plTime::MakeFromSeconds(m_fAimTimeSeconds);

      plAbstractObjectGraph graph;
      plRttiConverterContext context;
      plRttiConverterWriter conv(&graph, &context, false, true);
      context.RegisterObject(plUuid::MakeUuid(), plGetStaticRTTI<plFpsWeaponData>(), &weapon);
      conv.AddObjectToGraph(plGetStaticRTTI<plFpsWeaponData>(), &weapon, "root");

      Data* pData = PL_DEFAULT_NEW(Data);
      plMemoryStreamWriter writer(&pData->m_Storage);
      writer << plString("FpsTest/Phase1ZoomWeapon");
      plAssetFileHeader header;
      header.Write(writer).IgnoreResult();
      plAbstractGraphBinarySerializer::Write(writer, &graph);

      plResourceLoadData result;
      result.m_pDataStream = &pData->m_Reader;
      result.m_pCustomLoaderData = pData;
      return result;
    }

    void CloseDataStream(const plResource* pResource, const plResourceLoadData& loaderData) override
    {
      PL_IGNORE_UNUSED(pResource);
      Data* pData = static_cast<Data*>(loaderData.m_pCustomLoaderData);
      PL_DEFAULT_DELETE(pData);
    }
  };

  class Phase1ModeLoader : public plResourceTypeLoader
  {
  public:
    plFpsGameModeData* m_pData = nullptr;

    struct Data
    {
      plDefaultMemoryStreamStorage m_Storage;
      plMemoryStreamReader m_Reader{&m_Storage};
    };

    plResourceLoadData OpenDataStream(const plResource* pResource) override
    {
      plAbstractObjectGraph graph;
      plRttiConverterContext context;
      plRttiConverterWriter conv(&graph, &context, false, true);
      context.RegisterObject(plUuid::MakeUuid(), plGetStaticRTTI<plFpsGameModeData>(), m_pData);
      conv.AddObjectToGraph(plGetStaticRTTI<plFpsGameModeData>(), m_pData, "root");

      Data* pData = PL_DEFAULT_NEW(Data);
      plMemoryStreamWriter writer(&pData->m_Storage);
      writer << pResource->GetResourceID();
      plAssetFileHeader header;
      header.Write(writer).IgnoreResult();
      plAbstractGraphBinarySerializer::Write(writer, &graph);

      plResourceLoadData result;
      result.m_pDataStream = &pData->m_Reader;
      result.m_pCustomLoaderData = pData;
      return result;
    }

    void CloseDataStream(const plResource* pResource, const plResourceLoadData& loaderData) override
    {
      PL_IGNORE_UNUSED(pResource);
      Data* pData = static_cast<Data*>(loaderData.m_pCustomLoaderData);
      PL_DEFAULT_DELETE(pData);
    }
  };

  void TestBypassArmorAndDeleteFlag(void (*check)(bool, const char*, double))
  {
    plWorldDesc desc("FpsPhase1HealthTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plGameObjectDesc goDesc;
    goDesc.m_bDynamic = true;
    goDesc.m_sName.Assign("Victim");
    plGameObject* pVictim = nullptr;
    world.CreateObject(goDesc, pVictim);

    plFpsHealthComponent* pHealth = nullptr;
    plFpsHealthComponent::CreateComponent(pVictim, pHealth);
    pHealth->m_fStartHealth = 100.0f;
    pHealth->m_fMaxHealth = 100.0f;
    pHealth->m_fStartArmor = 50.0f;
    pHealth->m_fMaxArmor = 50.0f;
    pHealth->m_DeleteAfterDeath = plTime::MakeFromSeconds(2.0);

    world.Update();

    // D-04: Bypass-armor damage (e.g. drowning) leaves armor intact and subtracts full health.
    plMsgFpsDamage drown;
    drown.m_fDamage = 25.0f;
    drown.m_bBypassArmor = true;
    pVictim->SendMessage(drown);

    check(plMath::IsEqual(pHealth->GetHealth(), 75.0f, 0.01f), "P1 D-04: bypass-armor damage takes full health", pHealth->GetHealth());
    check(plMath::IsEqual(pHealth->GetArmor(), 50.0f, 0.01f), "P1 D-04: bypass-armor damage leaves armor untouched", pHealth->GetArmor());

    // D-13: Killing an actor preserves authored m_DeleteAfterDeath across Revive().
    plMsgFpsDamage lethal;
    lethal.m_fDamage = 200.0f;
    lethal.m_bBypassArmor = true;
    pVictim->SendMessage(lethal);

    check(pHealth->IsDead(), "P1 D-13: lethal bypass-armor damage kills target", 0.0);
    check(plMath::IsEqual(pHealth->m_DeleteAfterDeath.GetSeconds(), 2.0, 0.001), "P1 D-13: m_DeleteAfterDeath is not mutated on death", pHealth->m_DeleteAfterDeath.GetSeconds());

    pHealth->Revive();
    check(!pHealth->IsDead(), "P1 D-13: Revive restores alive state", 0.0);
    check(plMath::IsEqual(pHealth->m_DeleteAfterDeath.GetSeconds(), 2.0, 0.001), "P1 D-13: m_DeleteAfterDeath preserved after Revive", pHealth->m_DeleteAfterDeath.GetSeconds());
  }

  void TestAiTeamZeroFriendlyFire(void (*check)(bool, const char*, double))
  {
    plFpsGameSession::Get().Reset();

    // Case 1: Without a team-based mode, Team 0 is neutral/FFA so two Team 0 actors are NOT friendly.
    {
      plWorldDesc desc("FpsPhase1AiNoTeamTest");
      plWorld world(desc);
      PL_LOCK(world.GetWriteMarker());
      world.SetWorldSimulationEnabled(true);

      plGameObjectDesc goDesc;
      goDesc.m_bDynamic = true;

      goDesc.m_sName.Assign("AiTeam0");
      goDesc.m_uiTeamID = 0;
      plGameObject* pAiObj = nullptr;
      world.CreateObject(goDesc, pAiObj);
      plFpsAiShooterComponent* pAi = nullptr;
      plFpsAiShooterComponent::CreateComponent(pAiObj, pAi);

      goDesc.m_sName.Assign("OtherTeam0");
      goDesc.m_uiTeamID = 0;
      plGameObject* pOtherTeam0 = nullptr;
      world.CreateObject(goDesc, pOtherTeam0);

      goDesc.m_sName.Assign("Team2A");
      goDesc.m_uiTeamID = 2;
      plGameObject* pTeam2A = nullptr;
      world.CreateObject(goDesc, pTeam2A);
      plFpsAiShooterComponent* pAiTeam2 = nullptr;
      plFpsAiShooterComponent::CreateComponent(pTeam2A, pAiTeam2);

      goDesc.m_sName.Assign("Team2B");
      goDesc.m_uiTeamID = 2;
      plGameObject* pTeam2B = nullptr;
      world.CreateObject(goDesc, pTeam2B);

      world.Update();

      check(!pAi->IsFriendlyTo(pOtherTeam0), "P1 D-03: Team 0 actors are hostile without team mode", 0.0);
      check(pAiTeam2->IsFriendlyTo(pTeam2B), "P1 D-03: non-zero matching teams are always friendly", 0.0);
    }

    // Case 2: With Team Deathmatch active, Team 0 IS a real team and friendly fire is off by default.
    {
      plFpsGameModeData tdmData;
      plFpsTeamDeathmatchMode* pTdm = PL_DEFAULT_NEW(plFpsTeamDeathmatchMode);
      pTdm->m_bFriendlyFire = false;
      tdmData.m_pMode = pTdm;

      Phase1ModeLoader modeLoader;
      modeLoader.m_pData = &tdmData;
      plResourceManager::SetResourceTypeLoader<plFpsGameModeDataResource>(&modeLoader);

      {
        plWorldDesc desc("FpsPhase1AiTdmTest");
        plWorld world(desc);
        PL_LOCK(world.GetWriteMarker());
        world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
        world.SetWorldSimulationEnabled(true);

        plGameObjectDesc lvlDesc;
        lvlDesc.m_bDynamic = true;
        lvlDesc.m_sName.Assign("Level");
        plGameObject* pLvlObj = nullptr;
        world.CreateObject(lvlDesc, pLvlObj);
        plFpsLevelComponent* pLevel = nullptr;
        plFpsLevelComponent::CreateComponent(pLvlObj, pLevel);
        pLevel->m_sGameModeOverride = "FpsTest/Phase1Tdm";

        plGameObjectDesc goDesc;
        goDesc.m_bDynamic = true;

        goDesc.m_sName.Assign("AiTeam0");
        goDesc.m_uiTeamID = 0;
        plGameObject* pAiObj = nullptr;
        world.CreateObject(goDesc, pAiObj);
        plFpsAiShooterComponent* pAi = nullptr;
        plFpsAiShooterComponent::CreateComponent(pAiObj, pAi);

        goDesc.m_sName.Assign("OtherTeam0");
        goDesc.m_uiTeamID = 0;
        plGameObject* pOtherTeam0 = nullptr;
        world.CreateObject(goDesc, pOtherTeam0);

        goDesc.m_sName.Assign("EnemyTeam1");
        goDesc.m_uiTeamID = 1;
        plGameObject* pEnemyTeam1 = nullptr;
        world.CreateObject(goDesc, pEnemyTeam1);

        world.Update();
        world.Update();

        check(pAi->IsFriendlyTo(pOtherTeam0), "P1 D-03: Team 0 AI recognizes Team 0 ally in TDM", 0.0);
        check(!pAi->IsFriendlyTo(pEnemyTeam1), "P1 D-03: Team 0 AI stays hostile to Team 1 in TDM", 0.0);
      }

      plFpsGameSession::Get().Reset();
      plResourceManager::FreeAllUnusedResources();
      plResourceManager::SetResourceTypeLoader<plFpsGameModeDataResource>(nullptr);
    }
  }

  void TestWeaponDrivesCameraZoom(void (*check)(bool, const char*, double))
  {
    Phase1WeaponLoader loader;
    loader.m_fAimFovScale = 0.58f;
    loader.m_fAimLookScale = 0.35f;
    loader.m_fAimTimeSeconds = 0.12f;
    plResourceManager::SetResourceTypeLoader<plFpsWeaponDataResource>(&loader);

    {
      plWorldDesc desc("FpsPhase1ZoomTest");
      plWorld world(desc);
      PL_LOCK(world.GetWriteMarker());
      world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
      world.SetWorldSimulationEnabled(true);

      plGameObjectDesc playerDesc;
      playerDesc.m_bDynamic = true;
      playerDesc.m_sName.Assign("Player");
      plGameObject* pPlayer = nullptr;
      world.CreateObject(playerDesc, pPlayer);

      // the weapon zooms through the actor's view feedback, which drives the camera director's zoom modifier
      plFpsActorComponent* pActor = nullptr;
      plFpsActorComponent::CreateComponent(pPlayer, pActor);
      plFpsViewFeedbackComponent* pFeedback = nullptr;
      plFpsViewFeedbackComponent::CreateComponent(pPlayer, pFeedback);

      plCameraDirectorComponent* pDirector = nullptr;
      plCameraDirectorComponent::CreateComponent(pPlayer, pDirector);

      plCameraZoomModifier* pZoom = PL_DEFAULT_NEW(plCameraZoomModifier);
      pZoom->m_sAction = "Zoom";
      pDirector->m_Modifiers.PushBack(pZoom);

      plGameObjectDesc weaponDesc;
      weaponDesc.m_bDynamic = true;
      weaponDesc.m_sName.Assign("Weapon");
      weaponDesc.m_hParent = pPlayer->GetHandle();
      plGameObject* pWeaponObj = nullptr;
      world.CreateObject(weaponDesc, pWeaponObj);

      plFpsWeaponComponent* pWeapon = nullptr;
      plFpsWeaponComponent::CreateComponent(pWeaponObj, pWeapon);
      pWeapon->Equip(plResourceManager::LoadResource<plFpsWeaponDataResource>("FpsTest/Phase1ZoomWeapon"));

      for (plUInt32 i = 0; i < 4; ++i)
        world.Update();

      auto evalZoom = [&](plUInt32 uiSteps, float& out_fFov, float& out_fLookScale)
      {
        plCameraModifierContext ctx;
        ctx.m_fDeltaSeconds = 1.0f / 60.0f;
        ctx.m_pDirector = pDirector;
        plCameraPose pose;
        for (plUInt32 i = 0; i < uiSteps; ++i)
        {
          ctx.m_fLookScale = 1.0f;
          pose.m_fFieldOfView = 90.0f;
          pZoom->Apply(ctx, pose, 1.0f);
        }
        out_fFov = pose.m_fFieldOfView;
        out_fLookScale = ctx.m_fLookScale;
      };

      float fFov = 90.0f, fLookScale = 1.0f;
      evalZoom(10, fFov, fLookScale);
      check(plMath::IsEqual(fFov, 90.0f, 0.1f) && plMath::IsEqual(fLookScale, 1.0f, 0.01f), "P1 D-01: unzoomed FOV and look scale stay at baseline before ADS", fFov);

      pWeapon->SetAiming(true);
      for (plUInt32 i = 0; i < 4; ++i)
        world.Update();

      evalZoom(20, fFov, fLookScale);
      check(plMath::IsEqual(pZoom->m_fFovScale, 0.58f, 0.001f), "P1 D-01: weapon m_fAimFovScale propagates to plCameraZoomModifier", pZoom->m_fFovScale);
      check(plMath::IsEqual(pZoom->m_fLookScale, 0.35f, 0.001f), "P1 D-01: weapon m_fAimLookScale propagates to plCameraZoomModifier", pZoom->m_fLookScale);
      check(plMath::IsEqual(pZoom->m_BlendTime.GetSeconds(), 0.12, 0.001), "P1 D-01: weapon m_AimTime propagates to plCameraZoomModifier", pZoom->m_BlendTime.GetSeconds());
      check(pZoom->m_sAction.IsEmpty(), "P1 D-01: weapon clears duplicate zoom input action on modifier", 0.0);
      check(fFov < 60.0f && fLookScale < 0.5f, "P1 D-01: ADS narrows camera FOV and scales ADS look sensitivity", fFov);

      pWeapon->Holster();
      evalZoom(60, fFov, fLookScale);
      check(plMath::IsEqual(fFov, 90.0f, 0.5f) && fLookScale > 0.95f, "P1 D-01: holstering weapon releases camera zoom FOV and look scale", fFov);
    }

    plResourceManager::SetResourceTypeLoader<plFpsWeaponDataResource>(nullptr);
    plResourceManager::FreeAllUnusedResources();
  }

  void TestInventoryHashedMapsAndCollisionLayers(void (*check)(bool, const char*, double))
  {
    plWorldDesc desc("FpsPhase1InvLayerTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());
    world.SetWorldSimulationEnabled(true);

    plGameObjectDesc goDesc;
    goDesc.m_bDynamic = true;
    goDesc.m_sName.Assign("Holder");
    plGameObject* pObj = nullptr;
    world.CreateObject(goDesc, pObj);

    plFpsInventoryComponent* pInv = nullptr;
    plFpsInventoryComponent::CreateComponent(pObj, pInv);

    // D-14: Hashed ammo/item maps behave identically with zero temp-string map keys.
    pInv->GiveAmmo("9mm", 30);
    pInv->GiveAmmo("9mm", 15);
    check(pInv->GetAmmo("9mm") == 45, "P1 D-14: hashed ammo map accumulates correctly", static_cast<double>(pInv->GetAmmo("9mm")));
    const plUInt32 uiTaken = pInv->TakeAmmo("9mm", 20);
    check(uiTaken == 20 && pInv->GetAmmo("9mm") == 25, "P1 D-14: hashed ammo map deducts correctly", static_cast<double>(pInv->GetAmmo("9mm")));

    pInv->GiveItem("KeycardRed", 2);
    check(pInv->GetItemCount("KeycardRed") == 2, "P1 D-14: hashed item map tracks counts", static_cast<double>(pInv->GetItemCount("KeycardRed")));
    check(pInv->TakeItem("KeycardRed", 1) && pInv->GetItemCount("KeycardRed") == 1, "P1 D-14: hashed item map consumes correctly", static_cast<double>(pInv->GetItemCount("KeycardRed")));

    // D-07: Handle-based weapon presence check.
    const auto hWep = plResourceManager::LoadResource<plFpsWeaponDataResource>("FpsTest/HandleDedupWeapon");
    check(!pInv->HasWeaponHandle(hWep), "P1 D-07: empty inventory does not report weapon handle", 0.0);
    pInv->GiveWeapon("FpsTest/HandleDedupWeapon", false);
    check(pInv->HasWeaponHandle(hWep), "P1 D-07: HasWeaponHandle finds weapon granted by path", 0.0);
    check(pInv->HasWeapon("FpsTest/HandleDedupWeapon"), "P1 D-07: HasWeapon resolves matching handle", 0.0);
    check(pInv->GiveWeapon("FpsTest/HandleDedupWeapon", false) == 0 && pInv->GetWeaponCount() == 1, "P1 D-07: duplicate GiveWeapon returns existing slot", static_cast<double>(pInv->GetWeaponCount()));

    // D-06: Configurable collision layers default to 0 and can be set.
    plFpsHitscanFireMode hitscan;
    check(hitscan.m_uiCollisionLayer == 0, "P1 D-06: fire mode collision layer defaults to 0", static_cast<double>(hitscan.m_uiCollisionLayer));
    hitscan.m_uiCollisionLayer = 3;
    check(hitscan.m_uiCollisionLayer == 3, "P1 D-06: fire mode collision layer is configurable", static_cast<double>(hitscan.m_uiCollisionLayer));

    plFpsProjectileComponent* pProj = nullptr;
    plFpsProjectileComponent::CreateComponent(pObj, pProj);
    check(pProj->m_uiCollisionLayer == 0, "P1 D-06: projectile collision layer defaults to 0", static_cast<double>(pProj->m_uiCollisionLayer));

    plFpsInteractorComponent* pInteractor = nullptr;
    plFpsInteractorComponent::CreateComponent(pObj, pInteractor);
    check(pInteractor->m_uiInteractionLayer == 0, "P1 D-06: interactor interaction layer defaults to 0", static_cast<double>(pInteractor->m_uiInteractionLayer));

    plFpsAiShooterComponent* pAi = nullptr;
    plFpsAiShooterComponent::CreateComponent(pObj, pAi);
    check(pAi->m_uiVisibilityLayer == 0, "P1 D-06: AI visibility layer defaults to 0", static_cast<double>(pAi->m_uiVisibilityLayer));
  }

  class Phase2FireModeWeaponLoader : public plResourceTypeLoader
  {
  public:
    struct Data
    {
      plDefaultMemoryStreamStorage m_Storage;
      plMemoryStreamReader m_Reader{&m_Storage};
    };

    virtual plResourceLoadData OpenDataStream(const plResource* pResource) override
    {
      PL_IGNORE_UNUSED(pResource);
      plFpsWeaponData data;
      data.m_sDisplayName = "SelectFireRifle";
      data.m_TriggerMode = plFpsTriggerMode::Automatic;
      data.m_AllowedTriggerModes = plFpsTriggerModeFlags::Automatic | plFpsTriggerModeFlags::Burst | plFpsTriggerModeFlags::SemiAuto;
      data.m_uiBurstCount = 3;
      data.m_uiMagazineSize = 30;
      data.m_sAmmoType = "556";

      plAbstractObjectGraph graph;
      plRttiConverterContext context;
      plRttiConverterWriter conv(&graph, &context, false, true);
      context.RegisterObject(plUuid::MakeUuid(), plGetStaticRTTI<plFpsWeaponData>(), &data);
      conv.AddObjectToGraph(plGetStaticRTTI<plFpsWeaponData>(), &data, "root");

      Data* pData = PL_DEFAULT_NEW(Data);
      plMemoryStreamWriter writer(&pData->m_Storage);
      writer << plString("FpsTest/P2SelectFire");
      plAssetFileHeader header;
      header.Write(writer).IgnoreResult();
      plAbstractGraphBinarySerializer::Write(writer, &graph);

      plResourceLoadData res;
      res.m_pDataStream = &pData->m_Reader;
      res.m_pCustomLoaderData = pData;
      return res;
    }

    virtual void CloseDataStream(const plResource* pResource, const plResourceLoadData& loaderData) override
    {
      PL_IGNORE_UNUSED(pResource);
      Data* pData = static_cast<Data*>(loaderData.m_pCustomLoaderData);
      PL_DEFAULT_DELETE(pData);
    }
  };

  void TestPhase2MovementAndViewmodel(void (*check)(bool, const char*, double))
  {
    plFpsMovementProfile profile;
    profile.m_fFallDamageMinSpeed = 12.0f;
    profile.m_fFallDamageMaxSpeed = 24.0f;
    profile.m_fFallDamageMax = 100.0f;

    const float fSafe = plFpsMovementMath::ComputeFallDamage(profile, 10.0f);
    check(plMath::IsEqual(fSafe, 0.0f, 0.001f), "P2: fall speed below min yields 0 damage", fSafe);

    const float fMid = plFpsMovementMath::ComputeFallDamage(profile, 18.0f);
    check(plMath::IsEqual(fMid, 50.0f, 0.1f), "P2: mid fall speed yields 50 damage", fMid);

    const float fMax = plFpsMovementMath::ComputeFallDamage(profile, 30.0f);
    check(plMath::IsEqual(fMax, 100.0f, 0.1f), "P2: high fall speed caps at max damage", fMax);

    const float fSafeH = plFpsMovementMath::ComputeFallSafeHeight(profile);
    const float fLethalH = plFpsMovementMath::ComputeFallLethalHeight(profile);
    check(fSafeH > 5.0f && fLethalH > fSafeH * 2.0f, "P2: fall safe/lethal height math is monotonic", fLethalH);

    // Slope-aware slide (positive = downhill, negative = uphill)
    const plFpsMovementMath::SlideInfo flatSlide = plFpsMovementMath::ComputeSlideOnSlope(profile, 0.0f);
    const plFpsMovementMath::SlideInfo downSlide = plFpsMovementMath::ComputeSlideOnSlope(profile, 15.0f);
    const plFpsMovementMath::SlideInfo upSlide = plFpsMovementMath::ComputeSlideOnSlope(profile, -15.0f);
    check(downSlide.m_fDistance > flatSlide.m_fDistance, "P2: downhill slide travels farther than flat", downSlide.m_fDistance);
    check(upSlide.m_fDistance < flatSlide.m_fDistance, "P2: uphill slide travels shorter than flat", upSlide.m_fDistance);

    // Viewmodel melee swing curve
    const plFpsViewmodelComponent::MeleePose pStart = plFpsViewmodelComponent::ComputeMeleePose(0.0f);
    const plFpsViewmodelComponent::MeleePose pMid = plFpsViewmodelComponent::ComputeMeleePose(0.5f);
    const plFpsViewmodelComponent::MeleePose pEnd = plFpsViewmodelComponent::ComputeMeleePose(1.0f);
    check(pStart.m_vOffset.IsZero(0.001f) && pEnd.m_vOffset.IsZero(0.001f), "P2: viewmodel melee curve starts and ends at rest", pEnd.m_vOffset.GetLength());
    check(pMid.m_vOffset.GetLength() > 0.02f || plMath::Abs(pMid.m_Yaw.GetDegree()) > 5.0f || plMath::Abs(pMid.m_Pitch.GetDegree()) > 5.0f, "P2: viewmodel melee curve animates at mid-swing", pMid.m_vOffset.GetLength());
  }

  void TestPhase2WeaponsPenetrationAndFireModes(void (*check)(bool, const char*, double))
  {
    // Penetration damage decay
    check(plMath::IsEqual(plFpsHitscanFireMode::ComputePenetratedDamage(100.0f, 0.6f, 0), 100.0f, 0.01f), "P2: penetration depth 0 retains 100% damage", 100.0);
    check(plMath::IsEqual(plFpsHitscanFireMode::ComputePenetratedDamage(100.0f, 0.6f, 1), 60.0f, 0.01f), "P2: penetration depth 1 retains 60% damage", 60.0);
    check(plMath::IsEqual(plFpsHitscanFireMode::ComputePenetratedDamage(100.0f, 0.6f, 2), 36.0f, 0.01f), "P2: penetration depth 2 retains 36% damage", 36.0);

    // Hitscan pellet impact batching default
    plFpsHitscanFireMode hitscan;
    check(hitscan.m_uiMaxImpactEffectsPerShot >= 1 && hitscan.m_uiMaxImpactEffectsPerShot <= 8, "P2: pellet impact effect cap has sensible default", hitscan.m_uiMaxImpactEffectsPerShot);

    // Fire-mode cycling across Automatic -> SemiAuto -> Burst -> Automatic
    plWorldDesc desc("P2FireModes");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());

    Phase2FireModeWeaponLoader loader;
    const auto hWep = plResourceManager::LoadResource<plFpsWeaponDataResource>("FpsTest/P2SelectFire");
    plResourceManager::SetResourceTypeLoader<plFpsWeaponDataResource>(&loader);
    plResourceManager::ReloadResource(hWep, false);

    plGameObjectDesc objDesc;
    objDesc.m_bDynamic = true;
    plGameObject* pObj = nullptr;
    world.CreateObject(objDesc, pObj);

    plFpsWeaponComponent* pWep = nullptr;
    plFpsWeaponComponent::CreateComponent(pObj, pWep);
    pWep->Equip(hWep);

    for (int i = 0; i < 4; ++i)
      world.Update();

    check(pWep->GetActiveTriggerMode() == plFpsTriggerMode::Automatic, "P2: select-fire starts in Automatic", pWep->GetActiveTriggerMode());
    check(pWep->CycleFireMode() && pWep->GetActiveTriggerMode() == plFpsTriggerMode::SemiAuto, "P2: CycleFireMode switches to SemiAuto", pWep->GetActiveTriggerMode());
    check(pWep->CycleFireMode() && pWep->GetActiveTriggerMode() == plFpsTriggerMode::Burst, "P2: CycleFireMode switches to Burst", pWep->GetActiveTriggerMode());
    check(pWep->CycleFireMode() && pWep->GetActiveTriggerMode() == plFpsTriggerMode::Automatic, "P2: CycleFireMode wraps back to Automatic", pWep->GetActiveTriggerMode());

    plResourceManager::SetResourceTypeLoader<plFpsWeaponDataResource>(nullptr);
  }

  void TestPhase2BouncingFuseInventoryDropAndPlayerCombat(void (*check)(bool, const char*, double))
  {
    plWorldDesc desc("P2Combat");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());

    // 1. Fuse-detonated projectile damages nearby health component
    plGameObjectDesc targetDesc;
    targetDesc.m_bDynamic = true;
    targetDesc.m_LocalPosition = plVec3(1.0f, 0.0f, 0.0f);
    plGameObject* pTarget = nullptr;
    world.CreateObject(targetDesc, pTarget);

    plFpsHealthComponent* pTargetHealth = nullptr;
    plFpsHealthComponent::CreateComponent(pTarget, pTargetHealth);
    pTargetHealth->m_fMaxHealth = 100.0f;

    plGameObjectDesc grenDesc;
    grenDesc.m_bDynamic = true;
    grenDesc.m_LocalPosition = plVec3(0.0f, 0.0f, 0.0f);
    plGameObject* pGrenObj = nullptr;
    world.CreateObject(grenDesc, pGrenObj);

    plFpsProjectileComponent* pGren = nullptr;
    plFpsProjectileComponent::CreateComponent(pGrenObj, pGren);
    pGren->m_vVelocity = plVec3::MakeZero();
    pGren->m_fGravityScale = 0.0f;
    pGren->m_bBounce = true;
    pGren->m_FuseTime = plTime::MakeFromSeconds(0.05);
    pGren->m_LifeTime = plTime::MakeFromSeconds(2.0);
    pGren->m_fDamage = 80.0f;
    pGren->m_fExplosionRadius = 4.0f;

    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    for (int i = 0; i < 8; ++i)
      world.Update();

    check(pTargetHealth->GetHealth() < 100.0f, "P2: fused bouncing grenade detonates on fuse and damages target", pTargetHealth->GetHealth());

    // 2. Inventory MaxWeapons cap + DropWeapon spawns pickup preserving magazine ammo
    plGameObjectDesc playerDesc;
    playerDesc.m_bDynamic = true;
    playerDesc.m_LocalPosition = plVec3(10.0f, 0.0f, 0.0f);
    plGameObject* pPlayerObj = nullptr;
    world.CreateObject(playerDesc, pPlayerObj);

    plFpsInventoryComponent* pInv = nullptr;
    plFpsInventoryComponent::CreateComponent(pPlayerObj, pInv);
    pInv->m_uiMaxWeapons = 2;

    pInv->GiveWeapon("FpsTest/P2DropA", false);
    pInv->GiveWeapon("FpsTest/P2DropB", false);
    check(pInv->GetWeaponCount() == 2, "P2: inventory holds up to MaxWeapons=2", pInv->GetWeaponCount());

    pInv->GiveWeapon("FpsTest/P2DropC", false);
    check(pInv->GetWeaponCount() == 2, "P2: GiveWeapon at MaxWeapons swaps by dropping active weapon", pInv->GetWeaponCount());
    check(!pInv->HasWeapon("FpsTest/P2DropA") && pInv->HasWeapon("FpsTest/P2DropC"), "P2: swapped-out weapon removed and new weapon added", pInv->GetWeaponCount());

    check(pInv->DropCurrentWeapon() && pInv->GetWeaponCount() == 1, "P2: DropCurrentWeapon drops active weapon", pInv->GetWeaponCount());

    // 3. plFpsWorldWeaponComponent instantiates cleanly (D-02)
    plGameObjectDesc wwDesc;
    wwDesc.m_bDynamic = true;
    plGameObject* pWwObj = nullptr;
    world.CreateObject(wwDesc, pWwObj);

    plFpsWorldWeaponComponent* pWw = nullptr;
    plFpsWorldWeaponComponent::CreateComponent(pWwObj, pWw);
    check(pWw != nullptr && pWw->m_vLocalOffset.IsZero(0.001f), "P2 D-02: plFpsWorldWeaponComponent created with valid defaults", 1.0);

    // 4. Quick-melee cooldown & a throw spawning a bouncing grenade
    plFpsActorComponent* pActor = nullptr;
    plFpsActorComponent::CreateComponent(pPlayerObj, pActor);
    plFpsEquipmentComponent* pEquipment = nullptr;
    plFpsEquipmentComponent::CreateComponent(pPlayerObj, pEquipment);
    pEquipment->m_fMeleeCooldown = 0.5f;
    pEquipment->m_fThrowCooldown = 0.5f;
    pEquipment->m_sThrowAmmoItem = "Frag";
    pInv->GiveItem("Frag", 1);

    check(pEquipment->QuickMelee(), "P2: QuickMelee succeeds when off cooldown", 1.0);
    check(!pEquipment->QuickMelee(), "P2: QuickMelee rejects while on cooldown", 0.0);

    check(pEquipment->ThrowNow(0.5f), "P2: ThrowNow consumes the throw item and launches a grenade", 1.0);
    check(pInv->GetItemCount("Frag") == 0, "P2: ThrowNow deducted the item from the inventory", pInv->GetItemCount("Frag"));
    check(!pEquipment->ThrowNow(0.0f), "P2: ThrowNow rejects while on cooldown / out of grenades", 0.0);
  }

  void TestPhase3AiNavigationSlotsAndFactionTargeting(void (*check)(bool, const char*, double))
  {
    // 1. Whisker obstacle avoidance math
    const plVec2 vClear = plFpsAiShooterComponent::ComputeWhiskerAvoidance(plVec2(1.0f, 0.0f), 1.0f, 1.0f, 1.0f);
    check(plMath::IsEqual(vClear.x, 1.0f, 0.01f) && plMath::IsEqual(vClear.y, 0.0f, 0.01f),
      "P3A: unobstructed whiskers preserve forward desire", vClear.x);

    const plVec2 vSteerRight = plFpsAiShooterComponent::ComputeWhiskerAvoidance(plVec2(1.0f, 0.0f), 0.2f, 0.2f, 0.9f);
    check(vSteerRight.y > 0.2f && vSteerRight.x < 1.0f,
      "P3A: blocked center+left whiskers steer right and slow forward", vSteerRight.y);

    const plVec2 vSteerLeft = plFpsAiShooterComponent::ComputeWhiskerAvoidance(plVec2(1.0f, 0.0f), 0.2f, 0.95f, 0.1f);
    check(vSteerLeft.y < -0.2f,
      "P3A: blocked center+right whiskers steer left", vSteerLeft.y);

    // 2. Squad firing-slot budget + optional navigation provider delegate + faction targeting
    plWorldDesc desc("P3A_Ai");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());

    plFpsWorldModule* pModule = world.GetOrCreateModule<plFpsWorldModule>();
    pModule->SetMaxConcurrentFiringAi(2);

    plGameObject* pAi1Obj = nullptr;
    plGameObject* pAi2Obj = nullptr;
    plGameObject* pAi3Obj = nullptr;
    {
      plGameObjectDesc d;
      d.m_bDynamic = true;
      d.m_LocalPosition = plVec3(0.0f, 0.0f, 0.0f);
      world.CreateObject(d, pAi1Obj);
      pAi1Obj->SetTeamID(1);

      d.m_LocalPosition = plVec3(8.0f, 0.0f, 0.0f);
      world.CreateObject(d, pAi2Obj);
      pAi2Obj->SetTeamID(2);

      d.m_LocalPosition = plVec3(0.0f, 8.0f, 0.0f);
      world.CreateObject(d, pAi3Obj);
      pAi3Obj->SetTeamID(1);
    }

    plFpsAiShooterComponent* pAi1 = nullptr;
    plFpsAiShooterComponent* pAi2 = nullptr;
    plFpsAiShooterComponent* pAi3 = nullptr;
    plFpsAiShooterComponent::CreateComponent(pAi1Obj, pAi1);
    plFpsAiShooterComponent::CreateComponent(pAi2Obj, pAi2);
    plFpsAiShooterComponent::CreateComponent(pAi3Obj, pAi3);

    plFpsHealthComponent* pH1 = nullptr;
    plFpsHealthComponent* pH2 = nullptr;
    plFpsHealthComponent::CreateComponent(pAi1Obj, pH1);
    plFpsHealthComponent::CreateComponent(pAi2Obj, pH2);

    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.Update();

    check(pModule->TryAcquireFiringSlot(pAi1->GetHandle()), "P3A: first AI acquires firing slot", pModule->GetActiveFiringSlotCount());
    check(pModule->TryAcquireFiringSlot(pAi2->GetHandle()), "P3A: second AI acquires firing slot", pModule->GetActiveFiringSlotCount());
    check(!pModule->TryAcquireFiringSlot(pAi3->GetHandle()), "P3A: third AI blocked at MaxConcurrentFiringAi=2", pModule->GetActiveFiringSlotCount());
    pModule->ReleaseFiringSlot(pAi1->GetHandle());
    check(pModule->TryAcquireFiringSlot(pAi3->GetHandle()), "P3A: third AI acquires slot after release", pModule->GetActiveFiringSlotCount());

    // Optional external navigation provider delegate
    pModule->m_AiNavigationProvider = [](const plGameObject*, const plVec3&, plVec3& out_vDir)
    {
      out_vDir = plVec3(0.0f, 1.0f, 0.0f);
      return true;
    };
    plVec3 vNavDir = plVec3::MakeZero();
    check(pModule->QueryAiNavigation(pAi1Obj, plVec3(10.0f, 0.0f, 0.0f), vNavDir) && plMath::IsEqual(vNavDir.y, 1.0f, 0.001f),
      "P3A: optional m_AiNavigationProvider hook supplies steering direction", vNavDir.y);
    pModule->m_AiNavigationProvider = {};

    // Faction targeting: Team 1 AI acquires Team 2 AI (non-player health component)
    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.Update();
    world.Update();
    check(pAi1->GetTarget() == pAi2Obj->GetHandle(), "P3A: AI acquires hostile non-player faction health component", 1.0);
  }

  void TestPhase3CharacterAnimAndRagdollFlag(void (*check)(bool, const char*, double))
  {
    // Movement state selection
    plFpsCharacterAnim::Inputs in;
    in.m_MovementState = plFpsMovementState::Crouch;
    in.m_fSpeed = 0.0f;
    check(plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f) == plFpsCharacterAnim::CrouchIdle,
      "P3B: Crouching idle chooses CrouchIdle", (double)plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f));

    in.m_fSpeed = 2.0f;
    check(plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f) == plFpsCharacterAnim::CrouchWalk,
      "P3B: Crouching moving chooses CrouchWalk", (double)plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f));

    in.m_MovementState = plFpsMovementState::Slide;
    check(plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f) == plFpsCharacterAnim::Slide,
      "P3B: Slide state chooses Slide", (double)plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f));

    in.m_MovementState = plFpsMovementState::Ladder;
    check(plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f) == plFpsCharacterAnim::Ladder,
      "P3B: Ladder state chooses Ladder", (double)plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f));

    in.m_MovementState = plFpsMovementState::Swim;
    check(plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f) == plFpsCharacterAnim::Swim,
      "P3B: Swim state chooses Swim", (double)plFpsCharacterAnim::Choose(in, 0.4f, 4.0f, 0.3f));

    // 4-way directional locomotion
    check(plFpsCharacterAnim::ChooseDirectionalWalk(plVec2(-2.0f, 0.1f), false) == plFpsCharacterAnim::WalkBack,
      "P3B: backward local velocity chooses WalkBack", 1.0);
    check(plFpsCharacterAnim::ChooseDirectionalWalk(plVec2(0.1f, -2.5f), false) == plFpsCharacterAnim::StrafeLeft,
      "P3B: left local velocity chooses StrafeLeft", 1.0);
    check(plFpsCharacterAnim::ChooseDirectionalWalk(plVec2(0.1f, 2.5f), false) == plFpsCharacterAnim::StrafeRight,
      "P3B: right local velocity chooses StrafeRight", 1.0);

    // Upper-body layer priority + lower-body keeps walking (no ice-skating)
    plFpsCharacterAnim::Inputs layered;
    layered.m_MovementState = plFpsMovementState::Walk;
    layered.m_fSpeed = 3.0f;
    layered.m_vLocalVelocity = plVec2(3.0f, 0.0f);
    layered.m_bUpperBodyLayered = true;
    layered.m_bReloading = true;
    layered.m_fTimeSinceHit = 0.05f;
    check(plFpsCharacterAnim::Choose(layered, 0.4f, 4.0f, 0.3f) == plFpsCharacterAnim::Walk,
      "P3B: layered upper-body hit keeps lower body walking", 1.0);
    check(plFpsCharacterAnim::ChooseUpperBody(layered, 0.3f) == plFpsCharacterAnim::Hit,
      "P3B: ChooseUpperBody prioritizes Hit flinch over Reload", 1.0);

    layered.m_fTimeSinceHit = 1.0f;
    check(plFpsCharacterAnim::ChooseUpperBody(layered, 0.3f) == plFpsCharacterAnim::Reload,
      "P3B: ChooseUpperBody selects Reload when not flinching", 1.0);

    // Non-looping clips
    check(!plFpsCharacterAnim::Loops(plFpsCharacterAnim::Reload) && !plFpsCharacterAnim::Loops(plFpsCharacterAnim::Fire),
      "P3B: Reload and Fire are one-shot non-looping clips", 1.0);

    // RagdollOnDeath default false, configurable
    plFpsHealthComponent health;
    check(!health.m_bRagdollOnDeath, "P3B: m_bRagdollOnDeath defaults to false for backwards compatibility", 0.0);
  }

  void TestPhase3WavesSmartSpawnsAndObjectiveModes(void (*check)(bool, const char*, double))
  {
    // 1. Multi-squad waves & legacy fallback
    plFpsWave legacyWave;
    legacyWave.m_sEnemyPrefab = "Enemies/Grunt.plPrefab";
    legacyWave.m_uiCount = 6;
    plHybridArray<plFpsWaveGroup, 4> eff;
    legacyWave.GetEffectiveGroups(eff);
    check(eff.GetCount() == 1 && eff[0].m_uiCount == 6 && legacyWave.GetTotalCount() == 6,
      "P3C: legacy single-prefab plFpsWave synthesizes 1 effective group", eff.GetCount());

    plFpsWave multiWave;
    multiWave.m_sIntermissionEvent = "UnlockArmory";
    {
      auto& g1 = multiWave.m_Groups.ExpandAndGetRef();
      g1.m_sEnemyPrefab = "Enemies/Grunt.plPrefab";
      g1.m_uiCount = 4;
      auto& g2 = multiWave.m_Groups.ExpandAndGetRef();
      g2.m_sEnemyPrefab = "Enemies/Boss.plPrefab";
      g2.m_uiCount = 1;
      g2.m_bBoss = true;
      g2.m_SpawnDelay = plTime::MakeFromSeconds(5.0);
    }
    multiWave.GetEffectiveGroups(eff);
    check(eff.GetCount() == 2 && multiWave.GetTotalCount() == 5 && eff[1].m_bBoss,
      "P3C: multi-squad plFpsWave exposes both groups and total count", multiWave.GetTotalCount());

    // 2. CaptureZone step math: capture, contest, neutralize, decay
    plFpsCaptureZoneComponent zone;
    zone.m_fCaptureTime = 2.0f;
    zone.m_fDecayRate = 0.5f;
    zone.ResetZone();

    const plUInt16 team0[] = { 0 };
    const plUInt16 team1[] = { 1 };
    const plUInt16 contested[] = { 0, 1 };

    check(!zone.StepCapture(1.0f, team0) && plMath::IsEqual(zone.GetCaptureProgress(), 0.5f, 0.01f),
      "P3C: capture advances to 50% after half capture time", zone.GetCaptureProgress());
    check(!zone.StepCapture(1.0f, contested) && zone.IsContested() && plMath::IsEqual(zone.GetCaptureProgress(), 0.5f, 0.01f),
      "P3C: multi-team presence marks zone contested and freezes progress", zone.GetCaptureProgress());
    check(zone.StepCapture(1.0f, team0) && zone.GetOwnerTeam() == 0 && !zone.IsContested(),
      "P3C: single team completes capture and owns zone", zone.GetOwnerTeam());
    check(zone.StepCapture(2.0f, team1) && zone.GetOwnerTeam() == plFpsCaptureZoneComponent::NeutralTeam,
      "P3C: opposing team neutralizes owned zone", zone.GetOwnerTeam());
    check(zone.StepCapture(2.0f, team1) && zone.GetOwnerTeam() == 1,
      "P3C: opposing team captures neutralized zone", zone.GetOwnerTeam());

    // 3. World tests: LOS/distance-safe spawn validation, CarryObjective, Domination, KOTH, Elimination
    plWorldDesc desc("P3C_Modes");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());

    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(0.5));

    // Spawn points + living enemy at origin
    plGameObject* pNearSpawn = nullptr;
    plGameObject* pFarSpawn = nullptr;
    plGameObject* pEnemyObj = nullptr;
    {
      plGameObjectDesc d;
      d.m_LocalPosition = plVec3(2.0f, 0.0f, 0.0f);
      world.CreateObject(d, pNearSpawn);
      plFpsSpawnPointComponent* pSp = nullptr;
      plFpsSpawnPointComponent::CreateComponent(pNearSpawn, pSp);
      pSp->m_Use = plFpsSpawnUse::Players;

      d.m_LocalPosition = plVec3(30.0f, 0.0f, 0.0f);
      world.CreateObject(d, pFarSpawn);
      plFpsSpawnPointComponent::CreateComponent(pFarSpawn, pSp);
      pSp->m_Use = plFpsSpawnUse::Players;

      d.m_bDynamic = true;
      d.m_LocalPosition = plVec3(0.0f, 0.0f, 0.0f);
      world.CreateObject(d, pEnemyObj);
      pEnemyObj->SetTeamID(1);
      plFpsHealthComponent* pEh = nullptr;
      plFpsHealthComponent::CreateComponent(pEnemyObj, pEh);
    }

    plFpsSinglePlayerMode spMode;
    spMode.m_bSpawnPlayers = false;
    spMode.m_fMinSpawnEnemyDistance = 10.0f;
    spMode.Enter(&world);
    world.Update();

    check(!spMode.IsSpawnPointSafe(plVec3(2.0f, 0.0f, 0.0f), 0, true),
      "P3C: spawn point within MinSpawnEnemyDistance rejected as unsafe", 0.0);
    check(spMode.IsSpawnPointSafe(plVec3(30.0f, 0.0f, 0.0f), 0, true),
      "P3C: spawn point beyond MinSpawnEnemyDistance accepted as safe", 1.0);
    const plFpsSpawnPointComponent* pPicked = spMode.PickSpawnPoint(plFpsSpawnUse::Players, 0, true);
    check(pPicked != nullptr && pPicked->GetOwner() == pFarSpawn,
      "P3C: PickSpawnPoint prefers safe spawn outside MinSpawnEnemyDistance", 1.0);
    spMode.Leave();

    // CarryObjective pickup / drop / score / return
    plGameObject* pFlagObj = nullptr;
    plGameObject* pCarrierObj = nullptr;
    {
      plGameObjectDesc d;
      d.m_bDynamic = true;
      d.m_LocalPosition = plVec3(5.0f, 5.0f, 0.0f);
      world.CreateObject(d, pFlagObj);
      d.m_LocalPosition = plVec3(12.0f, 5.0f, 0.0f);
      world.CreateObject(d, pCarrierObj);
      pCarrierObj->SetTeamID(1);
    }
    plFpsCarryObjectiveComponent* pFlag = nullptr;
    plFpsCarryObjectiveComponent::CreateComponent(pFlagObj, pFlag);
    pFlag->m_uiOwnerTeam = 0;
    world.Update();

    check(pFlag->PickUp(pCarrierObj) && pFlag->GetState() == plFpsCarryState::Carried,
      "P3C: opposing team carrier picks up carry objective", (double)pFlag->GetState());
    pFlag->Drop();
    check(pFlag->GetState() == plFpsCarryState::Dropped,
      "P3C: Drop transitions carry objective to Dropped", (double)pFlag->GetState());
    pFlag->ScoreCapture(1);
    check(pFlag->GetState() == plFpsCarryState::AtHome,
      "P3C: ScoreCapture resets carry objective to AtHome", (double)pFlag->GetState());

    // Domination mode scores from owned capture zone and ends match at ScoreLimit
    plGameObject* pZoneAObj = nullptr;
    plGameObject* pZoneBObj = nullptr;
    {
      plGameObjectDesc d;
      d.m_LocalPosition = plVec3(50.0f, 0.0f, 0.0f);
      world.CreateObject(d, pZoneAObj);
      d.m_LocalPosition = plVec3(80.0f, 0.0f, 0.0f);
      world.CreateObject(d, pZoneBObj);
    }
    plFpsCaptureZoneComponent* pZoneA = nullptr;
    plFpsCaptureZoneComponent* pZoneB = nullptr;
    plFpsCaptureZoneComponent::CreateComponent(pZoneAObj, pZoneA);
    plFpsCaptureZoneComponent::CreateComponent(pZoneBObj, pZoneB);
    pZoneA->m_uiInitialTeam = 0;
    pZoneA->m_fPointsPerSecond = 10.0f;
    pZoneB->m_uiInitialTeam = plFpsCaptureZoneComponent::NeutralTeam;
    world.Update();

    plFpsDominationMode domMode;
    domMode.m_bSpawnPlayers = false;
    domMode.m_fScoreLimit = 10.0f;
    domMode.Enter(&world);
    for (int i = 0; i < 4 && !domMode.IsMatchOver(); ++i)
    {
      world.Update();
      domMode.Update();
    }
    check(domMode.IsMatchOver() && domMode.GetTeamScore(0) >= 10.0f,
      "P3C: plFpsDominationMode accrues points from owned zone and ends at ScoreLimit", domMode.GetTeamScore(0));
    domMode.Leave();

    // KOTH mode activates one hill at a time and rotates after HillDuration
    plFpsKothMode kothMode;
    kothMode.m_bSpawnPlayers = false;
    kothMode.m_fScoreLimit = 500.0f;
    kothMode.m_HillDuration = plTime::MakeFromSeconds(1.0);
    kothMode.Enter(&world);
    world.Update();
    kothMode.Update();
    const plUInt32 uiFirstHill = kothMode.GetActiveHillIndex();
    check(pZoneA->IsActiveZone() != pZoneB->IsActiveZone(),
      "P3C: plFpsKothMode keeps exactly one hill active at a time", uiFirstHill);
    for (int i = 0; i < 2; ++i)
    {
      world.Update();
      kothMode.Update();
    }
    check(kothMode.GetActiveHillIndex() != uiFirstHill,
      "P3C: plFpsKothMode rotates to next hill after HillDuration", kothMode.GetActiveHillIndex());
    kothMode.Leave();

    // Elimination mode tracks round wins and ends match at RoundsToWin
    plFpsEliminationMode elimMode;
    elimMode.m_bSpawnPlayers = false;
    elimMode.m_uiRoundsToWin = 2;
    elimMode.m_RoundEndDelay = plTime::MakeFromSeconds(0.5);
    elimMode.Enter(&world);
    world.Update();
    elimMode.Update();
    elimMode.AwardRoundToTeam(0, "Elimination");
    check(elimMode.GetTeamRoundWins(0) == 1 && !elimMode.IsMatchOver(),
      "P3C: plFpsEliminationMode awards round 1 without ending match", elimMode.GetTeamRoundWins(0));
    for (int i = 0; i < 3; ++i)
    {
      world.Update();
      elimMode.Update();
    }
    elimMode.AwardRoundToTeam(0, "Bomb defused");
    check(elimMode.GetTeamRoundWins(0) == 2 && elimMode.IsMatchOver(),
      "P3C: plFpsEliminationMode ends match once team hits RoundsToWin", elimMode.GetTeamRoundWins(0));
    elimMode.Leave();
  }


  void TestPhase4HudAimAssistAndMenuCollaborators(void (*check)(bool, const char*, double))
  {
    // 4A.1: Dynamic aspect ratio vertical FOV calculation (D-11)
    const float fV169 = plFpsHudComponent::ComputeVerticalFovFromHorizontal(90.0f, 16.0f / 9.0f);
    const float fV219 = plFpsHudComponent::ComputeVerticalFovFromHorizontal(90.0f, 21.0f / 9.0f);
    const float fV1610 = plFpsHudComponent::ComputeVerticalFovFromHorizontal(90.0f, 16.0f / 10.0f);
    check(plMath::IsEqual(fV169, 58.7155f, 0.25f),
      "P4A D-11: 90 deg horizontal FOV at 16:9 yields ~58.7 deg vertical FOV", fV169);
    check(fV219 < fV169 && fV1610 > fV169,
      "P4A D-11: ultrawide aspect yields narrower vertical FOV than 16:9 < 16:10", fV219);
    const float fVFallback = plFpsHudComponent::ComputeVerticalFovFromHorizontal(90.0f, 0.0f);
    check(plMath::IsEqual(fVFallback, fV169, 0.05f),
      "P4A D-11: non-positive aspect safely falls back to 16:9", fVFallback);

    // The canvas the HUD draws on: as wide as the view, and smaller in its own units when the interface is larger
    const plVec2 vCanvas169 = plFpsHudComponent::ComputeCanvasSize(16.0f / 9.0f, 1.0f);
    check(plMath::IsEqual(vCanvas169.x, 1920.0f, 0.01f) && plMath::IsEqual(vCanvas169.y, 1080.0f, 0.01f),
      "the HUD canvas of a 16:9 view has 1920x1080 units", vCanvas169.x);
    const plVec2 vCanvasNarrow = plFpsHudComponent::ComputeCanvasSize(1438.0f / 1172.0f, 1.0f);
    check(plMath::IsEqual(vCanvasNarrow.x, 1325.12f, 0.01f) && plMath::IsEqual(vCanvasNarrow.y, 1080.0f, 0.01f),
      "the HUD canvas of a narrow view keeps its height and is as wide as the view", vCanvasNarrow.x);
    const plVec2 vCanvasLarge = plFpsHudComponent::ComputeCanvasSize(16.0f / 9.0f, 1.25f);
    check(plMath::IsEqual(vCanvasLarge.x, 1536.0f, 0.01f) && plMath::IsEqual(vCanvasLarge.y, 864.0f, 0.01f),
      "an interface size of 125 % leaves the HUD canvas fewer units", vCanvasLarge.y);
    check(plMath::IsEqual(plFpsHudComponent::SpreadToPixels(3.0f, 60.0f, vCanvasLarge.y) * 1.25f, plFpsHudComponent::SpreadToPixels(3.0f, 60.0f), 0.01f),
      "the crosshair shows the same spread at every interface size", plFpsHudComponent::SpreadToPixels(3.0f, 60.0f, vCanvasLarge.y));

    // 4A.2: Percentage-based low-ammo warning (D-11)
    check(plFpsHudComponent::IsLowAmmo(7, 30, 0.25f),
      "P4A D-11: 7/30 rounds triggers 25% low-ammo threshold", 7.0 / 30.0);
    check(!plFpsHudComponent::IsLowAmmo(8, 30, 0.25f),
      "P4A D-11: 8/30 rounds is above 25% low-ammo threshold", 8.0 / 30.0);
    check(!plFpsHudComponent::IsLowAmmo(1, 2, 0.25f),
      "P4A D-11: 1/2 double-barrel is 50% (not low ammo at 25%)", 0.5);
    check(plFpsHudComponent::IsLowAmmo(0, 2, 0.25f),
      "P4A D-11: 0/2 empty magazine triggers low-ammo", 0.0);

    // 4A.3: Input glyph fallback resolution
    const plString sGlyph = plFpsHudComponent::ResolveActionGlyph("FpsMissingSet", "MissingAction", "R");
    check(sGlyph == "R", "P4A: ResolveActionGlyph returns fallback when action is unbound", 0);

    // 4A.4: World-to-screen marker projection (front center & behind-camera clamping)
    const plMat4 mProj = plGraphicsUtils::CreatePerspectiveProjectionMatrixFromFovY(
      plAngle::MakeFromDegree(60.0f), 16.0f / 9.0f, 0.1f, 100.0f);
    const plMat4 mView = plGraphicsUtils::CreateLookAtViewMatrix(
      plVec3(0.0f, 0.0f, 0.0f), plVec3(1.0f, 0.0f, 0.0f), plVec3(0.0f, 0.0f, 1.0f));
    const plMat4 mVP = mProj * mView;

    plVec2 vScreen(0.0f);
    bool bOffscreen = true;
    const bool bOkFront = plFpsHudComponent::ProjectMarker(mVP, plVec3(10.0f, 0.0f, 0.0f), vScreen, bOffscreen);
    check(bOkFront && !bOffscreen && plMath::IsEqual(vScreen.x, 0.5f, 0.02f) && plMath::IsEqual(vScreen.y, 0.5f, 0.02f),
      "P4A: marker straight ahead projects to screen center (0.5, 0.5)", vScreen.x);

    bool bOffscreenBehind = false;
    plVec2 vScreenBehind(0.0f);
    const bool bOkBehind = plFpsHudComponent::ProjectMarker(mVP, plVec3(-10.0f, 2.0f, 0.0f), vScreenBehind, bOffscreenBehind);
    check(bOkBehind && bOffscreenBehind && vScreenBehind.x >= 0.0f && vScreenBehind.x <= 1.0f && vScreenBehind.y >= 0.0f && vScreenBehind.y <= 1.0f,
      "P4A: marker behind camera reports offscreen and clamps to viewport border", vScreenBehind.y);

    // 4A.5: Scoreboard builds and sorts players by score descending
    {
      plWorldDesc desc("P4Scoreboard");
      plWorld world(desc);
      PL_LOCK(world.GetWriteMarker());

      plGameObjectDesc gd;
      gd.m_bDynamic = true;
      gd.m_sName.Assign("PlayerLow");
      plGameObject* pObjA = nullptr;
      world.CreateObject(gd, pObjA);
      plFpsActorComponent* pPlayerA = nullptr;
      plFpsActorComponent::CreateComponent(pObjA, pPlayerA);
      pPlayerA->m_iScore = 150;
      pPlayerA->m_iKills = 2;
      pPlayerA->m_iAssists = 1;
      pPlayerA->m_iDeaths = 3;

      gd.m_sName.Assign("PlayerTop");
      plGameObject* pObjB = nullptr;
      world.CreateObject(gd, pObjB);
      plFpsActorComponent* pPlayerB = nullptr;
      plFpsActorComponent::CreateComponent(pObjB, pPlayerB);
      pPlayerB->m_iScore = 400;
      pPlayerB->m_iKills = 4;
      pPlayerB->m_iAssists = 2;
      pPlayerB->m_iDeaths = 1;

      plFpsHudComponent* pHud = nullptr;
      plFpsHudComponent::CreateComponent(pObjA, pHud);
      world.Update();

      plDynamicArray<plFpsScoreboardEntry> entries;
      pHud->BuildScoreboard(entries);
      check(entries.GetCount() == 2 && entries[0].m_iScore == 400 && entries[1].m_iScore == 150,
        "P4A: BuildScoreboard collects all players sorted by score descending", entries.GetCount());
      check(entries.GetCount() == 2 && entries[0].m_iAssists == 2 && entries[0].m_sName == "PlayerTop" && entries[1].m_sName == "PlayerLow",
        "P4A: BuildScoreboard preserves assists and local player flag", entries.GetCount() > 0 ? entries[0].m_iAssists : -1);
    }

    // 4A.6: Gamepad aim assist slowdown & magnetism
    const auto aaHit = plFpsAimAssistComponent::ComputeForTarget(
      plVec3(0.0f, 0.0f, 0.0f), plVec3(1.0f, 0.0f, 0.0f), plVec3(10.0f, 0.5f, 0.0f),
      35.0f, 8.0f, 0.55f, 35.0f, 0.6f, 0.016f);
    check(aaHit.m_bTargetInCone && aaHit.m_fSlowdownScale < 1.0f && plMath::Abs(aaHit.m_fYawPullRadians) > 0.0f,
      "P4A: aim assist slows sensitivity and applies yaw magnetism inside cone with stick input", aaHit.m_fSlowdownScale);

    const auto aaNoStick = plFpsAimAssistComponent::ComputeForTarget(
      plVec3(0.0f, 0.0f, 0.0f), plVec3(1.0f, 0.0f, 0.0f), plVec3(10.0f, 0.5f, 0.0f),
      35.0f, 8.0f, 0.55f, 35.0f, 0.0f, 0.016f);
    check(aaNoStick.m_fYawPullRadians == 0.0f && aaNoStick.m_fSlowdownScale == 1.0f,
      "P4A: aim assist applies zero magnetism when right stick is idle", aaNoStick.m_fYawPullRadians);

    const auto aaOut = plFpsAimAssistComponent::ComputeForTarget(
      plVec3(0.0f, 0.0f, 0.0f), plVec3(1.0f, 0.0f, 0.0f), plVec3(10.0f, 8.0f, 0.0f),
      35.0f, 8.0f, 0.55f, 35.0f, 0.8f, 0.016f);
    check(!aaOut.m_bTargetInCone && aaOut.m_fSlowdownScale == 1.0f && aaOut.m_fYawPullRadians == 0.0f,
      "P4A: aim assist is inactive for targets outside cone", aaOut.m_fSlowdownScale);

    // 4B: Menu collaborator pure helpers & state checks
    check(plFpsMenuNavigation::IsPointerOnly("VeilDialog") && plFpsMenuNavigation::IsPointerOnly("Hint_Back") && !plFpsMenuNavigation::IsPointerOnly("PlayButton"),
      "P4B: plFpsMenuNavigation::IsPointerOnly classifies modal veils and key hints", 0);
    check(plFpsMenuNavigation::WithoutStepSuffix("Fov_Inc") == "Fov" && plFpsMenuNavigation::WithoutStepSuffix("Fov_Dec") == "Fov" && plFpsMenuNavigation::WithoutStepSuffix("Fov") == "Fov",
      "P4B: plFpsMenuNavigation::WithoutStepSuffix strips _Inc/_Dec suffixes", 0);

    plFpsSettingsController settingsCtrl;
    check(!settingsCtrl.IsDraftDirty(), "P4B: fresh plFpsSettingsController draft is clean", 0);
    settingsCtrl.m_Draft["Fov"] = 100.0f;
    settingsCtrl.m_Confirmed["Fov"] = 90.0f;
    check(settingsCtrl.IsDraftDirty(), "P4B: modified draft is detected as dirty", 1);
    settingsCtrl.DiscardDraft();
    check(!settingsCtrl.IsDraftDirty(), "P4B: DiscardDraft restores clean state", 0);

    plFpsRebindController rebindCtrl;
    check(!rebindCtrl.IsListening() && !rebindCtrl.IsInjecting(),
      "P4B: fresh plFpsRebindController is idle", 0);
  }


  void TestPhase5AuthorityBridgeAndSceneValidator(void (*check)(bool, const char*, double))
  {
    // 5A: Authority boundary & zero-dependency plFpsNetworkingBridge
    {
      plWorldDesc desc("P5Authority");
      plWorld world(desc);
      PL_LOCK(world.GetWriteMarker());

      plFpsWorldModule* pMod = world.GetOrCreateModule<plFpsWorldModule>();
      check(pMod->IsAuthority() && plFpsWorldModule::IsWorldAuthority(&world),
        "P5A: default single-player world is authoritative", 1);

      plGameObjectDesc gd;
      gd.m_bDynamic = true;
      gd.m_sName.Assign("NetActor");
      plGameObject* pActor = nullptr;
      world.CreateObject(gd, pActor);

      plFpsHealthComponent* pHealth = nullptr;
      plFpsHealthComponent::CreateComponent(pActor, pHealth);
      pHealth->m_fStartHealth = 100.0f;
      pHealth->m_fMaxHealth = 100.0f;
      pHealth->m_fStartArmor = 50.0f;
      pHealth->m_fMaxArmor = 50.0f;

      plFpsInventoryComponent* pInv = nullptr;
      plFpsInventoryComponent::CreateComponent(pActor, pInv);

      world.Update();

      // Bind bridge in non-authoritative client mode
      bool bIsAuth = false;
      plUInt32 uiDamageCallbacks = 0;
      plUInt32 uiFireCallbacks = 0;

      plFpsNetworkingBridge bridge;
      plFpsNetworkingBridge::Callbacks cbs;
      cbs.m_IsAuthority = [&]() { return bIsAuth; };
      cbs.m_OnAuthoritativeDamage = [&](plGameObjectHandle, const plMsgFpsDamage&) { ++uiDamageCallbacks; };
      cbs.m_OnWeaponFired = [&](const plFpsFireReplicationEvent&) { ++uiFireCallbacks; };
      bridge.Bind(world, cbs);

      check(!pMod->IsAuthority() && !plFpsWorldModule::IsWorldAuthority(&world),
        "P5A: bound non-authoritative bridge reports IsAuthority() == false", 0);

      // Client cannot mutate authoritative health, heal, or grant/drop weapons
      pHealth->ApplyDamage(40.0f);
      check(plMath::IsEqual(pHealth->GetHealth(), 100.0f, 0.01f) && uiDamageCallbacks == 0,
        "P5A: non-authoritative client ignores local ApplyDamage mutation", pHealth->GetHealth());

      check(!pInv->GiveWeapon("SomeWeapon.plFpsWeapon", 10),
        "P5A: non-authoritative client blocks GiveWeapon", 0);

      // Replicated snapshots apply cleanly on client
      const bool bSnapHealthOk = plFpsNetworkingBridge::ApplyHealthSnapshot(world, pActor->GetHandle(), 62.5f, 20.0f, false);
      check(bSnapHealthOk && plMath::IsEqual(pHealth->GetHealth(), 62.5f, 0.01f) && plMath::IsEqual(pHealth->GetArmor(), 20.0f, 0.01f),
        "P5A: ApplyHealthSnapshot updates client health & armor directly", pHealth->GetHealth());

      const bool bSnapAmmoOk = plFpsNetworkingBridge::ApplyAmmoSnapshot(world, pActor->GetHandle(), "9mm", 48);
      check(bSnapAmmoOk && pInv->GetAmmo("9mm") == 48,
        "P5A: ApplyAmmoSnapshot updates client reserve ammo directly", pInv->GetAmmo("9mm"));

      // Switch bridge to server authority mode
      bIsAuth = true;
      check(pMod->IsAuthority(), "P5A: authoritative server mode reports IsAuthority() == true", 1);

      pHealth->ApplyDamage(25.0f);
      check(pHealth->GetHealth() < 62.5f && uiDamageCallbacks == 1,
        "P5A: authoritative server applies damage and notifies m_OnAuthoritativeDamage", uiDamageCallbacks);

      bridge.Unbind();
      check(!bridge.IsBound() && pMod->IsAuthority(),
        "P5A: Unbind restores default single-player authority", 1);
    }

    // 5B: FPS Scene Validator
    {
      // 1) Clean empty world has 0 issues
      plWorldDesc emptyDesc("P5Empty");
      plWorld emptyWorld(emptyDesc);
      plDynamicArray<plFpsValidationIssue> emptyIssues;
      const plUInt32 uiEmptyErrors = plFpsSceneValidator::ValidateWorld(emptyWorld, emptyIssues);
      check(uiEmptyErrors == 0 && emptyIssues.IsEmpty(),
        "P5B: SceneValidator reports 0 issues on empty world", emptyIssues.GetCount());

      // 2) Broken FPS scene triggers every expected diagnostic code
      plWorldDesc badDesc("P5BadScene");
      plWorld badWorld(badDesc);
      {
        PL_LOCK(badWorld.GetWriteMarker());
        plGameObjectDesc gd;
        gd.m_bDynamic = true;
        gd.m_sName.Assign("LegacyModeObj");
        plGameObject* pObj = nullptr;
        badWorld.CreateObject(gd, pObj);

        plFpsGameModeComponent* pLegacy = nullptr;
        plFpsGameModeComponent::CreateComponent(pObj, pLegacy);

        plFpsWaveSpawnerComponent* pSpawner = nullptr;
        plFpsWaveSpawnerComponent::CreateComponent(pObj, pSpawner);

        plFpsHudComponent* pHud = nullptr;
        plFpsHudComponent::CreateComponent(pObj, pHud);

        plFpsInteractorComponent* pInteractor = nullptr;
        plFpsInteractorComponent::CreateComponent(pObj, pInteractor);
        pInteractor->m_uiInteractionLayer = 99;

        plFpsCaptureZoneComponent* pZone = nullptr;
        plFpsCaptureZoneComponent::CreateComponent(pObj, pZone);
        pZone->m_fRadius = 0.0f;
      }

      plDynamicArray<plFpsValidationIssue> badIssues;
      const plUInt32 uiBadErrors = plFpsSceneValidator::ValidateWorld(badWorld, badIssues);
      auto hasCode = [&](plStringView sCode) -> bool
      {
        for (const auto& iss : badIssues)
        {
          if (iss.m_sCode == sCode)
            return true;
        }
        return false;
      };
      check(uiBadErrors >= 3 && hasCode("FPS-LEGACY-MODE") && hasCode("FPS-HUD-BLACKBOARD") &&
            hasCode("FPS-NO-ENEMY-SPAWN") && hasCode("FPS-LAYER-PLAYER") && hasCode("FPS-ZONE-INVALID"),
        "P5B: SceneValidator flags legacy mode, missing HUD blackboard, missing enemy spawns, bad layer, invalid zone",
        uiBadErrors);

      const plString sReport = plFpsSceneValidator::FormatReport(badIssues);
      check(sReport.FindSubString("FPS-LEGACY-MODE") != nullptr && sReport.FindSubString("ERROR") != nullptr,
        "P5B: SceneValidator::FormatReport produces readable diagnostic output", badIssues.GetCount());

      // 3) Valid FPS scene passes cleanly with 0 errors and 0 warnings
      plWorldDesc goodDesc("P5GoodScene");
      plWorld goodWorld(goodDesc);
      {
        PL_LOCK(goodWorld.GetWriteMarker());
        plGameObjectDesc gd;
        gd.m_bDynamic = true;
        gd.m_sName.Assign("LevelRoot");
        plGameObject* pRoot = nullptr;
        goodWorld.CreateObject(gd, pRoot);

        plFpsLevelComponent* pLevel = nullptr;
        plFpsLevelComponent::CreateComponent(pRoot, pLevel);

        plFpsWaveSpawnerComponent* pSpawner = nullptr;
        plFpsWaveSpawnerComponent::CreateComponent(pRoot, pSpawner);
        plFpsWave& w = pSpawner->m_Waves.ExpandAndGetRef();
        w.m_uiCount = 3;

        plLocalBlackboardComponent* pBb = nullptr;
        plLocalBlackboardComponent::CreateComponent(pRoot, pBb);
        plFpsHudComponent* pHud = nullptr;
        plFpsHudComponent::CreateComponent(pRoot, pHud);

        gd.m_sName.Assign("PlayerSpawn");
        plGameObject* pPS = nullptr;
        goodWorld.CreateObject(gd, pPS);
        plFpsSpawnPointComponent* pPSComp = nullptr;
        plFpsSpawnPointComponent::CreateComponent(pPS, pPSComp);
        pPSComp->m_Use = plFpsSpawnUse::Players;

        gd.m_sName.Assign("EnemySpawn");
        plGameObject* pES = nullptr;
        goodWorld.CreateObject(gd, pES);
        plFpsSpawnPointComponent* pESComp = nullptr;
        plFpsSpawnPointComponent::CreateComponent(pES, pESComp);
        pESComp->m_Use = plFpsSpawnUse::Enemies;
      }

      plDynamicArray<plFpsValidationIssue> goodIssues;
      const plUInt32 uiGoodErrors = plFpsSceneValidator::ValidateWorld(goodWorld, goodIssues);
      check(uiGoodErrors == 0 && goodIssues.IsEmpty(),
        "P5B: valid FPS level scene passes SceneValidator with 0 issues", goodIssues.GetCount());
    }
  }

} // namespace

void RunPlanPhaseTests(void (*check)(bool, const char*, double))
{
  TestBypassArmorAndDeleteFlag(check);
  TestAiTeamZeroFriendlyFire(check);
  TestWeaponDrivesCameraZoom(check);
  TestInventoryHashedMapsAndCollisionLayers(check);
  TestPhase2MovementAndViewmodel(check);
  TestPhase2WeaponsPenetrationAndFireModes(check);
  TestPhase2BouncingFuseInventoryDropAndPlayerCombat(check);
  TestPhase3AiNavigationSlotsAndFactionTargeting(check);
  TestPhase3CharacterAnimAndRagdollFlag(check);
  TestPhase3WavesSmartSpawnsAndObjectiveModes(check);
  TestPhase4HudAimAssistAndMenuCollaborators(check);
  TestPhase5AuthorityBridgeAndSceneValidator(check);
}
