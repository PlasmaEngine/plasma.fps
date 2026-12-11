#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorPluginFps/AssetEditors/FpsMovementProfileView.h>

using namespace plFpsToolUi;

namespace
{
  constexpr const char* s_szStates = "Move.States";
  constexpr const char* s_szJump = "Move.Jump";
  constexpr const char* s_szSlide = "Move.Slide";
  constexpr const char* s_szMantle = "Move.Mantle";
  constexpr const char* s_szSpeeds = "Move.Speeds";
  constexpr const char* s_szMantleLine = "Move.MantleLine";
  constexpr const char* s_szSlideLine = "Move.SlideLine";
  constexpr const char* s_szSpeedsLine = "Move.SpeedsLine";

  constexpr float s_fStatesHeight = 31.0f;
  constexpr float s_fJumpBar = 38.0f;
  constexpr float s_fResultLine = 28.0f;
  constexpr float s_fStagePad = 4.0f;

  /// Play runs this long before the jump and pauses this long after landing.
  constexpr float s_fRunUp = 0.5f;
  constexpr float s_fLandPause = 0.3f;

  /// The capsule of the mantle view, in metres.
  constexpr float s_fCapsuleRadius = 0.35f;
  constexpr float s_fCapsuleHeight = 1.8f;

  const plString s_RunUps[] = {"Sprint", "Walk"};

  plColorGammaUB GroundColor()
  {
    return plColorGammaUB(0x26, 0x26, 0x2B);
  }

  plColorGammaUB GapColor()
  {
    return plColorGammaUB(0x12, 0x12, 0x14);
  }

  plColorGammaUB CapsuleColor()
  {
    return plColorGammaUB(0xD8, 0xD8, 0xDE);
  }

  plColorGammaUB White()
  {
    return plColorGammaUB(255, 255, 255);
  }

  /// The mantle view's scale and anchors for a canvas size: pixels per metre, the capsule's centre, the floor and the
  /// capsule's front. The mockup draws 100 px per metre on a 330 x 250 canvas with the floor 35 px above the bottom.
  struct MantleFrame
  {
    float m_fScale = 100.0f;
    float m_fCapsuleX = 70.0f;
    float m_fGround = 215.0f;
    float m_fFront = 105.0f;
  };

  MantleFrame GetMantleFrame(float w, float h)
  {
    MantleFrame f;
    f.m_fScale = plMath::Max(20.0f, plMath::Min((h - 35.0f) / 2.15f, (w - 40.0f) / 2.9f));
    f.m_fGround = h - 35.0f;
    f.m_fCapsuleX = 70.0f * f.m_fScale / 100.0f;
    f.m_fFront = f.m_fCapsuleX + s_fCapsuleRadius * f.m_fScale;
    return f;
  }
} // namespace

//////////////////////////////////////////////////////////////////////////
// building

plFpsMovementProfileView::plFpsMovementProfileView(plDocument* pDocument)
  : plFpsToolView("FpsMovementProfile", pDocument)
{
}

plFpsMovementProfileView::~plFpsMovementProfileView() = default;

plRectFloat plFpsMovementProfileView::BuildView(plUiPanel* pRoot, const plRectFloat& rect, plStringView sTitle, plStringView sCanvas, float fFooter, const plVec2& vDesign)
{
  using namespace plEditorUi;

  SectionHeader(pRoot, plRectFloat(rect.x, rect.y, rect.width, s_fHeaderHeight), sTitle);

  const float fStageTop = rect.y + s_fHeaderHeight;
  const float fStageHeight = plMath::Max(rect.height - s_fHeaderHeight - fFooter, 40.0f);

  auto* pStage = Panel(pRoot);
  Place(pStage, plRectFloat(rect.x, fStageTop, rect.width, fStageHeight));
  pStage->m_Color = StageColor();

  // the drawing keeps the mockup's proportions, centred on the stage, and scales with the stage's height
  const float fMaxWidth = rect.width - 2.0f * s_fStagePad;
  const float fMaxHeight = fStageHeight - 2.0f * s_fStagePad;
  const float fCanvasWidth = plMath::Min(fMaxWidth, plMath::Round(fMaxHeight * vDesign.x / vDesign.y));
  const float fCanvasHeight = plMath::Min(fMaxHeight, plMath::Round(fCanvasWidth * vDesign.y / vDesign.x));
  const plRectFloat canvas(rect.x + s_fStagePad + plMath::Round((fMaxWidth - fCanvasWidth) * 0.5f), fStageTop + s_fStagePad + plMath::Round((fMaxHeight - fCanvasHeight) * 0.5f), fCanvasWidth, fCanvasHeight);
  AddCanvas(pRoot, canvas, sCanvas);

  BarStrip(pRoot, plRectFloat(rect.x, fStageTop + fStageHeight, rect.width, fFooter));
  return canvas;
}

