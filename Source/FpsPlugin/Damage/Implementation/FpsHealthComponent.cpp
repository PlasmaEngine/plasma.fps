#include <FpsPlugin/FpsPCH.h>

#include <CamerasPlugin/Core/CameraDirectorComponent.h>
#include <CamerasPlugin/Core/CameraMessages.h>
#include <CamerasPlugin/Core/CameraWorldModule.h>

#include <FpsPlugin/Core/FpsProfiles.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsDamage.h>
#include <FpsPlugin/Damage/FpsDamageType.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Damage/FpsHitZoneComponent.h>
#include <FpsPlugin/GameMode/FpsGameMode.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>
#include <FpsPlugin/Character/FpsCharacterAnimationComponent.h>
#include <GameEngine/Messages/DamageMessage.h>
#include <JoltPlugin/JoltPluginPCH.h>
#include <JoltPlugin/Character/JoltDefaultCharacterComponent.h>
#include <JoltPlugin/Components/JoltRagdollComponent.h>

static plCVarBool cvar_FpsDebugGod("Fps.Debug.God", false, plCVarFlags::Default, "Players take no damage.");

// clang-format off
PL_BEGIN_STATIC_REFLECTED_TYPE(plFpsDamageResistance, plNoBase, 1, plRTTIDefaultAllocator<plFpsDamageResistance>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("DamageType", m_sDamageType)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_CustomData", "plFpsDamageType")),
    PL_MEMBER_PROPERTY("Multiplier", m_fMultiplier)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 100.0f)),
  }
  PL_END_PROPERTIES;
}
PL_END_STATIC_REFLECTED_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsHealthComponent, 4, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Profile", m_sProfile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsHealthProfile", plDependencyFlags::Package)),
    PL_MEMBER_PROPERTY("MaxHealth", m_fMaxHealth)->AddAttributes(new plDefaultValueAttribute(100.0f), new plClampValueAttribute(1.0f, plVariant())),
    PL_MEMBER_PROPERTY("StartHealth", m_fStartHealth)->AddAttributes(new plDefaultValueAttribute(100.0f), new plClampValueAttribute(1.0f, plVariant())),
    PL_MEMBER_PROPERTY("MaxArmor", m_fMaxArmor)->AddAttributes(new plDefaultValueAttribute(100.0f), new plClampValueAttribute(0.0f, plVariant())),
    PL_MEMBER_PROPERTY("StartArmor", m_fStartArmor)->AddAttributes(new plClampValueAttribute(0.0f, plVariant())),
    PL_MEMBER_PROPERTY("DefaultArmorAbsorb", m_fDefaultArmorAbsorb)->AddAttributes(new plDefaultValueAttribute(0.6f), new plClampValueAttribute(0.0f, 1.0f)),
    PL_MEMBER_PROPERTY("RegenRate", m_fRegenRate)->AddAttributes(new plClampValueAttribute(0.0f, plVariant()), new plSuffixAttribute(" hp/s"), new plGroupAttribute("Regeneration")),
    PL_MEMBER_PROPERTY("RegenDelay", m_RegenDelay)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(4.0)), new plGroupAttribute("Regeneration")),
    PL_MEMBER_PROPERTY("RegenLimit", m_fRegenLimit)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 1.0f), new plGroupAttribute("Regeneration")),
    PL_MEMBER_PROPERTY("SpawnInvulnerability", m_SpawnInvulnerability),
    PL_ARRAY_MEMBER_PROPERTY("Resistances", m_Resistances),
    PL_ACCESSOR_PROPERTY("DeathPrefab", GetDeathPrefabFile, SetDeathPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Death")),
    PL_MEMBER_PROPERTY("DeleteAfterDeath", m_DeleteAfterDeath)->AddAttributes(new plGroupAttribute("Death")),
    PL_MEMBER_PROPERTY("RagdollOnDeath", m_bRagdollOnDeath)->AddAttributes(new plDefaultValueAttribute(false), new plGroupAttribute("Death")),
    PL_ACCESSOR_PROPERTY("DamagedPrefab", GetDamagedPrefabFile, SetDamagedPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Effects")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgDamage, OnMsgDamage),
    PL_MESSAGE_HANDLER(plMsgFpsDamage, OnMsgFpsDamage),
    PL_MESSAGE_HANDLER(plMsgFpsHeal, OnMsgFpsHeal),
  }
  PL_END_MESSAGEHANDLERS;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(GetHealth),
    PL_SCRIPT_FUNCTION_PROPERTY(GetArmor),
    PL_SCRIPT_FUNCTION_PROPERTY(IsDead),
    PL_SCRIPT_FUNCTION_PROPERTY(Heal, In, "Health", In, "Armor"),
    PL_SCRIPT_FUNCTION_PROPERTY(ApplyDamage, In, "Damage"),
    PL_SCRIPT_FUNCTION_PROPERTY(Kill),
    PL_SCRIPT_FUNCTION_PROPERTY(Revive),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsHealthComponent::plFpsHealthComponent() = default;
plFpsHealthComponent::~plFpsHealthComponent() = default;

void plFpsHealthComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_fMaxHealth;
  s << m_fStartHealth;
  s << m_fMaxArmor;
  s << m_fStartArmor;
  s << m_fDefaultArmorAbsorb;
  s << m_fRegenRate;
  s << m_RegenDelay;
  s << m_fRegenLimit;
  s << m_SpawnInvulnerability;

  s << m_Resistances.GetCount();
  for (const auto& r : m_Resistances)
  {
    s << r.m_sDamageType;
    s << r.m_fMultiplier;
  }

  s << m_hDeathPrefab;
  s << m_DeleteAfterDeath;
  s << m_hDamagedPrefab;
  s << m_sProfile;
  s << m_bRagdollOnDeath;
}

void plFpsHealthComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_fMaxHealth;
  s >> m_fStartHealth;
  s >> m_fMaxArmor;
  s >> m_fStartArmor;
  s >> m_fDefaultArmorAbsorb;
  s >> m_fRegenRate;
  s >> m_RegenDelay;
  s >> m_fRegenLimit;
  s >> m_SpawnInvulnerability;

  plUInt32 uiCount = 0;
  s >> uiCount;
  m_Resistances.SetCount(uiCount);
  for (auto& r : m_Resistances)
  {
    s >> r.m_sDamageType;
    s >> r.m_fMultiplier;
  }

  s >> m_hDeathPrefab;
  s >> m_DeleteAfterDeath;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    s >> m_hDamagedPrefab;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 3)
    s >> m_sProfile;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 4)
    s >> m_bRagdollOnDeath;
}

const plFpsDamageTypeResourceHandle& plFpsHealthComponent::GetDamageTypeHandle(plStringView sDamageType) const
{
  // a character is usually hit by the same few weapons: the last type is kept, so a hit skips the lookup by name
  if (m_sCachedDamageType != sDamageType || !m_hCachedDamageType.IsValid())
  {
    m_sCachedDamageType = sDamageType;
    m_hCachedDamageType = plResourceManager::LoadResource<plFpsDamageTypeResource>(sDamageType);
  }

  return m_hCachedDamageType;
}

void plFpsHealthComponent::SetDeathPrefabFile(plStringView sFile)
{
  m_hDeathPrefab = sFile.IsEmpty() ? plPrefabResourceHandle() : plResourceManager::LoadResource<plPrefabResource>(sFile);
}

plStringView plFpsHealthComponent::GetDeathPrefabFile() const
{
  return plFpsUtils::GetResourceId(m_hDeathPrefab);
}

void plFpsHealthComponent::OnActivated()
{
  SUPER::OnActivated();

  GetWorld()->GetOrCreateModule<plFpsWorldModule>()->RegisterHealth(this);
}

void plFpsHealthComponent::OnDeactivated()
{
  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    pModule->UnregisterHealth(this);

  SUPER::OnDeactivated();
}

void plFpsHealthComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  // a profile replaces the values set here, resistances included
  plFpsProfiles::LoadAndApply<plFpsHealthProfileResource, plFpsHealthProfile>(m_sProfile, this, [](const plFpsHealthProfile& profile, plReflectedClass* pTarget)
    { static_cast<plFpsHealthComponent*>(pTarget)->m_Resistances = profile.m_Resistances; });

  plFpsUtils::PreloadEffectPrefab(m_hDeathPrefab);
  plFpsUtils::PreloadEffectPrefab(m_hDamagedPrefab);

  m_fHealth = plMath::Min(m_fStartHealth, m_fMaxHealth);
  m_fArmor = plMath::Min(m_fStartArmor, m_fMaxArmor);
  m_bDead = false;

  const plTime now = GetWorld()->GetClock().GetAccumulatedTime();
  m_InvulnerableUntil = now + m_SpawnInvulnerability;
  m_LastDamageTime = now;
}

float plFpsHealthComponent::Heal(float fHealth, float fArmor)
{
  if (!plFpsWorldModule::IsWorldAuthority(GetWorld()))
    return 0.0f;

  if (m_bDead)
    return 0.0f;

  const float fOldHealth = m_fHealth;
  m_fHealth = plMath::Min(m_fMaxHealth, m_fHealth + plMath::Max(0.0f, fHealth));
  m_fArmor = plMath::Min(m_fMaxArmor, m_fArmor + plMath::Max(0.0f, fArmor));

  return m_fHealth - fOldHealth;
}

void plFpsHealthComponent::ApplyDamage(float fDamage)
{
  plMsgFpsDamage msg;
  msg.m_fDamage = fDamage;
  TakeHit(msg);
}

void plFpsHealthComponent::Kill()
{
  if (m_bDead)
    return;

  m_fHealth = 0.0f;
  Die(plGameObjectHandle(), plFpsHitZone::Body, plStringView());
}

void plFpsHealthComponent::ApplyReplicatedState(float fHealth, float fArmor, bool bDead)
{
  m_fHealth = plMath::Clamp(fHealth, 0.0f, m_fMaxHealth);
  m_fArmor = plMath::Clamp(fArmor, 0.0f, m_fMaxArmor);
  m_bDead = bDead;
}

void plFpsHealthComponent::Revive()
{
  if (!plFpsWorldModule::IsWorldAuthority(GetWorld()))
    return;

  m_fHealth = plMath::Min(m_fStartHealth, m_fMaxHealth);
  m_fArmor = plMath::Min(m_fStartArmor, m_fMaxArmor);
  m_bDeleteQueued = false;

  const plTime now = GetWorld()->GetClock().GetAccumulatedTime();
  m_InvulnerableUntil = now + m_SpawnInvulnerability;
  m_LastDamageTime = now;

  if (!m_bDead)
    return;

  m_bDead = false;

  if (m_bRagdollOnDeath)
  {
    if (plJoltDefaultCharacterComponent* pCC = nullptr; GetOwner()->TryGetComponentOfBaseType(pCC))
      pCC->SetActiveFlag(true);
    if (plFpsCharacterAnimationComponent* pAnim = plFpsUtils::FindComponentInChildren<plFpsCharacterAnimationComponent>(GetOwner()))
      pAnim->SetActiveFlag(true);
    if (plJoltRagdollComponent* pRagdoll = plFpsUtils::FindComponentInChildren<plJoltRagdollComponent>(GetOwner()))
      pRagdoll->SetActiveFlag(false);
  }

  plMsgFpsRevived msg;
  GetOwner()->SendMessage(msg);

  plFpsGameEvent e;
  e.m_Type = plFpsGameEvent::Type::Revived;
  e.m_hObject = GetOwner()->GetHandle();
  e.m_vPosition = GetOwner()->GetGlobalPosition();
  GetWorld()->GetOrCreateModule<plFpsWorldModule>()->RaiseEvent(e);
}

