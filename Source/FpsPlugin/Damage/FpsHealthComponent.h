#pragma once

#include <Core/Prefabs/PrefabResource.h>
#include <Core/World/EventMessageHandlerComponent.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/Damage/FpsDamageType.h>

struct plMsgDamage;
struct plMsgFpsDamage;
struct plMsgFpsHeal;
struct plFpsDamageInput;
struct plFpsDamageRecord;

/// \brief How strongly a character resists one damage type.
struct PL_FPS_DLL plFpsDamageResistance
{
  /// A Damage Type asset.
  plString m_sDamageType;

  /// 0.5 halves the damage, 0 makes the character immune, 2 doubles it.
  float m_fMultiplier = 1.0f;

  bool operator==(const plFpsDamageResistance& rhs) const { return m_sDamageType == rhs.m_sDamageType && m_fMultiplier == rhs.m_fMultiplier; }
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsDamageResistance);

using plFpsHealthComponentManager = plComponentManagerSimple<class plFpsHealthComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Health and armour for players, enemies and anything else that can be shot.
///
/// Takes plMsgDamage (projectiles, area damage) and plMsgFpsDamage (FPS weapons). Both are event messages, so they
/// reach the nearest health component above the object that was hit; that is why this is an event message handler.
/// Damage goes through falloff, hit zones (a plFpsHitZoneComponent on the same object), resistances and armour.
///
/// Raises plMsgFpsDamaged, plMsgFpsDied and plMsgFpsRevived on its own object and the matching plFpsGameEvent.
class PL_FPS_DLL plFpsHealthComponent : public plEventMessageHandlerComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsHealthComponent, plEventMessageHandlerComponent, plFpsHealthComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnActivated() override;
  virtual void OnDeactivated() override;
  virtual void OnSimulationStarted() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsHealthComponent

public:
  plFpsHealthComponent();
  ~plFpsHealthComponent();

  /// A Health Profile asset. Set: its values replace the ones below (resistances included) when the simulation starts.
  plString m_sProfile; // [ property ]

  float m_fMaxHealth = 100.0f;  // [ property ]
  float m_fStartHealth = 100.0f; // [ property ]
  float m_fMaxArmor = 100.0f;   // [ property ]
  float m_fStartArmor = 0.0f;   // [ property ]

  /// Armour absorption for damage without a damage type (a plain plMsgDamage).
  float m_fDefaultArmorAbsorb = 0.6f; // [ property ]

  /// Health per second regenerated once no damage was taken for Regen Delay. Zero turns regeneration off.
  float m_fRegenRate = 0.0f;                                 // [ property ]
  plTime m_RegenDelay = plTime::MakeFromSeconds(4.0);         // [ property ]

  /// Regeneration stops at this fraction of Max Health.
  float m_fRegenLimit = 1.0f; // [ property ]

  /// After spawning or reviving, damage is ignored this long.
  plTime m_SpawnInvulnerability; // [ property ]

  plDynamicArray<plFpsDamageResistance> m_Resistances; // [ property ]

  /// Spawned where the character died (ragdoll, gibs, a dropped weapon).
  plPrefabResourceHandle m_hDeathPrefab; // [ property ]

  /// Deletes the object this long after death. Zero keeps it (players, which are respawned).
  plTime m_DeleteAfterDeath; // [ property ]

  /// When true, death disables the character capsule & animation and activates any Jolt ragdoll on this actor with the lethal hit impulse.
  bool m_bRagdollOnDeath = false; // [ property ]

  /// Spawned at chest height when a hit deals damage and does not kill (a grunt of pain, blood).
  plPrefabResourceHandle m_hDamagedPrefab;

  void SetDamagedPrefabFile(plStringView sFile) { m_hDamagedPrefab = plFpsUtils::LoadEffectPrefab(sFile); } // [ property ]
  plStringView GetDamagedPrefabFile() const { return plFpsUtils::GetResourceId(m_hDamagedPrefab); }           // [ property ]

  /// \brief Scales Regen Rate (the difficulty's player regeneration). 1 by default.
  void SetRegenScale(float fScale) { m_fRegenScale = plMath::Max(0.0f, fScale); }
  float GetRegenScale() const { return m_fRegenScale; }

  float GetHealth() const { return m_fHealth; }  // [ scriptable ]
  float GetArmor() const { return m_fArmor; }    // [ scriptable ]
  bool IsDead() const { return m_bDead; }        // [ scriptable ]

  /// \brief Counts the hits that dealt damage (animation and effects compare it to notice a new hit).
  plUInt32 GetHitCounter() const { return m_uiHitCounter; }

  /// \brief World time of the last hit that dealt damage.
  plTime GetLastHitTime() const { return m_LastHitTime; }

  /// \brief Adds health and armour up to the maximums. Returns how much health was added.
  float Heal(float fHealth, float fArmor); // [ scriptable ]

  /// \brief Damage without a type, zone or instigator.
  void ApplyDamage(float fDamage); // [ scriptable ]

  /// \brief Takes all health, whatever the armour or invulnerability.
  void Kill(); // [ scriptable ]

  /// \brief Back to Start Health and Start Armor, alive. Respawning players use this.
  /// \brief Applies authoritative replicated state directly on non-authoritative clients.
  void ApplyReplicatedState(float fHealth, float fArmor, bool bDead);

  void Revive(); // [ scriptable ]

  /// \brief Fills the armour, zone and resistance part of a damage calculation for this character.
  ///
  /// Used by the hit itself and by tools that preview damage (Damage Trace, AI threat).
  void FillDamageInput(const plMsgFpsDamage& msg, plFpsDamageInput& out_input) const;

  void SetDeathPrefabFile(plStringView sFile);  // [ property ]
  plStringView GetDeathPrefabFile() const;      // [ property ]

protected:
  void OnMsgDamage(plMsgDamage& msg);
  void OnMsgFpsDamage(plMsgFpsDamage& msg);
  void OnMsgFpsHeal(plMsgFpsHeal& msg);

  void Update();

  void TakeHit(const plMsgFpsDamage& msg);

  /// Fills the target part of a damage record: damage type, zone multipliers, resistances and start values.
  void FillDamageRecordTarget(const plMsgFpsDamage& msg, plFpsDamageRecord& out_record) const;
  void Die(plGameObjectHandle hInstigator, plFpsHitZone::Enum zone, plStringView sSource);

  /// The Damage Type asset \a sDamageType, kept for the next hit of the same type.
  const plFpsDamageTypeResourceHandle& GetDamageTypeHandle(plStringView sDamageType) const;
  mutable plString m_sCachedDamageType;
  mutable plFpsDamageTypeResourceHandle m_hCachedDamageType;

  float m_fHealth = 100.0f;
  float m_fArmor = 0.0f;
  float m_fRegenScale = 1.0f;
  bool m_bDead = false;
  plTime m_LastDamageTime;
  plTime m_LastHitTime;
  plTime m_LastDamagedEffect;
  plUInt32 m_uiHitCounter = 0;
  plTime m_InvulnerableUntil;
  plTime m_DeathTime;
  bool m_bDeleteQueued = false;
  plVec3 m_vLastHitPosition = plVec3::MakeZero();
  plVec3 m_vLastHitDirection = plVec3::MakeZero();
  float m_fLastHitImpulse = 0.0f;
};
