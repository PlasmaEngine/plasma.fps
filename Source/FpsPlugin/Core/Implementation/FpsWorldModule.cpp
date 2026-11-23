#include <FpsPlugin/FpsPCH.h>

#include <Core/Graphics/Camera.h>
#include <Foundation/Configuration/CVar.h>
#include <Foundation/Reflection/ReflectionUtils.h>
#include <Foundation/Utilities/Stats.h>
#include <FpsPlugin/Character/FpsLadderComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Damage/FpsHitZoneComponent.h>
#include <FpsPlugin/GameMode/FpsGameSession.h>
#include <FpsPlugin/GameMode/FpsObjectiveComponents.h>
#include <FpsPlugin/Items/FpsInteractableComponent.h>
#include <FpsPlugin/Menu/FpsMenuComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>
#include <GameEngine/GameApplication/GameApplication.h>
#include <GameEngine/GameState/GameState.h>
#include <GameUiPlugin/Components/UiCanvasComponent.h>
#include <RendererCore/Debug/DebugRenderer.h>
#include <RendererCore/Pipeline/View.h>
#include <RendererCore/RenderWorld/RenderWorld.h>

plCVarBool cvar_FpsDebugDamageTrace("Fps.Debug.DamageTrace", false, plCVarFlags::Default, "The Damage Trace view: marks the recent hits on their targets with the health damage they did, and records every hit's damage calculation.");
plCVarInt cvar_FpsDebugDamageTraceCount("Fps.Debug.DamageTraceCount", 0, plCVarFlags::Default, "How many of the latest hits the Damage Trace view also lists with every step, as text (0: none).");
plCVarFloat cvar_FpsDebugDamageTraceFade("Fps.Debug.DamageTraceFade", 5.0f, plCVarFlags::Default, "Seconds the Damage Trace view keeps marking a hit.");
plCVarInt cvar_FpsDebugDamageTraceSelected("Fps.Debug.DamageTraceSelected", 0, plCVarFlags::None, "The hit (record id) the Damage Trace view rings and keeps marking; the editor's Damage Trace panel sets it. 0: none.");
plCVarBool cvar_FpsDebugDamageTraceZones("Fps.Debug.DamageTraceZones", false, plCVarFlags::None, "The Damage Trace view outlines the hit zones of every target with their multipliers.");

plCVarBool cvar_FpsDebugShots("Fps.Debug.Shots", false, plCVarFlags::Default, "The shot view: draws every hitscan ray for two seconds (yellow when it hit something, with the object's name) and writes the latest ray per shooter to the stats under Fps/Shots/.");

// clang-format off
PL_IMPLEMENT_WORLD_MODULE(plFpsWorldModule);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsWorldModule, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

namespace
{
  void AddHandle(plDynamicArray<plComponentHandle>& ref_handles, plComponentHandle hComponent)
  {
    if (!ref_handles.Contains(hComponent))
      ref_handles.PushBack(hComponent);
  }
} // namespace

plFpsWorldModule::plFpsWorldModule(plWorld* pWorld)
  : plWorldModule(pWorld)
{
}

plFpsWorldModule::~plFpsWorldModule()
{
  // a world destroyed without deactivating its level first still leaves the session
  plFpsGameSession::Get().LeaveLevel(GetWorld());
}

plFpsGameMode* plFpsWorldModule::GetActiveMode() const
{
  return plFpsGameSession::Get().GetMode(GetWorld());
}

void plFpsWorldModule::Initialize()
{
  SUPER::Initialize();

  auto desc = PL_CREATE_MODULE_UPDATE_FUNCTION_DESC(plFpsWorldModule::Update, this);
  desc.m_Phase = UpdateFunctionDesc::Phase::PostTransform;
  desc.m_bOnlyUpdateWhenSimulating = true;
  RegisterUpdateFunction(desc);
}

void plFpsWorldModule::RaiseEvent(const plFpsGameEvent& e)
{
  m_Events.Broadcast(e, 4);

  // the session keeps the players' records and passes the event on to the level's scripts
  plFpsGameSession::Get().OnGameEvent(GetWorld(), e);
}

bool plFpsWorldModule::CanDamage(const plGameObject* pVictim, const plGameObject* pInstigator) const
{
  if (!m_CanDamage.IsValid() || pVictim == nullptr || pInstigator == nullptr)
    return true;

  return m_CanDamage(pVictim, pInstigator);
}

void plFpsWorldModule::RegisterPlayer(plFpsPlayerComponent* pPlayer)
{
  AddHandle(m_Players, pPlayer->GetHandle());
}

void plFpsWorldModule::UnregisterPlayer(plFpsPlayerComponent* pPlayer)
{
  m_Players.RemoveAndSwap(pPlayer->GetHandle());
}