void plFpsHealthComponent::OnMsgDamage(plMsgDamage& msg)
{
  // Projectiles and area damage: damage without a type. The sender component's object carries the team.
  plMsgFpsDamage fpsMsg;
  fpsMsg.m_fDamage = static_cast<float>(msg.m_fDamage);
  fpsMsg.m_sHitObjectName = msg.m_sHitObjectName;
  fpsMsg.m_vGlobalPosition = msg.m_vGlobalPosition;
  fpsMsg.m_vImpactDirection = msg.m_vImpactDirection;
  fpsMsg.m_fImpulse = msg.m_fImpulse;
  fpsMsg.m_hInstigator = msg.m_hSenderObject;

  TakeHit(fpsMsg);
}

void plFpsHealthComponent::OnMsgFpsDamage(plMsgFpsDamage& msg)
{
  TakeHit(msg);
}

void plFpsHealthComponent::OnMsgFpsHeal(plMsgFpsHeal& msg)
{
  const float fOldArmor = m_fArmor;
  msg.m_fHealthAdded = Heal(msg.m_fHealth, msg.m_fArmor);
  msg.m_fArmorAdded = m_fArmor - fOldArmor;
}

void plFpsHealthComponent::FillDamageInput(const plMsgFpsDamage& msg, plFpsDamageInput& out_input) const
{
  out_input.m_fBaseDamage = msg.m_fDamage;
  out_input.m_fDistance = msg.m_fDistance;
  out_input.m_fFalloffStart = msg.m_fFalloffStart;
  out_input.m_fFalloffEnd = msg.m_fFalloffEnd;
  out_input.m_fFalloffMinFraction = msg.m_fFalloffMinFraction;
  out_input.m_bUseFalloff = msg.m_fFalloffEnd > msg.m_fFalloffStart;
  out_input.m_fArmor = m_fArmor;
  out_input.m_fArmorAbsorb = m_fDefaultArmorAbsorb;
  out_input.m_fArmorPenetration = 0.0f;
  out_input.m_sDamageSource = msg.m_sSourceName.IsEmpty() ? plStringView("plMsgDamage") : msg.m_sSourceName.GetView();
  out_input.m_sResistanceSource = "plFpsHealthComponent";

  bool bUsesHitZones = true;

  if (msg.m_bBypassArmor)
  {
    out_input.m_fArmorAbsorb = 0.0f;
    out_input.m_fArmorPenetration = 1.0f;
    bUsesHitZones = false;
  }

  if (!msg.m_sDamageType.IsEmpty())
  {
    plResourceLock<plFpsDamageTypeResource> pType(GetDamageTypeHandle(msg.m_sDamageType), plResourceAcquireMode::BlockTillLoaded_NeverFail);

    if (pType.GetAcquireResult() == plResourceAcquireResult::Final)
    {
      if (const plFpsDamageType* pData = pType->GetData())
      {
        out_input.m_fArmorAbsorb = pData->m_fArmorAbsorb;
        out_input.m_fArmorPenetration = pData->m_fArmorPenetration;
        out_input.m_bUseFalloff = out_input.m_bUseFalloff && pData->m_bUsesFalloff;
        out_input.m_sDamageTypeName = pData->m_sDisplayName;
        bUsesHitZones = pData->m_bUsesHitZones;
      }
    }

    for (const auto& r : m_Resistances)
    {
      if (r.m_sDamageType == msg.m_sDamageType)
      {
        out_input.m_fResistance = r.m_fMultiplier;
        break;
      }
    }
  }

  out_input.m_Zone = plFpsHitZone::Body;
  out_input.m_fZoneMultiplier = 1.0f;
  out_input.m_sZoneSource = "no hit zones";

  const plFpsHitZoneComponent* pZones = nullptr;
  if (bUsesHitZones && GetOwner()->TryGetComponentOfBaseType(pZones) && pZones->IsActive())
  {
    out_input.m_Zone = pZones->FindZone(msg.m_sHitObjectName);
    out_input.m_fZoneMultiplier = pZones->GetMultiplier(out_input.m_Zone);
    out_input.m_sZoneSource = msg.m_sHitObjectName.IsEmpty() ? plStringView("plFpsHitZoneComponent") : msg.m_sHitObjectName.GetView();
  }
  else if (!bUsesHitZones)
  {
    out_input.m_sZoneSource = "damage type ignores hit zones";
  }
}