void plFpsMovementProfileView::BuildContent(plUiPanel* pRoot, const plVec2& vSize)
{
  using namespace plEditorUi;

  if (m_pProfile == nullptr)
  {
    AddEmptyState(pRoot, Icon::Human, "No movement profile data", "This document has no plFpsMovementProfile object.");
    return;
  }

  // the character state strip, drawn so Play can light up the current state
  {
    auto* pStrip = Panel(pRoot);
    Place(pStrip, plRectFloat(0.0f, 0.0f, vSize.x, s_fStatesHeight));
    pStrip->m_Color = Surface();

    auto* pLine = Panel(pRoot);
    Place(pLine, plRectFloat(0.0f, s_fStatesHeight - 1.0f, vSize.x, 1.0f));
    pLine->m_Color = Line();

    AddCanvas(pRoot, plRectFloat(s_fPad, 5.0f, vSize.x - 2.0f * s_fPad, s_fStatesHeight - 11.0f), s_szStates);
  }

  // two columns divided by a line: jump over slide, mantle over speeds
  const float fTop = s_fStatesHeight;
  const float fHeight = plMath::Max(vSize.y - fTop, 300.0f);

  auto* pGaps = Panel(pRoot);
  Place(pGaps, plRectFloat(0.0f, fTop, vSize.x, fHeight));
  pGaps->m_Color = Line();

  const float fLeft = plMath::Round((vSize.x - 1.0f) * 0.6f);
  const float fRight = vSize.x - 1.0f - fLeft;

  // the stages share what the headers and footers leave, as the mockup's 250 px and 170 px canvases do
  const float fFixed = 1.0f + 2.0f * s_fHeaderHeight + s_fJumpBar + s_fResultLine + 4.0f * s_fStagePad;
  const float fStages = plMath::Max(fHeight - fFixed, 200.0f);
  const float fTopStage = plMath::Round(fStages * 250.0f / 420.0f);
  const float fTopRow = s_fHeaderHeight + fTopStage + 2.0f * s_fStagePad + s_fJumpBar;
  const float fBottomRow = fHeight - fTopRow - 1.0f;

  const plRectFloat jump(0.0f, fTop, fLeft, fTopRow);
  const plRectFloat mantle(fLeft + 1.0f, fTop, fRight, fTopRow);
  const plRectFloat slide(0.0f, fTop + fTopRow + 1.0f, fLeft, fBottomRow);
  const plRectFloat speeds(fLeft + 1.0f, fTop + fTopRow + 1.0f, fRight, fBottomRow);

  // jump: the run-up, Play and the result
  {
    BuildView(pRoot, jump, "Jump \xC2\xB7 side view, metres", s_szJump, s_fJumpBar, plVec2(520.0f, 250.0f));
    const float y = jump.y + jump.height - s_fJumpBar + (s_fJumpBar - 24.0f) * 0.5f;
    float x = jump.x + s_fPad;

    const float fLabel = TextWidth("Run-up");
    AddLabel(pRoot, plRectFloat(x, y, fLabel, 24.0f), "Run-up", Muted(), s_uiNormal);
    x += fLabel + 5.0f;

    const float fSelect = SelectWidth(s_RunUps);
    AddSelect(pRoot, plRectFloat(x, y, fSelect, 24.0f), "Move.RunUp", s_RunUps, m_bSprintRunUp ? 0u : 1u, "Jump from SprintSpeed or WalkSpeed", [this](plUInt32 uiPick)
      {
        m_bSprintRunUp = uiPick == 0;
        Invalidate(); });
    x += fSelect + 8.0f;

    const float fPlay = ButtonWidth("Play");
    AddTextButton(pRoot, plRectFloat(x, y - 1.0f, fPlay, 26.0f), "Move.Play", "Play", "Runs the jump and the slide with the character states they pass through", [this]()
      { Play(); }, true);
    x += fPlay + 8.0f;

    plUiText* pResult = AddBoundLabel(pRoot, plRectFloat(x, y, plMath::Max(jump.x + jump.width - s_fPad - x, 40.0f), 24.0f), "Move.JumpResult", Muted(), s_uiNormal, true);
    pResult->m_HAlign = plUiTextHAlign::Right;
    pResult->m_Overflow = plUiTextOverflow::Ellipsis;
  }

  auto resultLine = [&](const plRectFloat& view, plStringView sCanvas)
  {
    AddCanvas(pRoot, plRectFloat(view.x + s_fPad, view.y + view.height - s_fResultLine + 1.0f, view.width - 2.0f * s_fPad, s_fResultLine - 1.0f), sCanvas);
  };

  BuildView(pRoot, mantle, "Mantle \xC2\xB7 drag the ledge", s_szMantle, s_fJumpBar, plVec2(330.0f, 250.0f));
  resultLine(plRectFloat(mantle.x, mantle.y, mantle.width, mantle.height - (s_fJumpBar - s_fResultLine)), s_szMantleLine);

  BuildView(pRoot, slide, "Slide \xC2\xB7 from sprint", s_szSlide, s_fResultLine, plVec2(520.0f, 170.0f));
  resultLine(slide, s_szSlideLine);

  BuildView(pRoot, speeds, "Speeds \xC2\xB7 m/s", s_szSpeeds, s_fResultLine, plVec2(330.0f, 170.0f));
  resultLine(speeds, s_szSpeedsLine);
}

//////////////////////////////////////////////////////////////////////////
// data

void plFpsMovementProfileView::OnDataChanged()
{
  const plDocumentObject* pData = GetDataObject();

  if (pData == nullptr || pData->GetType() != plGetStaticRTTI<plFpsMovementProfile>())
  {
    if (m_pProfile != nullptr)
    {
      m_pProfile.Clear();
      m_bPlaying = false;
      Invalidate();
    }

    return;
  }

  plUniquePtr<plFpsMovementProfile> pProfile = PL_DEFAULT_NEW(plFpsMovementProfile);
  if (!ReadDocumentObject(pData, plGetStaticRTTI<plFpsMovementProfile>(), pProfile.Borrow()))
    return;

  const bool bFirst = m_pProfile == nullptr;
  m_pProfile = std::move(pProfile);

  if (bFirst)
    Invalidate();
}

