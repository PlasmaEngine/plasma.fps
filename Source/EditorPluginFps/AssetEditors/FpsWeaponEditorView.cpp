#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorFramework/Assets/AssetCurator.h>
#include <EditorFramework/EditorApp/EditorApp.h>
#include <EditorPluginFps/AssetEditors/FpsWeaponEditorView.h>
#include <FpsGameFramework/Hud/FpsHudComponent.h>
#include <Foundation/Utilities/ConversionUtils.h>
#include <ToolsFoundation/Document/Document.h>

using namespace plFpsToolUi;

namespace
{
  constexpr const char* s_szRange = "Weapon.Range";
  constexpr const char* s_szRecoil = "Weapon.Recoil";
  constexpr const char* s_szFalloff = "Weapon.Falloff";
  constexpr const char* s_szCompare = "Weapon.Compare";
  constexpr const char* s_szStat = "Weapon.Stat";

  constexpr float s_fListRow = 46.0f;
  constexpr float s_fTabsHeight = 35.0f;
  constexpr float s_fStagePad = 8.0f;
  constexpr float s_fControl = 26.0f;
  constexpr float s_fStatHeight = 18.0f;
  constexpr float s_fBarGap = 8.0f;
  constexpr float s_fBarPadY = 7.0f;
  constexpr float s_fReadoutHeight = 48.0f;
  constexpr float s_fHandleSlack = 14.0f;

  /// The size the mockup draws the views at; larger stages scale the drawings up to fit.
  constexpr float s_fDesignWidth = 520.0f;
  constexpr float s_fDesignHeight = 330.0f;

  /// Margins of the falloff and compare charts.
  constexpr float s_fChartLeft = 46.0f;
  constexpr float s_fChartRight = 16.0f;
  constexpr float s_fChartTop = 22.0f;
  constexpr float s_fChartBottom = 34.0f;

  /// Compare plots this far.
  constexpr float s_fCompareRange = 60.0f;

  /// The weapon list is read again at most this often (when the view rebuilds).
  const plTime s_ScanInterval = plTime::MakeFromSeconds(2.0);

  /// The weapon whose document showed last: a newly opened weapon compares against it.
  plUuid s_LastShownWeapon;

  plColorGammaUB FigureColor()
  {
    return plColorGammaUB(0x2A, 0x2A, 0x30);
  }

  plColorGammaUB FigureLine()
  {
    return plColorGammaUB(0x4A, 0x4A, 0x52);
  }

  plColorGammaUB OtherColor()
  {
    return plColorGammaUB(0xD8, 0xD8, 0xDE);
  }

  plColorGammaUB White()
  {
    return plColorGammaUB(255, 255, 255);
  }

  plColorGammaUB Transparent()
  {
    return plColorGammaUB(0, 0, 0, 0);
  }

  plString FireModeName(const plFpsWeaponData& weapon)
  {
    if (plFpsWeaponLab::IsMelee(weapon))
      return "Melee";
    if (plFpsWeaponLab::IsProjectile(weapon))
      return "Projectile";
    if (weapon.m_pFireMode != nullptr)
      return "Hitscan";
    return "No fire mode";
  }

  float Degrees(float fMetres, float fDistance)
  {
    return plMath::ATan(fMetres / fDistance).GetDegree();
  }

  /// One control of a tool bar row: its size and what builds it at the rect it gets. Full-line items take a row of
  /// their own (the stat line).
  struct BarItem
  {
    float m_fWidth = 0.0f;
    float m_fHeight = s_fControl;
    bool m_bFullLine = false;
    float m_fGapAfter = s_fBarGap;
    std::function<void(const plRectFloat&)> m_Make;
  };

  /// Lays the items out left to right from fLeft to fRight, wrapping like the mockup's flex rows. Builds them when
  /// bBuild is set. Returns the bottom of the last row plus the bar's padding.
  float LayBar(plArrayPtr<BarItem> items, float fLeft, float fTop, float fRight, bool bBuild)
  {
    float x = fLeft;
    float y = fTop + s_fBarPadY;
    float fRow = 0.0f;
    bool bEmpty = true;

    auto newLine = [&]()
    {
      if (bEmpty)
        return;
      y += fRow + s_fBarGap;
      x = fLeft;
      fRow = 0.0f;
      bEmpty = true;
    };

    // a row is as high as its tallest control; controls are centred on it
    struct Placed
    {
      PL_DECLARE_POD_TYPE();

      plUInt32 m_uiItem;
      float m_fX;
      float m_fRowTop;
    };

    plHybridArray<Placed, 32> placed;
    plHybridArray<float, 8> rowHeights;
    plHybridArray<plUInt32, 32> rowOf;

    for (plUInt32 i = 0; i < items.GetCount(); ++i)
    {
      const BarItem& item = items[i];
      const float fWidth = item.m_bFullLine ? fRight - fLeft : item.m_fWidth;

      if (item.m_bFullLine || (!bEmpty && x + fWidth > fRight))
        newLine();

      if (bEmpty)
        rowHeights.PushBack(0.0f);

      placed.PushBack({i, x, y});
      rowOf.PushBack(rowHeights.GetCount() - 1);
      rowHeights.PeekBack() = plMath::Max(rowHeights.PeekBack(), item.m_fHeight);
      fRow = rowHeights.PeekBack();

      x += fWidth + item.m_fGapAfter;
      bEmpty = false;

      if (item.m_bFullLine)
        newLine();
    }

    const float fBottom = bEmpty ? y - s_fBarGap : y + fRow;

    if (bBuild)
    {
      for (plUInt32 p = 0; p < placed.GetCount(); ++p)
      {
        const BarItem& item = items[placed[p].m_uiItem];
        const float fRowHeight = rowHeights[rowOf[p]];
        const float fWidth = item.m_bFullLine ? fRight - fLeft : item.m_fWidth;
        if (item.m_Make)
          item.m_Make(plRectFloat(placed[p].m_fX, placed[p].m_fRowTop + (fRowHeight - item.m_fHeight) * 0.5f, fWidth, item.m_fHeight));
      }
    }

    return plMath::Max(fBottom, fTop + s_fBarPadY) + s_fBarPadY;
  }

  const plString s_Cadences[] = {"Hold trigger", "Bursts of 3", "Taps, 0.5 s"};
  const plString s_Moves[] = {"Idle", "Walk", "Crouch", "Jump"};
  const plFpsMovementState::Enum s_MoveStates[] = {plFpsMovementState::Idle, plFpsMovementState::Walk, plFpsMovementState::Crouch, plFpsMovementState::Jump};
  const plString s_Distances[] = {"1.5 m", "10 m", "20 m", "40 m"};
  const float s_fDistances[] = {1.5f, 10.0f, 20.0f, 40.0f};
  const plString s_Dummies[] = {"100 hp", "100 hp + 50 armour"};
  const plString s_Zones[] = {"Torso", "Head", "Leg"};
  const plFpsHitZone::Enum s_ZoneValues[] = {plFpsHitZone::Torso, plFpsHitZone::Head, plFpsHitZone::Leg};
} // namespace

//////////////////////////////////////////////////////////////////////////
// building

plFpsWeaponEditorView::plFpsWeaponEditorView(plDocument* pDocument)
  : plFpsToolView("FpsWeaponEditor", pDocument)
{
  // A is this weapon; B the weapon that showed before, if it is another one
  if (pDocument != nullptr)
  {
    m_Compared[0] = pDocument->GetGuid();
    if (s_LastShownWeapon.IsValid() && s_LastShownWeapon != pDocument->GetGuid())
      m_Compared[1] = s_LastShownWeapon;

    s_LastShownWeapon = pDocument->GetGuid();
  }
}

plFpsWeaponEditorView::~plFpsWeaponEditorView() = default;

void plFpsWeaponEditorView::BuildContent(plUiPanel* pRoot, const plVec2& vSize)
{
  using namespace plEditorUi;

  if ((plTime::Now() - m_LastScan) > s_ScanInterval || m_Weapons.IsEmpty())
    ScanWeapons();

  BuildList(pRoot, vSize.y);

  const float fLeft = ListWidth;
  const float fWidth = plMath::Max(vSize.x - ListWidth, 120.0f);

  if (m_pWeapon == nullptr)
  {
    auto* pArea = Panel(pRoot);
    Place(pArea, plRectFloat(fLeft, 0.0f, fWidth, vSize.y));
    pArea->m_Color = Surface();
    AddEmptyState(pArea, Icon::Locate, "No weapon data", "This document has no plFpsWeaponData object.");
    return;
  }

  const float fTabsBottom = BuildTabs(pRoot, fLeft, fWidth);

  // the bar below the stage takes what its controls need; the stage gets the rest
  const float fBarHeight = MeasureBar(fWidth);
  const float fBarTop = plMath::Max(vSize.y - fBarHeight, fTabsBottom + 120.0f);

  auto* pStage = Panel(pRoot);
  Place(pStage, plRectFloat(fLeft, fTabsBottom, fWidth, fBarTop - fTabsBottom));
  pStage->m_Color = StageColor();

  const plRectFloat canvas(fLeft + s_fStagePad, fTabsBottom + s_fStagePad, fWidth - 2.0f * s_fStagePad, fBarTop - fTabsBottom - 2.0f * s_fStagePad);

  static const char* s_Canvases[] = {s_szRange, s_szRecoil, s_szFalloff, s_szCompare};
  static const char* s_Tooltips[] = {"", "Drag a point to change its RecoilPattern entry", "Drag the white handles: FalloffStart, and FalloffEnd with MinDamagePercent", ""};
  const plUInt32 uiTab = static_cast<plUInt32>(m_Tab);
  AddCanvas(pRoot, canvas, s_Canvases[uiTab], s_Tooltips[uiTab]);

  BuildBar(pRoot, fLeft, fBarTop, fWidth, false);
}