plFpsPlayerComponent* plFpsWorldModule::FindPlayer(plUInt8 uiPlayerIndex) const
{
  for (const plComponentHandle& h : m_Players)
  {
    plFpsPlayerComponent* pPlayer = nullptr;
    if (const_cast<plWorld*>(GetWorld())->TryGetComponent(h, pPlayer) && pPlayer->m_uiPlayerIndex == uiPlayerIndex)
      return pPlayer;
  }

  return nullptr;
}

void plFpsWorldModule::RegisterHealth(plFpsHealthComponent* pHealth)
{
  AddHandle(m_Health, pHealth->GetHandle());
}

void plFpsWorldModule::UnregisterHealth(plFpsHealthComponent* pHealth)
{
  m_Health.RemoveAndSwap(pHealth->GetHandle());
}

void plFpsWorldModule::RegisterLadder(plFpsLadderComponent* pLadder)
{
  AddHandle(m_Ladders, pLadder->GetHandle());
}

void plFpsWorldModule::UnregisterLadder(plFpsLadderComponent* pLadder)
{
  m_Ladders.RemoveAndSwap(pLadder->GetHandle());
}

const plFpsLadderComponent* plFpsWorldModule::FindLadder(const plVec3& vFootPosition, float fRadius) const
{
  for (const plComponentHandle& h : m_Ladders)
  {
    const plFpsLadderComponent* pLadder = nullptr;
    if (GetWorld()->TryGetComponent(h, pLadder) && pLadder->IsActiveAndSimulating() && pLadder->ContainsPoint(vFootPosition, fRadius))
      return pLadder;
  }

  return nullptr;
}

void plFpsWorldModule::RegisterInteractable(plFpsInteractableComponent* pInteractable)
{
  AddHandle(m_Interactables, pInteractable->GetHandle());
}

void plFpsWorldModule::UnregisterInteractable(plFpsInteractableComponent* pInteractable)
{
  m_Interactables.RemoveAndSwap(pInteractable->GetHandle());
}

void plFpsWorldModule::RegisterCaptureZone(plFpsCaptureZoneComponent* pZone)
{
  AddHandle(m_CaptureZones, pZone->GetHandle());
}

void plFpsWorldModule::UnregisterCaptureZone(plFpsCaptureZoneComponent* pZone)
{
  m_CaptureZones.RemoveAndSwap(pZone->GetHandle());
}

void plFpsWorldModule::RegisterCarryObjective(plFpsCarryObjectiveComponent* pObjective)
{
  AddHandle(m_CarryObjectives, pObjective->GetHandle());
}

void plFpsWorldModule::UnregisterCarryObjective(plFpsCarryObjectiveComponent* pObjective)
{
  m_CarryObjectives.RemoveAndSwap(pObjective->GetHandle());
}

namespace
{
  /// Until when a tool asked for damage records (plFpsWorldModule::RequestDamageRecording).
  plTime s_DamageRecordingRequestedUntil;
} // namespace

bool plFpsWorldModule::IsDamageTraceEnabled()
{
  return cvar_FpsDebugDamageTrace || plTime::Now() < s_DamageRecordingRequestedUntil;
}

void plFpsWorldModule::RequestDamageRecording(plTime duration)
{
  s_DamageRecordingRequestedUntil = plTime::Now() + duration;
}

void plFpsWorldModule::RecordDamage(plFpsDamageRecord&& record)
{
  record.m_uiId = m_uiNextDamageRecordId++;
  m_DamageRecords.PushBack(std::move(record));

  while (m_DamageRecords.GetCount() > 64)
    m_DamageRecords.PopFront();
}

//////////////////////////////////////////////////////////////////////////
// plFpsDamageRecord

namespace
{
  constexpr plUInt8 s_uiDamageRecordVersion = 1;

  void WriteDamageInput(plStreamWriter& s, const plFpsDamageInput& in)
  {
    s << in.m_fBaseDamage;
    s << in.m_bUseFalloff;
    s << in.m_fDistance;
    s << in.m_fFalloffStart;
    s << in.m_fFalloffEnd;
    s << in.m_fFalloffMinFraction;
    s << in.m_Zone;
    s << in.m_fZoneMultiplier;
    s << in.m_fResistance;
    s << in.m_fArmorAbsorb;
    s << in.m_fArmorPenetration;
    s << in.m_fArmor;
    s << in.m_sDamageSource;
    s << in.m_sDamageTypeName;
    s << in.m_sZoneSource;
    s << in.m_sResistanceSource;
  }

  void ReadDamageInput(plStreamReader& s, plFpsDamageInput& out)
  {
    s >> out.m_fBaseDamage;
    s >> out.m_bUseFalloff;
    s >> out.m_fDistance;
    s >> out.m_fFalloffStart;
    s >> out.m_fFalloffEnd;
    s >> out.m_fFalloffMinFraction;
    s >> out.m_Zone;
    s >> out.m_fZoneMultiplier;
    s >> out.m_fResistance;
    s >> out.m_fArmorAbsorb;
    s >> out.m_fArmorPenetration;
    s >> out.m_fArmor;
    s >> out.m_sDamageSource;
    s >> out.m_sDamageTypeName;
    s >> out.m_sZoneSource;
    s >> out.m_sResistanceSource;
  }
} // namespace