void plFpsMovementProfileView::Refresh()
{
  if (m_pProfile == nullptr)
    return;

  DrawStates();
  DrawJump(-1000.0f);
  DrawSlide(-1000.0f);
  DrawMantle();
  DrawSpeeds();
}

float plFpsMovementProfileView::GetRunUpSpeed() const
{
  return m_bSprintRunUp ? m_pProfile->m_fSprintSpeed : m_pProfile->m_fWalkSpeed;
}

plFpsMovementState::Enum plFpsMovementProfileView::GetRunUpState() const
{
  return m_bSprintRunUp ? plFpsMovementState::Sprint : plFpsMovementState::Walk;
}

void plFpsMovementProfileView::DrawLine(plStringView sCanvas, plArrayPtr<const Piece> pieces)
{
  const plRectFloat canvas = GetCanvasRect(sCanvas);
  if (canvas.width <= 0.0f)
    return;

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, canvas.width, canvas.height));

  float x = 0.0f;
  for (const Piece& piece : pieces)
  {
    const float fWidth = piece.m_bCode ? plEditorUi::MeasureCodeText(piece.m_sText, s_uiNormal) : plEditorUi::MeasureText(piece.m_sText, s_uiNormal);
    writer.Text(plRectFloat(x, 0.0f, fWidth + 4.0f, canvas.height), piece.m_sText, piece.m_Color, s_uiNormal, plUiTextHAlign::Left, plUiTextVAlign::Center, piece.m_bCode);
    x += fWidth;
  }

  writer.PopClip();
  Publish(writer, sCanvas);
}

//////////////////////////////////////////////////////////////////////////
// Play

void plFpsMovementProfileView::Play()
{
  if (m_pProfile == nullptr)
    return;

  m_bPlaying = true;
  m_PlayStart = plTime::Now();
  RequestRedraw();
}

void plFpsMovementProfileView::OnViewUpdate()
{
  if (!m_bPlaying || m_pProfile == nullptr)
    return;

  const plFpsMovementMath::JumpInfo jump = plFpsMovementMath::ComputeJump(*m_pProfile, GetRunUpSpeed());
  const plFpsMovementMath::SlideInfo slide = plFpsMovementMath::ComputeSlide(*m_pProfile);
  const bool bSlides = slide.m_Outcome == plFpsMovementMath::SlideOutcome::Slides;

  const float t = (plTime::Now() - m_PlayStart).AsFloatInSeconds();
  const float fJumpTime = t - s_fRunUp;
  const float fLanded = jump.m_fAirTime + s_fLandPause;
  const float fTotal = s_fRunUp + fLanded + (bSlides ? slide.m_fDuration + s_fLandPause : 0.0f);

  // the state the character component would report
  if (fJumpTime < 0.0f)
    m_State = GetRunUpState();
  else if (fJumpTime < jump.m_fApexTime)
    m_State = plFpsMovementState::Jump;
  else if (fJumpTime < jump.m_fAirTime)
    m_State = plFpsMovementState::Fall;
  else if (fJumpTime < fLanded)
    m_State = GetRunUpState();
  else if (bSlides && fJumpTime < fLanded + slide.m_fDuration)
    m_State = plFpsMovementState::Slide;
  else
    m_State = bSlides ? plFpsMovementState::Crouch : GetRunUpState();

  if (t >= fTotal)
  {
    m_bPlaying = false;
    m_State = plFpsMovementState::Idle;
    RequestRefresh();
    return;
  }

  DrawStates();
  DrawJump(plMath::Min(fJumpTime, fLanded));
  DrawSlide(fJumpTime - fLanded);
  RequestRedraw();
}

//////////////////////////////////////////////////////////////////////////
// drawing

void plFpsMovementProfileView::DrawStates()
{
  using namespace plEditorUi;

  const plRectFloat canvas = GetCanvasRect(s_szStates);
  if (canvas.width <= 0.0f)
    return;

  static const char* s_States[] = {"Idle", "Walk", "Sprint", "Crouch", "Slide", "Jump", "Fall", "Ladder", "Mantle"};

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, canvas.width, canvas.height));

  float x = 0.0f;
  const float fStateWidth = TextWidth("State", s_uiSmall);
  writer.Text(plRectFloat(x, 0, fStateWidth + 4.0f, canvas.height), "State", Dim(), s_uiSmall);
  x += fStateWidth + 4.0f;

  for (plUInt32 i = 0; i < PL_ARRAY_SIZE(s_States); ++i)
  {
    const float fWidth = TextWidth(s_States[i], s_uiSmall) + 14.0f;
    const plRectFloat chip(x, 0.0f, fWidth, canvas.height);
    const bool bCurrent = static_cast<plUInt32>(m_State) == i;

    // the current state on the physics colour
    if (bCurrent)
      writer.Rect(chip, PhysicsColor(), 3.0f);
    else
      writer.RectOutline(chip, Border(), 1.0f, 3.0f);

    writer.Text(chip, s_States[i], bCurrent ? OnCategoryColor() : Dim(), s_uiSmall, plUiTextHAlign::Center);
    x += fWidth + 4.0f;
  }

  writer.PopClip();
  Publish(writer, s_szStates);
}

