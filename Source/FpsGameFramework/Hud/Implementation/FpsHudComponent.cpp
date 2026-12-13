#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <FpsGameFramework/Core/FpsGameWorldModule.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>

#include <Core/Input/InputManager.h>
#include <Core/Utils/Blackboard.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsGameFramework/GameMode/FpsGameModeComponent.h>
#include <FpsGameFramework/GameMode/FpsMission.h>
#include <FpsGameFramework/GameMode/FpsObjectiveComponents.h>
#include <FpsGameFramework/Hud/FpsHudComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Items/FpsInteractorComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <GameEngine/Gameplay/BlackboardComponent.h>
#include <GameEngine/Gameplay/InputComponent.h>
#include <GameUiPlugin/Elements/UiDrawList.h>
#include <RendererCore/Components/CameraComponent.h>
#include <RendererCore/Pipeline/View.h>
#include <RendererCore/RenderWorld/RenderWorld.h>

// the blackboard entries the HUD writes every frame
static plHashedString s_sKeyHealth = plMakeHashedString("Fps.Health");
static plHashedString s_sKeyHealthMax = plMakeHashedString("Fps.HealthMax");
static plHashedString s_sKeyArmor = plMakeHashedString("Fps.Armor");
static plHashedString s_sKeyArmorMax = plMakeHashedString("Fps.ArmorMax");
static plHashedString s_sKeyAmmo = plMakeHashedString("Fps.Ammo");
static plHashedString s_sKeyMagSize = plMakeHashedString("Fps.MagSize");
static plHashedString s_sKeyReserve = plMakeHashedString("Fps.Reserve");
static plHashedString s_sKeyLowAmmo = plMakeHashedString("Fps.LowAmmo");
static plHashedString s_sKeyNeedsReload = plMakeHashedString("Fps.NeedsReload");
static plHashedString s_sKeyFireMode = plMakeHashedString("Fps.FireMode");
static plHashedString s_sKeyWeapon = plMakeHashedString("Fps.Weapon");
static plHashedString s_sKeyActiveWeaponSlot = plMakeHashedString("Fps.ActiveWeaponSlot");
static plHashedString s_sKeyWeaponCount = plMakeHashedString("Fps.WeaponCount");
static plHashedString s_sKeySpread = plMakeHashedString("Fps.Spread");
static plHashedString s_sKeyState = plMakeHashedString("Fps.State");
static plHashedString s_sKeyPrompt = plMakeHashedString("Fps.Prompt");
static plHashedString s_sKeyUseKey = plMakeHashedString("Fps.UseKey");
static plHashedString s_sKeyReloadKey = plMakeHashedString("Fps.ReloadKey");
static plHashedString s_sKeyUseProgress = plMakeHashedString("Fps.UseProgress");
static plHashedString s_sKeyScore = plMakeHashedString("Fps.Score");
static plHashedString s_sKeyObjective = plMakeHashedString("Fps.Objective");
static plHashedString s_sKeyBreath = plMakeHashedString("Fps.Breath");
static plHashedString s_sKeyDamageVignette = plMakeHashedString("Fps.DamageVignette");
static plHashedString s_sKeyUnderwaterAlpha = plMakeHashedString("Fps.UnderwaterAlpha");
static plHashedString s_sKeyShowScoreboard = plMakeHashedString("Fps.ShowScoreboard");
static plHashedString s_sKeyScoreboardText = plMakeHashedString("Fps.ScoreboardText");
static plHashedString s_sKeyScoreboardCount = plMakeHashedString("Fps.ScoreboardCount");
static plHashedString s_sKeyUiScale = plMakeHashedString("Fps.UiScale");
static plHashedString s_sKeyTextScale = plMakeHashedString("Fps.TextScale");
static plHashedString s_sKeyReducedMotion = plMakeHashedString("Fps.ReducedMotion");

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsHudComponent, 4, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("CrosshairColor", m_CrosshairColor)->AddAttributes(new plDefaultValueAttribute(plColorGammaUB(240, 240, 240, 230))),
    PL_MEMBER_PROPERTY("AccentColor", m_AccentColor)->AddAttributes(new plDefaultValueAttribute(plColorGammaUB(11, 222, 179, 255))),
    PL_MEMBER_PROPERTY("UseKey", m_sUseKey)->AddAttributes(new plDefaultValueAttribute(plStringView("E"))),
    PL_MEMBER_PROPERTY("UseAction", m_sUseAction)->AddAttributes(new plDefaultValueAttribute(plStringView("Use")), new plGroupAttribute("Input")),
    PL_MEMBER_PROPERTY("ReloadAction", m_sReloadAction)->AddAttributes(new plDefaultValueAttribute(plStringView("Reload")), new plGroupAttribute("Input")),
    PL_MEMBER_PROPERTY("ScoreboardAction", m_sScoreboardAction)->AddAttributes(new plDefaultValueAttribute(plStringView("Scoreboard")), new plGroupAttribute("Input")),
    PL_MEMBER_PROPERTY("LowAmmoThreshold", m_fLowAmmoThreshold)->AddAttributes(new plDefaultValueAttribute(0.25f), new plClampValueAttribute(0.0f, 1.0f)),
    PL_MEMBER_PROPERTY("HitMarkerTime", m_HitMarkerTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.25))),
    PL_MEMBER_PROPERTY("DamageIndicatorTime", m_DamageIndicatorTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(1.2))),
    PL_MEMBER_PROPERTY("KillFeedTime", m_KillFeedTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(5.0))),
    PL_ACCESSOR_PROPERTY("HitPrefab", GetHitPrefabFile, SetHitPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Effects")),
    PL_ACCESSOR_PROPERTY("KillPrefab", GetKillPrefabFile, SetKillPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Effects")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(SetScoreboardShown, In, "Shown"),
    PL_SCRIPT_FUNCTION_PROPERTY(IsScoreboardShown),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

namespace
{
  const plColorGammaUB s_Shadow(0, 0, 0, 140);
  const plColorGammaUB s_Panel(0, 0, 0, 110);
  const plColorGammaUB s_Track(255, 255, 255, 40);
  const plColorGammaUB s_Health(115, 195, 145, 255);
  const plColorGammaUB s_HealthLow(255, 107, 107, 255);
  const plColorGammaUB s_Armor(110, 168, 254, 255);
  const plColorGammaUB s_Text(235, 235, 238, 255);
  const plColorGammaUB s_Dim(160, 160, 170, 255);
  const plColorGammaUB s_Kill(255, 90, 80, 255);
  const plColorGammaUB s_Head(255, 209, 102, 255);
  const plColorGammaUB s_Underwater(24, 92, 130, 125);
  const plColorGammaUB s_VignetteRed(185, 24, 24, 150);
  const plColorGammaUB s_ZoneNeutral(220, 220, 230, 220);
  const plColorGammaUB s_ZoneTeam0(80, 190, 255, 235);
  const plColorGammaUB s_ZoneTeam1(255, 110, 90, 235);
  const plColorGammaUB s_CarryGold(255, 215, 95, 240);

  void Publish(plUiDrawListWriter& ref_writer, plBlackboard& ref_board, const char* szEntry)
  {
    plHashedString sEntry;
    sEntry.Assign(szEntry);
    plUiPublishDrawList(ref_board, sEntry, ref_writer);
    ref_writer.Clear();
  }

  plUInt32 FontPx(float fBase, float fScale) { return plMath::Max<plUInt32>(8, (plUInt32)plMath::Round(fBase * fScale)); }

  plColorGammaUB WithAlpha(plColorGammaUB c, float fAlpha)
  {
    c.a = (plUInt8)plMath::Clamp(c.a * fAlpha, 0.0f, 255.0f);
    return c;
  }

  plStringView FireModeLabel(plFpsTriggerMode::Enum mode)
  {
    switch (mode)
    {
      case plFpsTriggerMode::Automatic:
        return "AUTO";
      case plFpsTriggerMode::Burst:
        return "BURST";
      case plFpsTriggerMode::SemiAuto:
        return "SEMI";
      default:
        return "";
    }
  }
} // namespace

plFpsHudComponent::plFpsHudComponent() = default;
plFpsHudComponent::~plFpsHudComponent() = default;

void plFpsHudComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_CrosshairColor;
  s << m_AccentColor;
  s << m_sUseKey;
  s << m_HitMarkerTime;
  s << m_DamageIndicatorTime;
  s << m_KillFeedTime;
  s << m_hHitPrefab;
  s << m_hKillPrefab;
  s << m_fLowAmmoThreshold;
  s << m_sUseAction;
  s << m_sReloadAction;
  s << m_sScoreboardAction;
}

void plFpsHudComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  const plUInt32 uiVersion = inout_stream.GetComponentTypeVersion(GetStaticRTTI());

  s >> m_CrosshairColor;
  s >> m_AccentColor;
  s >> m_sUseKey;
  s >> m_HitMarkerTime;
  s >> m_DamageIndicatorTime;
  s >> m_KillFeedTime;

  if (uiVersion >= 2)
  {
    s >> m_hHitPrefab;
    s >> m_hKillPrefab;
  }

  if (uiVersion >= 3)
  {
    s >> m_fLowAmmoThreshold;
  }

  if (uiVersion >= 4)
  {
    s >> m_sUseAction;
    s >> m_sReloadAction;
    s >> m_sScoreboardAction;
  }
}

