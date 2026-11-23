#pragma once

#include <Core/World/WorldModule.h>
#include <Foundation/Communication/Event.h>
#include <Foundation/Containers/Deque.h>
#include <Foundation/IO/Stream.h>
#include <Foundation/Types/Delegate.h>
#include <Foundation/Types/Variant.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/Damage/FpsDamage.h>

class plDebugRendererContext;
class plView;

class plFpsPlayerComponent;
class plFpsHealthComponent;
class plFpsLadderComponent;
class plFpsInteractableComponent;
class plFpsCaptureZoneComponent;
struct plMsgFpsDamage;

/// \brief Fire replication payload emitted when a weapon fires (used by optional networking bridges).
struct PL_FPS_DLL plFpsFireReplicationEvent
{
  plGameObjectHandle m_hWeapon;
  plGameObjectHandle m_hShooter;
  plVec3 m_vOrigin = plVec3::MakeZero();
  plVec3 m_vDirection = plVec3::MakeAxisX();
  plVec3 m_vMuzzle = plVec3::MakeZero();
  float m_fSpreadDegrees = 0.0f;
  bool m_bAltFire = false;
  plUInt32 m_uiShotCounter = 0;
};

class plFpsCarryObjectiveComponent;

/// \brief Something that happened in an FPS game. Raised through plFpsWorldModule::m_Events.
///
/// The HUD (hit markers, kill feed), the game mode (score, respawn), the AI bridge (gunfire noise) and project code
/// all listen here, so none of them has to know about the others.
struct PL_FPS_DLL plFpsGameEvent
{
  enum class Type
  {
    Damaged,      ///< m_hObject took damage from m_hInstigator. m_fValue = health damage.
    Died,         ///< m_hObject died, killed by m_hInstigator (may be invalid).
    Revived,      ///< m_hObject is alive again.
    WeaponFired,  ///< m_hObject (the shooter) fired. m_fValue = loudness in metres, m_sText = weapon name.
    ItemPickedUp, ///< m_hObject picked up m_sText. m_fValue = amount.
    ScoreChanged, ///< m_hObject's score is now m_fValue.
    WaveStarted,  ///< m_fValue = wave number (1-based).
    WaveCleared,  ///< m_fValue = wave number.
    MatchEnded,   ///< m_hObject won (invalid: nobody, the enemies, or the players together). m_fValue = 1 when the players won. m_sText = reason.
    ModeChanged,  ///< The session started a game mode in this world. m_sText = its display name.
    PhaseChanged,          ///< The match phase changed. m_fValue = the plFpsMatchPhase, m_sText = the mode's display name.
    ObjectiveCaptured,     ///< m_hObject = zone/objective, m_fValue = capturing team id, m_sText = objective name.
    ObjectiveStateChanged, ///< m_hObject = carry objective, m_hInstigator = carrier, m_fValue = state enum, m_sText = objective name.
  };

  Type m_Type = Type::Damaged;
  plGameObjectHandle m_hObject;
  plGameObjectHandle m_hInstigator;
  plEnum<plFpsHitZone> m_Zone;
  float m_fValue = 0.0f;
  bool m_bKilled = false;
  plString m_sText;
  plVec3 m_vPosition = plVec3::MakeZero();
  plVec3 m_vDirection = plVec3::MakeZero();
};

/// \brief What a damage type asset decided for a recorded hit. An empty m_sId is damage without a type.
struct PL_FPS_DLL plFpsDamageTypeInfo
{
  plString m_sId; ///< the Damage Type asset, as the message named it
  plString m_sDisplayName;
  float m_fArmorAbsorb = 0.6f;
  float m_fArmorPenetration = 0.0f;
  bool m_bUsesFalloff = true;
  bool m_bUsesHitZones = true;
};

/// \brief A recorded hit, kept for the Damage Trace view (cvar Fps.Debug.DamageTrace) and the editor's Damage Trace
/// panel.
///
/// Besides the trace it keeps everything a "what if" needs to recompute the hit with another distance, armour, damage
/// type or zone: the damage input that was used, the target's zone multipliers and resistances and its health.
struct PL_FPS_DLL plFpsDamageRecord
{
  plUInt32 m_uiId = 0; ///< counts up per world, from 1
  plTime m_Time;
  plString m_sTarget;
  plString m_sInstigator;
  plVec3 m_vPosition = plVec3::MakeZero(); ///< where the hit landed
  plFpsDamageTrace m_Trace;