void plFpsMovementProfileView::DrawJump(float fJumpTime)
{
  using namespace plEditorUi;

  const plRectFloat canvas = GetCanvasRect(s_szJump);
  if (canvas.width <= 0.0f)
    return;

  const plFpsMovementProfile& profile = *m_pProfile;
  const plFpsMovementMath::JumpInfo jump = plFpsMovementMath::ComputeJump(profile, GetRunUpSpeed());
  const float w = canvas.width;
  const float h = canvas.height;
  const float fGround = h - 50.0f;

  // metres to pixels: the whole jump and some run-up fit, and the apex stays below the title
  float S = plMath::Min(38.0f * plMath::Max(1.0f, h / 250.0f), (w - 50.0f) / (jump.m_fRange + jump.m_fCoyoteDistance + 4.5f));
  S = plMath::Max(4.0f, plMath::Min(S, (fGround - 40.0f) / plMath::Max(jump.m_fApexHeight + 0.4f, 2.0f)));
  const float fEdge = 20.0f + 3.0f * S;
  const float fFar = fEdge + jump.m_fRange * S;

  auto arc = [&](float t, float fOffset)
  { return plVec2(fEdge + (fOffset + plFpsMovementMath::GetAirDistance(profile, jump.m_fStartSpeed, t)) * S, fGround - plFpsMovementMath::GetJumpHeight(profile, t) * S); };

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, w, h));
  writer.Rect(plRectFloat(0, 0, w, h), StageColor());

  // a metre grid
  for (plUInt32 m = 0; 20.0f + m * S < w; ++m)
    writer.Line(plVec2(20.0f + m * S, 30.0f), plVec2(20.0f + m * S, fGround), GridColor());

  for (plUInt32 m = 0; m < 5 && fGround - m * S > 24.0f; ++m)
  {
    writer.Line(plVec2(20.0f, fGround - m * S), plVec2(w, fGround - m * S), GridColor());
    if (m > 0)
      PutText(writer, 4.0f, fGround - m * S + 1.0f, Fmt("{} m", m), Dim(), s_uiTiny);
  }

  // the two platforms and the gap the jump clears
  writer.Rect(plRectFloat(0, fGround, fEdge, 50.0f), GroundColor());
  writer.Rect(plRectFloat(fFar, fGround, plMath::Max(w - fFar, 0.0f), 50.0f), GroundColor());
  writer.Rect(plRectFloat(fEdge, fGround, plMath::Max(fFar - fEdge, 0.0f), 50.0f), GapColor());

  // coyote time: how far past the edge a jump still works
  writer.Rect(plRectFloat(fEdge, fGround - 6.0f, jump.m_fCoyoteDistance * S, 6.0f), WithAlpha(PhysicsColor(), 46));
  PutText(writer, fEdge + 2.0f, fGround + 13.0f, Fmt("CoyoteTime {} s = {} m past the edge", plArgF(profile.m_fCoyoteTime, 2), plArgF(jump.m_fCoyoteDistance, 2)), PhysicsColor(), s_uiSmall);

  // the arc
  plHybridArray<plVec2, 64> points;
  for (plUInt32 i = 0; i <= 60; ++i)
    points.PushBack(arc(jump.m_fAirTime * i / 60.0f, 0.0f));
  writer.Polyline(plUiPoints(points), PhysicsColor(), 2.0f);

  // the jump buffer: pressing jump on this end of the arc jumps again on landing
  const float fBufferStart = plMath::Max(0.0f, jump.m_fAirTime - profile.m_fJumpBuffer);
  points.Clear();
  for (plUInt32 i = 0; i <= 12; ++i)
    points.PushBack(arc(fBufferStart + (jump.m_fAirTime - fBufferStart) * i / 12.0f, 0.0f));
  writer.Polyline(plUiPoints(points), White(), 4.0f);

  const plVec2 vBuffer = arc(fBufferStart, 0.0f);
  PutText(writer, vBuffer.x - 4.0f, fGround - 49.0f, Fmt("JumpBuffer {} s: press here,", plArgF(profile.m_fJumpBuffer, 2)), Foreground(), s_uiSmall, plUiTextHAlign::Right);
  PutText(writer, vBuffer.x - 4.0f, fGround - 36.0f, "jumps again on landing", Foreground(), s_uiSmall, plUiTextHAlign::Right);

  // the latest jump coyote time allows
  points.Clear();
  for (plUInt32 i = 0; i <= 40; ++i)
    points.PushBack(arc(jump.m_fAirTime * i / 40.0f, jump.m_fCoyoteDistance));
  writer.Polyline(plUiPoints(points), WithAlpha(PhysicsColor(), 90), 1.0f, 4.0f, 4.0f);

  // the apex
  const plVec2 vApex = arc(jump.m_fApexTime, 0.0f);
  writer.Line(vApex, plVec2(vApex.x, fGround), Border(), 1.0f, 2.0f, 3.0f);
  PutText(writer, vApex.x + 6.0f, vApex.y - 9.0f, Fmt("apex {} m at {} s", plArgF(jump.m_fApexHeight, 2), plArgF(jump.m_fApexTime, 2)), Foreground(), s_uiSmall);
  PutText(writer, (fEdge + fFar) * 0.5f, fGround + 31.0f, Fmt("gap {} m", plArgF(jump.m_fRange, 1)), Muted(), s_uiSmall, plUiTextHAlign::Center);
  PutText(writer, 10.0f, 12.0f, Fmt("JumpSpeed {} m/s \xC2\xB7 gravity 9.81 \xC2\xB7 from {} {} m/s", plArgF(profile.m_fJumpSpeed, 1), m_bSprintRunUp ? "Sprint" : "Walk", plArgF(jump.m_fStartSpeed, 1)), Muted(), s_uiSmall);

  // the character: before the edge, in the air or on the far side
  float x = fEdge - 0.5f * S;
  float y = fGround;
  if (fJumpTime > -100.0f)
  {
    if (fJumpTime < 0.0f)
    {
      x = fEdge + fJumpTime * jump.m_fStartSpeed * S;
    }
    else if (fJumpTime <= jump.m_fAirTime)
    {
      const plVec2 p = arc(fJumpTime, 0.0f);
      x = p.x;
      y = p.y;
    }
    else
    {
      x = fFar + (fJumpTime - jump.m_fAirTime) * jump.m_fStartSpeed * S;
    }
  }

  writer.Rect(plRectFloat(x - 0.2f * S, y - 1.8f * S, 0.4f * S, 1.8f * S), CapsuleColor(), 0.2f * S);

  writer.PopClip();
  Publish(writer, s_szJump);

  SetBoundText("Move.JumpResult", Fmt("airtime {} s \xC2\xB7 clears {} m \xC2\xB7 {} m with coyote", plArgF(jump.m_fAirTime, 2), plArgF(jump.m_fRange, 1), plArgF(jump.m_fRange + jump.m_fCoyoteDistance, 1)));
}