bool plFpsHudComponent::IsScoreboardKeyHeld(const plInputComponent* pInput) const
{
  if (pInput != nullptr && !m_sScoreboardAction.IsEmpty() && pInput->GetCurrentInputState(m_sScoreboardAction, true) > 0.5f)
    return true;

  plKeyState::Enum st = plKeyState::Up;
  float fVal = 0.0f;
  return plInputManager::TryGetInputSlotState(plInputSlot_KeyTab, st, fVal) && (st == plKeyState::Down || st == plKeyState::Pressed);
}

void plFpsHudComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  plFpsUtils::PreloadEffectPrefab(m_hHitPrefab);
  plFpsUtils::PreloadEffectPrefab(m_hKillPrefab);

  if (!m_bSubscribed)
  {
    GetWorld()->GetOrCreateModule<plFpsWorldModule>()->m_Events.AddEventHandler(plMakeDelegate(&plFpsHudComponent::OnGameEvent, this));
    m_bSubscribed = true;
  }

  m_HitMarker = {};
  m_DamageIndicators.Clear();
  m_Feed.Clear();
  m_WorldMarkers.Clear();
  m_fUnderwaterAlpha = 0.0f;
}

void plFpsHudComponent::OnDeactivated()
{
  if (m_bSubscribed)
  {
    if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
      pModule->m_Events.RemoveEventHandler(plMakeDelegate(&plFpsHudComponent::OnGameEvent, this));

    m_bSubscribed = false;
  }

  SUPER::OnDeactivated();
}

float plFpsHudComponent::ComputeVerticalFovFromHorizontal(float fHorizontalFovDegrees, float fAspectRatio)
{
  const float fClampedFov = plMath::Clamp(fHorizontalFovDegrees, 10.0f, 170.0f);
  const float fAspect = fAspectRatio > 0.0f ? plMath::Clamp(fAspectRatio, 0.5f, 6.0f) : (16.0f / 9.0f);
  const float fHalfH = plAngle::MakeFromDegree(fClampedFov * 0.5f).GetRadian();
  const float fHalfV = plMath::ATan(plMath::Tan(plAngle::MakeFromRadian(fHalfH)) / fAspect).GetRadian();
  return plAngle::MakeFromRadian(2.0f * fHalfV).GetDegree();
}

float plFpsHudComponent::SpreadToPixels(float fSpreadDegrees, float fVerticalFovDegrees, float fScreenHeight)
{
  const float fHalfFov = plMath::Clamp(fVerticalFovDegrees, 10.0f, 170.0f) * 0.5f;
  return plMath::Tan(plAngle::MakeFromDegree(plMath::Clamp(fSpreadDegrees, 0.0f, 80.0f))) / plMath::Tan(plAngle::MakeFromDegree(fHalfFov)) * (fScreenHeight * 0.5f);
}

bool plFpsHudComponent::IsLowAmmo(plUInt32 uiAmmo, plUInt32 uiMagSize, float fThreshold)
{
  if (uiMagSize == 0)
    return false;
  return (float)uiAmmo / (float)uiMagSize <= plMath::Clamp(fThreshold, 0.0f, 1.0f);
}

plString plFpsHudComponent::ResolveActionGlyph(plStringView sInputSet, plStringView sAction, plStringView sFallback)
{
  if (!sInputSet.IsEmpty() && !sAction.IsEmpty())
  {
    const plStringView sDisplay = plInputManager::GetInputSlotDisplayName(sInputSet, sAction, 0);
    if (!sDisplay.IsEmpty())
    {
      plStringBuilder sb(sDisplay);
      sb.ReplaceAll("Keyboard ", "");
      sb.ReplaceAll("Controller0 ", "");
      sb.Trim(" ");
      if (!sb.IsEmpty())
        return sb;
    }

    const plInputActionConfig cfg = plInputManager::GetInputActionConfig(sInputSet, sAction);
    if (!cfg.m_sInputSlotTrigger[0].IsEmpty())
    {
      const plStringView sSlot = plInputManager::GetInputSlotDisplayName(cfg.m_sInputSlotTrigger[0]);
      if (!sSlot.IsEmpty())
      {
        plStringBuilder sb(sSlot);
        sb.ReplaceAll("Keyboard ", "");
        sb.ReplaceAll("Controller0 ", "");
        sb.Trim(" ");
        if (!sb.IsEmpty())
          return sb;
      }

      // Raw slot fallback cleanup (e.g. "keyboard_e" -> "E")
      plStringBuilder raw(cfg.m_sInputSlotTrigger[0]);
      raw.ReplaceAll("keyboard_", "");
      raw.ReplaceAll("controller0_", "");
      raw.ReplaceAll("mouse_", "");
      raw.ToUpper();
      if (!raw.IsEmpty())
        return raw;
    }
  }

  return plString(sFallback);
}

bool plFpsHudComponent::ProjectMarker(const plMat4& mViewProjection, const plVec3& vWorldPos, plVec2& out_vNormalizedScreen, bool& out_bOffscreen)
{
  const plVec4 vClip = mViewProjection * plVec4(vWorldPos.x, vWorldPos.y, vWorldPos.z, 1.0f);
  if (plMath::Abs(vClip.w) < 0.0001f)
    return false;

  const bool bBehind = vClip.w < 0.0f;
  const float fInvW = 1.0f / plMath::Abs(vClip.w);
  float fNdcX = vClip.x * fInvW;
  float fNdcY = vClip.y * fInvW;

  if (bBehind)
  {
    fNdcX = -fNdcX;
    fNdcY = -fNdcY;
  }

  float fU = 0.5f + 0.5f * fNdcX;
  float fV = 0.5f - 0.5f * fNdcY;

  out_bOffscreen = bBehind || fU < 0.04f || fU > 0.96f || fV < 0.04f || fV > 0.96f;
  if (out_bOffscreen)
  {
    plVec2 vDir(fU - 0.5f, fV - 0.5f);
    if (vDir.NormalizeIfNotZero(plVec2(0.0f, 1.0f)).Succeeded())
    {
      const float fScale = plMath::Min(0.46f / plMath::Max(0.001f, plMath::Abs(vDir.x)), 0.46f / plMath::Max(0.001f, plMath::Abs(vDir.y)));
      fU = 0.5f + vDir.x * fScale;
      fV = 0.5f + vDir.y * fScale;
    }
  }

  out_vNormalizedScreen = plVec2(plMath::Clamp(fU, 0.04f, 0.96f), plMath::Clamp(fV, 0.04f, 0.96f));
  return true;
}