float plFpsDamageRecord::GetResistance(plStringView sDamageType) const
{
  if (sDamageType.IsEmpty())
    return 1.0f;

  for (plUInt32 i = 0; i < m_ResistanceTypes.GetCount(); ++i)
  {
    if (m_ResistanceTypes[i] == sDamageType)
      return m_ResistanceMultipliers[i];
  }

  return 1.0f;
}

void plFpsDamageRecord::Write(plStreamWriter& inout_stream) const
{
  auto& s = inout_stream;
  s << s_uiDamageRecordVersion;

  s << m_uiId;
  s << m_Time;
  s << m_sTarget;
  s << m_sInstigator;
  s << m_vPosition;

  s << m_Trace.m_Steps.GetCount();
  for (const plFpsDamageTraceStep& step : m_Trace.m_Steps)
  {
    s << step.m_sStep;
    s << step.m_sSource;
    s << step.m_sValue;
  }

  WriteDamageInput(s, m_Input);
  s << m_Result.m_fTotal;
  s << m_Result.m_fArmorDamage;
  s << m_Result.m_fHealthDamage;

  s << m_DamageType.m_sId;
  s << m_DamageType.m_sDisplayName;
  s << m_DamageType.m_fArmorAbsorb;
  s << m_DamageType.m_fArmorPenetration;
  s << m_DamageType.m_bUsesFalloff;
  s << m_DamageType.m_bUsesHitZones;

  s << m_fDefaultArmorAbsorb;
  for (float f : m_ZoneMultipliers)
    s << f;
  s << m_bHasHitZones;

  s << m_ResistanceTypes.GetCount();
  for (plUInt32 i = 0; i < m_ResistanceTypes.GetCount(); ++i)
  {
    s << m_ResistanceTypes[i];
    s << m_ResistanceMultipliers[i];
  }

  s << m_fHealthBefore;
  s << m_fHealthAfter;
  s << m_fStartHealth;
  s << m_fStartArmor;
  s << m_fMaxArmor;
  s << m_bKilled;
}

plResult plFpsDamageRecord::Read(plStreamReader& inout_stream)
{
  auto& s = inout_stream;

  plUInt8 uiVersion = 0;
  s >> uiVersion;
  if (uiVersion != s_uiDamageRecordVersion)
    return PL_FAILURE;

  s >> m_uiId;
  s >> m_Time;
  s >> m_sTarget;
  s >> m_sInstigator;
  s >> m_vPosition;

  plUInt32 uiSteps = 0;
  s >> uiSteps;
  if (uiSteps > 256)
    return PL_FAILURE;

  m_Trace.m_Steps.SetCount(uiSteps);
  for (plFpsDamageTraceStep& step : m_Trace.m_Steps)
  {
    s >> step.m_sStep;
    s >> step.m_sSource;
    s >> step.m_sValue;
  }

  ReadDamageInput(s, m_Input);
  s >> m_Result.m_fTotal;
  s >> m_Result.m_fArmorDamage;
  s >> m_Result.m_fHealthDamage;

  s >> m_DamageType.m_sId;
  s >> m_DamageType.m_sDisplayName;
  s >> m_DamageType.m_fArmorAbsorb;
  s >> m_DamageType.m_fArmorPenetration;
  s >> m_DamageType.m_bUsesFalloff;
  s >> m_DamageType.m_bUsesHitZones;

  s >> m_fDefaultArmorAbsorb;
  for (float& f : m_ZoneMultipliers)
    s >> f;
  s >> m_bHasHitZones;

  plUInt32 uiResistances = 0;
  s >> uiResistances;
  if (uiResistances > 256)
    return PL_FAILURE;

  m_ResistanceTypes.SetCount(uiResistances);
  m_ResistanceMultipliers.SetCount(uiResistances);
  for (plUInt32 i = 0; i < uiResistances; ++i)
  {
    s >> m_ResistanceTypes[i];
    s >> m_ResistanceMultipliers[i];
  }

  s >> m_fHealthBefore;
  s >> m_fHealthAfter;
  s >> m_fStartHealth;
  s >> m_fStartArmor;
  s >> m_fMaxArmor;
  s >> m_bKilled;

  return PL_SUCCESS;
}

//////////////////////////////////////////////////////////////////////////
// plFpsDamageTraceDisplay

