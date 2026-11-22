#pragma once

#include <Core/World/World.h>
#include <Foundation/Containers/Deque.h>
#include <FpsPlugin/Core/FpsTypes.h>

struct plFpsGameEvent;
class plUiDrawListWriter;
class plBlackboard;

using plFpsHudComponentManager = plComponentManagerSimple<class plFpsHudComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Feeds the player's HUD.
///
/// Put it next to the plFpsPlayerComponent, together with a plBlackboardComponent. Every frame it writes the player's
/// state to that blackboard, where any GameUi document bound to it can show it:
///
///   Fps.Health, Fps.HealthMax, Fps.Armor, Fps.ArmorMax, Fps.Ammo, Fps.Reserve, Fps.Weapon, Fps.Spread, Fps.State,
///   Fps.Prompt, Fps.UseProgress, Fps.Score, Fps.Objective, Fps.Breath
///
/// and draws the parts that are drawings rather than values into GameUi draw lists (plUiDrawList elements bind them):
///
///   FpsHud.Center (400x400: crosshair, hit marker, damage direction), FpsHud.Status (380x90: health and armour),
///   FpsHud.Ammo (300x100), FpsHud.Feed (460x160: kill feed), FpsHud.Prompt (640x56), FpsHud.Objective (460x40)
///
/// The package's Default HUD document places all six; a game can restyle it or build its own from the values.
class PL_FPS_DLL plFpsHudComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsHudComponent, plComponent, plFpsHudComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsHudComponent

public:
  plFpsHudComponent();
  ~plFpsHudComponent();

  plColorGammaUB m_CrosshairColor = plColorGammaUB(240, 240, 240, 230); // [ property ]
  plColorGammaUB m_AccentColor = plColorGammaUB(11, 222, 179, 255);     // [ property ]

  /// The key shown in front of the Use prompt, e.g. "E".
  plString m_sUseKey = "E"; // [ property ]

  plTime m_HitMarkerTime = plTime::MakeFromSeconds(0.25);       // [ property ]
  plTime m_DamageIndicatorTime = plTime::MakeFromSeconds(1.2); // [ property ]
  plTime m_KillFeedTime = plTime::MakeFromSeconds(5.0);        // [ property ]

  /// Effect prefabs for the hit confirmation: spawned on the player when one of its shots deals damage, and when it
  /// kills (the "tick" and "ding").
  plPrefabResourceHandle m_hHitPrefab;
  plPrefabResourceHandle m_hKillPrefab;

  void SetHitPrefabFile(plStringView sFile) { m_hHitPrefab = plFpsUtils::LoadEffectPrefab(sFile); }   // [ property ]
  plStringView GetHitPrefabFile() const { return plFpsUtils::GetResourceId(m_hHitPrefab); }             // [ property ]
  void SetKillPrefabFile(plStringView sFile) { m_hKillPrefab = plFpsUtils::LoadEffectPrefab(sFile); } // [ property ]
  plStringView GetKillPrefabFile() const { return plFpsUtils::GetResourceId(m_hKillPrefab); }           // [ property ]

  /// \brief The crosshair gap, in px at 1080 lines, for a spread of \a fSpreadDegrees with a vertical field of view of
  /// \a fVerticalFovDegrees.
  static float SpreadToPixels(float fSpreadDegrees, float fVerticalFovDegrees, float fScreenHeight = 1080.0f);

private:
  void Update();
  void OnGameEvent(const plFpsGameEvent& e);

  void DrawCenter(plUiDrawListWriter& w, float fSpreadPx, bool bAiming, bool bDim) const;
  void DrawStatus(plUiDrawListWriter& w, float fHealth, float fHealthMax, float fArmor, float fArmorMax) const;
  void DrawAmmo(plUiDrawListWriter& w, plUInt32 uiAmmo, plUInt32 uiReserve, plStringView sWeapon, float fReload, bool bUsesAmmo) const;
  void DrawFeed(plUiDrawListWriter& w) const;
  void DrawPrompt(plUiDrawListWriter& w, plStringView sPrompt, float fProgress) const;
  void DrawObjective(plUiDrawListWriter& w, plStringView sText) const;

  struct HitMarker
  {
    plTime m_Time;
    bool m_bHead = false;
    bool m_bKill = false;
  };

  struct DamageIndicator
  {
    plTime m_Time;
    plVec3 m_vSource = plVec3::MakeZero();
  };

  struct FeedEntry
  {
    plTime m_Time;
    plString m_sText;
    bool m_bMine = false;
  };

  HitMarker m_HitMarker;
  plDeque<DamageIndicator> m_DamageIndicators;
  plDeque<FeedEntry> m_Feed;
  plTime m_Now;
  plTime m_LastConfirmTime = plTime::MakeFromSeconds(-1.0);
  bool m_bLastConfirmKill = false;
  float m_fViewYawRadians = 0.0f;
  plVec3 m_vViewPosition = plVec3::MakeZero();
  bool m_bSubscribed = false;
};