void plFpsHudComponent::BuildScoreboard(plDynamicArray<plFpsScoreboardEntry>& out_Entries) const
{
  out_Entries.Clear();
  const plWorld* pWorld = GetWorld();
  const plFpsWorldModule* pModule = pWorld ? pWorld->GetModule<plFpsWorldModule>() : nullptr;
  if (pModule == nullptr)
    return;

  for (const plComponentHandle& h : pModule->GetPlayers())
  {
    const plFpsActorComponent* pPlayer = nullptr;
    if (!pWorld->TryGetComponent(h, pPlayer))
      continue;

    plFpsScoreboardEntry& entry = out_Entries.ExpandAndGetRef();
    entry.m_sName = pPlayer->GetOwner()->GetName();
    if (entry.m_sName.IsEmpty())
      entry.m_sName = "Player";
    entry.m_iKills = pPlayer->m_iKills;
    entry.m_iDeaths = pPlayer->m_iDeaths;
    entry.m_iAssists = pPlayer->m_iAssists;
    entry.m_iScore = pPlayer->m_iScore;
    entry.m_uiTeam = pPlayer->GetOwner()->GetTeamID();
    entry.m_bAlive = pPlayer->GetHealth() == nullptr || !pPlayer->GetHealth()->IsDead();
  }

  out_Entries.Sort([](const plFpsScoreboardEntry& a, const plFpsScoreboardEntry& b)
    {
      if (a.m_uiTeam != b.m_uiTeam)
        return a.m_uiTeam < b.m_uiTeam;
      if (a.m_iScore != b.m_iScore)
        return a.m_iScore > b.m_iScore;
      return a.m_iKills > b.m_iKills;
    });
}

void plFpsHudComponent::OnGameEvent(const plFpsGameEvent& e)
{
  const plGameObjectHandle hMe = GetOwner()->GetHandle();
  plWorld* pWorld = GetWorld();

  switch (e.m_Type)
  {
    case plFpsGameEvent::Type::Damaged:
    {
      if (e.m_hInstigator == hMe && e.m_hObject != hMe)
      {
        m_HitMarker.m_Time = m_Now;
        m_HitMarker.m_bKill = e.m_bKilled;
        m_HitMarker.m_bHead = e.m_Zone == plFpsHitZone::Head;

        const bool bSameFrame = m_LastConfirmTime == m_Now;
        if (!bSameFrame || (e.m_bKilled && !m_bLastConfirmKill))
        {
          plFpsUtils::SpawnEffect(pWorld, e.m_bKilled ? m_hKillPrefab : m_hHitPrefab, plTransform(plVec3(0.0f, 0.0f, 1.6f)), nullptr, GetOwner());
          m_bLastConfirmKill = (bSameFrame && m_bLastConfirmKill) || e.m_bKilled;
          m_LastConfirmTime = m_Now;
        }
      }

      if (e.m_hObject == hMe)
      {
        m_LastDamagedTime = m_Now;

        DamageIndicator& d = m_DamageIndicators.ExpandAndGetRef();
        d.m_Time = m_Now;

        const plGameObject* pInstigator = nullptr;
        if (pWorld->TryGetObject(e.m_hInstigator, pInstigator))
          d.m_vSource = pInstigator->GetGlobalPosition();
        else
          d.m_vSource = e.m_vPosition - e.m_vDirection * 5.0f;

        while (m_DamageIndicators.GetCount() > 6)
          m_DamageIndicators.PopFront();
      }
      break;
    }

    case plFpsGameEvent::Type::Died:
    {
      const plGameObject* pVictim = nullptr;
      const plGameObject* pKiller = nullptr;
      pWorld->TryGetObject(e.m_hObject, pVictim); // ok
      pWorld->TryGetObject(e.m_hInstigator, pKiller);

      plStringBuilder s;
      const plStringView sVictim = pVictim ? pVictim->GetName() : plStringView("?");

      if (pKiller != nullptr && pKiller != pVictim)
        s.SetFormat("{}  >  {}{}", pKiller->GetName(), sVictim, e.m_Zone == plFpsHitZone::Head ? "  (headshot)" : "");
      else
        s.SetFormat("{} died", sVictim);

      if (!e.m_sText.IsEmpty() && pKiller != nullptr && pKiller != pVictim)
        s.AppendFormat("  [{}]", e.m_sText);

      FeedEntry& f = m_Feed.ExpandAndGetRef();
      f.m_Time = m_Now;
      f.m_sText = s;
      f.m_bMine = e.m_hInstigator == hMe || e.m_hObject == hMe;

      while (m_Feed.GetCount() > 5)
        m_Feed.PopFront();
      break;
    }

    default:
      break;
  }
}

void plFpsHudComponent::DrawCenter(plUiDrawListWriter& w, float fSpreadPx, bool bAiming, bool bDim, float fUiScale) const
{
  const plVec2 c(200.0f, 200.0f);
  const plColorGammaUB col = WithAlpha(m_CrosshairColor, bDim ? 0.3f : 1.0f);

  if (bAiming)
  {
    w.Circle(c, 2.5f * fUiScale, col, s_Shadow, 1.0f);
  }
  else
  {
    const float fGap = 5.0f * fUiScale + plMath::Min(fSpreadPx, 150.0f);
    const float fLen = 9.0f * fUiScale;
    const plVec2 dirs[4] = {plVec2(1, 0), plVec2(-1, 0), plVec2(0, 1), plVec2(0, -1)};

    for (const plVec2& d : dirs)
    {
      w.Line(c + d * fGap, c + d * (fGap + fLen), s_Shadow, 4.0f * fUiScale);
      w.Line(c + d * fGap, c + d * (fGap + fLen), col, 2.0f * fUiScale);
    }

    w.Circle(c, 1.2f * fUiScale, col);
  }

  // hit marker
  const float fHitAge = (float)(m_Now - m_HitMarker.m_Time).GetSeconds();
  if (m_HitMarker.m_Time.IsPositive() && fHitAge < m_HitMarkerTime.AsFloatInSeconds())
  {
    const float fFade = 1.0f - fHitAge / m_HitMarkerTime.AsFloatInSeconds();
    const plColorGammaUB hit = WithAlpha(m_HitMarker.m_bKill ? s_Kill : (m_HitMarker.m_bHead ? s_Head : s_Text), fFade);
    const float fSize = (m_HitMarker.m_bKill ? 16.0f : 13.0f) * fUiScale;
    const plVec2 diag[4] = {plVec2(1, 1), plVec2(-1, 1), plVec2(1, -1), plVec2(-1, -1)};

    for (const plVec2& d : diag)
      w.Line(c + d * (6.0f * fUiScale), c + d * fSize, hit, 2.5f * fUiScale);
  }

  // damage direction: arcs around the centre, pointing at the attacker
  for (const DamageIndicator& d : m_DamageIndicators)
  {
    const float fAge = (float)(m_Now - d.m_Time).GetSeconds();
    if (fAge >= m_DamageIndicatorTime.AsFloatInSeconds())
      continue;

    const float fFade = 1.0f - fAge / m_DamageIndicatorTime.AsFloatInSeconds();
    plVec3 vTo = d.m_vSource - m_vViewPosition;
    vTo.z = 0.0f;
    if (vTo.IsZero(0.001f))
      continue;

    const float fWorldYaw = plMath::ATan2(vTo.y, vTo.x).GetRadian();
    const float fScreen = fWorldYaw - m_fViewYawRadians;

    plHybridArray<plVec2, 24> arc;
    const float fRadius = 150.0f;
    for (plInt32 i = -10; i <= 10; ++i)
    {
      const float a = fScreen + i * 0.035f;
      arc.PushBack(c + plVec2(plMath::Sin(plAngle::MakeFromRadian(a)), -plMath::Cos(plAngle::MakeFromRadian(a))) * fRadius);
    }

    w.Polyline(plUiPoints(arc), WithAlpha(s_Kill, 0.85f * fFade), 7.0f * fUiScale);
  }
}