void plFpsMovementProfileView::DrawSlide(float fSlideTime)
{
  using namespace plEditorUi;

  const plRectFloat canvas = GetCanvasRect(s_szSlide);
  if (canvas.width <= 0.0f)
    return;

  const plFpsMovementProfile& profile = *m_pProfile;
  const plFpsMovementMath::SlideInfo slide = plFpsMovementMath::ComputeSlide(profile);
  const float w = canvas.width;
  const float h = canvas.height;

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, w, h));
  writer.Rect(plRectFloat(0, 0, w, h), StageColor());

  if (slide.m_Outcome != plFpsMovementMath::SlideOutcome::Slides)
  {
    const plString sWhy = slide.m_Outcome == plFpsMovementMath::SlideOutcome::Disabled
                            ? plString("SlideEnabled is off")
                            : Fmt("No slide: SprintSpeed {} m/s is not above SlideMinSpeed {} m/s", plArgF(profile.m_fSprintSpeed, 1), plArgF(profile.m_fSlideMinSpeed, 1));

    PutText(writer, w * 0.5f, h * 0.47f, sWhy, BadColor(), s_uiNormal, plUiTextHAlign::Center);
    writer.PopClip();
    Publish(writer, s_szSlide);

    const Piece pieces[] = {{sWhy, BadColor()}};
    DrawLine(s_szSlideLine, pieces);
    return;
  }

  const float fGround = h - 50.0f;
  const float x0 = 30.0f;
  const float S = plMath::Max(4.0f, plMath::Min(50.0f * plMath::Max(1.0f, h / 170.0f), (w - 80.0f) / (slide.m_fDistance + 1.5f)));
  const float V = plMath::Max(1.0f, plMath::Min(8.0f * plMath::Max(1.0f, h / 170.0f), (fGround - 50.0f) / plMath::Max(slide.m_fStartSpeed, 0.1f)));

  writer.Rect(plRectFloat(0, fGround, w, h - fGround), GroundColor());

  for (plUInt32 m = 0; x0 + m * S < w; ++m)
  {
    writer.Line(plVec2(x0 + m * S, fGround), plVec2(x0 + m * S, fGround + 8.0f), GridColor());
    if (m % 2 == 0)
      PutText(writer, x0 + m * S, fGround + 20.0f, Fmt("{} m", m), Dim(), s_uiTiny, plUiTextHAlign::Center);
  }

  // the speed while sliding, above the distance it has covered
  plHybridArray<plVec2, 64> points;
  for (plUInt32 i = 0; i <= 40; ++i)
  {
    const float t = slide.m_fDuration * i / 40.0f;
    const float d = plFpsMovementMath::GetSlideDistance(profile, slide, t);
    const float v = slide.m_fStartSpeed - profile.m_fSlideFriction * t;
    points.PushBack(plVec2(x0 + d * S, fGround - 12.0f - v * V));
  }
  writer.Polyline(plUiPoints(points), PhysicsColor(), 2.0f);

  PutText(writer, x0, fGround - 20.0f - slide.m_fStartSpeed * V, Fmt("{} m/s", plArgF(slide.m_fStartSpeed, 1)), PhysicsColor(), s_uiSmall);
  PutText(writer, x0 + slide.m_fDistance * S + 4.0f, fGround - 16.0f - slide.m_fEndSpeed * V, Fmt("{} m/s", plArgF(slide.m_fEndSpeed, 1)), PhysicsColor(), s_uiSmall);

  // ghosts every 0.1 s show where it slows down
  for (float t = 0.0f; t <= slide.m_fDuration + 0.000001f; t += 0.1f)
  {
    const float d = plFpsMovementMath::GetSlideDistance(profile, slide, t);
    writer.Rect(plRectFloat(x0 + d * S - 6.0f, fGround - 10.0f, 16.0f, 10.0f), WithAlpha(CapsuleColor(), 46));
  }

  // Slope-aware slide comparison: -15 deg uphill vs flat vs +15 deg downhill (Phase 5B)
  const float fSlideDown = plFpsMovementMath::ComputeSlideOnSlope(profile, 15.0f).m_fDistance;
  const float fSlideUp = plFpsMovementMath::ComputeSlideOnSlope(profile, -15.0f).m_fDistance;
  const float xDown = plMath::Min(w - 18.0f, x0 + fSlideDown * S);
  const float xUp = plMath::Max(x0 + 4.0f, x0 + fSlideUp * S);
  writer.Line(plVec2(xUp, fGround - 18.0f), plVec2(xUp, fGround + 4.0f), WithAlpha(HoldColor(), 190), 1.5f);
  PutText(writer, xUp, fGround - 24.0f, Fmt("up {}m", plArgF(fSlideUp, 1)), HoldColor(), s_uiTiny, plUiTextHAlign::Center);
  writer.Line(plVec2(xDown, fGround - 18.0f), plVec2(xDown, fGround + 4.0f), WithAlpha(GoodColor(), 200), 1.5f);
  PutText(writer, xDown, fGround - 24.0f, Fmt("down {}m", plArgF(fSlideDown, 1)), GoodColor(), s_uiTiny, plUiTextHAlign::Center);

  const float xEnd = x0 + slide.m_fDistance * S;
  writer.Line(plVec2(xEnd, fGround - 30.0f), plVec2(xEnd, fGround + 6.0f), White());
  writer.Text(plRectFloat(xEnd - 60.0f, fGround - 44.0f, 120.0f, 18.0f), Fmt("{} m", plArgF(slide.m_fDistance, 1)), Foreground(), s_uiNormal, plUiTextHAlign::Center);
  PutText(writer, 10.0f, 12.0f, Fmt("SprintSpeed {} + SlideBoost {}, minus SlideFriction {} m/s per s \xC2\xB7 ghosts every 0.1 s", plArgF(profile.m_fSprintSpeed, 1), plArgF(profile.m_fSlideBoost, 1), plArgF(profile.m_fSlideFriction, 1)), Muted(), s_uiSmall);

  if (fSlideTime >= 0.0f)
  {
    const float d = plFpsMovementMath::GetSlideDistance(profile, slide, fSlideTime);
    writer.Rect(plRectFloat(x0 + d * S - 8.0f, fGround - 14.0f, 22.0f, 14.0f), CapsuleColor(), 3.0f);
  }

  writer.PopClip();
  Publish(writer, s_szSlide);

  const plString sEnd = slide.m_bSlowedToCrouch ? Fmt("slowed to CrouchSpeed {} m/s.", plArgF(profile.m_fCrouchSpeed, 1))
                                                 : Fmt("hit SlideMaxDuration {} s at {} m/s.", plArgF(profile.m_fSlideMaxDuration, 1), plArgF(slide.m_fEndSpeed, 1));
  const Piece pieces[] = {
    {"Slides ", Muted()},
    {Fmt("{} m", plArgF(slide.m_fDistance, 1)), Foreground(), true},
    {Fmt(" in {} s, then {}", plArgF(slide.m_fDuration, 2), sEnd), Muted()},
  };
  DrawLine(s_szSlideLine, pieces);
}