void plFpsHealthComponent::FillDamageRecordTarget(const plMsgFpsDamage& msg, plFpsDamageRecord& out_record) const
{
  out_record.m_fDefaultArmorAbsorb = m_fDefaultArmorAbsorb;
  out_record.m_fStartHealth = m_fStartHealth;
  out_record.m_fStartArmor = m_fStartArmor;
  out_record.m_fMaxArmor = m_fMaxArmor;

  // the damage type as FillDamageInput resolved it; without a type: the target's default absorption
  plFpsDamageTypeInfo& type = out_record.m_DamageType;
  type = plFpsDamageTypeInfo();
  type.m_sId = msg.m_sDamageType;
  type.m_fArmorAbsorb = m_fDefaultArmorAbsorb;

  if (!msg.m_sDamageType.IsEmpty())
  {
    plResourceLock<plFpsDamageTypeResource> pType(GetDamageTypeHandle(msg.m_sDamageType), plResourceAcquireMode::BlockTillLoaded_NeverFail);

    if (pType.GetAcquireResult() == plResourceAcquireResult::Final)
    {
      if (const plFpsDamageType* pData = pType->GetData())
      {
        type.m_sDisplayName = pData->m_sDisplayName;
        type.m_fArmorAbsorb = pData->m_fArmorAbsorb;
        type.m_fArmorPenetration = pData->m_fArmorPenetration;
        type.m_bUsesFalloff = pData->m_bUsesFalloff;
        type.m_bUsesHitZones = pData->m_bUsesHitZones;
      }
    }
  }

  out_record.m_bHasHitZones = false;
  const plFpsHitZoneComponent* pZones = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pZones) && pZones->IsActive())
  {
    out_record.m_bHasHitZones = true;
    for (plUInt32 i = 0; i < PL_ARRAY_SIZE(out_record.m_ZoneMultipliers); ++i)
      out_record.m_ZoneMultipliers[i] = pZones->GetMultiplier(static_cast<plFpsHitZone::Enum>(i));
  }

  out_record.m_ResistanceTypes.Clear();
  out_record.m_ResistanceMultipliers.Clear();
  for (const plFpsDamageResistance& r : m_Resistances)
  {
    out_record.m_ResistanceTypes.PushBack(r.m_sDamageType);
    out_record.m_ResistanceMultipliers.PushBack(r.m_fMultiplier);
  }
}