  /// The target object, for the viewport view of this world only: Write and Read leave it out.
  plGameObjectHandle m_hTarget;

  /// The input plFpsDamage::Compute was given, and what it returned.
  plFpsDamageInput m_Input;
  plFpsDamageResult m_Result;

  /// The damage type of the hit.
  plFpsDamageTypeInfo m_DamageType;

  /// The target's armour absorption for damage without a type.
  float m_fDefaultArmorAbsorb = 0.6f;

  /// The target's zone multipliers, indexed by plFpsHitZone::Enum. Only meaningful with m_bHasHitZones.
  float m_ZoneMultipliers[6] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
  bool m_bHasHitZones = false;

  /// The target's resistances: damage type asset and multiplier.
  plHybridArray<plString, 2> m_ResistanceTypes;
  plHybridArray<float, 2> m_ResistanceMultipliers;

  float m_fHealthBefore = 0.0f;
  float m_fHealthAfter = 0.0f;
  float m_fStartHealth = 100.0f;
  float m_fStartArmor = 0.0f;
  float m_fMaxArmor = 100.0f;
  bool m_bKilled = false;

  /// The target's resistance to a damage type asset; 1 when it has none.
  float GetResistance(plStringView sDamageType) const;

  void Write(plStreamWriter& inout_stream) const;
  plResult Read(plStreamReader& inout_stream);
};

/// \brief What the Damage Trace view shows, without drawing: plain functions, so the FpsTest program checks them.
namespace plFpsDamageTraceDisplay
{
  /// \brief How strongly a hit's marker shows at an age: fully for the first 60 % of fFadeSeconds, then fading to
  /// nothing. The selected hit always shows fully.
  PL_FPS_DLL float GetMarkerOpacity(double fAgeSeconds, double fFadeSeconds, bool bSelected);

  /// \brief The marker's label: "-28.4", or "-28.4 KILL" for the hit that killed.
  PL_FPS_DLL plString FormatMarkerLabel(float fHealthDamage, bool bKilled);

  /// \brief "9 hits - 2 kills".
  PL_FPS_DLL plString FormatHitCount(plUInt32 uiHits, plUInt32 uiKills);

  /// \brief The opacity of a hit zone's outline: stronger multipliers show stronger.
  PL_FPS_DLL float GetZoneOpacity(float fMultiplier);
} // namespace plFpsDamageTraceDisplay

/// \brief Per-world hub of the FPS framework: game events, registries of players, ladders and interactables, the
/// damage rules hook and the debug displays.
class PL_FPS_DLL plFpsWorldModule final : public plWorldModule
{
  PL_DECLARE_WORLD_MODULE();
  PL_ADD_DYNAMIC_REFLECTION(plFpsWorldModule, plWorldModule);

public:
  plFpsWorldModule(plWorld* pWorld);
  ~plFpsWorldModule();

  virtual void Initialize() override;

  /// \brief Everything that happens in the game. Handlers run immediately, inside the update of whoever raised it.
  ///
  /// Handlers may raise events themselves (a death gives score) and may subscribe or unsubscribe while one is being
  /// broadcast (an enemy spawned by a wave), up to a nesting depth of 4.
  plEvent<const plFpsGameEvent&, plNoMutex, plDefaultAllocatorWrapper, plEventType::CopyOnBroadcast> m_Events;

  void RaiseEvent(const plFpsGameEvent& e);

  /// \brief Decides whether \a pInstigator may damage \a pVictim (friendly fire). Set by the game mode; unset means yes.
  plDelegate<bool(const plGameObject* pVictim, const plGameObject* pInstigator)> m_CanDamage;

  bool CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const;

  void RegisterPlayer(plFpsPlayerComponent* pPlayer);
  void UnregisterPlayer(plFpsPlayerComponent* pPlayer);
  const plDynamicArray<plComponentHandle>& GetPlayers() const { return m_Players; }

