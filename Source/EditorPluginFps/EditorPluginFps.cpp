#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorPluginFps/Assets/FpsAssetConversion.h>
#include <EditorPluginFps/Assets/FpsAssetWindows.h>
#include <EditorPluginFps/DamageTrace/FpsDamageTracePanel.h>
#include <EditorPluginFps/FpsToolEntries.h>
#include <EditorPluginFps/GameModes/FpsGameModeEditor.h>
#include <EditorPluginFps/Starter/FpsCreatePlayer.h>
#include <EditorPluginFps/WavesEditor/FpsWavesPanel.h>
#include <EditorUi/Widgets.h>
#include <Foundation/Configuration/Plugin.h>
#include <FpsPlugin/Character/FpsCharacterAnimationComponent.h>
#include <FpsPlugin/Character/FpsMovementProfile.h>
#include <FpsPlugin/Core/FpsProfiles.h>
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>
#include <FpsPlugin/Items/FpsInteractableComponent.h>
#include <FpsPlugin/Items/FpsPickupComponent.h>
#include <FpsGameFramework/Menu/FpsMenuComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

// The editor side of the FPS framework: the package's icons, hiding properties that do nothing in the current setup,
// and the FPS Weapon and FPS Movement Profile asset types with their document windows (the document manager is found
// through reflection). Damage types stay Custom Data assets, edited by the engine's own custom data editor.

namespace
{
  /// The package's icon folder (":/TypeIcons/plFpsHealthComponent.svg" is "EditorIcons/TypeIcons/...").
  /// The plugin binary lives in <package>/Bin/<configuration>.
  plString s_sIconFolder;

  /// The scene windows' menu bars (EditorPluginScene).
  constexpr const char* s_SceneMenuBars[] = {"EditorPluginScene_DocumentMenuBar", "EditorPluginScene_Scene2MenuBar"};

  void AddPackageIconFolder()
  {
    plStringBuilder sPluginFile, sCopiedFile;
    plPlugin::GetPluginPaths("plEditorPluginFps", sPluginFile, sCopiedFile, 0);

    plStringBuilder sFolder = sPluginFile.GetFileDirectory();
    sFolder.AppendPath("..", "..", "EditorIcons");
    sFolder.MakeCleanPath();

    s_sIconFolder = sFolder;
    plEditorUi::AddIconFolder(s_sIconFolder);
  }

  void RemovePackageIconFolder()
  {
    if (s_sIconFolder.IsEmpty())
      return;

    plEditorUi::RemoveIconFolder(s_sIconFolder);
    s_sIconFolder.Clear();
  }

  void Show(plPropertyMetaStateEvent& e, const char* szProperty, bool bVisible)
  {
    (*e.m_pPropertyStates)[szProperty].m_Visibility = bVisible ? plPropertyUiState::Default : plPropertyUiState::Invisible;
  }

  float GetFloat(plPropertyMetaStateEvent& e, const char* szProperty)
  {
    return e.m_pObject->GetTypeAccessor().GetValue(szProperty).ConvertTo<float>();
  }

  bool GetBool(plPropertyMetaStateEvent& e, const char* szProperty)
  {
    return e.m_pObject->GetTypeAccessor().GetValue(szProperty).ConvertTo<bool>();
  }

  plInt64 GetInt(plPropertyMetaStateEvent& e, const char* szProperty)
  {
    return e.m_pObject->GetTypeAccessor().GetValue(szProperty).ConvertTo<plInt64>();
  }

  plString GetString(plPropertyMetaStateEvent& e, const char* szProperty)
  {
    return e.m_pObject->GetTypeAccessor().GetValue(szProperty).ConvertTo<plString>();
  }

  /// A component that names a shared-settings asset in \a szAssetProperty takes every property of \a pProfileType from
  /// it: those properties do nothing on the component, so they are hidden. Returns whether the asset is set.
  bool HideProfileProperties(plPropertyMetaStateEvent& e, const char* szAssetProperty, const plRTTI* pProfileType)
  {
    if (GetString(e, szAssetProperty).IsEmpty())
      return false;

    plHybridArray<const plAbstractProperty*, 32> properties;
    pProfileType->GetAllProperties(properties);
    for (const plAbstractProperty* pProp : properties)
    {
      if (pProp->GetCategory() == plPropertyCategory::Member || pProp->GetCategory() == plPropertyCategory::Array)
        Show(e, pProp->GetPropertyName(), false);
    }

    return true;
  }