float plFpsDamageTraceDisplay::GetMarkerOpacity(double fAgeSeconds, double fFadeSeconds, bool bSelected)
{
  if (bSelected)
    return 1.0f;

  if (fFadeSeconds <= 0.0 || fAgeSeconds < 0.0 || fAgeSeconds >= fFadeSeconds)
    return fAgeSeconds < 0.0 ? 1.0f : 0.0f;

  // full strength for the first 60 %, then fading out
  const double fFadeStart = fFadeSeconds * 0.6;
  if (fAgeSeconds <= fFadeStart)
    return 1.0f;

  return (float)(1.0 - (fAgeSeconds - fFadeStart) / (fFadeSeconds - fFadeStart));
}

plString plFpsDamageTraceDisplay::FormatMarkerLabel(float fHealthDamage, bool bKilled)
{
  plStringBuilder s;
  s.SetFormat("-{}{}", plArgF(fHealthDamage, 1), bKilled ? " KILL" : "");
  return s;
}

plString plFpsDamageTraceDisplay::FormatHitCount(plUInt32 uiHits, plUInt32 uiKills)
{
  plStringBuilder s;
  s.SetFormat("{} {} - {} {}", uiHits, uiHits == 1 ? "hit" : "hits", uiKills, uiKills == 1 ? "kill" : "kills");
  return s;
}

float plFpsDamageTraceDisplay::GetZoneOpacity(float fMultiplier)
{
  // stronger zones stand out: x0.7 faint, x2 almost opaque, as the editor's zone overlay
  return plMath::Clamp(0.35f + (fMultiplier - 0.7f) * 0.45f, 0.25f, 0.95f);
}

//////////////////////////////////////////////////////////////////////////
// plFpsWorldModule: the Damage Trace view

void plFpsWorldModule::Update(const plWorldModule::UpdateContext& context)
{
  plFpsGameSession::Get().UpdateWorld(GetWorld());

  HostPauseMenu();

  if (cvar_FpsDebugDamageTrace)
    DrawDamageTrace();

  if (cvar_FpsDebugShots)
    DrawShots();
}

namespace
{
  plGameState* GetActiveGameState()
  {
    plGameApplication* pApp = plGameApplication::GetGameApplicationInstance();
    return pApp != nullptr ? plDynamicCast<plGameState*>(pApp->GetActiveGameState()) : nullptr;
  }
} // namespace

bool plFpsWorldModule::IsInputBlocked() const
{
  if (m_uiOpenMenus > 0)
    return true;

  const plGameState* pState = GetActiveGameState();
  return pState != nullptr && pState->IsPaused();
}

void plFpsWorldModule::HostPauseMenu()
{
  const plGameState* pState = GetActiveGameState();
  if (pState == nullptr || !pState->IsPaused())
    return;

  // the engine names the object it builds its pause document on "ScreenUi"
  plUiCanvasComponentManager* pCanvases = GetWorld()->GetComponentManager<plUiCanvasComponentManager>();
  if (pCanvases == nullptr)
    return;

  for (auto it = pCanvases->GetComponents(); it.IsValid(); ++it)
  {
    plGameObject* pOwner = it->GetOwner();
    if (pOwner->GetName() != "ScreenUi")
      continue;

    plFpsMenuComponent* pMenu = nullptr;
    if (pOwner->TryGetComponentOfBaseType(pMenu))
      continue;

    plFpsMenuComponent::CreateComponent(pOwner, pMenu);
    pMenu->SetHosted(true);
  }
}

namespace
{
  bool ReadGameSettingBool(plStringView sKey, bool bDefault)
  {
    if (plGameApplication* pApp = plGameApplication::GetGameApplicationInstance())
    {
      const plVariantDictionary values = pApp->GetGameSettings().GetEffectiveSettings();
      if (const plVariant* pVal = values.GetValue(sKey); pVal != nullptr && pVal->CanConvertTo<bool>())
        return pVal->ConvertTo<bool>();
    }
    return bDefault;
  }

  float ReadGameSettingFloat(plStringView sKey, float fDefault)
  {
    if (plGameApplication* pApp = plGameApplication::GetGameApplicationInstance())
    {
      const plVariantDictionary values = pApp->GetGameSettings().GetEffectiveSettings();
      if (const plVariant* pVal = values.GetValue(sKey); pVal != nullptr && pVal->CanConvertTo<float>())
        return pVal->ConvertTo<float>();
    }
    return fDefault;
  }
} // namespace

bool plFpsWorldModule::IsReducedMotionEnabled()
{
  return ReadGameSettingBool("Accessibility.ReducedMotion", false);
}

float plFpsWorldModule::GetAccessibilityScreenShakeScale()
{
  if (IsReducedMotionEnabled())
    return 0.0f;
  return plMath::Clamp(ReadGameSettingFloat("Accessibility.ScreenShake", 1.0f), 0.0f, 1.0f);
}

float plFpsWorldModule::GetAccessibilityUiScale()
{
  return plMath::Clamp(ReadGameSettingFloat("Accessibility.UiScale", 1.0f), 0.5f, 2.0f);
}