void plFpsHudComponent::DrawStatus(plUiDrawListWriter& w, float fHealth, float fHealthMax, float fArmor, float fArmorMax, float fUiScale, float fTextScale) const
{
  plStringBuilder s;

  w.Rect(plRectFloat(0, 0, 380 * fUiScale, 90 * fUiScale), s_Panel, 6.0f);

  const float fH = fHealthMax > 0.0f ? plMath::Clamp(fHealth / fHealthMax, 0.0f, 1.0f) : 0.0f;
  const float fA = fArmorMax > 0.0f ? plMath::Clamp(fArmor / fArmorMax, 0.0f, 1.0f) : 0.0f;

  w.Text(plRectFloat(16 * fUiScale, 8 * fUiScale, 120 * fUiScale, 40 * fUiScale), "HEALTH", s_Dim, FontPx(13.0f, fTextScale));
  s.SetFormat("{}", (plInt32)plMath::Ceil(fHealth));
  w.Text(plRectFloat(250 * fUiScale, 4 * fUiScale, 114 * fUiScale, 40 * fUiScale), s, fH < 0.35f ? s_HealthLow : s_Text, FontPx(30.0f, fTextScale), plUiTextHAlign::Right);

  w.Rect(plRectFloat(16 * fUiScale, 46 * fUiScale, 348 * fUiScale, 12 * fUiScale), s_Track, 3.0f);
  w.Rect(plRectFloat(16 * fUiScale, 46 * fUiScale, 348 * fUiScale * fH, 12 * fUiScale), fH < 0.35f ? s_HealthLow : s_Health, 3.0f);

  w.Rect(plRectFloat(16 * fUiScale, 66 * fUiScale, 348 * fUiScale, 7 * fUiScale), s_Track, 2.0f);
  if (fA > 0.0f)
    w.Rect(plRectFloat(16 * fUiScale, 66 * fUiScale, 348 * fUiScale * fA, 7 * fUiScale), s_Armor, 2.0f);
}

void plFpsHudComponent::DrawAmmo(plUiDrawListWriter& w, plUInt32 uiAmmo, plUInt32 uiMagSize, plUInt32 uiReserve, plStringView sWeapon, plStringView sFireMode, plStringView sReloadGlyph, float fReload, bool bUsesAmmo, plInt32 iActiveSlot, plInt32 iWeaponCount, float fUiScale, float fTextScale) const
{
  plStringBuilder s;
  const bool bLowAmmo = bUsesAmmo && IsLowAmmo(uiAmmo, uiMagSize, m_fLowAmmoThreshold);

  w.Rect(plRectFloat(0, 0, 300 * fUiScale, 108 * fUiScale), s_Panel, 6.0f);

  if (!sFireMode.IsEmpty())
  {
    w.Rect(plRectFloat(14 * fUiScale, 8 * fUiScale, 54 * fUiScale, 20 * fUiScale), s_Track, 3.0f);
    w.Text(plRectFloat(14 * fUiScale, 8 * fUiScale, 54 * fUiScale, 20 * fUiScale), sFireMode, m_AccentColor, FontPx(11.0f, fTextScale), plUiTextHAlign::Center);
  }

  w.Text(plRectFloat(74 * fUiScale, 6 * fUiScale, 210 * fUiScale, 28 * fUiScale), sWeapon, s_Dim, FontPx(14.0f, fTextScale), plUiTextHAlign::Right);

  if (bUsesAmmo)
  {
    s.SetFormat("{}", uiAmmo);
    w.Text(plRectFloat(16 * fUiScale, 30 * fUiScale, 190 * fUiScale, 52 * fUiScale), s, bLowAmmo ? s_HealthLow : s_Text, FontPx(42.0f, fTextScale), plUiTextHAlign::Right);
    s.SetFormat("/ {}", uiReserve);
    w.Text(plRectFloat(212 * fUiScale, 42 * fUiScale, 76 * fUiScale, 36 * fUiScale), s, s_Dim, FontPx(20.0f, fTextScale));

    if (bLowAmmo && uiReserve > 0 && fReload <= 0.0f)
    {
      s.SetFormat("[{}] RELOAD", sReloadGlyph.IsEmpty() ? plStringView("R") : sReloadGlyph);
      w.Text(plRectFloat(16 * fUiScale, 60 * fUiScale, 130 * fUiScale, 22 * fUiScale), s, s_HealthLow, FontPx(12.0f, fTextScale));
    }
  }

  if (fReload > 0.0f)
  {
    w.Rect(plRectFloat(16 * fUiScale, 86 * fUiScale, 268 * fUiScale, 4 * fUiScale), s_Track, 2.0f);
    w.Rect(plRectFloat(16 * fUiScale, 86 * fUiScale, 268 * fUiScale * fReload, 4 * fUiScale), m_AccentColor, 2.0f);
  }

  // Weapon slot strip along the bottom edge of the ammo card.
  if (iWeaponCount > 1)
  {
    const plInt32 iClampedCount = plMath::Min(iWeaponCount, 8);
    const float fSlotW = (268.0f * fUiScale - (iClampedCount - 1) * 4.0f) / (float)iClampedCount;
    for (plInt32 i = 0; i < iClampedCount; ++i)
    {
      const float x = 16.0f * fUiScale + i * (fSlotW + 4.0f);
      w.Rect(plRectFloat(x, 96 * fUiScale, fSlotW, 5 * fUiScale), i == iActiveSlot ? m_AccentColor : s_Track, 2.0f);
    }
  }
}

void plFpsHudComponent::DrawFeed(plUiDrawListWriter& w, float fUiScale, float fTextScale) const
{
  float y = 0.0f;

  for (plUInt32 i = m_Feed.GetCount(); i > 0; --i)
  {
    const FeedEntry& f = m_Feed[i - 1];
    const float fAge = (float)(m_Now - f.m_Time).GetSeconds();
    if (fAge >= m_KillFeedTime.AsFloatInSeconds())
      continue;

    const float fFade = plMath::Min(1.0f, (m_KillFeedTime.AsFloatInSeconds() - fAge) * 2.0f);
    w.Rect(plRectFloat(0, y, 460 * fUiScale, 28 * fUiScale), WithAlpha(f.m_bMine ? plColorGammaUB(60, 20, 20, 150) : s_Panel, fFade), 4.0f);
    w.Text(plRectFloat(10 * fUiScale, y, 440 * fUiScale, 28 * fUiScale), f.m_sText, WithAlpha(s_Text, fFade), FontPx(15.0f, fTextScale), plUiTextHAlign::Right);
    y += 32.0f * fUiScale;

    if (y > 130.0f * fUiScale)
      break;
  }
}