void plFpsWeaponEditorView::BuildList(plUiPanel* pRoot, float fHeight)
{
  using namespace plEditorUi;

  auto* pList = Panel(pRoot);
  Place(pList, plRectFloat(0.0f, 0.0f, ListWidth, fHeight));
  pList->m_Color = Surface();

  auto* pEdge = Panel(pRoot);
  Place(pEdge, plRectFloat(ListWidth - 1.0f, 0.0f, 1.0f, fHeight));
  pEdge->m_Color = Line();

  SectionHeader(pRoot, plRectFloat(0.0f, 0.0f, ListWidth - 1.0f, s_fHeaderHeight), "Weapons");

  const plUuid ownGuid = GetDocument() != nullptr ? GetDocument()->GetGuid() : plUuid();
  float y = s_fHeaderHeight;

  if (m_Weapons.IsEmpty())
  {
    AddLabel(pRoot, plRectFloat(s_fPad, y + 8.0f, ListWidth - 2.0f * s_fPad, 18.0f), "No FPS Weapon assets", Dim(), s_uiSmall);
    return;
  }

  for (plUInt32 i = 0; i < m_Weapons.GetCount(); ++i)
  {
    const Entry& entry = m_Weapons[i];
    const bool bOwn = entry.m_Guid == ownGuid;
    const plRectFloat row(0.0f, y, ListWidth - 1.0f, s_fListRow);

    if (bOwn)
    {
      // the open weapon: the selection plate and the accent edge
      auto* pPlate = Panel(pRoot);
      Place(pPlate, row);
      pPlate->m_Color = Mix(Surface(), Accent(), 0.16f);

      auto* pMark = Panel(pRoot);
      Place(pMark, plRectFloat(0.0f, y, 2.0f, s_fListRow));
      pMark->m_Color = Accent();
    }

    auto* pIcon = Panel(pRoot);
    Place(pIcon, plRectFloat(s_fPad + 1.0f, y + (s_fListRow - 10.0f) * 0.5f, 10.0f, 10.0f));
    pIcon->m_Color = GameplayColor();
    pIcon->m_vCornerRadius = plVec4(2.0f);

    // the open weapon's line follows unsaved changes
    const plString sName = bOwn ? GetWeaponName() : entry.m_sName;
    const plString sMeta = bOwn && m_pWeapon != nullptr ? DescribeWeapon(*m_pWeapon) : entry.m_sMeta;

    const float fTextLeft = s_fPad + 20.0f;
    const float fTextWidth = ListWidth - fTextLeft - 6.0f;
    plUiText* pName = AddLabel(pRoot, plRectFloat(fTextLeft, y + 6.0f, fTextWidth, 18.0f), sName, Foreground(), s_uiName);
    pName->m_Overflow = plUiTextOverflow::Ellipsis;
    plUiText* pMeta = AddLabel(pRoot, plRectFloat(fTextLeft, y + 24.0f, fTextWidth, 15.0f), sMeta, Dim(), s_uiSmall);
    pMeta->m_Overflow = plUiTextOverflow::Ellipsis;

    plStringBuilder sName2;
    sName2.SetFormat("Weapon.List.{}", i);
    const plString sPath = entry.m_sPath;
    AddClickArea(pRoot, row, sName2, bOwn ? plStringView("The weapon of this document") : plStringView("Opens this weapon"), [bOwn, sPath]()
      {
        if (!bOwn)
          plEditorApp::GetSingleton()->OpenDocumentQueued(sPath); });

    y += s_fListRow;
  }
}

float plFpsWeaponEditorView::BuildTabs(plUiPanel* pRoot, float fLeft, float fWidth)
{
  using namespace plEditorUi;

  auto* pStrip = Panel(pRoot);
  Place(pStrip, plRectFloat(fLeft, 0.0f, fWidth, s_fTabsHeight));
  pStrip->m_Color = Surface();

  auto* pLine = Panel(pRoot);
  Place(pLine, plRectFloat(fLeft, s_fTabsHeight - 1.0f, fWidth, 1.0f));
  pLine->m_Color = Line();

  struct TabDesc
  {
    Tab m_Tab;
    const char* m_szName;
    const char* m_szLabel;
  };

  static const TabDesc s_Tabs[] = {
    {Tab::Range, "Weapon.Tab.Range", "Test Range"},
    {Tab::Recoil, "Weapon.Tab.Recoil", "Recoil Pattern"},
    {Tab::Falloff, "Weapon.Tab.Falloff", "Falloff"},
    {Tab::Compare, "Weapon.Tab.Compare", "Compare"},
  };

  float x = fLeft + 8.0f;
  for (const TabDesc& tab : s_Tabs)
  {
    const float fTabWidth = TabWidth(tab.m_szLabel);
    const Tab target = tab.m_Tab;
    AddTab(pRoot, plRectFloat(x, 0.0f, fTabWidth, s_fTabsHeight - 1.0f), tab.m_szName, tab.m_szLabel, m_Tab == tab.m_Tab, [this, target]()
      { SetTab(target); });
    x += fTabWidth + 2.0f;
  }

  return s_fTabsHeight;
}

float plFpsWeaponEditorView::MeasureBar(float fWidth)
{
  return BuildBar(nullptr, 0.0f, 0.0f, fWidth, true);
}

float plFpsWeaponEditorView::BuildBar(plUiPanel* pRoot, float fLeft, float fTop, float fWidth, bool bMeasureOnly)
{
  if (!bMeasureOnly)
    BarStrip(pRoot, plRectFloat(fLeft, fTop, fWidth, 4000.0f));

  const float fInnerLeft = fLeft + s_fPad;
  const float fInnerRight = fLeft + fWidth - s_fPad;

  switch (m_Tab)
  {
    case Tab::Range:
      return BuildRangeBar(pRoot, fInnerLeft, fTop, fInnerRight, bMeasureOnly);
    case Tab::Recoil:
      return BuildRecoilBar(pRoot, fInnerLeft, fTop, fInnerRight, bMeasureOnly);
    case Tab::Falloff:
      return BuildFalloffBar(pRoot, fInnerLeft, fTop, fInnerRight, bMeasureOnly);
    case Tab::Compare:
      return BuildCompareBar(pRoot, fInnerLeft, fTop, fInnerRight, bMeasureOnly);
  }

  return 0.0f;
}

float plFpsWeaponEditorView::BuildRangeBar(plUiPanel* pRoot, float fLeft, float fTop, float fRight, bool bMeasureOnly)
{
  using namespace plEditorUi;

  plHybridArray<BarItem, 24> items;

  auto label = [&](const char* szText, float fGap = 5.0f)
  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = TextWidth(szText);
    item.m_fGapAfter = fGap;
    const plString sText(szText);
    item.m_Make = [this, pRoot, sText](const plRectFloat& rect)
    { AddLabel(pRoot, rect, sText, Muted(), s_uiNormal); };
  };

  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = ButtonWidth("Fire magazine");
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    {
      AddTextButton(pRoot, rect, "Range.Fire", "Fire magazine", "Empties one magazine at the dummy with this weapon's recoil, spread and bloom", [this]()
        { Fire(); }, true);
    };
  }

  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = ButtonWidth("Aim (ADS)");
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    {
      AddTextButton(pRoot, rect, "Range.Aim", "Aim (ADS)", "Aiming applies AimSpreadScale and AimRecoilScale", [this]()
        {
          m_Range.m_bAiming = !m_Range.m_bAiming;
          Fire();
          Invalidate(); }, false, true, m_Range.m_bAiming);
    };
  }

  label("Pull-down");
  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = 80.0f;
    item.m_fGapAfter = 5.0f;
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    {
      AddSlider(pRoot, rect, "Range.PullDown", 0.0f, 100.0f, m_Range.m_fPullDown * 100.0f, "How much of the upward kick the player pulls down", [this](float fValue)
        {
          m_Range.m_fPullDown = plMath::RoundToMultiple(fValue, 5.0f) / 100.0f;
          SetBoundText("Range.PullDown.Text", Fmt("{}%", plArgF(m_Range.m_fPullDown * 100.0f, 0)));
          Fire(false); });
    };
  }
  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = CodeWidth("100%");
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    {
      AddBoundLabel(pRoot, rect, "Range.PullDown.Text", Muted(), s_uiNormal, true);
      SetBoundText("Range.PullDown.Text", Fmt("{}%", plArgF(m_Range.m_fPullDown * 100.0f, 0)));
    };
  }

  auto select = [&](const char* szLabel, plArrayPtr<const plString> choices, plUInt32 uiCurrent, const char* szName, const char* szTooltip, std::function<void(plUInt32)> onPick)
  {
    if (szLabel != nullptr)
      label(szLabel);

    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = SelectWidth(choices);
    item.m_fHeight = 24.0f;
    const plString sName(szName);
    const plString sTooltip(szTooltip);
    item.m_Make = [this, pRoot, choices, uiCurrent, sName, sTooltip, onPick](const plRectFloat& rect)
    { AddSelect(pRoot, rect, sName, choices, uiCurrent, sTooltip, onPick); };
  };

  select("Cadence", s_Cadences, static_cast<plUInt32>(m_Range.m_Cadence), "Range.Cadence", "How the trigger is pulled: held, bursts of three, or one tap every half second", [this](plUInt32 uiPick)
    {
      m_Range.m_Cadence = static_cast<plFpsWeaponLab::Cadence>(plMath::Min(uiPick, 2u));
      Fire();
      Invalidate(); });

  plUInt32 uiMove = 0;
  for (plUInt32 i = 0; i < PL_ARRAY_SIZE(s_MoveStates); ++i)
  {
    if (s_MoveStates[i] == m_Range.m_Movement)
      uiMove = i;
  }

  select("Move", s_Moves, uiMove, "Range.Move", "The shooter's movement: Walk, Crouch and Jump apply MovingSpreadScale, CrouchSpreadScale and AirSpreadScale", [this](plUInt32 uiPick)
    {
      m_Range.m_Movement = s_MoveStates[plMath::Min(uiPick, 3u)];
      Fire();
      Invalidate(); });

  plUInt32 uiDistance = 2;
  for (plUInt32 i = 0; i < PL_ARRAY_SIZE(s_fDistances); ++i)
  {
    if (plMath::IsEqual(s_fDistances[i], m_Range.m_fDistance, 0.01f))
      uiDistance = i;
  }

  select("Target", s_Distances, uiDistance, "Range.Target", "Distance to the dummy", [this](plUInt32 uiPick)
    {
      m_Range.m_fDistance = s_fDistances[plMath::Min(uiPick, 3u)];
      Fire();
      Invalidate(); });

  select(nullptr, s_Dummies, m_Range.m_fArmor > 0.0f ? 1u : 0u, "Range.Dummy", "The dummy's health and armour", [this](plUInt32 uiPick)
    {
      m_Range.m_fArmor = uiPick == 1 ? 50.0f : 0.0f;
      Fire();
      Invalidate(); });

  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_bFullLine = true;
    item.m_fHeight = s_fStatHeight;
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    { AddBoundLabel(pRoot, rect, s_szStat, Muted(), s_uiNormal, true); };
  }

  return LayBar(items, fLeft, fTop, fRight, !bMeasureOnly) - fTop;
}