float plFpsWorldModule::GetAccessibilityTextScale()
{
  return plMath::Clamp(ReadGameSettingFloat("Accessibility.TextScale", 1.0f), 0.5f, 2.0f);
}

bool plFpsWorldModule::IsShotViewEnabled()
{
  return cvar_FpsDebugShots;
}

void plFpsWorldModule::RecordShot(const plGameObject* pShooter, const plVec3& vFrom, const plVec3& vTo, const plGameObject* pHit)
{
  if (m_Shots.GetCount() >= 64)
    m_Shots.PopFront();

  ShotRecord& shot = m_Shots.ExpandAndGetRef();
  shot.m_Time = GetWorld()->GetClock().GetAccumulatedTime();
  shot.m_vFrom = vFrom;
  shot.m_vTo = vTo;
  shot.m_sShooter = pShooter ? pShooter->GetName() : "";
  shot.m_sHit = pHit ? pHit->GetName() : "";

  // for tools: the latest ray of each shooter name
  plStringBuilder sKey;
  sKey.SetFormat("Fps/Shots/{}", shot.m_sShooter.IsEmpty() ? "Unknown" : shot.m_sShooter.GetData());

  plStringBuilder sValue;
  sValue.SetFormat("#{} from ({}, {}, {}) to ({}, {}, {}) hit '{}'", ++m_uiShotsRecorded, plArgF(vFrom.x, 2), plArgF(vFrom.y, 2), plArgF(vFrom.z, 2), plArgF(vTo.x, 2), plArgF(vTo.y, 2), plArgF(vTo.z, 2), shot.m_sHit);
  plStats::SetStat(sKey, sValue.GetData());
}

void plFpsWorldModule::DrawShots() const
{
  const plTime now = GetWorld()->GetClock().GetAccumulatedTime();
  const plColor hitColor = plColorGammaUB(0xff, 0xd1, 0x4a);
  const plColor missColor = plColorGammaUB(0x8a, 0x8a, 0x94);

  plHybridArray<plDebugRenderer::Line, 64> lines;

  for (const ShotRecord& shot : m_Shots)
  {
    const float fAge = (float)(now - shot.m_Time).GetSeconds();
    if (fAge > 2.0f)
      continue;

    plColor color = shot.m_sHit.IsEmpty() ? missColor : hitColor;
    color.a = 1.0f - fAge * 0.5f;

    lines.PushBack(plDebugRenderer::Line(shot.m_vFrom, shot.m_vTo, color));

    if (!shot.m_sHit.IsEmpty())
      plDebugRenderer::Draw3DText(GetWorld(), shot.m_sHit.GetData(), shot.m_vTo, color, 12);
  }

  if (!lines.IsEmpty())
    plDebugRenderer::DrawLines(GetWorld(), lines, plColor::White);
}

namespace FpsDamageTraceViewDetail
{
  const plColor s_Physics = plColorGammaUB(0xD7, 0x82, 0x78);
  const plColor s_Accent = plColorGammaUB(0x6e, 0xa8, 0xfe);
  const plColor s_Label = plColorGammaUB(0xf0, 0xc0, 0xb8);
  const plColor s_Muted = plColorGammaUB(0xb4, 0xb4, 0xbc);
  const plColor s_Dim = plColorGammaUB(0x8a, 0x8a, 0x94);
  const plColor s_Outline = plColorGammaUB(0x11, 0x11, 0x11);
  const plColor s_Plate = plColorGammaUB(0x1f, 0x20, 0x25);
  const plColor s_PlateLine = plColorGammaUB(0x3a, 0x3a, 0x42);

  constexpr plUInt32 s_uiTextSize = 13;

  plColor WithAlpha(plColor color, float fAlpha)
  {
    color.a *= fAlpha;
    return color;
  }

  /// A filled diamond of half size iRadius pixels, one horizontal line per pixel row.
  void Diamond(const plDebugRendererContext& context, const plVec2& vCenter, plInt32 iRadius, const plColor& color)
  {
    plHybridArray<plDebugRenderer::Line, 32> lines;
    for (plInt32 dy = -iRadius; dy <= iRadius; ++dy)
    {
      const float fHalf = (float)(iRadius - plMath::Abs(dy)) + 0.5f;
      const float y = vCenter.y + (float)dy;
      lines.PushBack(plDebugRenderer::Line(plVec3(vCenter.x - fHalf, y, 0), plVec3(vCenter.x + fHalf, y, 0)));
    }

    plDebugRenderer::Draw2DLines(context, lines, color);
  }