  /// \brief The player with this index (plFpsPlayerComponent::m_uiPlayerIndex), or nullptr.
  plFpsPlayerComponent* FindPlayer(plUInt8 uiPlayerIndex) const;

  void RegisterHealth(plFpsHealthComponent* pHealth);
  void UnregisterHealth(plFpsHealthComponent* pHealth);
  const plDynamicArray<plComponentHandle>& GetHealthComponents() const { return m_Health; }

  void RegisterLadder(plFpsLadderComponent* pLadder);
  void UnregisterLadder(plFpsLadderComponent* pLadder);

  /// \brief The ladder whose climb volume contains \a vFootPosition, or nullptr.
  const plFpsLadderComponent* FindLadder(const plVec3& vFootPosition, float fRadius) const;

  void RegisterInteractable(plFpsInteractableComponent* pInteractable);
  void UnregisterInteractable(plFpsInteractableComponent* pInteractable);
  const plDynamicArray<plComponentHandle>& GetInteractables() const { return m_Interactables; }

  void RegisterCaptureZone(plFpsCaptureZoneComponent* pZone);
  void UnregisterCaptureZone(plFpsCaptureZoneComponent* pZone);
  const plDynamicArray<plComponentHandle>& GetCaptureZones() const { return m_CaptureZones; }

  void RegisterCarryObjective(plFpsCarryObjectiveComponent* pObjective);
  void UnregisterCarryObjective(plFpsCarryObjectiveComponent* pObjective);
  const plDynamicArray<plComponentHandle>& GetCarryObjectives() const { return m_CarryObjectives; }

  /// \brief The game mode the session runs in this world, or nullptr. The HUD reads its objective.
  class plFpsGameMode* GetActiveMode() const;

  /// \brief A menu (plFpsMenuComponent) counts itself in while it has a screen open.
  void AddOpenMenu() { ++m_uiOpenMenus; }
  void RemoveOpenMenu() { m_uiOpenMenus -= plMath::Min<plUInt32>(m_uiOpenMenus, 1); }
  bool IsMenuOpen() const { return m_uiOpenMenus > 0; }

  /// \brief Whether players should ignore their input right now: a menu is open, or the engine's pause menu is up.
  bool IsInputBlocked() const;

  /// \brief The item of the pause menu's first page that the next menu on the pause canvas gives the focus to. Set
  /// when the pause menu is opened anew to leave its settings page; that menu clears it.
  plString m_sPauseMenuFocus;

  /// \brief The game settings a menu applied last where they are not saved (the editor's play mode), so the
  /// settings screen shows them when it opens again. Empty until something was applied.
  plVariantDictionary m_SessionSettings;

  /// \brief Keeps the last 64 damage calculations for the Damage Trace view. Gives the record its id.
  void RecordDamage(plFpsDamageRecord&& record);
  const plDeque<plFpsDamageRecord>& GetDamageRecords() const { return m_DamageRecords; }

  /// \brief Whether hits should record their damage calculation: cvar Fps.Debug.DamageTrace is on, or a tool asked
  /// for records within the last few seconds (RequestDamageRecording).
  static bool IsDamageTraceEnabled();

  /// \brief Records hits for \a duration from now, without the viewport display of the cvar. The editor's Damage
  /// Trace panel calls this with every poll, so recording stops a moment after the panel closes.
  static void RequestDamageRecording(plTime duration);

  /// \brief One hitscan ray, kept for the shot view (cvar Fps.Debug.Shots).
  struct ShotRecord
  {
    plTime m_Time;
    plVec3 m_vFrom = plVec3::MakeZero();
    plVec3 m_vTo = plVec3::MakeZero();
    plString m_sShooter;
    plString m_sHit; ///< name of the object hit, empty for a miss
  };

  /// \brief Squad firing-slot budget: caps how many AIs fire bursts simultaneously (0 = unlimited).
  void SetMaxConcurrentFiringAi(plUInt32 uiMax) { m_uiMaxConcurrentFiringAi = uiMax; }
  plUInt32 GetMaxConcurrentFiringAi() const { return m_uiMaxConcurrentFiringAi; }
  bool TryAcquireFiringSlot(plComponentHandle hAi);
  void ReleaseFiringSlot(plComponentHandle hAi);
  plUInt32 GetActiveFiringSlotCount() const;