float plFpsWeaponEditorView::BuildRecoilBar(plUiPanel* pRoot, float fLeft, float fTop, float fRight, bool bMeasureOnly)
{
  using namespace plEditorUi;

  const plUInt32 uiCount = m_pWeapon->m_RecoilPattern.GetCount();
  m_uiSelectedEntry = uiCount > 0 ? plMath::Min(m_uiSelectedEntry, uiCount - 1) : 0;

  plHybridArray<BarItem, 16> items;

  auto label = [&](plStringView sText, bool bCode)
  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = bCode ? CodeWidth(sText) : TextWidth(sText);
    item.m_fGapAfter = 5.0f;
    const plString sCopy(sText);
    item.m_Make = [this, pRoot, sCopy, bCode](const plRectFloat& rect)
    {
      plUiText* pText = AddLabel(pRoot, rect, sCopy, bCode ? Foreground() : Muted(), s_uiNormal, bCode);
      if (bCode)
        pText->m_hFont = GetCodeFont();
    };
  };

  if (uiCount > 0)
  {
    label("Entry", false);
    label(Fmt("{}", m_uiSelectedEntry + 1), true);
    items.PeekBack().m_fGapAfter = s_fBarGap;

    const plVec2 vEntry = m_pWeapon->m_RecoilPattern[m_uiSelectedEntry];
    for (plUInt32 c = 0; c < 2; ++c)
    {
      label(c == 0 ? "x" : "y", false);
      BarItem& item = items.ExpandAndGetRef();
      item.m_fWidth = 66.0f;
      item.m_fHeight = 24.0f;
      const bool bX = c == 0;
      const double fValue = bX ? vEntry.x : vEntry.y;
      item.m_Make = [this, pRoot, bX, fValue](const plRectFloat& rect)
      {
        AddNumberField(pRoot, rect, bX ? "Recoil.X" : "Recoil.Y", fValue, 2, {}, {}, bX ? "Kick to the right of this entry, in degrees" : "Kick upwards of this entry, in degrees", [this, bX](const plString& sText)
          { SetRecoilEntry(bX, sText); });
      };
    }
  }
  else
  {
    label("RecoilPattern is empty: every shot kicks 0.6\xC2\xB0 up", false);
  }

  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = ButtonWidth("Add entry");
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    {
      AddTextButton(pRoot, rect, "Recoil.Add", "Add entry", "Adds an entry after the last one (a copy of it), which repeats from then on", [this]()
        { AddRecoilEntry(); });
    };
  }
  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = ButtonWidth("Remove entry");
    item.m_Make = [this, pRoot, uiCount](const plRectFloat& rect)
    {
      AddTextButton(pRoot, rect, "Recoil.Remove", "Remove entry", "Removes the selected entry", [this]()
        { RemoveRecoilEntry(); }, false, uiCount > 1);
    };
  }
  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_bFullLine = true;
    item.m_fHeight = s_fStatHeight;
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    { AddBoundLabel(pRoot, rect, s_szStat, Muted(), s_uiNormal, true); };
  }

  return LayBar(items, fLeft, fTop, fRight, !bMeasureOnly) - fTop;
}

float plFpsWeaponEditorView::BuildFalloffBar(plUiPanel* pRoot, float fLeft, float fTop, float fRight, bool bMeasureOnly)
{
  using namespace plEditorUi;

  plHybridArray<BarItem, 8> items;

  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = TextWidth("Distance");
    item.m_fGapAfter = 5.0f;
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    { AddLabel(pRoot, rect, "Distance", Muted(), s_uiNormal); };
  }
  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = 180.0f;
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    {
      AddSlider(pRoot, rect, "Falloff.Distance", 0.0f, 100.0f, m_fFalloffDistance, "The distance the readouts below are for", [this](float fValue)
        {
          m_fFalloffDistance = plMath::Round(fValue);
          RequestRefresh(); });
    };
  }

  // the distance at the bar's right end
  const float fUsed = TextWidth("Distance") + 5.0f + 180.0f + s_fBarGap;
  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = plMath::Max(fRight - fLeft - fUsed, 40.0f);
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    {
      plUiText* pText = AddBoundLabel(pRoot, rect, "Falloff.DistanceText", Muted(), s_uiNormal, true);
      pText->m_HAlign = plUiTextHAlign::Right;
    };
  }

  const float fBarBottom = LayBar(items, fLeft, fTop, fRight, !bMeasureOnly);

  // the readouts below: four cells side by side, divided by lines
  const float fCellsLeft = fLeft - s_fPad;
  const float fCellsWidth = fRight + s_fPad - fCellsLeft;
  const plUInt32 uiColumns = fCellsWidth >= 4.0f * 121.0f ? 4u : 2u;
  const plUInt32 uiRows = 4 / uiColumns;
  const float fCellWidth = (fCellsWidth - (uiColumns - 1)) / uiColumns;

  if (!bMeasureOnly)
  {
    auto* pGrid = Panel(pRoot);
    Place(pGrid, plRectFloat(fCellsLeft, fBarBottom, fCellsWidth, uiRows * (s_fReadoutHeight + 1.0f)));
    pGrid->m_Color = Line();

    for (plUInt32 i = 0; i < 4; ++i)
    {
      const plUInt32 uiCol = i % uiColumns;
      const plUInt32 uiRow = i / uiColumns;
      const plRectFloat cell(fCellsLeft + uiCol * (fCellWidth + 1.0f), fBarBottom + 1.0f + uiRow * (s_fReadoutHeight + 1.0f), fCellWidth, s_fReadoutHeight);

      auto* pCell = Panel(pRoot);
      Place(pCell, cell);
      pCell->m_Color = Surface();

      AddBoundLabel(pRoot, plRectFloat(cell.x + s_fPad, cell.y + 6.0f, cell.width - 2.0f * s_fPad, 15.0f), Fmt("Falloff.Label{}", i), Dim(), s_uiSmall);
      plUiText* pValue = AddBoundLabel(pRoot, plRectFloat(cell.x + s_fPad, cell.y + 22.0f, cell.width - 2.0f * s_fPad, 20.0f), Fmt("Falloff.Value{}", i), Foreground(), s_uiName + 1, true);
      pValue->m_hFont = GetCodeFont();
    }
  }

  return fBarBottom + uiRows * (s_fReadoutHeight + 1.0f) + 1.0f - fTop;
}

float plFpsWeaponEditorView::BuildCompareBar(plUiPanel* pRoot, float fLeft, float fTop, float fRight, bool bMeasureOnly)
{
  using namespace plEditorUi;

  // the weapons to pick from: the list
  plDynamicArray<plString> names;
  plUInt32 uiCurrent[2] = {0, 0};
  for (plUInt32 i = 0; i < m_Weapons.GetCount(); ++i)
  {
    names.PushBack(m_Weapons[i].m_Guid == GetDocument()->GetGuid() ? GetWeaponName() : m_Weapons[i].m_sName);
    for (plUInt32 k = 0; k < 2; ++k)
    {
      if (m_Weapons[i].m_Guid == m_Compared[k])
        uiCurrent[k] = i;
    }
  }

  if (names.IsEmpty())
    names.PushBack(GetWeaponName());

  plHybridArray<BarItem, 16> items;

  auto label = [&](const char* szText)
  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = TextWidth(szText);
    item.m_fGapAfter = 5.0f;
    const plString sText(szText);
    item.m_Make = [this, pRoot, sText](const plRectFloat& rect)
    { AddLabel(pRoot, rect, sText, Muted(), s_uiNormal); };
  };

  for (plUInt32 k = 0; k < 2; ++k)
  {
    label(k == 0 ? "A" : "B");

    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = SelectWidth(names);
    item.m_fHeight = 24.0f;
    const plUInt32 uiPicked = m_Compared[k].IsValid() ? uiCurrent[k] : plInvalidIndex;
    item.m_Make = [this, pRoot, names, uiPicked, k](const plRectFloat& rect)
    {
      AddSelect(pRoot, rect, k == 0 ? "Compare.A" : "Compare.B", names, uiPicked, k == 0 ? "Weapon A (solid line)" : "Weapon B (dashed line)", [this, k](plUInt32 uiPick)
        {
          if (uiPick >= m_Weapons.GetCount())
            return;
          m_Compared[k] = m_Weapons[uiPick].m_Guid;
          LoadCompared(k);
          Invalidate(); });
    };
  }

  label("Zone");
  {
    plUInt32 uiZone = 0;
    for (plUInt32 i = 0; i < PL_ARRAY_SIZE(s_ZoneValues); ++i)
    {
      if (s_ZoneValues[i] == m_CompareZone)
        uiZone = i;
    }

    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = SelectWidth(s_Zones);
    item.m_fHeight = 24.0f;
    item.m_Make = [this, pRoot, uiZone](const plRectFloat& rect)
    {
      AddSelect(pRoot, rect, "Compare.Zone", s_Zones, uiZone, "Every pellet hits this zone (the hit zone component's default multipliers)", [this](plUInt32 uiPick)
        {
          m_CompareZone = s_ZoneValues[plMath::Min(uiPick, 2u)];
          Invalidate(); });
    };
  }

  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_fWidth = CheckBoxWidth("+50 armour");
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    {
      AddCheckBox(pRoot, rect, "Compare.Armor", "+50 armour", m_bCompareArmor, "The target has 50 armour on top of 100 health", [this]()
        {
          m_bCompareArmor = !m_bCompareArmor;
          Invalidate(); });
    };
  }

  {
    BarItem& item = items.ExpandAndGetRef();
    item.m_bFullLine = true;
    item.m_fHeight = s_fStatHeight;
    item.m_Make = [this, pRoot](const plRectFloat& rect)
    { AddBoundLabel(pRoot, rect, s_szStat, Muted(), s_uiNormal, true); };
  }

  return LayBar(items, fLeft, fTop, fRight, !bMeasureOnly) - fTop;
}

void plFpsWeaponEditorView::SetTab(Tab tab)
{
  m_Tab = tab;
  m_bAnimating = false;
  m_fElapsed = 1.0e9f;
  Invalidate();
}

//////////////////////////////////////////////////////////////////////////
// the weapon list

plString plFpsWeaponEditorView::DescribeWeapon(const plFpsWeaponData& weapon)
{
  const plUInt32 uiRpm = static_cast<plUInt32>(plMath::Round(weapon.m_fRoundsPerMinute));

  if (plFpsWeaponLab::IsMelee(weapon))
    return Fmt("{} RPM \xC2\xB7 melee {}", uiRpm, plArgF(weapon.m_fDamage, 0));

  if (const plFpsProjectileFireMode* pProjectile = plDynamicCast<const plFpsProjectileFireMode*>(weapon.m_pFireMode))
    return Fmt("{} RPM \xC2\xB7 {} \xC2\xB7 {} r{} m", uiRpm, weapon.m_uiMagazineSize, plArgF(weapon.m_fDamage, 0), plArgF(pProjectile->m_fExplosionRadius, 0));

  const plUInt32 uiPellets = plFpsWeaponLab::GetPellets(weapon);
  if (uiPellets > 1)
    return Fmt("{} RPM \xC2\xB7 {} \xC2\xB7 {} / {} pel", uiRpm, weapon.m_uiMagazineSize, plArgF(weapon.m_fDamage, 0), uiPellets);

  return Fmt("{} RPM \xC2\xB7 {} \xC2\xB7 {}", uiRpm, weapon.m_uiMagazineSize, plArgF(weapon.m_fDamage, 0));
}