  void Circle(const plDebugRendererContext& context, const plVec2& vCenter, float fRadius, const plColor& color)
  {
    plHybridArray<plDebugRenderer::Line, 64> lines;
    constexpr plUInt32 uiSegments = 32;

    for (float fOffset : {-0.5f, 0.5f})
    {
      const float r = fRadius + fOffset;
      for (plUInt32 i = 0; i < uiSegments; ++i)
      {
        const plAngle a0 = plAngle::MakeFromDegree(360.0f * i / uiSegments);
        const plAngle a1 = plAngle::MakeFromDegree(360.0f * (i + 1) / uiSegments);
        lines.PushBack(plDebugRenderer::Line(plVec3(vCenter.x + plMath::Cos(a0) * r, vCenter.y + plMath::Sin(a0) * r, 0), plVec3(vCenter.x + plMath::Cos(a1) * r, vCenter.y + plMath::Sin(a1) * r, 0)));
      }
    }

    plDebugRenderer::Draw2DLines(context, lines, color);
  }

  /// The pixel position of a world point in a view; false when it is behind the camera.
  bool Project(const plView& view, const plVec3& vPoint, plVec2& out_vPixel)
  {
    plVec3 vScreen;
    if (view.ComputeScreenSpacePos(vPoint, vScreen).Failed() || vScreen.z <= 0.0f || vScreen.z >= 1.0f)
      return false;

    out_vPixel.Set(plMath::Round(vScreen.x), plMath::Round(vScreen.y));
    return true;
  }

  /// The view looks through the eyes of this object: its camera stands inside the object's upright capsule.
  bool IsViewedFrom(const plView& view, const plGameObject* pObject)
  {
    const plCamera* pCamera = view.GetCamera();
    if (pCamera == nullptr || pObject == nullptr)
      return false;

    const plVec3 vToCamera = pCamera->GetCenterPosition() - pObject->GetGlobalPosition();
    return vToCamera.GetAsVec2().GetLength() < 0.75f && vToCamera.z > -0.5f && vToCamera.z < 2.5f;
  }

  /// A float property of a component by name, through reflection; false when the component has none.
  bool GetFloatProperty(const plComponent* pComponent, plStringView sName, float& out_fValue)
  {
    const plAbstractProperty* pProperty = pComponent->GetDynamicRTTI()->FindPropertyByName(sName);
    if (pProperty == nullptr || pProperty->GetCategory() != plPropertyCategory::Member)
      return false;

    const plVariant value = plReflectionUtils::GetMemberPropertyValue(static_cast<const plAbstractMemberProperty*>(pProperty), pComponent);
    if (!value.CanConvertTo<float>())
      return false;

    out_fValue = value.ConvertTo<float>();
    return true;
  }
} // namespace FpsDamageTraceViewDetail