  /// \brief Multiplayer authority boundary (defaults to true in single-player with zero overhead).
  /// Bind m_AuthorityDelegate from an optional plasma.networking bridge to return false on non-authoritative clients.
  plDelegate<bool()> m_AuthorityDelegate;
  bool IsAuthority() const { return !m_AuthorityDelegate.IsValid() || m_AuthorityDelegate(); }
  static bool IsWorldAuthority(const plWorld* pWorld);

  /// \brief Optional networking hooks (zero hard dependency on plasma.networking).
  plDelegate<void(const plFpsFireReplicationEvent&)> m_OnWeaponFiredRequest;
  plDelegate<void(plGameObjectHandle hTarget, const plMsgFpsDamage& msg)> m_OnAuthoritativeDamage;
  plDelegate<void(plGameObjectHandle hPlayer, const plTransform& spawnTransform)> m_OnAuthoritativeRespawn;

  /// \brief Optional external navigation hook (e.g. bound by a plasma.ai NavMesh adapter without adding a hard dependency).
  /// Returns true and writes a unit world-space steering direction into \a out_vSteerDir when a path is available.
  plDelegate<bool(const plGameObject* pAi, const plVec3& vGoal, plVec3& out_vSteerDir)> m_AiNavigationProvider;
  bool QueryAiNavigation(const plGameObject* pAi, const plVec3& vGoal, plVec3& out_vSteerDir) const;

  /// \brief Accessibility settings read from plGameSettings (defaults to neutral when no game app is running).
  static bool IsReducedMotionEnabled();
  static float GetAccessibilityScreenShakeScale();
  static float GetAccessibilityUiScale();
  static float GetAccessibilityTextScale();

  /// \brief Whether rays should be recorded (cvar Fps.Debug.Shots).
  static bool IsShotViewEnabled();

  /// \brief Keeps the last 64 rays. Also writes the latest one to the stats under Fps/Shots/.
  void RecordShot(const plGameObject* pShooter, const plVec3& vFrom, const plVec3& vTo, const plGameObject* pHit);
  const plDeque<ShotRecord>& GetShotRecords() const { return m_Shots; }

private:
  void Update(const plWorldModule::UpdateContext& context);

  /// \brief Puts a plFpsMenuComponent on the canvas the engine creates for its pause menu, so the pause document can
  /// show the settings screen and the match values.
  void HostPauseMenu();

  plUInt32 m_uiOpenMenus = 0;

  /// \brief The Damage Trace view (cvar Fps.Debug.DamageTrace), drawn into every main view of this world: a diamond
  /// at each hit of the last Fps.Debug.DamageTraceFade seconds (white for head hits, the Physics colour otherwise)
  /// with its health damage, the hit Fps.Debug.DamageTraceSelected ringed in the accent colour and kept while it is
  /// older, each hit target's name and health below it, and a box listing the hits on the player whose camera the
  /// view looks through. Fps.Debug.DamageTraceZones adds the hit zone overlay; Fps.Debug.DamageTraceCount lists the
  /// steps of the latest hits.
  void DrawDamageTrace() const;
  void DrawHitZones(const plDebugRendererContext& context, const plView& view) const;

  plDynamicArray<plComponentHandle> m_Players;
  plDynamicArray<plComponentHandle> m_Health;
  plDynamicArray<plComponentHandle> m_Ladders;
  plDynamicArray<plComponentHandle> m_Interactables;
  plDynamicArray<plComponentHandle> m_CaptureZones;
  plDynamicArray<plComponentHandle> m_CarryObjectives;
  plDeque<plFpsDamageRecord> m_DamageRecords;
  plUInt32 m_uiNextDamageRecordId = 1;

  /// The shot view: every recorded ray as a line for two seconds, yellow when it hit something, grey for a miss, with
  /// the hit object's name at the end.
  void DrawShots() const;
  plDeque<ShotRecord> m_Shots;
  plUInt32 m_uiShotsRecorded = 0;

  plUInt32 m_uiMaxConcurrentFiringAi = 4;
  plDynamicArray<plComponentHandle> m_ActiveFiringAi;
};