plString plFpsWeaponEditorView::GetWeaponName() const
{
  if (m_pWeapon != nullptr && !m_pWeapon->m_sDisplayName.IsEmpty())
    return m_pWeapon->m_sDisplayName;

  return GetDocumentName();
}

void plFpsWeaponEditorView::ScanWeapons()
{
  m_LastScan = plTime::Now();
  m_Weapons.Clear();

  plDynamicArray<Entry> found;
  {
    auto assets = plAssetCurator::GetSingleton()->GetKnownAssets();
    for (auto it = assets->GetIterator(); it.IsValid(); ++it)
    {
      const plAssetInfo* pInfo = it.Value();
      if (pInfo->m_pDocumentTypeDescriptor == nullptr || pInfo->m_pDocumentTypeDescriptor->m_sDocumentTypeName != "FpsWeapon")
        continue;

      Entry& entry = found.ExpandAndGetRef();
      entry.m_Guid = it.Key();
      entry.m_sPath = pInfo->m_Path.GetAbsolutePath();
    }
  }

  for (Entry& entry : found)
  {
    plStringBuilder sGuid;
    plConversionUtils::ToString(entry.m_Guid, sGuid);

    plFpsWeaponData weapon;
    if (!ReadAsset(sGuid, plGetStaticRTTI<plFpsWeaponData>(), &weapon))
      continue;

    entry.m_sName = weapon.m_sDisplayName.IsEmpty() ? plPathUtils::GetFileName(entry.m_sPath) : weapon.m_sDisplayName.GetView();
    entry.m_sMeta = DescribeWeapon(weapon);
    entry.m_uiSlot = weapon.m_uiSlot;
    m_Weapons.PushBack(entry);
  }

  // in inventory order: by slot, then by name
  m_Weapons.Sort([](const Entry& a, const Entry& b)
    {
      if (a.m_uiSlot != b.m_uiSlot)
        return a.m_uiSlot < b.m_uiSlot;
      return a.m_sName.Compare(b.m_sName) < 0; });

  // B starts as another weapon when none showed before
  if (!m_Compared[1].IsValid())
  {
    for (const Entry& entry : m_Weapons)
    {
      if (entry.m_Guid != m_Compared[0])
      {
        m_Compared[1] = entry.m_Guid;
        break;
      }
    }
  }

  LoadCompared(0);
  LoadCompared(1);
}

//////////////////////////////////////////////////////////////////////////
// data

void plFpsWeaponEditorView::OnDataChanged()
{
  const plDocumentObject* pData = GetDataObject();

  if (pData == nullptr || pData->GetType() != plGetStaticRTTI<plFpsWeaponData>())
  {
    const bool bHad = m_pWeapon != nullptr;
    m_pWeapon.Clear();
    m_pDamageType.Clear();
    m_bHasResult = false;

    if (bHad)
      Invalidate();
    return;
  }

  plUniquePtr<plFpsWeaponData> pWeapon = PL_DEFAULT_NEW(plFpsWeaponData);
  if (!ReadDocumentObject(pData, plGetStaticRTTI<plFpsWeaponData>(), pWeapon.Borrow()))
    return;

  const bool bFirst = m_pWeapon == nullptr;
  m_pWeapon = std::move(pWeapon);

  // the damage type is read again only when the weapon names another one (drags change the weapon many times)
  if (bFirst || m_pWeapon->m_sDamageType != m_sLoadedDamageType)
  {
    m_sLoadedDamageType = m_pWeapon->m_sDamageType;

    plUniquePtr<plFpsDamageType> pType = PL_DEFAULT_NEW(plFpsDamageType);
    if (ReadAsset(m_pWeapon->m_sDamageType, plGetStaticRTTI<plFpsDamageType>(), pType.Borrow()))
      m_pDamageType = std::move(pType);
    else
      m_pDamageType.Clear();
  }

  // the list line, the bar's fields and the readouts show values that are not bound; during a drag the rebuild waits
  // for the release, the drawings follow at once
  m_sFireModeName = FireModeName(*m_pWeapon);
  Invalidate();

  // a run on the range shows the weapon as it is now (same seed, no animation)
  if (m_bHasResult)
  {
    plFpsWeaponLab::SimulateMagazine(*m_pWeapon, GetDamageType(), m_Range, m_Result);
    UpdateRangeStat();
  }
}

void plFpsWeaponEditorView::Refresh()
{
  if (m_pWeapon == nullptr)
    return;

  switch (m_Tab)
  {
    case Tab::Range:
      DrawRange();
      UpdateRangeStat();
      break;
    case Tab::Recoil:
      DrawRecoil();
      UpdateRecoilFields();
      break;
    case Tab::Falloff:
      DrawFalloff();
      break;
    case Tab::Compare:
      DrawCompare();
      break;
  }
}

void plFpsWeaponEditorView::OnViewUpdate()
{
  if (!m_bAnimating || m_Tab != Tab::Range)
    return;

  m_fElapsed = (plTime::Now() - m_FireStart).AsFloatInSeconds();

  if (m_fElapsed > m_Result.m_fEndTime + 0.2f)
  {
    m_bAnimating = false;
    m_fElapsed = 1.0e9f;
  }

  DrawRange();

  if (m_bAnimating)
    RequestRedraw();
}

//////////////////////////////////////////////////////////////////////////
// test range

void plFpsWeaponEditorView::Fire(bool bAnimate)
{
  if (m_pWeapon == nullptr)
    return;

  // a new spray each press
  if (bAnimate)
    ++m_Range.m_uiSeed;

  plFpsWeaponLab::SimulateMagazine(*m_pWeapon, GetDamageType(), m_Range, m_Result);
  m_bHasResult = true;
  m_bAnimating = bAnimate;
  m_FireStart = plTime::Now();
  m_fElapsed = bAnimate ? 0.0f : 1.0e9f;

  UpdateRangeStat();
  RequestRefresh();
}

void plFpsWeaponEditorView::UpdateRangeStat()
{
  if (m_Tab != Tab::Range || m_pWeapon == nullptr)
    return;

  if (!m_bHasResult)
  {
    SetBoundText(s_szStat, "");
    return;
  }

  const bool bMelee = plFpsWeaponLab::IsMelee(*m_pWeapon);
  const char* szUnit = plFpsWeaponLab::GetPellets(*m_pWeapon) > 1 ? "pellets" : bMelee ? "swings" : "shots";

  plStringBuilder sStat;
  sStat.SetFormat("{} / {} {} on target \xC2\xB7 {} head \xC2\xB7 ", m_Result.m_uiHits, m_Result.m_uiTotal, szUnit, m_Result.m_uiHeadHits);

  if (m_Result.m_iKillShot >= 0)
    sStat.AppendFormat("kill on shot {} ({} s)", m_Result.m_iKillShot + 1, plArgF(m_Result.m_fKillTime, 2));
  else
    sStat.Append("no kill");

  sStat.Append(m_Range.m_fArmor > 0.0f ? " vs 100 hp + 50 armour" : " vs 100 hp");

  if (m_pDamageType == nullptr && !m_pWeapon->m_sDamageType.IsEmpty())
    sStat.Append(" \xC2\xB7 damage type not found, untyped damage assumed");

  SetBoundText(s_szStat, sStat);
}

