#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Validation/FpsSceneValidator.h>

#include <Core/World/World.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>
#include <FpsGameFramework/GameMode/FpsLevelComponent.h>
#include <FpsGameFramework/GameMode/FpsObjectiveComponents.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/Hud/FpsHudComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Items/FpsInteractorComponent.h>
#include <GameEngine/Gameplay/BlackboardComponent.h>

namespace FpsSceneValidatorDetail
{
  void AddIssue(plDynamicArray<plFpsValidationIssue>& out_Issues, plFpsValidationIssue::Severity sev,
    plStringView sCode, plStringView sMessage, plStringView sObj = {})
  {
    plFpsValidationIssue& issue = out_Issues.ExpandAndGetRef();
    issue.m_Severity = sev;
    issue.m_sCode = sCode;
    issue.m_sMessage = sMessage;
    issue.m_sObjectName = sObj;
  }
} // namespace FpsSceneValidatorDetail

plUInt32 plFpsSceneValidator::ValidateWorld(const plWorld& world, plDynamicArray<plFpsValidationIssue>& out_Issues)
{
  PL_LOCK(world.GetReadMarker());
  plUInt32 uiLevelCount = 0;
  plUInt32 uiDeprecatedModeCount = 0;
  plUInt32 uiPlayerSpawns = 0;
  plUInt32 uiEnemySpawns = 0;
  plUInt32 uiWaveSpawners = 0;
  plUInt32 uiPlayers = 0;
  bool bHasAnyFpsContent = false;

  for (auto it = world.GetObjects(); it.IsValid(); ++it)
  {
    const plGameObject& obj = *it;
    const plStringView sName = obj.GetName();

    if (const plFpsLevelComponent* pLevel = nullptr; obj.TryGetComponentOfBaseType(pLevel))
    {
      ++uiLevelCount;
      bHasAnyFpsContent = true;
    }

    if (const plFpsGameModeComponent* pLegacy = nullptr; obj.TryGetComponentOfBaseType(pLegacy))
    {
      ++uiDeprecatedModeCount;
      bHasAnyFpsContent = true;
      FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Warning, "FPS-LEGACY-MODE",
        "Deprecated plFpsGameModeComponent found; migrate to plFpsLevelComponent + plFpsWaveSpawnerComponent.", sName);
    }

    if (const plFpsWaveSpawnerComponent* pSpawner = nullptr; obj.TryGetComponentOfBaseType(pSpawner))
    {
      ++uiWaveSpawners;
      bHasAnyFpsContent = true;
      if (pSpawner->m_Waves.IsEmpty())
      {
        FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Warning, "FPS-EMPTY-WAVES",
          "plFpsWaveSpawnerComponent has no waves configured.", sName);
      }
    }

    if (const plFpsSpawnPointComponent* pSpawn = nullptr; obj.TryGetComponentOfBaseType(pSpawn))
    {
      bHasAnyFpsContent = true;
      if (pSpawn->m_Use == plFpsSpawnUse::Players || pSpawn->m_Use == plFpsSpawnUse::Both)
        ++uiPlayerSpawns;
      if (pSpawn->m_Use == plFpsSpawnUse::Enemies || pSpawn->m_Use == plFpsSpawnUse::Both)
        ++uiEnemySpawns;
    }

    if (const plFpsActorComponent* pActor = nullptr; obj.TryGetComponentOfBaseType(pActor))
    {
      bHasAnyFpsContent = true;
      if (pActor->IsPlayer())
        ++uiPlayers;
    }

    if (const plFpsInteractorComponent* pInteractor = nullptr; obj.TryGetComponentOfBaseType(pInteractor))
    {
      bHasAnyFpsContent = true;
      if (pInteractor->m_uiInteractionLayer >= 64)
      {
        FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Error, "FPS-LAYER-PLAYER",
          "plFpsInteractorComponent InteractionLayer is out of valid range [0..63].", sName);
      }
    }

    if (const plFpsAiShooterComponent* pAi = nullptr; obj.TryGetComponentOfBaseType(pAi))
    {
      bHasAnyFpsContent = true;
      if (pAi->m_uiVisibilityLayer >= 64)
      {
        FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Error, "FPS-LAYER-AI",
          "plFpsAiShooterComponent VisibilityCollisionLayer is out of valid range [0..63].", sName);
      }
    }

    if (const plFpsAiSensesComponent* pSenses = nullptr; obj.TryGetComponentOfBaseType(pSenses))
    {
      bHasAnyFpsContent = true;
      if (pSenses->m_uiVisibilityLayer >= 64)
      {
        FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Error, "FPS-LAYER-AI",
          "plFpsAiSensesComponent VisibilityLayer is out of valid range [0..63].", sName);
      }
    }

    if (const plFpsAiMoverComponent* pMover = nullptr; obj.TryGetComponentOfBaseType(pMover))
    {
      bHasAnyFpsContent = true;
      if (pMover->m_uiVisibilityLayer >= 64)
      {
        FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Error, "FPS-LAYER-AI",
          "plFpsAiMoverComponent VisibilityLayer is out of valid range [0..63].", sName);
      }
    }

    // a gunner fires the weapon on its object: without one it never shoots
    if (const plFpsAiGunnerComponent* pGunner = nullptr; obj.TryGetComponentOfBaseType(pGunner))
    {
      bHasAnyFpsContent = true;
      const plFpsWeaponComponent* pWeapon = plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(const_cast<plGameObject*>(&obj));
      if (pWeapon == nullptr)
      {
        FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Warning, "FPS-AI-NOWEAPON",
          "plFpsAiGunnerComponent has no plFpsWeaponComponent on its object or children, so it never fires.", sName);
      }
    }

    if (const plFpsHudComponent* pHud = nullptr; obj.TryGetComponentOfBaseType(pHud))
    {
      bHasAnyFpsContent = true;
      const plBlackboardComponent* pBb = nullptr;
      if (!obj.TryGetComponentOfBaseType(pBb))
      {
        FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Warning, "FPS-HUD-BLACKBOARD",
          "plFpsHudComponent has no sibling plBlackboardComponent; HUD UI bindings will not receive updates unless a global blackboard is used.", sName);
      }
    }

    if (const plFpsCaptureZoneComponent* pZone = nullptr; obj.TryGetComponentOfBaseType(pZone))
    {
      bHasAnyFpsContent = true;
      if (pZone->m_fRadius <= 0.0f || pZone->m_fCaptureTime <= 0.0f)
      {
        FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Error, "FPS-ZONE-INVALID",
          "plFpsCaptureZoneComponent must have positive Radius and CaptureTime.", sName);
      }
    }
  }

  if (bHasAnyFpsContent && uiLevelCount == 0 && uiDeprecatedModeCount == 0)
  {
    FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Warning, "FPS-NO-LEVEL",
      "Scene contains FPS components but no plFpsLevelComponent to drive game mode and spawning.");
  }

  if (uiLevelCount > 1)
  {
    FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Warning, "FPS-MULTI-LEVEL",
      "Scene contains multiple plFpsLevelComponent instances; only one level controller should be active.");
  }

  if ((uiLevelCount > 0 || uiDeprecatedModeCount > 0) && uiPlayerSpawns == 0 && uiPlayers == 0)
  {
    FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Error, "FPS-NO-PLAYER-SPAWN",
      "FPS level has no player plFpsSpawnPointComponent and no pre-placed player plFpsActorComponent.");
  }

  if (uiWaveSpawners > 0 && uiEnemySpawns == 0)
  {
    FpsSceneValidatorDetail::AddIssue(out_Issues, plFpsValidationIssue::Severity::Error, "FPS-NO-ENEMY-SPAWN",
      "Scene has a plFpsWaveSpawnerComponent but zero enemy plFpsSpawnPointComponent instances.");
  }

  plUInt32 uiErrors = 0;
  for (const plFpsValidationIssue& issue : out_Issues)
  {
    if (issue.m_Severity == plFpsValidationIssue::Severity::Error)
      ++uiErrors;
  }
  return uiErrors;
}