void plFpsMovementProfileView::DrawMantle()
{
  using namespace plEditorUi;

  const plRectFloat canvas = GetCanvasRect(s_szMantle);
  if (canvas.width <= 0.0f)
    return;

  const plFpsMovementProfile& profile = *m_pProfile;
  const plFpsMovementMath::JumpInfo jump = plFpsMovementMath::ComputeJump(profile, GetRunUpSpeed());
  const float w = canvas.width;
  const float h = canvas.height;
  const MantleFrame f = GetMantleFrame(w, h);
  const float MS = f.m_fScale;

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, w, h));
  writer.Rect(plRectFloat(0, 0, w, h), StageColor());
  writer.Rect(plRectFloat(0, f.m_fGround, w, h - f.m_fGround), GroundColor());

  for (plUInt32 m = 1; m <= 2; ++m)
  {
    const float y = f.m_fGround - m * MS;
    if (y < 0.0f)
      break;

    writer.Line(plVec2(0, y), plVec2(w, y), GridColor());
    PutText(writer, 4.0f, y - 8.0f, Fmt("{} m", m), Dim(), s_uiTiny);
  }

  // where a ledge must be: MantleReach in front, between MantleMinHeight and MantleMaxHeight
  if (profile.m_bMantleEnabled)
  {
    const plRectFloat reach(f.m_fFront, f.m_fGround - profile.m_fMantleMaxHeight * MS, profile.m_fMantleReach * MS, plMath::Max(profile.m_fMantleMaxHeight - profile.m_fMantleMinHeight, 0.0f) * MS);
    writer.Rect(reach, WithAlpha(PhysicsColor(), 30));
    const plVec2 corners[] = {plVec2(reach.x, reach.y), plVec2(reach.x + reach.width, reach.y), plVec2(reach.x + reach.width, reach.y + reach.height), plVec2(reach.x, reach.y + reach.height), plVec2(reach.x, reach.y)};
    writer.Polyline(plUiPoints(corners), WithAlpha(PhysicsColor(), 180), 1.0f, 4.0f, 3.0f);
    PutText(writer, reach.x + 3.0f, reach.y - 9.0f, "mantle reach", PhysicsColor(), s_uiTiny);
  }

  // how high a jump gets
  const float yApex = f.m_fGround - jump.m_fApexHeight * MS;
  writer.Line(plVec2(0, yApex), plVec2(w, yApex), WithAlpha(Foreground(), 77), 1.0f, 2.0f, 4.0f);
  PutText(writer, w - 4.0f, yApex - 9.0f, Fmt("jump apex {} m", plArgF(jump.m_fApexHeight, 2)), Dim(), s_uiTiny, plUiTextHAlign::Right);

  // the character
  writer.Rect(plRectFloat(f.m_fCapsuleX - s_fCapsuleRadius * MS, f.m_fGround - s_fCapsuleHeight * MS, 2.0f * s_fCapsuleRadius * MS, s_fCapsuleHeight * MS), CapsuleColor(), s_fCapsuleRadius * MS);

  // the ledge
  float fBy = 0.0f;
  const plFpsMovementMath::MantleOutcome outcome = plFpsMovementMath::CheckMantle(profile, m_fLedgeHeight, m_fLedgeDistance, fBy);
  const bool bOk = outcome == plFpsMovementMath::MantleOutcome::Mantles;
  const float lx = f.m_fFront + m_fLedgeDistance * MS;
  const float ly = f.m_fGround - m_fLedgeHeight * MS;

  writer.Rect(plRectFloat(lx, ly, plMath::Max(w - lx, 0.0f), f.m_fGround - ly), plColorGammaUB(0x33, 0x33, 0x3A));
  const plVec2 outline[] = {plVec2(lx, f.m_fGround), plVec2(lx, ly), plVec2(w, ly)};
  writer.Polyline(plUiPoints(outline), bOk ? GoodColor() : BadColor(), 2.0f);
  writer.Circle(plVec2(lx, ly), 6.0f, White());

  if (m_bLedgeDrag)
    writer.Circle(plVec2(lx, ly), 10.0f, plColorGammaUB(0, 0, 0, 0), Accent(), 2.0f);

  // the climb
  if (bOk)
  {
    const plVec2 a(f.m_fCapsuleX, f.m_fGround - 1.0f * MS);
    const plVec2 c(lx - 10.0f, ly - 0.9f * MS);
    const plVec2 b(lx + 0.4f * MS, ly - 0.9f * MS);

    plHybridArray<plVec2, 24> path;
    for (plUInt32 i = 0; i <= 16; ++i)
    {
      const float t = i / 16.0f;
      path.PushBack(a * (1.0f - t) * (1.0f - t) + c * (2.0f * (1.0f - t) * t) + b * (t * t));
    }

    writer.Polyline(plUiPoints(path), GoodColor(), 1.0f, 3.0f, 3.0f);
  }

  PutText(writer, lx + 8.0f, ly - 11.0f, Fmt("{} m high \xC2\xB7 {} m away", plArgF(m_fLedgeHeight, 2), plArgF(m_fLedgeDistance, 2)), Foreground(), s_uiSmall);

  writer.PopClip();
  Publish(writer, s_szMantle);

  switch (outcome)
  {
    case plFpsMovementMath::MantleOutcome::Mantles:
    {
      const Piece pieces[] = {{"Mantles", GoodColor()}, {Fmt(" in {} s \xC2\xB7 ledge inside reach box", plArgF(profile.m_fMantleDuration, 1)), Muted()}};
      DrawLine(s_szMantleLine, pieces);
      break;
    }
    case plFpsMovementMath::MantleOutcome::Disabled:
    {
      const Piece pieces[] = {{"MantleEnabled is off", BadColor()}};
      DrawLine(s_szMantleLine, pieces);
      break;
    }
    case plFpsMovementMath::MantleOutcome::TooHigh:
    {
      const Piece pieces[] = {{"Too high", BadColor()}, {Fmt(" by {} m (MantleMaxHeight {})", plArgF(fBy, 2), plArgF(profile.m_fMantleMaxHeight, 2)), Muted()}};
      DrawLine(s_szMantleLine, pieces);
      break;
    }
    case plFpsMovementMath::MantleOutcome::TooLow:
    {
      const Piece pieces[] = {{Fmt("Below MantleMinHeight {}", plArgF(profile.m_fMantleMinHeight, 2)), HoldColor()}, {": walk or step over", Muted()}};
      DrawLine(s_szMantleLine, pieces);
      break;
    }
    case plFpsMovementMath::MantleOutcome::TooFar:
    {
      const Piece pieces[] = {{"Too far", BadColor()}, {Fmt(" by {} m (MantleReach {})", plArgF(fBy, 2), plArgF(profile.m_fMantleReach, 2)), Muted()}};
      DrawLine(s_szMantleLine, pieces);
      break;
    }
  }
}