void plFpsWeaponEditorView::DrawRange()
{
  using namespace plEditorUi;

  const plRectFloat canvas = GetCanvasRect(s_szRange);
  if (canvas.width <= 0.0f || m_pWeapon == nullptr)
    return;

  const float w = canvas.width;
  const float h = canvas.height;
  const float fDistance = m_Range.m_fDistance;

  // the dummy and every impact fit; the title lines stay free above, the kill line and the ammo below
  const float fMaxScale = 36.0f * plMath::Max(1.0f, plMath::Min(w / s_fDesignWidth, h / s_fDesignHeight));
  const plFpsWeaponLab::RangeView view = plFpsWeaponLab::FitRangeView(m_bHasResult ? &m_Result : nullptr, fDistance, plVec2(w, h), 44.0f, 26.0f, fMaxScale);
  const float K = view.m_fPixelsPerDegree;
  const float ox = view.m_vAimPoint.x;
  const float oy = view.m_vAimPoint.y;

  auto X = [&](float fMetres)
  { return ox + Degrees(fMetres, fDistance) * K; };
  auto Y = [&](float fMetres)
  { return oy - Degrees(fMetres - plFpsWeaponLab::AimHeight, fDistance) * K; };
  auto P = [&](const plVec2& vDegrees)
  { return plVec2(ox + vDegrees.x * K, oy - vDegrees.y * K); };

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, w, h));
  writer.Rect(plRectFloat(0, 0, w, h), StageColor());

  // the floor
  const float fGround = Y(0.0f);
  if (fGround < h)
  {
    writer.Rect(plRectFloat(0, fGround, w, h - fGround), plColorGammaUB(0x16, 0x16, 0x1A));
    writer.Line(plVec2(0, fGround), plVec2(w, fGround), Line());
  }

  // the dummy
  auto box = [&](float x0, float y0, float x1, float y1)
  {
    const plRectFloat rect(X(x0), Y(y1), X(x1) - X(x0), Y(y0) - Y(y1));
    writer.Rect(rect, FigureColor());
    writer.RectOutline(rect, FigureLine());
  };

  box(-0.19f, 0.0f, -0.02f, 0.85f);
  box(0.02f, 0.0f, 0.19f, 0.85f);
  box(-0.19f, 0.85f, 0.19f, 1.0f);
  box(-0.21f, 1.0f, 0.21f, 1.5f);
  box(-0.31f, 0.85f, -0.21f, 1.48f);
  box(0.21f, 0.85f, 0.31f, 1.48f);
  box(-0.06f, 1.5f, 0.06f, 1.56f);
  writer.Circle(plVec2(X(0.0f), Y(1.62f)), X(0.12f) - X(0.0f), FigureColor(), FigureLine(), 1.0f);

  // a metre for scale
  writer.Line(plVec2(w - 24.0f, Y(1.3f)), plVec2(w - 24.0f, Y(0.3f)), Border());
  PutText(writer, w - 28.0f, (Y(1.3f) + Y(0.3f)) * 0.5f, "1 m", Dim(), s_uiTiny, plUiTextHAlign::Right);

  static const char* s_StateNames[] = {"Idle", "Walk", "Sprint", "Crouch", "Slide", "Jump", "Fall", "Ladder", "Mantle"};
  PutText(writer, 10.0f, 15.0f, Fmt("Target {} m \xC2\xB7 {} \xC2\xB7 {} \xC2\xB7 {}", plArgF(fDistance, fDistance < 2.0f ? 1 : 0), m_Range.m_bAiming ? "aiming" : "hip", s_StateNames[m_Range.m_Movement], m_sFireModeName), Muted(), s_uiNormal);
  PutText(writer, 10.0f, 31.0f, Fmt("1\xC2\xB0 = {} m here", plArgF(plMath::Tan(plAngle::MakeFromDegree(1.0f)) * fDistance, 2)), Dim(), s_uiSmall);

  if (!m_bHasResult)
  {
    PutText(writer, ox, h - 30.0f, "Press Fire magazine", Dim(), s_uiNormal, plUiTextHAlign::Center);
    writer.PopClip();
    Publish(writer, s_szRange);
    return;
  }

  const float fElapsed = m_fElapsed;
  const plFpsProjectileFireMode* pProjectile = plDynamicCast<const plFpsProjectileFireMode*>(m_pWeapon->m_pFireMode);

  // explosion radius around each landed projectile
  if (pProjectile != nullptr && pProjectile->m_fExplosionRadius > 0.0f)
  {
    const float fRadius = Degrees(pProjectile->m_fExplosionRadius, fDistance) * K;
    for (const auto& shot : m_Result.m_Shots)
    {
      if (shot.m_fTime > fElapsed)
        continue;

      const plVec2 p = P(shot.m_vDegrees);
      writer.Circle(p, fRadius, WithAlpha(GameplayColor(), 26), WithAlpha(GameplayColor(), 128), 1.0f);
      PutText(writer, p.x + 8.0f, p.y - 8.0f, Fmt("ExplosionRadius {} m", plArgF(pProjectile->m_fExplosionRadius, 0)), GameplayColor(), s_uiSmall);
    }
  }

  // where the aim went, shot by shot
  plHybridArray<plVec2, 64> aimPath;
  const plFpsWeaponLab::RangeAim* pCurrentAim = nullptr;
  plUInt32 uiFired = 0;
  for (const auto& aim : m_Result.m_Aims)
  {
    if (aim.m_fTime > fElapsed)
      break;

    aimPath.PushBack(P(aim.m_vDegrees));
    pCurrentAim = &aim;
    ++uiFired;
  }

  if (aimPath.GetCount() > 1)
    writer.Polyline(plUiPoints(aimPath), plColorGammaUB(180, 180, 188, 90), 1.0f, 3.0f, 3.0f);

  // impacts: head white, other zones in the weapon colour, misses grey
  const float fDot = plFpsWeaponLab::GetPellets(*m_pWeapon) > 1 ? 2.0f : 3.0f;
  for (const auto& shot : m_Result.m_Shots)
  {
    if (shot.m_fTime > fElapsed)
      continue;

    const plVec2 p = P(shot.m_vDegrees);

    if (!shot.m_bOnTarget)
      writer.Circle(p, fDot, plColorGammaUB(0x6A, 0x6A, 0x72));
    else if (shot.m_Zone == plFpsHitZone::Head)
      writer.Circle(p, fDot, White(), GameplayColor(), 1.5f);
    else
      writer.Circle(p, fDot, GameplayColor());
  }

  // the crosshair: the aim of the last shot and its spread cone
  if (pCurrentAim != nullptr)
  {
    const plVec2 c = P(pCurrentAim->m_vDegrees);
    const float r = plMath::Max(3.0f, pCurrentAim->m_fSpread * K);
    const plColorGammaUB cross(231, 231, 234, 190);
    writer.Circle(c, r, Transparent(), cross, 1.0f);
    writer.Line(plVec2(c.x - r - 6.0f, c.y), plVec2(c.x - r + 2.0f, c.y), cross);
    writer.Line(plVec2(c.x + r - 2.0f, c.y), plVec2(c.x + r + 6.0f, c.y), cross);
    writer.Line(plVec2(c.x, c.y + r - 2.0f), plVec2(c.x, c.y + r + 6.0f), cross);
  }

  if (m_Result.m_iKillShot >= 0 && m_Result.m_fKillTime <= fElapsed)
    PutText(writer, 10.0f, h - 13.0f, Fmt("KILL \xC2\xB7 shot {} \xC2\xB7 {} s", m_Result.m_iKillShot + 1, plArgF(m_Result.m_fKillTime, 2)), White(), s_uiNormal);

  if (!m_Result.m_sNote.IsEmpty())
    PutText(writer, ox, h - 40.0f, m_Result.m_sNote, BadColor(), s_uiNormal, plUiTextHAlign::Center);

  // ADS Zoom FOV preview frame + fire-mode & alt-fire badge (Phase 5B)
  {
    const float fAimScale = plMath::Clamp(m_pWeapon->m_fAimFovScale, 0.1f, 1.5f);
    const float fBaseVFov = plFpsHudComponent::ComputeVerticalFovFromHorizontal(90.0f, 16.0f / 9.0f);
    const float fAdsVFov = fBaseVFov * fAimScale;

    if (fAimScale < 0.99f)
    {
      const float fw = w * fAimScale;
      const float fh = h * fAimScale;
      const plRectFloat adsRect((w - fw) * 0.5f, (h - fh) * 0.5f, fw, fh);
      const plVec2 adsBox[] = {plVec2(adsRect.x, adsRect.y), plVec2(adsRect.Right(), adsRect.y), plVec2(adsRect.Right(), adsRect.Bottom()), plVec2(adsRect.x, adsRect.Bottom()), plVec2(adsRect.x, adsRect.y)};
      writer.Polyline(plUiPoints(adsBox), WithAlpha(Accent(), 95), 1.0f, 4.0f, 3.0f);
    }

    plStringBuilder sModes;
    if (m_pWeapon->m_AllowedTriggerModes.IsSet(plFpsTriggerModeFlags::Automatic) || m_pWeapon->m_TriggerMode == plFpsTriggerMode::Automatic)
      sModes.AppendWithSeparator("/", "AUTO");
    if (m_pWeapon->m_AllowedTriggerModes.IsSet(plFpsTriggerModeFlags::Burst) || m_pWeapon->m_TriggerMode == plFpsTriggerMode::Burst)
      sModes.AppendWithSeparator("/", "BURST");
    if (m_pWeapon->m_AllowedTriggerModes.IsSet(plFpsTriggerModeFlags::SemiAuto) || m_pWeapon->m_TriggerMode == plFpsTriggerMode::SemiAuto)
      sModes.AppendWithSeparator("/", "SEMI");
    if (sModes.IsEmpty())
      sModes = "SINGLE";
    if (m_pWeapon->m_pAltFireMode != nullptr)
      sModes.Append(" + ALT");

    const plString sZoom = Fmt("ADS {}x ({}\xC2\xB0 vFOV \xC2\xB7 look {}x \xC2\xB7 {} s)  \xC2\xB7  {}",
      plArgF(1.0f / fAimScale, 2), plArgF(fAdsVFov, 1), plArgF(m_pWeapon->m_fAimLookScale, 2),
      plArgF(m_pWeapon->m_AimTime.GetSeconds(), 2), sModes);
    PutText(writer, 10.0f, h - 29.0f, sZoom, Dim(), s_uiTiny);
  }

  // rounds left in the magazine, or swings made
  const plUInt32 uiMagazine = plFpsWeaponLab::GetShotsPerMagazine(*m_pWeapon);
  const plString sAmmo = uiMagazine > 0 ? Fmt("{} / {}", uiMagazine - plMath::Min(uiFired, uiMagazine), uiMagazine) : Fmt("{} swings", uiFired);
  writer.Text(plRectFloat(w - 212.0f, h - 24.0f, 200.0f, 22.0f), sAmmo, Foreground(), plEditorUi::FontSize + 3, plUiTextHAlign::Right, plUiTextVAlign::Center, true);

  writer.PopClip();
  Publish(writer, s_szRange);
}

//////////////////////////////////////////////////////////////////////////
// recoil pattern

plVec2 plFpsWeaponEditorView::GetRecoilOrigin(const plRectFloat& canvas) const
{
  return plVec2(canvas.width * 0.5f, canvas.height - 30.0f);
}

void plFpsWeaponEditorView::DrawRecoil()
{
  using namespace plEditorUi;

  const plRectFloat canvas = GetCanvasRect(s_szRecoil);
  if (canvas.width <= 0.0f || m_pWeapon == nullptr)
    return;

  const float w = canvas.width;
  const float h = canvas.height;
  const plVec2 o = GetRecoilOrigin(canvas);

  // the pattern's points, then the repeats of its last entry up to a full magazine
  const plUInt32 uiEntries = m_pWeapon->m_RecoilPattern.GetCount();
  const plUInt32 uiShots = plMath::Max(plFpsWeaponLab::GetShotsPerMagazine(*m_pWeapon), uiEntries);
  plDynamicArray<plVec2> path;
  plFpsWeaponLab::ComputeRecoilPath(*m_pWeapon, uiShots, path);

  // the scale fits the whole magazine; it stays while a point is dragged, so the point stays under the pointer
  if (!m_bRecoilDrag)
  {
    float fMaxY = 1.0f;
    float fMaxX = 1.0f;
    for (const plVec2& p : path)
    {
      fMaxY = plMath::Max(fMaxY, p.y);
      fMaxX = plMath::Max(fMaxX, plMath::Abs(p.x));
    }

    const float fMaxScale = 48.0f * plMath::Max(1.0f, plMath::Min(w / s_fDesignWidth, h / s_fDesignHeight));
    m_fRecoilPixelsPerDegree = plMath::Max(4.0f, plMath::Min(fMaxScale, (o.y - 40.0f) / fMaxY, (w * 0.5f - 60.0f) / fMaxX));
  }

  const float K = m_fRecoilPixelsPerDegree;
  auto P = [&](const plVec2& v)
  { return plVec2(o.x + v.x * K, o.y - v.y * K); };

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, w, h));
  writer.Rect(plRectFloat(0, 0, w, h), StageColor());

  // a degree grid
  const plInt32 iLabelStep = K >= 20.0f ? 1 : (K >= 8.0f ? 2 : 5);
  for (plInt32 d = -60; d <= 80; ++d)
  {
    const float x = o.x + d * K;
    const float y = o.y - d * K;

    if (x >= 0.0f && x <= w && (K >= 6.0f || d % 5 == 0))
      writer.Line(plVec2(x, 0), plVec2(x, h), GridColor());

    if (y >= 0.0f && y <= h && (K >= 6.0f || d % 5 == 0))
    {
      writer.Line(plVec2(0, y), plVec2(w, y), GridColor());

      // the title line keeps its row free
      if (d > 0 && y > 30.0f && d % iLabelStep == 0)
        PutText(writer, 6.0f, y + 1.0f, Fmt("{}\xC2\xB0", d), Dim(), s_uiTiny);
    }
  }

  writer.Line(plVec2(o.x, 0), plVec2(o.x, h), Border());

  // the repeats of the last entry
  if (path.GetCount() > uiEntries && uiEntries > 0)
  {
    plHybridArray<plVec2, 64> ghost;
    ghost.PushBack(P(path[uiEntries - 1]));
    for (plUInt32 i = uiEntries; i < path.GetCount(); ++i)
      ghost.PushBack(P(path[i]));

    writer.Polyline(plUiPoints(ghost), WithAlpha(GameplayColor(), 115), 1.0f, 4.0f, 4.0f);

    for (plUInt32 i = 1; i < ghost.GetCount(); ++i)
      writer.Circle(ghost[i], 2.5f, Transparent(), WithAlpha(GameplayColor(), 150), 1.0f);

    const plVec2 e = ghost.PeekBack();
    PutText(writer, plMath::Min(e.x + 8.0f, w - 230.0f), plMath::Max(14.0f, e.y), Fmt("last entry repeats x{} (shots {}-{})", path.GetCount() - uiEntries, uiEntries + 1, path.GetCount()), GameplayColor(), s_uiSmall);
  }

  // the pattern itself
  plHybridArray<plVec2, 64> line;
  line.PushBack(o);
  for (plUInt32 i = 0; i < uiEntries; ++i)
    line.PushBack(P(path[i]));

  if (line.GetCount() > 1)
    writer.Polyline(plUiPoints(line), GameplayColor(), 2.0f);

  writer.Circle(o, 3.0f, Dim());
  PutText(writer, o.x + 6.0f, o.y + 11.0f, "aim", Dim(), s_uiSmall);

  for (plUInt32 i = 0; i < uiEntries; ++i)
  {
    const plVec2 p = P(path[i]);
    writer.Circle(p, 5.0f, GameplayColor());

    if (i == m_uiSelectedEntry)
      writer.Circle(p, 9.0f, Transparent(), Accent(), 2.0f);

    PutText(writer, p.x + 8.0f, p.y - 9.0f, Fmt("{}", i + 1), Muted(), s_uiTiny);
  }

  PutText(writer, 10.0f, 15.0f, "Camera kick per shot, degrees (x right, y up) \xC2\xB7 drag a point", Muted(), s_uiNormal);

  writer.PopClip();
  Publish(writer, s_szRecoil);

  // where a magazine ends up
  const plVec2 vEnd = path.IsEmpty() ? plVec2::MakeZero() : path.PeekBack();
  SetBoundText(s_szStat, Fmt("{} entries \xC2\xB7 after {} shots: {}\xC2\xB0 up, {}\xC2\xB0 {} \xC2\xB7 RecoilScale {}", uiEntries, path.GetCount(), plArgF(vEnd.y, 1), plArgF(plMath::Abs(vEnd.x), 1), vEnd.x < 0.0f ? "left" : "right", plArgF(m_pWeapon->m_fRecoilScale, 2)));
}