void plFpsHealthComponent::TakeHit(const plMsgFpsDamage& msg)
{
  if (m_bDead || msg.m_fDamage <= 0.0f)
    return;

  const plTime now = GetWorld()->GetClock().GetAccumulatedTime();
  if (now < m_InvulnerableUntil)
    return;

  // debug: players take no damage
  if (cvar_FpsDebugGod)
  {
    const plFpsPlayerComponent* pPlayer = nullptr;
    if (GetOwner()->TryGetComponentOfBaseType(pPlayer))
      return;
  }

  plFpsWorldModule* pModule = GetWorld()->GetOrCreateModule<plFpsWorldModule>();
  if (pModule != nullptr && !pModule->IsAuthority())
    return;

  const plGameObject* pInstigator = nullptr;
  GetWorld()->TryGetObject(msg.m_hInstigator, pInstigator);

  if (!pModule->CanDamage(GetOwner(), pInstigator))
    return;

  plFpsDamageInput input;
  FillDamageInput(msg, input);

  // the difficulty: players and everything else take more or less damage
  if (const plFpsGameMode* pMode = pModule->GetActiveMode())
    input.m_fBaseDamage *= pMode->GetDamageScale(GetOwner());

  const bool bTrace = plFpsWorldModule::IsDamageTraceEnabled();
  plFpsDamageRecord record;

  const plFpsDamageResult res = plFpsDamage::Compute(input, bTrace ? &record.m_Trace : nullptr);

  const float fHealthBefore = m_fHealth;

  m_fArmor = plMath::Max(0.0f, m_fArmor - res.m_fArmorDamage);
  m_fHealth = plMath::Max(0.0f, m_fHealth - res.m_fHealthDamage);
  m_LastDamageTime = now;
  m_LastHitTime = now;
  ++m_uiHitCounter;

  if (pModule != nullptr && pModule->m_OnAuthoritativeDamage.IsValid())
    pModule->m_OnAuthoritativeDamage(GetOwner()->GetHandle(), msg);

  const bool bKilled = m_fHealth <= 0.0f;

  // the hurt effect, not for every pellet of a shotgun blast; a kill has the death prefab instead
  if (!bKilled && m_hDamagedPrefab.IsValid() && now - m_LastDamagedEffect >= plTime::MakeFromSeconds(0.15))
  {
    m_LastDamagedEffect = now;
    plFpsUtils::SpawnEffect(GetWorld(), m_hDamagedPrefab, plTransform(GetOwner()->GetGlobalPosition() + plVec3(0.0f, 0.0f, 1.2f)), GetOwner());
  }

  // camera hit shake on player damage, scaled by accessibility screen shake
  if (const float fTotalTaken = res.m_fHealthDamage + res.m_fArmorDamage; fTotalTaken > 0.0f)
  {
    const plFpsPlayerComponent* pPlayer = nullptr;
    if (GetOwner()->TryGetComponentOfBaseType(pPlayer))
    {
      const float fShakeScale = plFpsWorldModule::GetAccessibilityScreenShakeScale();
      if (fShakeScale > 0.0f)
      {
        if (plCameraWorldModule* pCamMod = GetWorld()->GetModule<plCameraWorldModule>())
        {
          if (plCameraDirectorComponent* pDirector = pCamMod->FindDirector(pPlayer->m_uiPlayerIndex))
          {
            plMsgCameraImpulse shake;
            shake.m_Type = plCameraImpulseType::Shake;
            shake.m_fStrength = plMath::Clamp((fTotalTaken / plMath::Max(1.0f, m_fMaxHealth)) * 0.9f, 0.08f, 0.7f) * fShakeScale;
            pDirector->GetOwner()->SendMessage(shake);
          }
        }
      }
    }
  }

  if (bTrace)
  {
    record.m_Time = now;
    record.m_sTarget = GetOwner()->GetName();
    record.m_sInstigator = pInstigator ? pInstigator->GetName() : plStringView();
    record.m_vPosition = msg.m_vGlobalPosition;
    record.m_hTarget = GetOwner()->GetHandle();
    record.m_Input = input;
    record.m_Result = res;
    record.m_fHealthBefore = fHealthBefore;
    record.m_fHealthAfter = m_fHealth;
    record.m_bKilled = bKilled;
    FillDamageRecordTarget(msg, record);
    pModule->RecordDamage(std::move(record));
  }

  {
    plMsgFpsDamaged damaged;
    damaged.m_fHealthDamage = res.m_fHealthDamage;
    damaged.m_fArmorDamage = res.m_fArmorDamage;
    damaged.m_fHealth = m_fHealth;
    damaged.m_fArmor = m_fArmor;
    damaged.m_Zone = input.m_Zone;
    damaged.m_hInstigator = msg.m_hInstigator;
    damaged.m_vGlobalPosition = msg.m_vGlobalPosition;
    damaged.m_vImpactDirection = msg.m_vImpactDirection;
    damaged.m_bKilled = bKilled;
    GetOwner()->SendMessage(damaged);
  }

  {
    plFpsGameEvent e;
    e.m_Type = plFpsGameEvent::Type::Damaged;
    e.m_hObject = GetOwner()->GetHandle();
    e.m_hInstigator = msg.m_hInstigator;
    e.m_Zone = input.m_Zone;
    e.m_fValue = res.m_fHealthDamage + res.m_fArmorDamage;
    e.m_bKilled = bKilled;
    e.m_sText = msg.m_sSourceName;
    e.m_vPosition = msg.m_vGlobalPosition;
    e.m_vDirection = msg.m_vImpactDirection;
    pModule->RaiseEvent(e);
  }

  m_vLastHitPosition = msg.m_vGlobalPosition;
  m_vLastHitDirection = msg.m_vImpactDirection;
  m_fLastHitImpulse = msg.m_fImpulse;

  if (bKilled)
  {
    Die(msg.m_hInstigator, input.m_Zone, msg.m_sSourceName);
  }
}