void plFpsHudComponent::DrawPrompt(plUiDrawListWriter& w, plStringView sUseGlyph, plStringView sPrompt, float fProgress, float fUiScale, float fTextScale) const
{
  if (sPrompt.IsEmpty())
    return;

  plStringBuilder s;
  s.SetFormat("[{}]  {}", sUseGlyph.IsEmpty() ? m_sUseKey.GetView() : sUseGlyph, sPrompt);

  w.Rect(plRectFloat(120 * fUiScale, 4 * fUiScale, 400 * fUiScale, 40 * fUiScale), s_Panel, 6.0f);
  w.Text(plRectFloat(120 * fUiScale, 4 * fUiScale, 400 * fUiScale, 40 * fUiScale), s, s_Text, FontPx(18.0f, fTextScale), plUiTextHAlign::Center);

  if (fProgress > 0.0f)
  {
    w.Rect(plRectFloat(140 * fUiScale, 46 * fUiScale, 360 * fUiScale, 4 * fUiScale), s_Track, 2.0f);
    w.Rect(plRectFloat(140 * fUiScale, 46 * fUiScale, 360 * fUiScale * fProgress, 4 * fUiScale), m_AccentColor, 2.0f);
  }
}

void plFpsHudComponent::DrawObjective(plUiDrawListWriter& w, plStringView sText, float fUiScale, float fTextScale) const
{
  if (sText.IsEmpty())
    return;

  w.Rect(plRectFloat(0, 0, 460 * fUiScale, 36 * fUiScale), s_Panel, 4.0f);
  w.Rect(plRectFloat(0, 0, 4 * fUiScale, 36 * fUiScale), m_AccentColor);
  w.Text(plRectFloat(16 * fUiScale, 0, 436 * fUiScale, 36 * fUiScale), sText, s_Text, FontPx(16.0f, fTextScale));
}

void plFpsHudComponent::DrawOverlay(plUiDrawListWriter& w, float fDamageVignette, float fUnderwaterAlpha) const
{
  // Full-screen 1920x1080 virtual overlay for underwater tint & damage edge vignette.
  if (fUnderwaterAlpha > 0.01f)
  {
    w.Rect(plRectFloat(0, 0, 1920, 1080), WithAlpha(s_Underwater, fUnderwaterAlpha));
  }

  if (fDamageVignette > 0.01f)
  {
    const plColorGammaUB edge = WithAlpha(s_VignetteRed, fDamageVignette);
    const float fBand = 46.0f;
    w.Rect(plRectFloat(0, 0, 1920, fBand), edge);
    w.Rect(plRectFloat(0, 1080 - fBand, 1920, fBand), edge);
    w.Rect(plRectFloat(0, fBand, fBand, 1080 - 2.0f * fBand), edge);
    w.Rect(plRectFloat(1920 - fBand, fBand, fBand, 1080 - 2.0f * fBand), edge);
  }
}

void plFpsHudComponent::DrawMarkers(plUiDrawListWriter& w, float fUiScale, float fTextScale) const
{
  plStringBuilder s;
  for (const plFpsHudMarker& m : m_WorldMarkers)
  {
    const float px = m.m_vScreenNormalized.x * 1920.0f;
    const float py = m.m_vScreenNormalized.y * 1080.0f;
    const float r = (m.m_bOffscreen ? 10.0f : 14.0f) * fUiScale;
    w.Circle(plVec2(px, py), r, WithAlpha(m.m_Color, m.m_bOffscreen ? 0.65f : 0.92f), s_Shadow, 2.0f);
    s.SetFormat("{} ({}m)", m.m_sLabel, (plInt32)plMath::Round(m.m_fDistance));
    w.Text(plRectFloat(px - 70.0f * fUiScale, py + r + 2.0f, 140.0f * fUiScale, 20.0f * fUiScale), s, s_Text, FontPx(12.0f, fTextScale), plUiTextHAlign::Center);
  }
}

void plFpsHudComponent::DrawScoreboard(plUiDrawListWriter& w, const plDynamicArray<plFpsScoreboardEntry>& entries, float fUiScale, float fTextScale) const
{
  const float fW = 680.0f * fUiScale;
  const float fRowH = 30.0f * fUiScale;
  const float fH = (44.0f + entries.GetCount() * 32.0f) * fUiScale;

  w.Rect(plRectFloat(0, 0, fW, fH), plColorGammaUB(10, 12, 16, 210), 8.0f);
  w.Text(plRectFloat(16 * fUiScale, 8 * fUiScale, 220 * fUiScale, 28 * fUiScale), "PLAYER", s_Dim, FontPx(13.0f, fTextScale));
  w.Text(plRectFloat(260 * fUiScale, 8 * fUiScale, 70 * fUiScale, 28 * fUiScale), "TEAM", s_Dim, FontPx(13.0f, fTextScale), plUiTextHAlign::Right);
  w.Text(plRectFloat(340 * fUiScale, 8 * fUiScale, 70 * fUiScale, 28 * fUiScale), "K", s_Dim, FontPx(13.0f, fTextScale), plUiTextHAlign::Right);
  w.Text(plRectFloat(420 * fUiScale, 8 * fUiScale, 70 * fUiScale, 28 * fUiScale), "D", s_Dim, FontPx(13.0f, fTextScale), plUiTextHAlign::Right);
  w.Text(plRectFloat(500 * fUiScale, 8 * fUiScale, 70 * fUiScale, 28 * fUiScale), "A", s_Dim, FontPx(13.0f, fTextScale), plUiTextHAlign::Right);
  w.Text(plRectFloat(580 * fUiScale, 8 * fUiScale, 84 * fUiScale, 28 * fUiScale), "SCORE", s_Dim, FontPx(13.0f, fTextScale), plUiTextHAlign::Right);

  plStringBuilder s;
  for (plUInt32 i = 0; i < entries.GetCount(); ++i)
  {
    const plFpsScoreboardEntry& e = entries[i];
    const float y = (40.0f + i * 32.0f) * fUiScale;
    const plColorGammaUB rowCol = e.m_bAlive ? s_Text : s_Dim;

    w.Rect(plRectFloat(8 * fUiScale, y, fW - 16.0f * fUiScale, fRowH), s_Panel, 4.0f);
    w.Text(plRectFloat(16 * fUiScale, y, 220 * fUiScale, fRowH), e.m_sName, rowCol, FontPx(15.0f, fTextScale));
    s.SetFormat("{}", e.m_uiTeam);
    w.Text(plRectFloat(260 * fUiScale, y, 70 * fUiScale, fRowH), s, rowCol, FontPx(15.0f, fTextScale), plUiTextHAlign::Right);
    s.SetFormat("{}", e.m_iKills);
    w.Text(plRectFloat(340 * fUiScale, y, 70 * fUiScale, fRowH), s, rowCol, FontPx(15.0f, fTextScale), plUiTextHAlign::Right);
    s.SetFormat("{}", e.m_iDeaths);
    w.Text(plRectFloat(420 * fUiScale, y, 70 * fUiScale, fRowH), s, rowCol, FontPx(15.0f, fTextScale), plUiTextHAlign::Right);
    s.SetFormat("{}", e.m_iAssists);
    w.Text(plRectFloat(500 * fUiScale, y, 70 * fUiScale, fRowH), s, rowCol, FontPx(15.0f, fTextScale), plUiTextHAlign::Right);
    s.SetFormat("{}", e.m_iScore);
    w.Text(plRectFloat(580 * fUiScale, y, 84 * fUiScale, fRowH), s, m_AccentColor, FontPx(15.0f, fTextScale), plUiTextHAlign::Right);
  }
}

