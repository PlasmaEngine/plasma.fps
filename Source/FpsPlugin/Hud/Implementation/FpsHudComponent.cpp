#include <FpsPlugin/FpsPCH.h>

#include <Core/Utils/Blackboard.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/GameMode/FpsGameModeComponent.h>
#include <FpsPlugin/Hud/FpsHudComponent.h>
#include <FpsPlugin/Player/FpsPlayerComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <GameEngine/Gameplay/BlackboardComponent.h>
#include <GameUiPlugin/Elements/UiDrawList.h>
#include <RendererCore/Components/CameraComponent.h>

// the blackboard entries the HUD writes every frame
static plHashedString s_sKeyHealth = plMakeHashedString("Fps.Health");
static plHashedString s_sKeyHealthMax = plMakeHashedString("Fps.HealthMax");
static plHashedString s_sKeyArmor = plMakeHashedString("Fps.Armor");
static plHashedString s_sKeyArmorMax = plMakeHashedString("Fps.ArmorMax");
static plHashedString s_sKeyAmmo = plMakeHashedString("Fps.Ammo");
static plHashedString s_sKeyReserve = plMakeHashedString("Fps.Reserve");
static plHashedString s_sKeyWeapon = plMakeHashedString("Fps.Weapon");
static plHashedString s_sKeySpread = plMakeHashedString("Fps.Spread");
static plHashedString s_sKeyState = plMakeHashedString("Fps.State");
static plHashedString s_sKeyPrompt = plMakeHashedString("Fps.Prompt");
static plHashedString s_sKeyUseProgress = plMakeHashedString("Fps.UseProgress");
static plHashedString s_sKeyScore = plMakeHashedString("Fps.Score");
static plHashedString s_sKeyObjective = plMakeHashedString("Fps.Objective");
static plHashedString s_sKeyBreath = plMakeHashedString("Fps.Breath");

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsHudComponent, 2, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("CrosshairColor", m_CrosshairColor)->AddAttributes(new plDefaultValueAttribute(plColorGammaUB(240, 240, 240, 230))),
    PL_MEMBER_PROPERTY("AccentColor", m_AccentColor)->AddAttributes(new plDefaultValueAttribute(plColorGammaUB(11, 222, 179, 255))),
    PL_MEMBER_PROPERTY("UseKey", m_sUseKey)->AddAttributes(new plDefaultValueAttribute(plStringView("E"))),
    PL_MEMBER_PROPERTY("HitMarkerTime", m_HitMarkerTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.25))),
    PL_MEMBER_PROPERTY("DamageIndicatorTime", m_DamageIndicatorTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(1.2))),
    PL_MEMBER_PROPERTY("KillFeedTime", m_KillFeedTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(5.0))),
    PL_ACCESSOR_PROPERTY("HitPrefab", GetHitPrefabFile, SetHitPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Effects")),
    PL_ACCESSOR_PROPERTY("KillPrefab", GetKillPrefabFile, SetKillPrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package), new plGroupAttribute("Effects")),
  }
  PL_END_PROPERTIES;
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

  void Publish(plUiDrawListWriter& ref_writer, plBlackboard& ref_board, const char* szEntry)
  {
    plHashedString sEntry;
    sEntry.Assign(szEntry);
    ref_writer.Publish(ref_board, sEntry);
    ref_writer.Clear();
  }

  plColorGammaUB WithAlpha(plColorGammaUB c, float fAlpha)
  {
    c.a = (plUInt8)plMath::Clamp(c.a * fAlpha, 0.0f, 255.0f);
    return c;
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
}

void plFpsHudComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_CrosshairColor;
  s >> m_AccentColor;
  s >> m_sUseKey;
  s >> m_HitMarkerTime;
  s >> m_DamageIndicatorTime;
  s >> m_KillFeedTime;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
  {
    s >> m_hHitPrefab;
    s >> m_hKillPrefab;
  }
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