void plFpsHealthComponent::Die(plGameObjectHandle hInstigator, plFpsHitZone::Enum zone, plStringView sSource)
{
  if (m_bDead)
    return;

  m_bDead = true;
  m_DeathTime = GetWorld()->GetClock().GetAccumulatedTime();

  plMsgFpsDied died;
  died.m_hInstigator = hInstigator;
  died.m_Zone = zone;
  died.m_sSourceName = sSource;
  GetOwner()->SendMessage(died);

  plFpsGameEvent e;
  e.m_Type = plFpsGameEvent::Type::Died;
  e.m_hObject = GetOwner()->GetHandle();
  e.m_hInstigator = hInstigator;
  e.m_Zone = zone;
  e.m_bKilled = true;
  e.m_sText = sSource;
  e.m_vPosition = GetOwner()->GetGlobalPosition();
  GetWorld()->GetOrCreateModule<plFpsWorldModule>()->RaiseEvent(e);

  if (m_bRagdollOnDeath)
  {
    if (plJoltDefaultCharacterComponent* pCC = nullptr; GetOwner()->TryGetComponentOfBaseType(pCC))
      pCC->SetActiveFlag(false);
    if (plFpsCharacterAnimationComponent* pAnim = plFpsUtils::FindComponentInChildren<plFpsCharacterAnimationComponent>(GetOwner()))
      pAnim->SetActiveFlag(false);
    if (plJoltRagdollComponent* pRagdoll = plFpsUtils::FindComponentInChildren<plJoltRagdollComponent>(GetOwner()))
    {
      pRagdoll->SetStartMode(plJoltRagdollStartMode::WithCurrentMeshPose);
      if (m_fLastHitImpulse > 0.0f && !m_vLastHitDirection.IsZero(0.001f))
        pRagdoll->SetInitialImpulse(m_vLastHitPosition, m_vLastHitDirection.GetNormalized() * m_fLastHitImpulse);
      pRagdoll->SetActiveFlag(true);
    }
  }

  if (m_hDeathPrefab.IsValid())
  {
    plPrefabInstantiationOptions options;
    options.m_pOverrideTeamID = &GetOwner()->GetTeamID();
    plPrefabResource::InstantiatePrefab(m_hDeathPrefab, true, *GetWorld(), GetOwner()->GetGlobalTransform(), options);
  }
}

void plFpsHealthComponent::Update()
{
  const plTime now = GetWorld()->GetClock().GetAccumulatedTime();

  if (m_bDead)
  {
    if (!m_bDeleteQueued && m_DeleteAfterDeath.IsPositive() && now - m_DeathTime >= m_DeleteAfterDeath)
    {
      m_bDeleteQueued = true;
      GetWorld()->DeleteObjectDelayed(GetOwner()->GetHandle());
    }

    return;
  }

  if (m_fRegenRate * m_fRegenScale > 0.0f && now - m_LastDamageTime >= m_RegenDelay)
  {
    const float fLimit = m_fMaxHealth * m_fRegenLimit;
    if (m_fHealth < fLimit)
    {
      const float fDelta = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds() * m_fRegenRate * m_fRegenScale;
      m_fHealth = plMath::Min(fLimit, m_fHealth + fDelta);
    }
  }
}