void plFpsWeaponEditorView::UpdateRecoilFields()
{
  if (m_uiSelectedEntry >= m_pWeapon->m_RecoilPattern.GetCount())
    return;

  const plVec2 vEntry = m_pWeapon->m_RecoilPattern[m_uiSelectedEntry];
  SetNumberField("Recoil.X", vEntry.x, 2);
  SetNumberField("Recoil.Y", vEntry.y, 2);
}

void plFpsWeaponEditorView::SetRecoilEntry(bool bX, const plString& sText)
{
  double fValue = 0.0;
  if (m_pWeapon == nullptr || !ParseNumber(sText, fValue) || m_uiSelectedEntry >= m_pWeapon->m_RecoilPattern.GetCount())
    return;

  plVec2 vEntry = m_pWeapon->m_RecoilPattern[m_uiSelectedEntry];
  (bX ? vEntry.x : vEntry.y) = static_cast<float>(fValue);
  SetDataArrayValue("RecoilPattern", m_uiSelectedEntry, vEntry, "Change Recoil Entry");
}

void plFpsWeaponEditorView::AddRecoilEntry()
{
  if (m_pWeapon == nullptr)
    return;

  const plUInt32 uiCount = m_pWeapon->m_RecoilPattern.GetCount();
  const plVec2 vEntry = uiCount > 0 ? m_pWeapon->m_RecoilPattern[uiCount - 1] : plVec2(0.0f, 0.3f);

  InsertDataArrayValue("RecoilPattern", uiCount, vEntry, "Add Recoil Entry");
  m_uiSelectedEntry = uiCount;
  Invalidate();
}

void plFpsWeaponEditorView::RemoveRecoilEntry()
{
  if (m_pWeapon == nullptr || m_pWeapon->m_RecoilPattern.GetCount() <= 1)
    return;

  RemoveDataArrayValue("RecoilPattern", m_uiSelectedEntry, "Remove Recoil Entry");
  m_uiSelectedEntry = m_uiSelectedEntry > 0 ? m_uiSelectedEntry - 1 : 0;
  Invalidate();
}

//////////////////////////////////////////////////////////////////////////
// falloff

bool plFpsWeaponEditorView::UsesFalloff() const
{
  if (m_pWeapon == nullptr || plFpsWeaponLab::IsMelee(*m_pWeapon))
    return false;

  if (m_pDamageType != nullptr && !m_pDamageType->m_bUsesFalloff)
    return false;

  return m_pWeapon->m_fFalloffEnd > m_pWeapon->m_fFalloffStart;
}

float plFpsWeaponEditorView::GetFalloffRange() const
{
  // stays while a handle is dragged, so the handle stays under the pointer
  if (m_iFalloffHandle >= 0)
    return m_fFalloffFrozenRange;

  const float fEnd = m_pWeapon != nullptr && m_pWeapon->m_fFalloffEnd > 0.0f ? m_pWeapon->m_fFalloffEnd : 40.0f;
  return plMath::Clamp(plMath::Ceil(fEnd * 1.4f / 10.0f) * 10.0f, 60.0f, 100.0f);
}

plVec2 plFpsWeaponEditorView::FalloffToCanvas(const plRectFloat& canvas, float fDistance, float fDamage) const
{
  const float fMaxDamage = plMath::Max(m_pWeapon->m_fDamage, 1.0f) * 1.18f;
  return plVec2(s_fChartLeft + fDistance / GetFalloffRange() * (canvas.width - s_fChartLeft - s_fChartRight), canvas.height - s_fChartBottom - fDamage / fMaxDamage * (canvas.height - s_fChartTop - s_fChartBottom));
}

