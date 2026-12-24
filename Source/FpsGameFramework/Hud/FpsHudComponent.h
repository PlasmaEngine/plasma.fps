#pragma once

#include <Core/World/World.h>
#include <Foundation/Containers/Deque.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>
#include <FpsPlugin/Core/FpsTypes.h>

struct plFpsGameEvent;
class plUiDrawListWriter;
class plBlackboard;

/// \brief One row of the match scoreboard, sorted by team then score.
struct PL_FPSGAME_DLL plFpsScoreboardEntry
{
  plString m_sName;
  plInt32 m_iKills = 0;
  plInt32 m_iDeaths = 0;
  plInt32 m_iAssists = 0;
  plInt32 m_iScore = 0;
  plUInt16 m_uiTeam = 0;
  bool m_bAlive = true;
};

/// \brief Projected 3D-to-2D world marker (capture zone, carry objective, or threat).
struct PL_FPSGAME_DLL plFpsHudMarker
{
  plString m_sLabel;
  plVec2 m_vScreenNormalized = plVec2(0.5f, 0.5f); ///< [0..1] in viewport space (0,0 top-left)
  float m_fDistance = 0.0f;
  plColorGammaUB m_Color = plColorGammaUB(240, 240, 240, 230);
  bool m_bOffscreen = false;
};

using plFpsHudComponentManager = plComponentManagerSimple<class plFpsHudComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Feeds the player's HUD with dynamic viewport aspect FOV, percentage low-ammo warning, live input glyphs,
/// fire-mode & weapon-slot strip, reload prompt, edge damage vignette, underwater tint, 3D projected objective
/// markers, Tab-hold scoreboard, and Accessibility (UiScale, TextScale, ReducedMotion) support.
class PL_FPSGAME_DLL plFpsHudComponent : public plComponent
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

  /// Fallback key shown in front of the Use prompt when no active input binding is found, e.g. "E".
  plString m_sUseKey = "E"; // [ property ]

  /// The input actions whose bound keys the HUD shows in the Use prompt and the reload warning, and the one that
  /// holds the scoreboard open (Tab always does). They are looked up in the input set of the player's Input component.
  plString m_sUseAction = "Use";               // [ property ]
  plString m_sReloadAction = "Reload";         // [ property ]
  plString m_sScoreboardAction = "Scoreboard"; // [ property ]

  /// \brief Shows the scoreboard regardless of the scoreboard key (a match result screen, a controller's own key).
  void SetScoreboardShown(bool bShown) { m_bScoreboardShown = bShown; } // [ scriptable ]
  bool IsScoreboardShown() const { return m_bScoreboardShown; }         // [ scriptable ]

  /// Magazine fraction at or below which ammo turns red and shows the reload warning (default 25%).
  float m_fLowAmmoThreshold = 0.25f; // [ property ]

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

  /// \brief Converts horizontal camera FOV (degrees) and actual viewport aspect ratio (width/height) to vertical FOV (degrees).
  static float ComputeVerticalFovFromHorizontal(float fHorizontalFovDegrees, float fAspectRatio);

  /// \brief The crosshair gap, in px at 1080 lines, for a spread of \a fSpreadDegrees with a vertical field of view of
  /// \a fVerticalFovDegrees.
  static float SpreadToPixels(float fSpreadDegrees, float fVerticalFovDegrees, float fScreenHeight = 1080.0f);

  /// \brief The size of a full-screen canvas in its own units: 1080 lines divided by the interface size \a fUiScale, and as
  /// wide as a view with \a fAspectRatio (width/height).
  static plVec2 ComputeCanvasSize(float fAspectRatio, float fUiScale);

  /// \brief Returns true when \a uiAmmo / \a uiMagSize is at or below \a fThreshold (percentage-based low-ammo check).
  static bool IsLowAmmo(plUInt32 uiAmmo, plUInt32 uiMagSize, float fThreshold = 0.25f);

  /// \brief Resolves the live bound key/gamepad glyph for \a sAction in \a sInputSet, falling back to \a sFallback.
  static plString ResolveActionGlyph(plStringView sInputSet, plStringView sAction, plStringView sFallback);

  /// \brief Projects \a vWorldPos through \a mViewProjection into normalized [0..1] screen coordinates (clamped to edge when offscreen).
  static bool ProjectMarker(const plMat4& mViewProjection, const plVec3& vWorldPos, plVec2& out_vNormalizedScreen, bool& out_bOffscreen);

  /// \brief Collects and sorts the current match scoreboard entries across all registered players in this world.
  void BuildScoreboard(plDynamicArray<plFpsScoreboardEntry>& out_Entries) const;

  const plDynamicArray<plFpsHudMarker>& GetWorldMarkers() const { return m_WorldMarkers; }

private:
  void Update();
  void OnGameEvent(const plFpsGameEvent& e);

  /// Whether the scoreboard key (the Scoreboard action or Tab) is held.
  bool IsScoreboardKeyHeld(const class plInputComponent* pInput) const;

  bool m_bScoreboardShown = false;

  void DrawCenter(plUiDrawListWriter& w, float fSpreadPx, bool bAiming, bool bDim) const;
  void DrawStatus(plUiDrawListWriter& w, float fHealth, float fHealthMax, float fArmor, float fArmorMax, float fTextScale) const;
  void DrawAmmo(plUiDrawListWriter& w, plUInt32 uiAmmo, plUInt32 uiMagSize, plUInt32 uiReserve, plStringView sWeapon, plStringView sFireMode, plStringView sReloadGlyph, float fReload, bool bUsesAmmo, plInt32 iActiveSlot, plInt32 iWeaponCount, float fTextScale) const;
  void DrawFeed(plUiDrawListWriter& w, float fTextScale) const;
  void DrawPrompt(plUiDrawListWriter& w, plStringView sUseGlyph, plStringView sPrompt, float fProgress, float fTextScale) const;
  void DrawObjective(plUiDrawListWriter& w, plStringView sText, float fTextScale) const;
  void DrawOverlay(plUiDrawListWriter& w, const plVec2& vCanvas, float fDamageVignette, float fUnderwaterAlpha) const;
  void DrawMarkers(plUiDrawListWriter& w, const plVec2& vCanvas, float fTextScale) const;
  void DrawScoreboard(plUiDrawListWriter& w, const plDynamicArray<plFpsScoreboardEntry>& entries, float fTextScale) const;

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
  plDynamicArray<plFpsHudMarker> m_WorldMarkers;
  plTime m_Now;
  plTime m_LastConfirmTime = plTime::MakeFromSeconds(-1.0);
  plTime m_LastDamagedTime = plTime::MakeFromSeconds(-10.0);
  bool m_bLastConfirmKill = false;
  float m_fViewYawRadians = 0.0f;
  plVec3 m_vViewPosition = plVec3::MakeZero();
  float m_fUnderwaterAlpha = 0.0f;
  bool m_bSubscribed = false;
};