namespace
{
  /// The mission's current objective, in the Objective list (top left): the objective done last fades out above it.
  void DrawMissionTracker(plUiDrawListWriter& w, const plFpsMissionComponent& mission, const plFpsObjectiveContext& ctx, plColorGammaUB accent, float fUiScale, float fTextScale)
  {
    float y = 0.0f;
    const float fW = 460.0f * fUiScale;

    if (const plFpsObjective* pPrevious = mission.GetPreviousObjective())
    {
      const float fAge = (float)(ctx.m_Now - mission.GetPreviousDoneTime()).GetSeconds();
      if (fAge >= 0.0f && fAge < 3.0f)
      {
        const float fFade = plMath::Min(1.0f, (3.0f - fAge) * 1.5f);
        w.Rect(plRectFloat(0, y, fW, 28 * fUiScale), WithAlpha(s_Panel, fFade * 0.8f), 4.0f);
        w.Text(plRectFloat(14 * fUiScale, y, fW - 20 * fUiScale, 28 * fUiScale), pPrevious->m_sTitle, WithAlpha(s_Dim, fFade), FontPx(15.0f, fTextScale));
        w.Rect(plRectFloat(14 * fUiScale, y + 14 * fUiScale, plMath::Min(fW - 28 * fUiScale, (12.0f + pPrevious->m_sTitle.GetCharacterCount() * 7.5f) * fUiScale), 1.5f * fUiScale), WithAlpha(s_Dim, fFade));
        y += 34.0f * fUiScale;
      }
    }

    const plFpsObjective* pObjective = mission.GetCurrentObjective();
    if (pObjective == nullptr)
      return;

    plDynamicArray<plString> lines;
    plDynamicArray<bool> done;
    pObjective->GetChecklist(ctx, lines, done);

    const plString sProgress = pObjective->GetProgressText(ctx);
    const float fProgress = pObjective->GetProgress(ctx);

    float fH = 58.0f * fUiScale;
    if (!sProgress.IsEmpty())
      fH += 22.0f * fUiScale;
    fH += lines.GetCount() * 22.0f * fUiScale;
    if (fProgress >= 0.0f)
      fH += 10.0f * fUiScale;

    w.Rect(plRectFloat(0, y, fW, fH), s_Panel, 4.0f);
    w.Rect(plRectFloat(0, y, 4 * fUiScale, fH), accent);

    plStringBuilder s;
    s.SetFormat("OBJECTIVE {} / {}", mission.GetCurrentIndex() + 1, mission.GetObjectiveCount());
    w.Text(plRectFloat(16 * fUiScale, y + 6 * fUiScale, fW - 24 * fUiScale, 18 * fUiScale), s, accent, FontPx(12.0f, fTextScale));
    w.Text(plRectFloat(16 * fUiScale, y + 24 * fUiScale, fW - 24 * fUiScale, 30 * fUiScale), pObjective->m_sTitle, s_Text, FontPx(22.0f, fTextScale));

    float yy = y + 56.0f * fUiScale;
    if (!sProgress.IsEmpty())
    {
      w.Text(plRectFloat(16 * fUiScale, yy, fW - 24 * fUiScale, 20 * fUiScale), sProgress, s_Dim, FontPx(14.0f, fTextScale));
      yy += 22.0f * fUiScale;
    }

    for (plUInt32 i = 0; i < lines.GetCount(); ++i)
    {
      const float fBox = 11.0f * fUiScale;
      w.Rect(plRectFloat(18 * fUiScale, yy + 5 * fUiScale, fBox, fBox), done[i] ? accent : s_Track, 2.0f);
      w.Text(plRectFloat(38 * fUiScale, yy, fW - 46 * fUiScale, 20 * fUiScale), lines[i], done[i] ? s_Dim : s_Text, FontPx(14.0f, fTextScale));
      yy += 22.0f * fUiScale;
    }

    if (fProgress >= 0.0f)
    {
      w.Rect(plRectFloat(16 * fUiScale, yy + 2 * fUiScale, fW - 32 * fUiScale, 4 * fUiScale), s_Track, 2.0f);
      w.Rect(plRectFloat(16 * fUiScale, yy + 2 * fUiScale, (fW - 32 * fUiScale) * plMath::Clamp(fProgress, 0.0f, 1.0f), 4 * fUiScale), accent, 2.0f);
    }
  }

  /// Radio subtitles (bottom centre) and the checkpoint toast (top right), in the 1920x1080 overlay.
  void DrawMissionOverlay(plUiDrawListWriter& w, const plFpsMissionComponent& mission, plColorGammaUB accent, float fTextScale)
  {
    plString sSpeaker, sLine;
    if (mission.GetSubtitle(sSpeaker, sLine))
    {
      plStringBuilder s;
      if (sSpeaker.IsEmpty())
        s = sLine;
      else
        s.SetFormat("{}:  {}", sSpeaker, sLine);

      w.Rect(plRectFloat(360, 930, 1200, 46), plColorGammaUB(0, 0, 0, 150), 4.0f);
      w.Text(plRectFloat(380, 930, 1160, 46), s, s_Text, FontPx(19.0f, fTextScale), plUiTextHAlign::Center);
    }

    if (mission.IsCheckpointToastShown())
    {
      w.Rect(plRectFloat(1920 - 280, 40, 240, 44), accent, 4.0f);
      w.Text(plRectFloat(1920 - 280, 40, 240, 44), "CHECKPOINT", plColorGammaUB(6, 18, 16, 255), FontPx(20.0f, fTextScale), plUiTextHAlign::Center);
    }
  }
} // namespace