void plFpsWeaponEditorView::DrawFalloff()
{
  using namespace plEditorUi;

  const plRectFloat canvas = GetCanvasRect(s_szFalloff);
  if (canvas.width <= 0.0f || m_pWeapon == nullptr)
    return;

  const plFpsWeaponData& weapon = *m_pWeapon;
  const float w = canvas.width;
  const float h = canvas.height;
  const float fRange = GetFalloffRange();
  const float fBottom = h - s_fChartBottom;
  auto X = [&](float d)
  { return FalloffToCanvas(canvas, d, 0.0f).x; };
  auto Y = [&](float v)
  { return FalloffToCanvas(canvas, 0.0f, v).y; };
  auto damageAt = [&](float d, plFpsHitZone::Enum zone)
  { return plFpsDamage::Compute(plFpsWeaponLab::MakeDamageInput(weapon, GetDamageType(), d, zone, 0.0f)).m_fTotal; };

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, w, h));
  writer.Rect(plRectFloat(0, 0, w, h), StageColor());

  // bands of equal hits to kill 100 hp with body hits
  {
    plUInt32 uiBand = 0;
    float fBandStart = 0.0f;
    plUInt32 uiHits = plFpsDamage::ComputeHitsToKill(plFpsWeaponLab::MakeDamageInput(weapon, GetDamageType(), 0.0f, plFpsHitZone::Torso, 0.0f), 100.0f);

    auto band = [&](float fFrom, float fTo, plUInt32 uiCount)
    {
      const float x0 = X(fFrom);
      const float x1 = X(fTo);
      writer.Rect(plRectFloat(x0, s_fChartTop, x1 - x0, fBottom - s_fChartTop), (uiBand++ % 2) ? plColorGammaUB(0x14, 0x14, 0x17) : plColorGammaUB(0x18, 0x18, 0x1C));

      if (x1 - x0 > 34.0f && uiCount < 999)
        PutText(writer, (x0 + x1) * 0.5f, s_fChartTop + 12.0f, Fmt("{} {}", uiCount, uiCount == 1 ? "hit" : "hits"), Dim(), s_uiTiny, plUiTextHAlign::Center);
    };

    for (float d = 0.5f; d <= fRange + 0.001f; d += 0.5f)
    {
      const plUInt32 uiNow = plFpsDamage::ComputeHitsToKill(plFpsWeaponLab::MakeDamageInput(weapon, GetDamageType(), d, plFpsHitZone::Torso, 0.0f), 100.0f);
      if (uiNow != uiHits)
      {
        band(fBandStart, d, uiHits);
        fBandStart = d;
        uiHits = uiNow;
      }
    }

    band(fBandStart, fRange, uiHits);
  }

  // axes
  writer.Line(plVec2(s_fChartLeft, s_fChartTop), plVec2(s_fChartLeft, fBottom), Line());
  writer.Line(plVec2(s_fChartLeft, fBottom), plVec2(w - s_fChartRight, fBottom), Line());

  for (float d = 0.0f; d <= fRange + 0.001f; d += 10.0f)
    PutText(writer, X(d), fBottom + 13.0f, Fmt("{} m", plArgF(d, 0)), Dim(), s_uiTiny, plUiTextHAlign::Center);

  const float fStep = weapon.m_fDamage > 60.0f ? 20.0f : 10.0f;
  for (float v = 0.0f; v <= weapon.m_fDamage * 1.1f; v += fStep)
    PutText(writer, s_fChartLeft - 6.0f, Y(v), Fmt("{}", plArgF(v, 0)), Dim(), s_uiTiny, plUiTextHAlign::Right);

  PutText(writer, s_fChartLeft, 11.0f, "Damage per hit (body) \xC2\xB7 bands: hits to kill 100 hp", Muted(), s_uiNormal);

  // the curves: body solid, legs dashed
  const bool bZones = m_pDamageType == nullptr || m_pDamageType->m_bUsesHitZones;
  auto curve = [&](plFpsHitZone::Enum zone, const plColorGammaUB& color, bool bDashed)
  {
    plHybridArray<plVec2, 256> points;
    for (float d = 0.0f; d <= fRange + 0.001f; d += 0.5f)
      points.PushBack(plVec2(X(d), plMath::Max(s_fChartTop - 8.0f, Y(damageAt(d, zone)))));

    writer.Polyline(plUiPoints(points), color, bDashed ? 1.0f : 2.0f, bDashed ? 3.0f : 0.0f, bDashed ? 4.0f : 0.0f);
  };

  curve(plFpsHitZone::Torso, GameplayColor(), false);

  if (bZones && !plFpsWeaponLab::IsProjectile(weapon))
  {
    curve(plFpsHitZone::Leg, WithAlpha(GameplayColor(), 115), true);
    PutText(writer, w - s_fChartRight - 4.0f, Y(damageAt(fRange, plFpsHitZone::Leg)) - 7.0f, "Leg x0.7", Dim(), s_uiTiny, plUiTextHAlign::Right);
  }

  // the handles
  if (UsesFalloff())
  {
    const plVec2 handles[] = {
      FalloffToCanvas(canvas, weapon.m_fFalloffStart, weapon.m_fDamage),
      FalloffToCanvas(canvas, weapon.m_fFalloffEnd, weapon.m_fDamage * weapon.m_fMinDamagePercent / 100.0f),
    };

    for (plUInt32 i = 0; i < 2; ++i)
    {
      const plVec2 p = handles[i];
      writer.Line(p, plVec2(p.x, fBottom), WithAlpha(White(), 38));
      writer.Circle(p, 6.0f, White());

      if (m_iFalloffHandle == static_cast<plInt32>(i))
        writer.Circle(p, 10.0f, Transparent(), Accent(), 2.0f);
    }

    PutText(writer, handles[0].x + 8.0f, handles[0].y - 11.0f, Fmt("FalloffStart {} m", plArgF(weapon.m_fFalloffStart, 1)), Foreground(), s_uiSmall);
    PutText(writer, handles[1].x - 8.0f, handles[1].y - 11.0f, Fmt("FalloffEnd \xC2\xB7 MinDamagePercent {} m \xC2\xB7 {}%", plArgF(weapon.m_fFalloffEnd, 1), plArgF(weapon.m_fMinDamagePercent, 0)), Foreground(), s_uiSmall, plUiTextHAlign::Right);
  }
  else
  {
    plStringBuilder sWhy;
    if (plFpsWeaponLab::IsMelee(weapon))
      sWhy.SetFormat("Melee: Range {} m, no distance falloff", plArgF(plFpsWeaponLab::GetReach(weapon), 1));
    else if (m_pDamageType != nullptr && !m_pDamageType->m_bUsesFalloff)
      sWhy = "This damage type ignores falloff (DamageType \xC2\xB7 UsesFalloff off)";
    else
      sWhy = "No falloff: FalloffEnd is not after FalloffStart";

    PutText(writer, (s_fChartLeft + w) * 0.5f, Y(weapon.m_fDamage) + 22.0f, sWhy, Muted(), s_uiNormal, plUiTextHAlign::Center);
  }

  // the probe distance
  const float fProbe = plMath::Min(m_fFalloffDistance, fRange);
  const float xProbe = X(fProbe);
  writer.Line(plVec2(xProbe, s_fChartTop), plVec2(xProbe, fBottom), Foreground(), 1.0f, 2.0f, 3.0f);
  writer.Circle(plVec2(xProbe, Y(damageAt(fProbe, plFpsHitZone::Torso))), 3.5f, Foreground());

  // Bullet penetration depth & retained-damage overlay (Phase 5B)
  if (const auto* pHitscan = plDynamicCast<const plFpsHitscanFireMode*>(weapon.m_pFireMode))
  {
    if (pHitscan->m_uiMaxPenetrations > 0)
    {
      plStringBuilder sPen;
      sPen.SetFormat("Penetration: {} wall{} (power {})", pHitscan->m_uiMaxPenetrations,
        pHitscan->m_uiMaxPenetrations == 1 ? "" : "s", plArgF(pHitscan->m_fPenetrationPower, 1));
      const float fProbeDmg = damageAt(fProbe, plFpsHitZone::Torso);
      for (plUInt32 uiDepth = 1; uiDepth <= plMath::Min<plUInt32>(pHitscan->m_uiMaxPenetrations, 4u); ++uiDepth)
      {
        const float fRetained = plFpsHitscanFireMode::ComputePenetratedDamage(fProbeDmg, pHitscan->m_fPenetrationDamageRetention, uiDepth);
        sPen.AppendFormat("  \xC2\xB7  #{} {} dmg", uiDepth, plArgF(fRetained, 1));
        const float yPen = Y(fRetained);
        writer.Circle(plVec2(xProbe + uiDepth * 7.0f, yPen), 2.5f, WithAlpha(Accent(), 200));
      }
      PutText(writer, s_fChartLeft, s_fChartTop + 12.0f, sPen, Accent(), s_uiTiny);
    }
  }

  writer.PopClip();
  Publish(writer, s_szFalloff);

  // the readouts
  auto ttk = [&](plFpsHitZone::Enum zone, float fArmor) -> plString
  {
    const plFpsWeaponLab::TimeToKill t = plFpsWeaponLab::ComputeTimeToKill(weapon, GetDamageType(), m_fFalloffDistance, zone, 100.0f, fArmor);
    if (!t.m_bValid)
      return "out of range";

    return Fmt("{} \xC2\xB7 {} s", t.m_uiHits, plArgF(t.m_fSeconds, 2));
  };

  const plString sDistance = Fmt("{} m", plArgF(m_fFalloffDistance, 0));
  SetBoundText("Falloff.DistanceText", sDistance);
  SetBoundText("Falloff.Label0", Fmt("Damage per hit at {}", sDistance));
  SetBoundText("Falloff.Value0", Fmt("{}", plArgF(damageAt(m_fFalloffDistance, plFpsHitZone::Torso), 1)));
  SetBoundText("Falloff.Label1", "Body vs 100 hp");
  SetBoundText("Falloff.Value1", ttk(plFpsHitZone::Torso, 0.0f));
  SetBoundText("Falloff.Label2", "Body vs 100 hp + 50 armour");
  SetBoundText("Falloff.Value2", ttk(plFpsHitZone::Torso, 50.0f));
  SetBoundText("Falloff.Label3", "Head vs 100 hp");
  SetBoundText("Falloff.Value3", ttk(plFpsHitZone::Head, 0.0f));
}

//////////////////////////////////////////////////////////////////////////
// compare

void plFpsWeaponEditorView::LoadCompared(plUInt32 uiSide)
{
  m_pCompared[uiSide].Clear();
  m_pComparedDamageType[uiSide].Clear();
  m_sComparedName[uiSide].Clear();

  if (!m_Compared[uiSide].IsValid())
    return;

  for (const Entry& entry : m_Weapons)
  {
    if (entry.m_Guid == m_Compared[uiSide])
      m_sComparedName[uiSide] = entry.m_sName;
  }

  // this document's weapon is drawn from the live data
  if (GetDocument() != nullptr && m_Compared[uiSide] == GetDocument()->GetGuid())
    return;

  plStringBuilder sGuid;
  plConversionUtils::ToString(m_Compared[uiSide], sGuid);

  plUniquePtr<plFpsWeaponData> pWeapon = PL_DEFAULT_NEW(plFpsWeaponData);
  if (!ReadAsset(sGuid, plGetStaticRTTI<plFpsWeaponData>(), pWeapon.Borrow()))
    return;

  m_pCompared[uiSide] = std::move(pWeapon);

  plUniquePtr<plFpsDamageType> pType = PL_DEFAULT_NEW(plFpsDamageType);
  if (ReadAsset(m_pCompared[uiSide]->m_sDamageType, plGetStaticRTTI<plFpsDamageType>(), pType.Borrow()))
    m_pComparedDamageType[uiSide] = std::move(pType);
}