void plFpsMovementProfileView::DrawSpeeds()
{
  using namespace plEditorUi;

  const plRectFloat canvas = GetCanvasRect(s_szSpeeds);
  if (canvas.width <= 0.0f)
    return;

  const plFpsMovementProfile& profile = *m_pProfile;
  const plFpsMovementMath::SlideInfo slide = plFpsMovementMath::ComputeSlide(profile);
  const bool bSlides = slide.m_Outcome == plFpsMovementMath::SlideOutcome::Slides;
  const float w = canvas.width;
  const float h = canvas.height;

  struct Bar
  {
    const char* m_szName;
    float m_fSpeed;
  };

  const Bar bars[] = {
    {"Walk", profile.m_fWalkSpeed},
    {"Sprint", profile.m_fSprintSpeed},
    {"Crouch", profile.m_fCrouchSpeed},
    {"Slide start", bSlides ? slide.m_fStartSpeed : 0.0f},
    {"Air", profile.m_fAirSpeed},
    {"Ladder", profile.m_fLadderSpeed},
  };

  float fMax = 10.0f;
  for (const Bar& bar : bars)
    fMax = plMath::Max(fMax, bar.m_fSpeed);

  const float fBarLeft = 80.0f;
  const float fScale = plMath::Max(w - 120.0f, 10.0f) / fMax;
  const float fRow = plMath::Max(16.0f, plMath::Min(25.0f * plMath::Max(1.0f, h / 170.0f), (h - 24.0f) / PL_ARRAY_SIZE(bars)));
  const float fBarHeight = plMath::Min(13.0f * fRow / 25.0f, 18.0f);

  plUiDrawListWriter writer;
  writer.PushClip(plRectFloat(0, 0, w, h));
  writer.Rect(plRectFloat(0, 0, w, h), StageColor());

  for (plUInt32 i = 0; i < PL_ARRAY_SIZE(bars); ++i)
  {
    const float y = 14.0f + i * fRow;
    const float fWidth = bars[i].m_fSpeed * fScale;
    const bool bSlideBar = i == 3;
    const float fMid = y + 2.0f + fBarHeight * 0.5f;

    PutText(writer, 8.0f, fMid, bars[i].m_szName, Muted(), s_uiSmall);
    writer.Rect(plRectFloat(fBarLeft, y + 2.0f, fWidth, fBarHeight), bSlideBar ? WithAlpha(PhysicsColor(), 140) : PhysicsColor());
    PutText(writer, fBarLeft + fWidth + 6.0f, fMid, bars[i].m_fSpeed > 0.0f ? Fmt("{}", plArgF(bars[i].m_fSpeed, 1)).GetView() : plStringView("off"), Foreground(), s_uiSmall, plUiTextHAlign::Left, true);
  }

  // a sprint faster than this slides
  if (profile.m_bSlideEnabled)
  {
    const float x = fBarLeft + profile.m_fSlideMinSpeed * fScale;
    const float fBottom = 14.0f + PL_ARRAY_SIZE(bars) * fRow;
    writer.Line(plVec2(x, 8.0f), plVec2(x, fBottom), Foreground(), 1.0f, 3.0f, 3.0f);
    PutText(writer, x + 3.0f, fBottom + 6.0f, "SlideMinSpeed", Dim(), s_uiTiny);
  }

  writer.PopClip();
  Publish(writer, s_szSpeeds);

  plStringBuilder sMeta;
  if (profile.m_fFallDamageMax > 0.0f)
    sMeta.SetFormat("Fall damage: safe \xE2\x89\xA4 {} m \xC2\xB7 lethal \xE2\x89\xA5 {} m ({} max dmg)",
      plArgF(plFpsMovementMath::ComputeFallSafeHeight(profile), 1),
      plArgF(plFpsMovementMath::ComputeFallLethalHeight(profile), 1),
      plArgF(profile.m_fFallDamageMax, 0));
  else
    sMeta = "Fall damage: off";
  if (profile.m_fMaxStamina > 0.0f)
    sMeta.AppendFormat("  \xC2\xB7  Stamina {}", plArgF(profile.m_fMaxStamina, 0));
  if (profile.m_fLeanMaxAngle > 0.0f)
    sMeta.AppendFormat("  \xC2\xB7  Lean {}\xC2\xB0", plArgF(profile.m_fLeanMaxAngle, 0));

  const Piece pieces[] = {{sMeta, Foreground()}, {"  \xC2\xB7  ADS scales speed by AimMoveScale.", Muted()}};
  DrawLine(s_szSpeedsLine, pieces);
}