void plFpsHudComponent::Update()
{
  plWorld* pWorld = GetWorld();
  m_Now = pWorld->GetClock().GetAccumulatedTime();
  const float fDelta = (float)pWorld->GetClock().GetTimeDiff().GetSeconds();

  plSharedPtr<plBlackboard> pBoard = plBlackboardComponent::FindBlackboard(GetOwner());
  if (pBoard == nullptr)
    return;

  const plFpsActorComponent* pPlayer = plFpsActorComponent::FindActor(GetOwner());
  if (pPlayer == nullptr)
    return;

  const plFpsInteractorComponent* pInteractor = nullptr;
  pPlayer->GetOwner()->TryGetComponentOfBaseType(pInteractor);
  const plString sPrompt = pInteractor != nullptr ? pInteractor->GetPrompt() : plString();
  const float fUseProgress = pInteractor != nullptr ? pInteractor->GetUseProgress() : 0.0f;

  const plFpsHealthComponent* pHealth = pPlayer->GetHealth();
  const plFpsWeaponComponent* pWeapon = pPlayer->GetWeapon();
  const plFpsCharacterComponent* pCharacter = pPlayer->GetCharacter();
  const plFpsInventoryComponent* pInventory = pPlayer->GetInventory();

  // Accessibility settings (D-12).
  const bool bReducedMotion = plFpsWorldModule::IsReducedMotionEnabled();
  const float fUiScale = plFpsWorldModule::GetAccessibilityUiScale();
  const float fTextScale = plFpsWorldModule::GetAccessibilityTextScale();

  // Query active render viewport aspect ratio (D-11) instead of assuming 16:9.
  float fAspectRatio = 16.0f / 9.0f;
  const plView* pMainView = nullptr;
  for (const plViewHandle& hView : plRenderWorld::GetMainViews())
  {
    plView* pView = nullptr;
    if (plRenderWorld::TryGetView(hView, pView) && pView->GetWorld() == pWorld && pView->GetCamera() != nullptr)
    {
      const plRectFloat& vp = pView->GetViewport();
      if (vp.width > 1.0f && vp.height > 1.0f)
      {
        fAspectRatio = vp.width / vp.height;
        pMainView = pView;
        break;
      }
    }
  }

  // View direction and true vertical FOV from the camera + real viewport aspect ratio.
  float fVerticalFov = 60.0f;
  {
    const plGameObject* pCamera = pPlayer->GetViewObjectOrSelf();

    m_vViewPosition = pCamera->GetGlobalPosition();
    const plVec3 vFwd = pCamera->GetGlobalDirForwards();
    m_fViewYawRadians = plMath::ATan2(vFwd.y, vFwd.x).GetRadian();

    const plCameraComponent* pCameraComp = nullptr;
    if (pCamera->TryGetComponentOfBaseType(pCameraComp) && pCameraComp->GetFieldOfView() > 1.0f)
    {
      fVerticalFov = ComputeVerticalFovFromHorizontal(pCameraComp->GetFieldOfView(), fAspectRatio);
    }
  }

  // Live input glyphs from active input set.
  plStringView sInputSet;
  const plInputComponent* pInputComp = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pInputComp) || pPlayer->GetOwner()->TryGetComponentOfBaseType(pInputComp))
    sInputSet = pInputComp->m_sInputSet;
  const plString sUseGlyph = ResolveActionGlyph(sInputSet, m_sUseAction, m_sUseKey);
  const plString sReloadGlyph = ResolveActionGlyph(sInputSet, m_sReloadAction, "R");

  const float fHealth = pHealth ? pHealth->GetHealth() : 0.0f;
  const float fHealthMax = pHealth ? pHealth->m_fMaxHealth : 100.0f;
  const float fArmor = pHealth ? pHealth->GetArmor() : 0.0f;
  const float fArmorMax = pHealth ? pHealth->m_fMaxArmor : 100.0f;

  const plFpsWeaponData* pData = pWeapon ? pWeapon->AcquireData() : nullptr;
  const bool bUsesAmmo = pWeapon && pWeapon->UsesAmmo();
  const plUInt32 uiAmmo = pWeapon ? pWeapon->GetAmmoInMagazine() : 0;
  const plUInt32 uiMagSize = pData ? pData->m_uiMagazineSize : 0;
  const plUInt32 uiReserve = pWeapon ? pWeapon->GetReserveAmmo() : 0;
  const bool bLowAmmo = bUsesAmmo && IsLowAmmo(uiAmmo, uiMagSize, m_fLowAmmoThreshold);
  const bool bNeedsReload = bLowAmmo && uiReserve > 0 && pWeapon && pWeapon->GetState() != plFpsWeaponState::Reloading;
  const plStringView sFireMode = pWeapon ? FireModeLabel(pWeapon->GetActiveTriggerMode()) : plStringView();
  const float fSpread = pWeapon ? pWeapon->GetCurrentSpread() : 0.0f;
  const plFpsWeaponState::Enum weaponState = pWeapon ? pWeapon->GetState() : plFpsWeaponState::Holstered;
  const plStringView sWeapon = pData ? pData->m_sDisplayName.GetView() : plStringView();
  const plInt32 iActiveSlot = pInventory ? pInventory->GetCurrentWeaponIndex() : -1;
  const plInt32 iWeaponCount = pInventory ? (plInt32)pInventory->GetWeaponCount() : 0;

  // Damage edge vignette + low-health pulse (respects ReducedMotion).
  const float fHitFlashAge = (float)(m_Now - m_LastDamagedTime).GetSeconds();
  float fDamageVignette = (fHitFlashAge >= 0.0f && fHitFlashAge < 0.75f) ? (1.0f - fHitFlashAge / 0.75f) * 0.8f : 0.0f;
  const float fHealthFrac = fHealthMax > 0.0f ? plMath::Clamp(fHealth / fHealthMax, 0.0f, 1.0f) : 1.0f;
  if (fHealthFrac < 0.35f && fHealth > 0.0f)
  {
    const float fLowBase = (0.35f - fHealthFrac) / 0.35f;
    const float fPulse = bReducedMotion ? 0.65f : (0.55f + 0.45f * plMath::Sin(plAngle::MakeFromRadian((float)m_Now.GetSeconds() * 5.0f)));
    fDamageVignette = plMath::Max(fDamageVignette, fLowBase * fPulse * 0.65f);
  }

  // Smooth underwater tint alpha.
  const float fBreath = pCharacter ? pCharacter->GetBreath() : 1.0f;
  const bool bUnderwater = pCharacter != nullptr && pCharacter->GetMovementState() == plFpsMovementState::Swim && fBreath < 0.999f;
  const float fTargetUnderwater = bUnderwater ? 1.0f : 0.0f;
  const float fRate = plMath::Clamp(fDelta * 5.0f, 0.0f, 1.0f);
  m_fUnderwaterAlpha = plMath::Lerp(m_fUnderwaterAlpha, fTargetUnderwater, fRate);

  const plFpsGameWorldModule* pFpsModule = pWorld->GetModule<plFpsGameWorldModule>();
  plString sObjective;
  if (const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(pWorld))
    sObjective = pMode->GetDisplayedObjectiveText();

  // a story mission shows its own objective instead of the mode's line
  const plFpsMissionComponent* pMission = plFpsMissionComponent::FindMission(pWorld);
  plFpsObjectiveContext missionCtx;
  const plFpsObjective* pMissionObjective = nullptr;
  if (pMission != nullptr && !pMission->IsComplete())
  {
    missionCtx = pMission->MakeContext();
    pMissionObjective = pMission->GetCurrentObjective();
    if (pMissionObjective != nullptr)
      sObjective = pMissionObjective->m_sTitle;
  }

  // Collect 3D-to-2D projected markers for active capture zones & carry objectives.
  m_WorldMarkers.Clear();
  if (pMainView != nullptr && pFpsModule != nullptr)
  {
    const plCamera* pCam = pMainView->GetCamera();
    const plMat4 mView = pCam->GetViewMatrix();
    plMat4 mProj;
    pCam->GetProjectionMatrix(fAspectRatio, mProj);
    const plMat4 mVP = mProj * mView;

    for (const plComponentHandle& hZone : pFpsModule->GetCaptureZones())
    {
      const plFpsCaptureZoneComponent* pZone = nullptr;
      if (!pWorld->TryGetComponent(hZone, pZone) || !pZone->IsActiveZone())
        continue;

      const plVec3 vPos = pZone->GetOwner()->GetGlobalPosition() + plVec3(0.0f, 0.0f, 2.0f);
      plVec2 vScreen;
      bool bOff = false;
      if (ProjectMarker(mVP, vPos, vScreen, bOff))
      {
        plFpsHudMarker& m = m_WorldMarkers.ExpandAndGetRef();
        m.m_sLabel = pZone->m_sZoneName;
        m.m_vScreenNormalized = vScreen;
        m.m_fDistance = (vPos - m_vViewPosition).GetLength();
        m.m_bOffscreen = bOff;
        m.m_Color = pZone->GetOwnerTeam() == plFpsCaptureZoneComponent::NeutralTeam ? s_ZoneNeutral : (pZone->GetOwnerTeam() == 0 ? s_ZoneTeam0 : s_ZoneTeam1);
      }
    }

    for (const plComponentHandle& hObj : pFpsModule->GetCarryObjectives())
    {
      const plFpsCarryObjectiveComponent* pObj = nullptr;
      if (!pWorld->TryGetComponent(hObj, pObj))
        continue;

      const plVec3 vPos = pObj->GetOwner()->GetGlobalPosition() + plVec3(0.0f, 0.0f, 0.6f);
      plVec2 vScreen;
      bool bOff = false;
      if (ProjectMarker(mVP, vPos, vScreen, bOff))
      {
        plFpsHudMarker& m = m_WorldMarkers.ExpandAndGetRef();
        m.m_sLabel = pObj->m_sObjectiveName;
        m.m_vScreenNormalized = vScreen;
        m.m_fDistance = (vPos - m_vViewPosition).GetLength();
        m.m_bOffscreen = bOff;
        m.m_Color = s_CarryGold;
      }
    }

    plVec3 vObjectivePos;
    if (pMissionObjective != nullptr && pMissionObjective->GetMarkerPosition(missionCtx, vObjectivePos))
    {
      plVec2 vScreen;
      bool bOff = false;
      if (ProjectMarker(mVP, vObjectivePos + plVec3(0.0f, 0.0f, 0.5f), vScreen, bOff))
      {
        plFpsHudMarker& m = m_WorldMarkers.ExpandAndGetRef();
        m.m_sLabel = pMissionObjective->m_sTitle;
        m.m_vScreenNormalized = vScreen;
        m.m_fDistance = (vObjectivePos - m_vViewPosition).GetLength();
        m.m_bOffscreen = bOff;
        m.m_Color = m_AccentColor;
      }
    }
  }

  // Scoreboard entries + Tab-hold visibility.
  plDynamicArray<plFpsScoreboardEntry> scoreboard;
  BuildScoreboard(scoreboard);
  const bool bShowScoreboard = m_bScoreboardShown || (pPlayer->IsInputEnabled() && IsScoreboardKeyHeld(pInputComp));
  plStringBuilder sScoreboardText;
  for (const plFpsScoreboardEntry& e : scoreboard)
  {
    if (!sScoreboardText.IsEmpty())
      sScoreboardText.Append("\n");
    sScoreboardText.AppendFormat("{}  |  T{}  |  {}/{}/{}  |  {}", e.m_sName, e.m_uiTeam, e.m_iKills, e.m_iDeaths, e.m_iAssists, e.m_iScore);
  }

  // Publish values to blackboard.
  pBoard->SetEntryValue(s_sKeyHealth, fHealth);
  pBoard->SetEntryValue(s_sKeyHealthMax, fHealthMax);
  pBoard->SetEntryValue(s_sKeyArmor, fArmor);
  pBoard->SetEntryValue(s_sKeyArmorMax, fArmorMax);
  pBoard->SetEntryValue(s_sKeyAmmo, (plInt32)uiAmmo);
  pBoard->SetEntryValue(s_sKeyMagSize, (plInt32)uiMagSize);
  pBoard->SetEntryValue(s_sKeyReserve, (plInt32)uiReserve);
  pBoard->SetEntryValue(s_sKeyLowAmmo, bLowAmmo);
  pBoard->SetEntryValue(s_sKeyNeedsReload, bNeedsReload);
  pBoard->SetEntryValue(s_sKeyFireMode, plString(sFireMode));
  pBoard->SetEntryValue(s_sKeyWeapon, plString(sWeapon));
  pBoard->SetEntryValue(s_sKeyActiveWeaponSlot, iActiveSlot);
  pBoard->SetEntryValue(s_sKeyWeaponCount, iWeaponCount);
  pBoard->SetEntryValue(s_sKeySpread, fSpread);
  pBoard->SetEntryValue(s_sKeyState, plString(pCharacter ? plFpsMovementState::GetName(pCharacter->GetMovementState()) : ""));
  pBoard->SetEntryValue(s_sKeyPrompt, sPrompt);
  pBoard->SetEntryValue(s_sKeyUseKey, sUseGlyph);
  pBoard->SetEntryValue(s_sKeyReloadKey, sReloadGlyph);
  pBoard->SetEntryValue(s_sKeyUseProgress, fUseProgress);
  pBoard->SetEntryValue(s_sKeyScore, pPlayer->m_iScore);
  pBoard->SetEntryValue(s_sKeyObjective, sObjective);
  pBoard->SetEntryValue(s_sKeyBreath, fBreath);
  pBoard->SetEntryValue(s_sKeyDamageVignette, fDamageVignette);
  pBoard->SetEntryValue(s_sKeyUnderwaterAlpha, m_fUnderwaterAlpha);
  pBoard->SetEntryValue(s_sKeyShowScoreboard, bShowScoreboard);
  pBoard->SetEntryValue(s_sKeyScoreboardText, plString(sScoreboardText));
  pBoard->SetEntryValue(s_sKeyScoreboardCount, (plInt32)scoreboard.GetCount());
  pBoard->SetEntryValue(s_sKeyUiScale, fUiScale);
  pBoard->SetEntryValue(s_sKeyTextScale, fTextScale);
  pBoard->SetEntryValue(s_sKeyReducedMotion, bReducedMotion);

  const plFpsWorldModule* pCoreModule = pWorld->GetModule<plFpsWorldModule>();
  const bool bShown = pCoreModule == nullptr || !pCoreModule->IsInputBlocked();
  plUiDrawListWriter w;

  if (bShown && (pHealth == nullptr || !pHealth->IsDead()))
  {
    const bool bAiming = pWeapon && pWeapon->GetAimAmount() > 0.6f;
    const bool bDim = weaponState != plFpsWeaponState::Ready;
    DrawCenter(w, SpreadToPixels(fSpread, fVerticalFov), bAiming, bDim, fUiScale);
  }
  Publish(w, *pBoard, "FpsHud.Center");

  if (bShown)
    DrawStatus(w, fHealth, fHealthMax, fArmor, fArmorMax, fUiScale, fTextScale);
  Publish(w, *pBoard, "FpsHud.Status");

  if (bShown && pData != nullptr)
    DrawAmmo(w, uiAmmo, uiMagSize, uiReserve, sWeapon, sFireMode, sReloadGlyph, pWeapon->GetReloadProgress(), bUsesAmmo, iActiveSlot, iWeaponCount, fUiScale, fTextScale);
  Publish(w, *pBoard, "FpsHud.Ammo");

  if (bShown)
    DrawFeed(w, fUiScale, fTextScale);
  Publish(w, *pBoard, "FpsHud.Feed");

  if (bShown)
    DrawPrompt(w, sUseGlyph, sPrompt, fUseProgress, fUiScale, fTextScale);

  if (bShown && fBreath < 0.999f)
  {
    const float y = (sPrompt.IsEmpty() ? 4.0f : 56.0f) * fUiScale;
    w.Rect(plRectFloat(220 * fUiScale, y, 200 * fUiScale, 26 * fUiScale), s_Panel, 4.0f);
    w.Text(plRectFloat(228 * fUiScale, y, 40 * fUiScale, 26 * fUiScale), "AIR", s_Dim, FontPx(12.0f, fTextScale));
    w.Rect(plRectFloat(266 * fUiScale, y + 10 * fUiScale, 146 * fUiScale, 6 * fUiScale), s_Track, 2.0f);
    w.Rect(plRectFloat(266 * fUiScale, y + 10 * fUiScale, 146 * fUiScale * fBreath, 6 * fUiScale), fBreath < 0.3f ? s_HealthLow : m_AccentColor, 2.0f);
  }
  Publish(w, *pBoard, "FpsHud.Prompt");

  if (bShown)
  {
    if (pMission != nullptr && !pMission->IsComplete())
      DrawMissionTracker(w, *pMission, missionCtx, m_AccentColor, fUiScale, fTextScale);
    else
      DrawObjective(w, sObjective, fUiScale, fTextScale);
  }
  Publish(w, *pBoard, "FpsHud.Objective");

  if (bShown)
  {
    DrawOverlay(w, fDamageVignette, m_fUnderwaterAlpha);
    if (pMission != nullptr)
      DrawMissionOverlay(w, *pMission, m_AccentColor, fTextScale);
  }
  Publish(w, *pBoard, "FpsHud.Overlay");

  if (bShown)
    DrawMarkers(w, fUiScale, fTextScale);
  Publish(w, *pBoard, "FpsHud.Markers");

  if (bShown && bShowScoreboard)
    DrawScoreboard(w, scoreboard, fUiScale, fTextScale);
  Publish(w, *pBoard, "FpsHud.Scoreboard");
}