void plFpsWeaponEditorView::DrawCompare()
{
  using namespace plEditorUi;

  const plRectFloat canvas = GetCanvasRect(s_szCompare);
  if (canvas.width <= 0.0f || m_pWeapon == nullptr)
    return;

  const float w = canvas.width;
  const float h = canvas.height;
  const float fBottom = h - s_fChartBottom;
  const float fArmor = m_bCompareArmor ? 50.0f : 0.0f;
  constexpr float fStep = 0.5f;
  const plUInt32 uiSamples = static_cast<plUInt32>(s_fCompareRange / fStep) + 1;

  // the two weapons: this document's live data, or a weapon read from the project
  const plFpsWeaponData* weapons[2] = {};
  const plFpsDamageType* types[2] = {};
  plString names[2];
  for (plUInt32 k = 0; k < 2; ++k)
  {
    const bool bOwn = GetDocument() != nullptr && m_Compared[k] == GetDocument()->GetGuid();
    weapons[k] = bOwn ? m_pWeapon.Borrow() : m_pCompared[k].Borrow();
    types[k] = bOwn ? GetDamageType() : m_pComparedDamageType[k].Borrow();
    names[k] = bOwn ? GetWeaponName() : m_sComparedName[k];
  }

  // time to kill of both weapons every half metre
  plDynamicArray<plFpsWeaponLab::TimeToKill> curves[2];
  float fMaxSeconds = 0.25f;
  for (plUInt32 k = 0; k < 2; ++k)
  {
    if (weapons[k] == nullptr)
      continue;

    curves[k].SetCount(uiSamples);
    for (plUInt32 i = 0; i < uiSamples; ++i)
    {
      curves[k][i] = plFpsWeaponLab::ComputeTimeToKill(*weapons[k], types[k], i * fStep, m_CompareZone, 100.0f, fArmor);
      if (curves[k][i].m_bValid)
        fMaxSeconds = plMath::Max(fMaxSeconds, curves[k][i].m_fSeconds);
    }
  }

  const float fTop = plMath::Max(0.25f, plMath::Ceil(fMaxSeconds * 4.0f + 0.5f) / 4.0f);
  auto X = [&](float d)
  { return s_fChartLeft + d / s_fCompareRange * (w - s_fChartLeft - s_fChartRight); };
  auto Y = [&](float t)
  { return fBottom - t / fTop * (fBottom - s_fChartTop); };

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, w, h));
  writer.Rect(plRectFloat(0, 0, w, h), StageColor());

  // which one is faster where; -1 for neither
  auto winner = [&](plUInt32 i) -> plInt32
  {
    const bool bA = !curves[0].IsEmpty() && curves[0][i].m_bValid;
    const bool bB = !curves[1].IsEmpty() && curves[1][i].m_bValid;

    if (bA && (!bB || curves[0][i].m_fSeconds < curves[1][i].m_fSeconds - 0.000001f))
      return 0;
    if (bB && (!bA || curves[1][i].m_fSeconds < curves[0][i].m_fSeconds - 0.000001f))
      return 1;
    return -1;
  };

  // a faint tint where each weapon kills faster, one band per run of samples
  if (!curves[0].IsEmpty() && !curves[1].IsEmpty())
  {
    const plColorGammaUB tints[2] = {Mix(StageColor(), GameplayColor(), 0.07f), Mix(StageColor(), OtherColor(), 0.05f)};
    plUInt32 uiStart = 0;
    for (plUInt32 i = 1; i <= uiSamples; ++i)
    {
      if (i < uiSamples && winner(i) == winner(uiStart))
        continue;

      const plInt32 iWin = winner(uiStart);
      if (iWin >= 0)
      {
        const float x0 = X(uiStart * fStep);
        const float x1 = X(plMath::Min((i - 1) * fStep + fStep, s_fCompareRange));
        writer.Rect(plRectFloat(x0, s_fChartTop, x1 - x0, fBottom - s_fChartTop), tints[iWin]);
      }

      uiStart = i;
    }
  }

  const float fGridStep = fTop > 2.0f ? (fTop > 6.0f ? 2.0f : 0.5f) : 0.25f;
  for (float t = 0.0f; t <= fTop + 0.001f; t += fGridStep)
  {
    writer.Line(plVec2(s_fChartLeft, Y(t)), plVec2(w - s_fChartRight, Y(t)), GridColor());
    PutText(writer, s_fChartLeft - 6.0f, Y(t), Fmt("{} s", plArgF(t, 2)), Dim(), s_uiTiny, plUiTextHAlign::Right);
  }

  for (float d = 0.0f; d <= s_fCompareRange + 0.001f; d += 10.0f)
    PutText(writer, X(d), fBottom + 13.0f, Fmt("{} m", plArgF(d, 0)), Dim(), s_uiTiny, plUiTextHAlign::Center);

  static const char* s_ZoneNames[] = {"Body", "Head", "Torso", "Stomach", "Arm", "Leg"};
  PutText(writer, s_fChartLeft, 11.0f, Fmt("Time to kill by distance \xC2\xB7 {} \xC2\xB7 {}", s_ZoneNames[m_CompareZone], m_bCompareArmor ? "100 hp + 50 armour" : "100 hp"), Muted(), s_uiNormal);

  const plColorGammaUB colors[2] = {GameplayColor(), OtherColor()};
  for (plUInt32 k = 0; k < 2; ++k)
  {
    // breaks where the weapon cannot kill (out of reach)
    plHybridArray<plVec2, 128> run;
    auto flush = [&]()
    {
      if (run.GetCount() > 1)
        writer.Polyline(plUiPoints(run), colors[k], 2.0f, k == 1 ? 6.0f : 0.0f, k == 1 ? 3.0f : 0.0f);
      run.Clear();
    };

    for (plUInt32 i = 0; i < curves[k].GetCount(); ++i)
    {
      if (!curves[k][i].m_bValid)
      {
        flush();
        continue;
      }

      run.PushBack(plVec2(X(i * fStep), Y(curves[k][i].m_fSeconds)));
    }

    flush();
  }

  // the legend
  for (plUInt32 k = 0; k < 2; ++k)
  {
    if (weapons[k] == nullptr)
      continue;

    writer.Rect(plRectFloat(w - 150.0f, 30.0f + k * 16.0f, 14.0f, 3.0f), colors[k]);
    PutText(writer, w - 130.0f, 31.0f + k * 16.0f, names[k], Foreground(), s_uiSmall);
  }

  if (weapons[1] == nullptr)
    PutText(writer, (s_fChartLeft + w) * 0.5f, h * 0.5f, m_Weapons.GetCount() < 2 ? "No other FPS Weapon in the project to compare with" : "Pick weapon B below", Dim(), s_uiNormal, plUiTextHAlign::Center);

  writer.PopClip();
  Publish(writer, s_szCompare);

  // "Pump Shotgun faster 0-12.5 m · Assault Rifle faster 13-60 m"
  plStringBuilder sStat;
  if (weapons[0] != nullptr && weapons[1] != nullptr)
  {
    plInt32 iCurrent = -2;
    float fStart = 0.0f;
    float fLast = 0.0f;

    auto close = [&]()
    {
      if (iCurrent < 0)
        return;

      if (!sStat.IsEmpty())
        sStat.Append(" \xC2\xB7 ");

      sStat.AppendFormat("{} faster {}-{} m", names[iCurrent], plArgF(fStart, plMath::Fraction(fStart) > 0.0f ? 1 : 0), plArgF(fLast, plMath::Fraction(fLast) > 0.0f ? 1 : 0));
    };

    for (plUInt32 i = 0; i < uiSamples; ++i)
    {
      const plInt32 iWin = winner(i);
      const float fDistance = i * fStep;
      if (iWin != iCurrent)
      {
        close();
        iCurrent = iWin;
        fStart = fDistance;
      }

      fLast = fDistance;
    }

    close();

    if (sStat.IsEmpty())
      sStat = "Both kill equally fast";

    sStat.Append(" \xC2\xB7 all pellets assumed to hit");
  }

  SetBoundText(s_szStat, sStat);
}

//////////////////////////////////////////////////////////////////////////
// pointer

void plFpsWeaponEditorView::OnCanvasPointer(plStringView sCanvas, const plEditorUiPointerEvent& e, const plVec2& vLocal)
{
  using Type = plEditorUiPointerEvent::Type;

  if (m_pWeapon == nullptr)
    return;

  const bool bPress = e.m_Type == Type::Press && e.m_Button == plEditorUiPointerEvent::Button::Left;
  const bool bMove = e.m_Type == Type::Move || e.m_Type == Type::DragStart || e.m_Type == Type::DragMove;
  const bool bEnd = e.m_Type == Type::Release || e.m_Type == Type::Drop || e.m_Type == Type::DragCancel;

  if (sCanvas == s_szRecoil)
  {
    const plRectFloat canvas = GetCanvasRect(s_szRecoil);
    const plVec2 o = GetRecoilOrigin(canvas);
    const float K = m_fRecoilPixelsPerDegree;

    if (bPress)
    {
      plDynamicArray<plVec2> path;
      plFpsWeaponLab::ComputeRecoilPath(*m_pWeapon, m_pWeapon->m_RecoilPattern.GetCount(), path);

      plInt32 iBest = -1;
      float fBest = s_fHandleSlack;
      for (plUInt32 i = 0; i < m_pWeapon->m_RecoilPattern.GetCount(); ++i)
      {
        const float fDist = (plVec2(o.x + path[i].x * K, o.y - path[i].y * K) - vLocal).GetLength();
        if (fDist < fBest)
        {
          fBest = fDist;
          iBest = static_cast<plInt32>(i);
        }
      }

      if (iBest >= 0)
      {
        m_uiSelectedEntry = static_cast<plUInt32>(iBest);
        m_bRecoilDrag = true;
        BeginDataDrag("Move Recoil Point");
        Invalidate();
      }

      RequestRefresh();
      return;
    }

    if (bMove && m_bRecoilDrag)
    {
      // the pointer in pattern degrees, before RecoilScale
      const float fScale = m_pWeapon->m_fRecoilScale > 0.0001f ? m_pWeapon->m_fRecoilScale : 1.0f;
      plVec2 vTarget((vLocal.x - o.x) / K / fScale, (o.y - vLocal.y) / K / fScale);
      vTarget.x = plMath::RoundToMultiple(vTarget.x, 0.01f);
      vTarget.y = plMath::RoundToMultiple(vTarget.y, 0.01f);

      plDynamicArray<plVec2>& pattern = m_pWeapon->m_RecoilPattern;
      const plUInt32 uiIndex = m_uiSelectedEntry;
      if (uiIndex >= pattern.GetCount())
        return;

      plFpsWeaponLab::MovePatternPoint(pattern, uiIndex, vTarget);
      pattern[uiIndex].x = plMath::RoundToMultiple(pattern[uiIndex].x, 0.01f);
      pattern[uiIndex].y = plMath::RoundToMultiple(pattern[uiIndex].y, 0.01f);

      DragSetArrayValue("RecoilPattern", uiIndex, pattern[uiIndex]);

      if (uiIndex + 1 < pattern.GetCount())
      {
        pattern[uiIndex + 1].x = plMath::RoundToMultiple(pattern[uiIndex + 1].x, 0.01f);
        pattern[uiIndex + 1].y = plMath::RoundToMultiple(pattern[uiIndex + 1].y, 0.01f);
        DragSetArrayValue("RecoilPattern", uiIndex + 1, pattern[uiIndex + 1]);
      }

      RequestRefresh();
      return;
    }

    if (bEnd && m_bRecoilDrag)
    {
      m_bRecoilDrag = false;
      EndDataDrag();
      RequestRefresh();
    }

    return;
  }

  if (sCanvas == s_szFalloff)
  {
    const plRectFloat canvas = GetCanvasRect(s_szFalloff);
    plFpsWeaponData& weapon = *m_pWeapon;

    if (bPress)
    {
      if (!UsesFalloff())
        return;

      const plVec2 handles[] = {
        FalloffToCanvas(canvas, weapon.m_fFalloffStart, weapon.m_fDamage),
        FalloffToCanvas(canvas, weapon.m_fFalloffEnd, weapon.m_fDamage * weapon.m_fMinDamagePercent / 100.0f),
      };

      for (plUInt32 i = 0; i < 2; ++i)
      {
        if ((handles[i] - vLocal).GetLength() < s_fHandleSlack)
        {
          m_fFalloffFrozenRange = GetFalloffRange();
          m_iFalloffHandle = static_cast<plInt32>(i);
          BeginDataDrag("Drag Falloff");
          RequestRefresh();
          return;
        }
      }

      return;
    }

    if (bMove && m_iFalloffHandle >= 0)
    {
      const float fRange = GetFalloffRange();
      const float fPlotWidth = canvas.width - s_fChartLeft - s_fChartRight;
      const float fPlotHeight = canvas.height - s_fChartTop - s_fChartBottom;
      const float fDistance = plMath::Round(plMath::Clamp((vLocal.x - s_fChartLeft) / fPlotWidth * fRange, 0.0f, fRange));

      if (m_iFalloffHandle == 0)
      {
        weapon.m_fFalloffStart = plMath::Max(0.0f, plMath::Min(fDistance, weapon.m_fFalloffEnd - 1.0f));
        DragSetProperty("FalloffStart", weapon.m_fFalloffStart);
      }
      else
      {
        const float fMaxDamage = plMath::Max(weapon.m_fDamage, 1.0f) * 1.18f;
        const float fValue = (canvas.height - s_fChartBottom - vLocal.y) / fPlotHeight * fMaxDamage;
        weapon.m_fFalloffEnd = plMath::Max(fDistance, weapon.m_fFalloffStart + 1.0f);
        weapon.m_fMinDamagePercent = plMath::Round(plMath::Clamp(fValue / plMath::Max(weapon.m_fDamage, 0.001f) * 100.0f, 0.0f, 100.0f));
        DragSetProperty("FalloffEnd", weapon.m_fFalloffEnd);
        DragSetProperty("MinDamagePercent", weapon.m_fMinDamagePercent);
      }

      RequestRefresh();
      return;
    }

    if (bEnd && m_iFalloffHandle >= 0)
    {
      m_iFalloffHandle = -1;
      EndDataDrag();
      Invalidate();
    }
  }
}