  void FpsPropertyMetaState(plPropertyMetaStateEvent& e)
  {
    const plRTTI* pType = e.m_pObject->GetTypeAccessor().GetType();

    if (pType == plGetStaticRTTI<plFpsHealthComponent>())
    {
      if (!HideProfileProperties(e, "Profile", plGetStaticRTTI<plFpsHealthProfile>()))
      {
        // regeneration settings only matter once regeneration is on
        const bool bRegen = GetFloat(e, "RegenRate") > 0.0f;
        Show(e, "RegenDelay", bRegen);
        Show(e, "RegenLimit", bRegen);
      }
    }
    else if (pType == plGetStaticRTTI<plFpsAiShooterComponent>())
    {
      HideProfileProperties(e, "Profile", plGetStaticRTTI<plFpsAiProfile>());
    }
    else if (pType == plGetStaticRTTI<plFpsCharacterAnimationComponent>())
    {
      HideProfileProperties(e, "LocomotionSet", plGetStaticRTTI<plFpsLocomotionSet>());
    }
    else if (pType == plGetStaticRTTI<plFpsMovementProfile>())
    {
      const bool bSlide = GetBool(e, "SlideEnabled");
      for (const char* szProperty : {"SlideMinSpeed", "SlideBoost", "SlideFriction", "SlideMaxDuration"})
        Show(e, szProperty, bSlide);

      const bool bMantle = GetBool(e, "MantleEnabled");
      for (const char* szProperty : {"MantleMinHeight", "MantleMaxHeight", "MantleReach", "MantleDuration", "MantleInAir"})
        Show(e, szProperty, bMantle);
      Show(e, "MantleInAirMinHeight", bMantle && GetBool(e, "MantleInAir"));

      const bool bSwim = GetBool(e, "SwimEnabled");
      for (const char* szProperty : {"SwimSpeed", "SwimSprintSpeed", "SwimVerticalSpeed", "SwimDepth", "BreathTime"})
        Show(e, szProperty, bSwim);
      Show(e, "DrownDamagePerSecond", bSwim && GetFloat(e, "BreathTime") > 0.0f);
    }
    else if (pType == plGetStaticRTTI<plFpsWeaponData>())
    {
      Show(e, "BurstCount", GetInt(e, "TriggerMode") == plFpsTriggerMode::Burst);

      // a weapon without an ammo type (a knife) never reloads
      const bool bAmmo = !GetString(e, "AmmoType").IsEmpty();
      for (const char* szProperty : {"MagazineSize", "MaxReserve", "AmmoPerShot", "ReloadTime", "EmptyReloadTime", "ReloadPerRound"})
        Show(e, szProperty, bAmmo);
    }
    else if (pType == plGetStaticRTTI<plFpsHitscanFireMode>())
    {
      Show(e, "PelletSpread", GetInt(e, "Pellets") > 1);
      Show(e, "StretchTracer", !GetString(e, "TracerPrefab").IsEmpty());
    }
    else if (pType == plGetStaticRTTI<plFpsPickupComponent>())
    {
      // with Grants, Type / Item / Amount do nothing; health and armour pickups have no item
      const bool bGrants = e.m_pObject->GetTypeAccessor().GetCount("Grants") > 0;
      const plInt64 iType = GetInt(e, "Type");
      Show(e, "Type", !bGrants);
      Show(e, "Amount", !bGrants);
      Show(e, "Item", !bGrants && iType != plFpsPickupType::Health && iType != plFpsPickupType::Armor);
    }
    else if (pType == plGetStaticRTTI<plFpsInteractableComponent>())
    {
      Show(e, "MissingItemPrompt", !GetString(e, "RequiredItem").IsEmpty());
    }
    else if (pType == plGetStaticRTTI<plFpsGameModeComponent>())
    {
      const plInt64 iRules = GetInt(e, "Rules");
      const bool bWaves = iRules == plFpsGameRules::Waves;
      for (const char* szProperty : {"Waves", "WaveDelay", "SpawnInterval", "MaxAlive", "EnemyTeam"})
        Show(e, szProperty, bWaves);

      // the score limit decides deathmatches; friendly fire needs teams or enemies
      Show(e, "ScoreLimit", iRules == plFpsGameRules::Deathmatch || iRules == plFpsGameRules::TeamDeathmatch);
      Show(e, "FriendlyFire", iRules != plFpsGameRules::Deathmatch);
    }
    else if (pType == plGetStaticRTTI<plFpsMenuComponent>())
    {
      const bool bResult = GetBool(e, "ShowResult");
      Show(e, "ResultScreen", bResult);
      Show(e, "ResultDelay", bResult);
    }
    else if (pType == plGetStaticRTTI<plFpsMenuMode>())
    {
      // a mode that can be played needs no reason why it cannot
      Show(e, "LockedText", !GetBool(e, "Available"));
    }
  }

  void OnLoadPlugin()
  {
    AddPackageIconFolder();
    plPropertyMetaState::GetSingleton()->m_Events.AddEventHandler(FpsPropertyMetaState);
    plFpsAssetWindows::Register();
    plFpsAssetConversion::RegisterAction();
    plFpsWavesPanel::Register();
    plFpsDamageTracePanel::Register();
    plFpsToolEntries::Register();
    plFpsGameModeEditor::Register();

    // Tools > Create FPS Player in the scene windows
    plFpsCreatePlayer::RegisterActions();
    for (const char* szMenuBar : s_SceneMenuBars)
      plFpsCreatePlayer::MapActions(szMenuBar);
  }

  void OnUnloadPlugin()
  {
    for (const char* szMenuBar : s_SceneMenuBars)
      plFpsCreatePlayer::UnmapActions(szMenuBar);
    plFpsCreatePlayer::UnregisterActions();

    plFpsGameModeEditor::Unregister();
    plFpsToolEntries::Unregister();
    plFpsDamageTracePanel::Unregister();
    plFpsWavesPanel::Unregister();
    plFpsAssetConversion::UnregisterAction();
    plFpsAssetWindows::Unregister();
    plPropertyMetaState::GetSingleton()->m_Events.RemoveEventHandler(FpsPropertyMetaState);
    RemovePackageIconFolder();
  }
} // namespace

PL_PLUGIN_DEPENDENCY(plFpsPlugin);

PL_PLUGIN_ON_LOADED()
{
  OnLoadPlugin();
}

PL_PLUGIN_ON_UNLOADED()
{
  OnUnloadPlugin();
}