plString plFpsSceneValidator::FormatReport(const plDynamicArray<plFpsValidationIssue>& issues)
{
  if (issues.IsEmpty())
    return "FPS Scene Validation passed: 0 issues found.";

  plStringBuilder sb;
  plUInt32 uiErrors = 0, uiWarnings = 0;
  for (const plFpsValidationIssue& issue : issues)
  {
    if (issue.m_Severity == plFpsValidationIssue::Severity::Error)
      ++uiErrors;
    else if (issue.m_Severity == plFpsValidationIssue::Severity::Warning)
      ++uiWarnings;
  }
  sb.SetFormat("FPS Scene Validation: {} error(s), {} warning(s)\n", uiErrors, uiWarnings);

  for (const plFpsValidationIssue& issue : issues)
  {
    const char* szSev = issue.m_Severity == plFpsValidationIssue::Severity::Error ? "ERROR"
                      : (issue.m_Severity == plFpsValidationIssue::Severity::Warning ? "WARN" : "INFO");
    if (!issue.m_sObjectName.IsEmpty())
      sb.AppendFormat("[{}] {} ({}): {}\n", szSev, issue.m_sCode, issue.m_sObjectName, issue.m_sMessage);
    else
      sb.AppendFormat("[{}] {}: {}\n", szSev, issue.m_sCode, issue.m_sMessage);
  }
  return sb;
}