void plFpsWorldModule::DrawDamageTrace() const
{
  using namespace FpsDamageTraceViewDetail;

  const plWorld* pWorld = GetWorld();
  const plTime now = pWorld->GetClock().GetAccumulatedTime();
  const double fFade = plMath::Max(0.1f, cvar_FpsDebugDamageTraceFade.GetValue());
  const plUInt32 uiSelected = (plUInt32)plMath::Max(0, cvar_FpsDebugDamageTraceSelected.GetValue());

  plUInt32 uiKills = 0;
  for (const plFpsDamageRecord& rec : m_DamageRecords)
    uiKills += rec.m_bKilled ? 1 : 0;

  plStringBuilder sLine;
  sLine.SetFormat("Damage Trace - markers fade after {} s - white = head", plArgF(fFade, 0));
  plDebugRenderer::DrawInfoText(pWorld, plDebugTextPlacement::TopLeft, "FpsDamageTrace", sLine, s_Dim);
  sLine = plFpsDamageTraceDisplay::FormatHitCount(m_DamageRecords.GetCount(), uiKills);
  plDebugRenderer::DrawInfoText(pWorld, plDebugTextPlacement::TopRight, "FpsDamageTrace", sLine, s_Muted);

  // the steps of the latest hits, as text
  const plUInt32 uiListed = plMath::Min<plUInt32>(m_DamageRecords.GetCount(), (plUInt32)plMath::Max(0, cvar_FpsDebugDamageTraceCount.GetValue()));
  for (plUInt32 i = 0; i < uiListed; ++i)
  {
    const plFpsDamageRecord& rec = m_DamageRecords[m_DamageRecords.GetCount() - 1 - i];

    sLine.SetFormat("{} hit {}  ({}s ago)", rec.m_sInstigator.IsEmpty() ? plStringView("?") : rec.m_sInstigator.GetView(), rec.m_sTarget, plArgF((now - rec.m_Time).GetSeconds(), 1));
    plDebugRenderer::DrawInfoText(pWorld, plDebugTextPlacement::TopLeft, "FpsDamageTraceSteps", sLine, i == 0 ? plColor::White : s_Muted);

    for (const plFpsDamageTraceStep& step : rec.m_Trace.m_Steps)
    {
      sLine.SetFormat("    {}: {}   [{}]", step.m_sStep, step.m_sValue, step.m_sSource);
      plDebugRenderer::DrawInfoText(pWorld, plDebugTextPlacement::TopLeft, "FpsDamageTraceSteps", sLine, s_Dim);
    }
  }

  for (const plViewHandle& hView : plRenderWorld::GetMainViews())
  {
    plView* pView = nullptr;
    if (!plRenderWorld::TryGetView(hView, pView) || pView->GetWorld() != pWorld || pView->GetCamera() == nullptr)
      continue;

    const plDebugRendererContext context(hView);

    if (cvar_FpsDebugDamageTraceZones)
      DrawHitZones(context, *pView);

    // hits on the object this view looks through cannot be marked on it: a box at the bottom left counts them
    plUInt32 uiOnViewer = 0;
    plStringView sViewer;
    bool bViewerSelected = false;

    plHybridArray<plGameObjectHandle, 16> labelled;

    for (const plFpsDamageRecord& rec : m_DamageRecords)
    {
      const bool bSelected = rec.m_uiId == uiSelected;
      const float fOpacity = plFpsDamageTraceDisplay::GetMarkerOpacity((now - rec.m_Time).GetSeconds(), fFade, bSelected);
      if (fOpacity <= 0.0f)
        continue;

      const plGameObject* pTarget = nullptr;
      pWorld->TryGetObject(rec.m_hTarget, pTarget);

      if (IsViewedFrom(*pView, pTarget))
      {
        ++uiOnViewer;
        sViewer = rec.m_sTarget;
        bViewerSelected = bViewerSelected || bSelected;
        continue;
      }

      plVec2 p;
      if (!Project(*pView, rec.m_vPosition, p))
        continue;

      const bool bHead = rec.m_Input.m_Zone == plFpsHitZone::Head;

      if (bSelected)
        Circle(context, p, 11.0f, s_Accent);

      Diamond(context, p, 6, WithAlpha(s_Outline, fOpacity));
      Diamond(context, p, 5, WithAlpha(bHead ? plColor::White : s_Physics, fOpacity));

      sLine = plFpsDamageTraceDisplay::FormatMarkerLabel(rec.m_Result.m_fHealthDamage, rec.m_bKilled);
      plDebugRenderer::Draw2DText(context, sLine, plVec2I32((plInt32)p.x + 10, (plInt32)p.y - 7), WithAlpha(rec.m_bKilled ? plColor::White : s_Label, fOpacity), s_uiTextSize, plDebugTextHAlign::Left, plDebugTextVAlign::Bottom);

      // the target's name and health, once, at its feet
      if (pTarget != nullptr && !labelled.Contains(rec.m_hTarget))
      {
        labelled.PushBack(rec.m_hTarget);

        plVec2 vFeet;
        if (Project(*pView, pTarget->GetGlobalPosition(), vFeet))
        {
          const plFpsHealthComponent* pHealth = nullptr;
          if (pTarget->TryGetComponentOfBaseType(pHealth))
            sLine.SetFormat("{} - {} hp", rec.m_sTarget, (plInt32)plMath::Round(pHealth->GetHealth()));
          else
            sLine = rec.m_sTarget;

          plDebugRenderer::Draw2DText(context, sLine, plVec2I32((plInt32)vFeet.x, (plInt32)vFeet.y + 8), s_Muted, s_uiTextSize, plDebugTextHAlign::Center, plDebugTextVAlign::Top);
        }
      }
    }

    if (uiOnViewer > 0)
    {
      const plRectFloat& viewport = pView->GetViewport();
      sLine.SetFormat("{} {} on {} (this camera) >", uiOnViewer, uiOnViewer == 1 ? "hit" : "hits", sViewer);

      const float fWidth = 24.0f + sLine.GetCharacterCount() * 8.0f;
      const plRectFloat box(12.0f, viewport.height - 38.0f, fWidth, 26.0f);
      plDebugRenderer::Draw2DRectangle(context, box, 0.0f, s_Plate);
      plDebugRenderer::Draw2DLineRectangle(context, box, 0.0f, bViewerSelected ? s_Accent : s_PlateLine);
      plDebugRenderer::Draw2DText(context, sLine, plVec2I32((plInt32)box.x + 10, (plInt32)(box.y + box.height * 0.5f)), s_Muted, s_uiTextSize, plDebugTextHAlign::Left, plDebugTextVAlign::Center);
    }
  }
}