float plFpsHudComponent::SpreadToPixels(float fSpreadDegrees, float fVerticalFovDegrees, float fScreenHeight)
{
  const float fHalfFov = plMath::Clamp(fVerticalFovDegrees, 10.0f, 170.0f) * 0.5f;
  return plMath::Tan(plAngle::MakeFromDegree(plMath::Clamp(fSpreadDegrees, 0.0f, 80.0f))) / plMath::Tan(plAngle::MakeFromDegree(fHalfFov)) * (fScreenHeight * 0.5f);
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

        // the hit confirmation: attached to the player, so it sounds the same wherever the target is. Once per frame,
        // so a shotgun's pellets confirm once; a kill in the same frame still plays its own sound.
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
      pWorld->TryGetObject(e.m_hObject, pVictim);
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

void plFpsHudComponent::DrawCenter(plUiDrawListWriter& w, float fSpreadPx, bool bAiming, bool bDim) const
{
  const plVec2 c(200.0f, 200.0f);
  const plColorGammaUB col = WithAlpha(m_CrosshairColor, bDim ? 0.3f : 1.0f);

  if (bAiming)
  {
    w.Circle(c, 2.5f, col, s_Shadow, 1.0f);
  }
  else
  {
    const float fGap = 5.0f + plMath::Min(fSpreadPx, 150.0f);
    const float fLen = 9.0f;
    const plVec2 dirs[4] = {plVec2(1, 0), plVec2(-1, 0), plVec2(0, 1), plVec2(0, -1)};

    for (const plVec2& d : dirs)
    {
      w.Line(c + d * fGap, c + d * (fGap + fLen), s_Shadow, 4.0f);
      w.Line(c + d * fGap, c + d * (fGap + fLen), col, 2.0f);
    }

    w.Circle(c, 1.2f, col);
  }

  // hit marker
  const float fHitAge = (float)(m_Now - m_HitMarker.m_Time).GetSeconds();
  if (m_HitMarker.m_Time.IsPositive() && fHitAge < m_HitMarkerTime.AsFloatInSeconds())
  {
    const float fFade = 1.0f - fHitAge / m_HitMarkerTime.AsFloatInSeconds();
    const plColorGammaUB hit = WithAlpha(m_HitMarker.m_bKill ? s_Kill : (m_HitMarker.m_bHead ? s_Head : s_Text), fFade);
    const float fSize = m_HitMarker.m_bKill ? 16.0f : 13.0f;
    const plVec2 diag[4] = {plVec2(1, 1), plVec2(-1, 1), plVec2(1, -1), plVec2(-1, -1)};

    for (const plVec2& d : diag)
      w.Line(c + d * 6.0f, c + d * fSize, hit, 2.5f);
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

    // screen angle: 0 straight up (in front), positive clockwise (to the right)
    const float fWorldYaw = plMath::ATan2(vTo.y, vTo.x).GetRadian();
    const float fScreen = fWorldYaw - m_fViewYawRadians;

    plHybridArray<plVec2, 24> arc;
    const float fRadius = 150.0f;
    for (plInt32 i = -10; i <= 10; ++i)
    {
      const float a = fScreen + i * 0.035f;
      arc.PushBack(c + plVec2(plMath::Sin(plAngle::MakeFromRadian(a)), -plMath::Cos(plAngle::MakeFromRadian(a))) * fRadius);
    }

    w.Polyline(arc, WithAlpha(s_Kill, 0.85f * fFade), 7.0f);
  }
}

void plFpsHudComponent::DrawStatus(plUiDrawListWriter& w, float fHealth, float fHealthMax, float fArmor, float fArmorMax) const
{
  plStringBuilder s;

  w.Rect(plRectFloat(0, 0, 380, 90), s_Panel, 6.0f);

  const float fH = fHealthMax > 0.0f ? plMath::Clamp(fHealth / fHealthMax, 0.0f, 1.0f) : 0.0f;
  const float fA = fArmorMax > 0.0f ? plMath::Clamp(fArmor / fArmorMax, 0.0f, 1.0f) : 0.0f;

  w.Text(plRectFloat(16, 8, 120, 40), "HEALTH", s_Dim, 13);
  s.SetFormat("{}", (plInt32)plMath::Ceil(fHealth));
  w.Text(plRectFloat(250, 4, 114, 40), s, fH < 0.35f ? s_HealthLow : s_Text, 30, plUiTextHAlign::Right);

  w.Rect(plRectFloat(16, 46, 348, 12), s_Track, 3.0f);
  w.Rect(plRectFloat(16, 46, 348 * fH, 12), fH < 0.35f ? s_HealthLow : s_Health, 3.0f);

  w.Rect(plRectFloat(16, 66, 348, 7), s_Track, 2.0f);
  if (fA > 0.0f)
    w.Rect(plRectFloat(16, 66, 348 * fA, 7), s_Armor, 2.0f);
}

void plFpsHudComponent::DrawAmmo(plUiDrawListWriter& w, plUInt32 uiAmmo, plUInt32 uiReserve, plStringView sWeapon, float fReload, bool bUsesAmmo) const
{
  plStringBuilder s;

  w.Rect(plRectFloat(0, 0, 300, 100), s_Panel, 6.0f);
  w.Text(plRectFloat(16, 6, 268, 28), sWeapon, s_Dim, 14, plUiTextHAlign::Right);

  if (bUsesAmmo)
  {
    s.SetFormat("{}", uiAmmo);
    w.Text(plRectFloat(16, 30, 190, 52), s, uiAmmo <= 3 ? s_HealthLow : s_Text, 42, plUiTextHAlign::Right);
    s.SetFormat("/ {}", uiReserve);
    w.Text(plRectFloat(212, 42, 76, 36), s, s_Dim, 20);
  }

  if (fReload > 0.0f)
  {
    w.Rect(plRectFloat(16, 86, 268, 4), s_Track, 2.0f);
    w.Rect(plRectFloat(16, 86, 268 * fReload, 4), m_AccentColor, 2.0f);
  }
}

void plFpsHudComponent::DrawFeed(plUiDrawListWriter& w) const
{
  float y = 0.0f;

  for (plUInt32 i = m_Feed.GetCount(); i > 0; --i)
  {
    const FeedEntry& f = m_Feed[i - 1];
    const float fAge = (float)(m_Now - f.m_Time).GetSeconds();
    if (fAge >= m_KillFeedTime.AsFloatInSeconds())
      continue;

    const float fFade = plMath::Min(1.0f, (m_KillFeedTime.AsFloatInSeconds() - fAge) * 2.0f);
    w.Rect(plRectFloat(0, y, 460, 28), WithAlpha(f.m_bMine ? plColorGammaUB(60, 20, 20, 150) : s_Panel, fFade), 4.0f);
    w.Text(plRectFloat(10, y, 440, 28), f.m_sText, WithAlpha(s_Text, fFade), 15, plUiTextHAlign::Right);
    y += 32.0f;

    if (y > 130.0f)
      break;
  }
}

void plFpsHudComponent::DrawPrompt(plUiDrawListWriter& w, plStringView sPrompt, float fProgress) const
{
  if (sPrompt.IsEmpty())
    return;

  plStringBuilder s;
  s.SetFormat("[{}]  {}", m_sUseKey, sPrompt);

  w.Rect(plRectFloat(120, 4, 400, 40), s_Panel, 6.0f);
  w.Text(plRectFloat(120, 4, 400, 40), s, s_Text, 18, plUiTextHAlign::Center);

  if (fProgress > 0.0f)
  {
    w.Rect(plRectFloat(140, 46, 360, 4), s_Track, 2.0f);
    w.Rect(plRectFloat(140, 46, 360 * fProgress, 4), m_AccentColor, 2.0f);
  }
}

void plFpsHudComponent::DrawObjective(plUiDrawListWriter& w, plStringView sText) const
{
  if (sText.IsEmpty())
    return;

  w.Rect(plRectFloat(0, 0, 460, 36), s_Panel, 4.0f);
  w.Rect(plRectFloat(0, 0, 4, 36), m_AccentColor);
  w.Text(plRectFloat(16, 0, 436, 36), sText, s_Text, 16);
}

void plFpsHudComponent::Update()
{
  plWorld* pWorld = GetWorld();
  m_Now = pWorld->GetClock().GetAccumulatedTime();

  plSharedPtr<plBlackboard> pBoard = plBlackboardComponent::FindBlackboard(GetOwner());
  if (pBoard == nullptr)
    return;

  plFpsPlayerComponent* pPlayer = nullptr;
  GetOwner()->TryGetComponentOfBaseType(pPlayer);
  if (pPlayer == nullptr)
    return;

  const plFpsHealthComponent* pHealth = pPlayer->GetHealth();
  const plFpsWeaponComponent* pWeapon = pPlayer->GetWeapon();
  const plFpsCharacterComponent* pCharacter = pPlayer->GetCharacter();

  // view direction and field of view from the camera
  float fVerticalFov = 60.0f;
  {
    const plGameObject* pCamera = nullptr;
    if (!pWorld->TryGetObject(pPlayer->GetCameraObject(), pCamera))
      pCamera = GetOwner();

    m_vViewPosition = pCamera->GetGlobalPosition();
    const plVec3 vFwd = pCamera->GetGlobalDirForwards();
    m_fViewYawRadians = plMath::ATan2(vFwd.y, vFwd.x).GetRadian();

    const plCameraComponent* pCameraComp = nullptr;
    if (pCamera->TryGetComponentOfBaseType(pCameraComp) && pCameraComp->GetFieldOfView() > 1.0f)
    {
      // the camera's angle is horizontal; the HUD is laid out against 1080 lines at 16:9
      const float fHalfH = plAngle::MakeFromDegree(pCameraComp->GetFieldOfView() * 0.5f).GetRadian();
      fVerticalFov = plAngle::MakeFromRadian(2.0f * plMath::ATan(plMath::Tan(plAngle::MakeFromRadian(fHalfH)) * 9.0f / 16.0f).GetRadian()).GetDegree();
    }
  }

  const float fHealth = pHealth ? pHealth->GetHealth() : 0.0f;
  const float fHealthMax = pHealth ? pHealth->m_fMaxHealth : 100.0f;
  const float fArmor = pHealth ? pHealth->GetArmor() : 0.0f;
  const float fArmorMax = pHealth ? pHealth->m_fMaxArmor : 100.0f;

  const plFpsWeaponData* pData = pWeapon ? pWeapon->AcquireData() : nullptr;
  const bool bUsesAmmo = pWeapon && pWeapon->UsesAmmo();
  const plUInt32 uiAmmo = pWeapon ? pWeapon->GetAmmoInMagazine() : 0;
  const plUInt32 uiReserve = pWeapon ? pWeapon->GetReserveAmmo() : 0;
  const float fSpread = pWeapon ? pWeapon->GetCurrentSpread() : 0.0f;
  const plFpsWeaponState::Enum weaponState = pWeapon ? pWeapon->GetState() : plFpsWeaponState::Holstered;
  const plStringView sWeapon = pData ? pData->m_sDisplayName.GetView() : plStringView();

  plString sObjective;
  {
    const plFpsWorldModule* pModule = pWorld->GetModule<plFpsWorldModule>();
    if (const plFpsGameMode* pMode = pModule ? pModule->GetActiveMode() : nullptr)
      sObjective = pMode->GetObjectiveText();
  }

  // values for documents that bind them; the keys are hashed once, not every frame
  pBoard->SetEntryValue(s_sKeyHealth, fHealth);
  pBoard->SetEntryValue(s_sKeyHealthMax, fHealthMax);
  pBoard->SetEntryValue(s_sKeyArmor, fArmor);
  pBoard->SetEntryValue(s_sKeyArmorMax, fArmorMax);
  pBoard->SetEntryValue(s_sKeyAmmo, (plInt32)uiAmmo);
  pBoard->SetEntryValue(s_sKeyReserve, (plInt32)uiReserve);
  pBoard->SetEntryValue(s_sKeyWeapon, plString(sWeapon));
  pBoard->SetEntryValue(s_sKeySpread, fSpread);
  pBoard->SetEntryValue(s_sKeyState, plString(pCharacter ? plFpsMovementState::GetName(pCharacter->GetMovementState()) : ""));
  pBoard->SetEntryValue(s_sKeyPrompt, pPlayer->GetInteractionPrompt());
  pBoard->SetEntryValue(s_sKeyUseProgress, pPlayer->GetUseProgress());
  pBoard->SetEntryValue(s_sKeyScore, pPlayer->m_iScore);
  pBoard->SetEntryValue(s_sKeyObjective, sObjective);

  const float fBreath = pCharacter ? pCharacter->GetBreath() : 1.0f;
  pBoard->SetEntryValue(s_sKeyBreath, fBreath);

  // drawings: none while a menu covers the game (the pause menu, the match result)
  const plFpsWorldModule* pFpsModule = pWorld->GetModule<plFpsWorldModule>();
  const bool bShown = pFpsModule == nullptr || !pFpsModule->IsInputBlocked();

  plUiDrawListWriter w;

  if (bShown && (pHealth == nullptr || !pHealth->IsDead()))
  {
    const bool bAiming = pWeapon && pWeapon->GetAimAmount() > 0.6f;
    const bool bDim = weaponState != plFpsWeaponState::Ready;
    DrawCenter(w, SpreadToPixels(fSpread, fVerticalFov), bAiming, bDim);
  }
  Publish(w, *pBoard, "FpsHud.Center");

  if (bShown)
    DrawStatus(w, fHealth, fHealthMax, fArmor, fArmorMax);
  Publish(w, *pBoard, "FpsHud.Status");

  if (bShown && pData != nullptr)
    DrawAmmo(w, uiAmmo, uiReserve, sWeapon, pWeapon->GetReloadProgress(), bUsesAmmo);
  Publish(w, *pBoard, "FpsHud.Ammo");

  if (bShown)
    DrawFeed(w);
  Publish(w, *pBoard, "FpsHud.Feed");

  if (bShown)
    DrawPrompt(w, pPlayer->GetInteractionPrompt(), pPlayer->GetUseProgress());

  // air, under the prompt (or in its place): only shown while it is not full
  if (bShown && fBreath < 0.999f)
  {
    const float y = pPlayer->GetInteractionPrompt().IsEmpty() ? 4.0f : 56.0f;
    w.Rect(plRectFloat(220, y, 200, 26), s_Panel, 4.0f);
    w.Text(plRectFloat(228, y, 40, 26), "AIR", s_Dim, 12);
    w.Rect(plRectFloat(266, y + 10, 146, 6), s_Track, 2.0f);
    w.Rect(plRectFloat(266, y + 10, 146 * fBreath, 6), fBreath < 0.3f ? s_HealthLow : m_AccentColor, 2.0f);
  }
  Publish(w, *pBoard, "FpsHud.Prompt");

  if (bShown)
    DrawObjective(w, sObjective);
  Publish(w, *pBoard, "FpsHud.Objective");
}