//////////////////////////////////////////////////////////////////////////
// pointer

void plFpsMovementProfileView::OnCanvasPointer(plStringView sCanvas, const plEditorUiPointerEvent& e, const plVec2& vLocal)
{
  using Type = plEditorUiPointerEvent::Type;

  if (sCanvas != s_szMantle || m_pProfile == nullptr)
    return;

  const bool bPress = e.m_Type == Type::Press && e.m_Button == plEditorUiPointerEvent::Button::Left;
  const bool bMove = e.m_Type == Type::Move || e.m_Type == Type::DragStart || e.m_Type == Type::DragMove;
  const bool bEnd = e.m_Type == Type::Release || e.m_Type == Type::Drop || e.m_Type == Type::DragCancel;

  if (bPress)
    m_bLedgeDrag = true;

  if (bEnd)
  {
    m_bLedgeDrag = false;
    DrawMantle();
    return;
  }

  if (!(bPress || (bMove && m_bLedgeDrag)))
    return;

  // the ledge's corner follows the pointer
  const plRectFloat canvas = GetCanvasRect(s_szMantle);
  const MantleFrame f = GetMantleFrame(canvas.width, canvas.height);
  m_fLedgeDistance = plMath::RoundToMultiple(plMath::Clamp((vLocal.x - f.m_fFront) / f.m_fScale, 0.0f, 2.2f), 0.01f);
  m_fLedgeHeight = plMath::RoundToMultiple(plMath::Clamp((f.m_fGround - vLocal.y) / f.m_fScale, 0.1f, 2.0f), 0.01f);
  DrawMantle();
}