void plFpsWorldModule::DrawHitZones(const plDebugRendererContext& context, const plView& view) const
{
  using namespace FpsDamageTraceViewDetail;

  const plWorld* pWorld = GetWorld();
  plStringBuilder sText;

  for (const plComponentHandle& hHealth : m_Health)
  {
    const plFpsHealthComponent* pHealth = nullptr;
    if (!pWorld->TryGetComponent(hHealth, pHealth) || !pHealth->IsActiveAndSimulating())
      continue;

    const plGameObject* pOwner = pHealth->GetOwner();
    if (IsViewedFrom(view, pOwner))
      continue;

    const plFpsHitZoneComponent* pZones = nullptr;
    if (!pOwner->TryGetComponentOfBaseType(pZones) || !pZones->IsActive())
      continue;

    // every child object a zone rule names: its collision shape outlined in the zone's strength, and the multiplier
    plHybridArray<const plGameObject*, 32> stack;
    for (auto it = pOwner->GetChildren(); it.IsValid(); ++it)
      stack.PushBack(&(*it));

    while (!stack.IsEmpty())
    {
      const plGameObject* pChild = stack.PeekBack();
      stack.PopBack();

      for (auto it = pChild->GetChildren(); it.IsValid(); ++it)
        stack.PushBack(&(*it));

      const plFpsHitZone::Enum zone = pZones->FindZone(pChild->GetName());
      if (zone == plFpsHitZone::Body)
        continue;

      const float fMultiplier = pZones->GetMultiplier(zone);
      const plColor color = WithAlpha(s_Physics, plFpsDamageTraceDisplay::GetZoneOpacity(fMultiplier));
      const plTransform t = pChild->GetGlobalTransform();

      for (const plComponent* pComponent : pChild->GetComponents())
      {
        float fRadius = 0.0f, fHeight = 0.0f;
        const bool bRadius = GetFloatProperty(pComponent, "Radius", fRadius);
        const bool bHeight = GetFloatProperty(pComponent, "Height", fHeight);

        const plAbstractProperty* pExtents = pComponent->GetDynamicRTTI()->FindPropertyByName("HalfExtents");

        if (bRadius && bHeight)
        {
          plDebugRenderer::DrawLineCapsuleZ(context, fHeight, fRadius, color, t);
        }
        else if (bRadius)
        {
          plDebugRenderer::DrawLineSphere(context, plBoundingSphere::MakeFromCenterAndRadius(plVec3::MakeZero(), fRadius), color, t);
        }
        else if (pExtents != nullptr && pExtents->GetCategory() == plPropertyCategory::Member)
        {
          const plVec3 vHalf = plReflectionUtils::GetMemberPropertyValue(static_cast<const plAbstractMemberProperty*>(pExtents), pComponent).ConvertTo<plVec3>();
          plDebugRenderer::DrawLineBox(context, plBoundingBox::MakeFromCenterAndHalfExtents(plVec3::MakeZero(), vHalf), color, t);
        }
      }

      plVec2 p;
      if (Project(view, t.m_vPosition, p))
      {
        sText.SetFormat("x{}", plArgF(fMultiplier, 2));
        while (sText.EndsWith("0") && sText.FindSubString(".") != nullptr)
          sText.Shrink(0, 1);
        if (sText.EndsWith("."))
          sText.Shrink(0, 1);

        plDebugRenderer::Draw2DText(context, sText, plVec2I32((plInt32)p.x, (plInt32)p.y), plColor::White, s_uiTextSize - 1, plDebugTextHAlign::Center, plDebugTextVAlign::Center);
      }
    }
  }
}

bool plFpsWorldModule::TryAcquireFiringSlot(plComponentHandle hAi)
{
  if (hAi.IsInvalidated())
    return false;

  // Prune dead or destroyed AI handles.
  for (plInt32 i = (plInt32)m_ActiveFiringAi.GetCount() - 1; i >= 0; --i)
  {
    const plComponent* pComp = nullptr;
    if (!GetWorld()->TryGetComponent(m_ActiveFiringAi[i], pComp) || !pComp->IsActiveAndSimulating())
      m_ActiveFiringAi.RemoveAtAndSwap((plUInt32)i);
  }

  if (m_ActiveFiringAi.Contains(hAi))
    return true;

  if (m_uiMaxConcurrentFiringAi > 0 && m_ActiveFiringAi.GetCount() >= m_uiMaxConcurrentFiringAi)
    return false;

  m_ActiveFiringAi.PushBack(hAi);
  return true;
}

void plFpsWorldModule::ReleaseFiringSlot(plComponentHandle hAi)
{
  m_ActiveFiringAi.RemoveAndSwap(hAi);
}

plUInt32 plFpsWorldModule::GetActiveFiringSlotCount() const
{
  return m_ActiveFiringAi.GetCount();
}

bool plFpsWorldModule::QueryAiNavigation(const plGameObject* pAi, const plVec3& vGoal, plVec3& out_vSteerDir) const
{
  if (!m_AiNavigationProvider.IsValid() || pAi == nullptr)
    return false;

  return m_AiNavigationProvider(pAi, vGoal, out_vSteerDir);
}

bool plFpsWorldModule::IsWorldAuthority(const plWorld* pWorld)
{
  if (pWorld == nullptr)
    return true;
  const plFpsWorldModule* pModule = pWorld->GetModule<plFpsWorldModule>();
  return pModule == nullptr || pModule->IsAuthority();
}
