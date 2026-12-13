#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <AiPlugin/Tactical/TacticalWorldModule.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <RendererCore/Debug/DebugRenderer.h>

extern plCVarBool cvar_FpsDebugAiPaths;

namespace
{
  constexpr plUInt32 s_uiNoQuery = 0xFFFFFFFF;
} // namespace

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsAiCoverComponent, 1, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ACCESSOR_PROPERTY("EyeObject", DummyGetter, SetEyeObjectReference)->AddAttributes(new plGameObjectReferenceAttribute()),
    PL_MEMBER_PROPERTY("PreferredDistance", m_fPreferredDistance)->AddAttributes(new plDefaultValueAttribute(12.0f), new plClampValueAttribute(0.0f, 500.0f)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(FindCover, In, "Threat"),
    PL_SCRIPT_FUNCTION_PROPERTY(StepOut),
    PL_SCRIPT_FUNCTION_PROPERTY(StepBack),
    PL_SCRIPT_FUNCTION_PROPERTY(SetCrouched, In, "Crouched"),
    PL_SCRIPT_FUNCTION_PROPERTY(ReleaseCover),
    PL_SCRIPT_FUNCTION_PROPERTY(HasCover),
    PL_SCRIPT_FUNCTION_PROPERTY(GetCoverPosition),
    PL_SCRIPT_FUNCTION_PROPERTY(IsHighCover),
    PL_SCRIPT_FUNCTION_PROPERTY(IsSteppedOut),
    PL_SCRIPT_FUNCTION_PROPERTY(GetStandPosition),
    PL_SCRIPT_FUNCTION_PROPERTY(IsAtCover),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS/AI"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsAiCoverComponent::plFpsAiCoverComponent() = default;
plFpsAiCoverComponent::~plFpsAiCoverComponent() = default;

void plFpsAiCoverComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  inout_stream.WriteGameObjectHandle(m_hEye);
  s << m_fPreferredDistance;
}

void plFpsAiCoverComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  m_hEye = inout_stream.ReadGameObjectHandle();
  s >> m_fPreferredDistance;
}

void plFpsAiCoverComponent::SetEyeObjectReference(const char* szReference)
{
  auto resolver = GetWorld()->GetGameObjectReferenceResolver();

  if (!resolver.IsValid())
    return;

  m_hEye = resolver(szReference, GetHandle(), "EyeObject");
}

void plFpsAiCoverComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();
  m_Random.Initialize(0xC0FFEEull + GetOwner()->GetHandle().GetInternalID().m_Data);
}

void plFpsAiCoverComponent::OnDeactivated()
{
  ReleaseCover();
  m_bCrouched = false;
  UpdateEyeHeight(1.0f);

  SUPER::OnDeactivated();
}

void plFpsAiCoverComponent::FindCover(const plVec3& vThreat)
{
  m_vThreat = vThreat;
  m_bHasThreat = true;
}

bool plFpsAiCoverComponent::StepOut()
{
  if (!m_bHasCover || !m_bHighCover || !m_bHasThreat)
    return false;

  if (m_bSteppedOut)
    return true;

  plAiTacticalWorldModule* pTactical = GetWorld()->GetModule<plAiTacticalWorldModule>();
  if (pTactical == nullptr || !pTactical->FindPeekPosition(GetOwner()->GetHandle(), m_vThreat, 2.5f, m_vPeek))
    return false;

  m_bSteppedOut = true;
  return true;
}

void plFpsAiCoverComponent::StepBack()
{
  m_bSteppedOut = false;
}

void plFpsAiCoverComponent::SetCrouched(bool bCrouched)
{
  m_bCrouched = bCrouched;
}

void plFpsAiCoverComponent::ReleaseCover()
{
  m_bHasThreat = false;
  DropCover(true);
}

bool plFpsAiCoverComponent::IsAtCover() const
{
  return m_bHasCover && (m_vCover - GetOwner()->GetGlobalPosition()).GetAsVec2().GetLengthSquared() < plMath::Square(0.8f);
}

void plFpsAiCoverComponent::DropCover(bool bRaiseEvent)
{
  if (plAiTacticalWorldModule* pTactical = GetWorld()->GetModule<plAiTacticalWorldModule>())
  {
    if (m_uiQuery != s_uiNoQuery)
      pTactical->ReleaseQuery(m_uiQuery);

    if (m_bHasCover)
      pTactical->ReleaseClaim(GetOwner()->GetHandle());
  }

  const bool bHad = m_bHasCover;
  m_uiQuery = s_uiNoQuery;
  m_bHasCover = false;
  m_bSteppedOut = false;

  if (bHad && bRaiseEvent)
  {
    plMsgFpsAiCoverLost msg;
    GetOwner()->SendMessage(msg);
  }
}

void plFpsAiCoverComponent::UpdateEyeHeight(float fDelta)
{
  // the crouch is only touched when it changes, so a brain can crouch the character itself while not in cover
  plFpsCharacterComponent* pCharacter = nullptr;
  if (m_bCrouched != m_bCrouchApplied && GetOwner()->TryGetComponentOfBaseType(pCharacter))
  {
    pCharacter->SetCrouch(m_bCrouched);
    m_bCrouchApplied = m_bCrouched;
  }

  if (!m_bCrouched && m_fEyeDrop <= 0.001f)
    return;

  plGameObject* pEye = nullptr;
  if (!GetWorld()->TryGetObject(m_hEye, pEye) || pEye == GetOwner())
    return;

  if (!m_bEyeHeightCaptured)
  {
    m_fEyeHeight = pEye->GetLocalPosition().z;
    m_bEyeHeightCaptured = true;
  }

  // about as far as the capsule sinks when crouching
  m_fEyeDrop = plMath::Lerp(m_fEyeDrop, m_bCrouched ? 0.6f : 0.0f, plMath::Min(1.0f, fDelta * 8.0f));

  if (!m_bCrouched && m_fEyeDrop < 0.01f)
    m_fEyeDrop = 0.0f;

  plVec3 vLocal = pEye->GetLocalPosition();
  vLocal.z = m_fEyeHeight - m_fEyeDrop;
  pEye->SetLocalPosition(vLocal);
}

void plFpsAiCoverComponent::Step(float fDeltaSeconds)
{
  plWorld* pWorld = GetWorld();
  const plTime now = pWorld->GetClock().GetAccumulatedTime();

  const plFpsHealthComponent* pHealth = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pHealth) && pHealth->IsDead())
  {
    ReleaseCover();
    m_bCrouched = false;
  }

  UpdateEyeHeight(fDeltaSeconds);

  if (!m_bHasThreat)
    return;

  plAiTacticalWorldModule* pTactical = pWorld->GetOrCreateModule<plAiTacticalWorldModule>();
  if (pTactical == nullptr)
    return;

  const plGameObjectHandle hSelf = GetOwner()->GetHandle();

  // a claim ends when it times out far from the point, or when the point's sector re-bakes
  plAiCoverPointHandle hClaimed;
  if (m_bHasCover && !pTactical->GetClaimedCover(hSelf, hClaimed))
  {
    DropCover(true);
    m_NextSearch = now;
  }

  if (cvar_FpsDebugAiPaths)
  {
    if (m_bHasCover)
      plDebugRenderer::DrawLineSphere(pWorld, plBoundingSphere::MakeFromCenterAndRadius(m_vCover + plVec3(0, 0, 0.3f), 0.3f), m_bHighCover ? plColor::LimeGreen : plColor::Yellow);

    if (m_bSteppedOut)
      plDebugRenderer::DrawLineSphere(pWorld, plBoundingSphere::MakeFromCenterAndRadius(m_vPeek + plVec3(0, 0, 0.3f), 0.2f), plColor::Magenta);
  }

  if (m_uiQuery != s_uiNoQuery)
  {
    plAiTacticalQueryResult result;
    if (!pTactical->TryGetResult(m_uiQuery, result) || result.m_Status == plAiTacticalQueryResult::Status::Pending)
    {
      if (result.m_Status != plAiTacticalQueryResult::Status::Pending)
        m_uiQuery = s_uiNoQuery;

      return;
    }

    if (result.m_Status == plAiTacticalQueryResult::Status::Ready && !result.m_TopN.IsEmpty())
    {
      // the held cover stays while it is still among the good ones, so the AI does not hop between equal points
      bool bKeep = false;
      for (const auto& candidate : result.m_TopN)
        bKeep |= m_bHasCover && candidate.m_CoverHandle == hClaimed;

      plAiCoverPoint point;
      const plAiCoverPointHandle hBest = result.m_TopN[0].m_CoverHandle;

      if (!bKeep && hBest.IsValid() && pTactical->ResolveCover(hBest, point) && pTactical->ClaimCover(hBest, hSelf, plTime::MakeFromSeconds(10.0)))
      {
        m_vCover = point.m_vPosition;
        m_bHighCover = point.m_Quality == plAiCoverQuality::High;
        m_bHasCover = true;
        m_bSteppedOut = false;

        plMsgFpsAiCoverFound msg;
        msg.m_vPosition = m_vCover;
        msg.m_bHighCover = m_bHighCover;
        GetOwner()->SendMessage(msg);
      }
    }
    else if (result.m_Status == plAiTacticalQueryResult::Status::AreaNotReady)
    {
      // the navmesh around is still building
      m_NextSearch = now + plTime::MakeFromSeconds(0.5);
    }

    pTactical->ReleaseQuery(m_uiQuery);
    m_uiQuery = s_uiNoQuery;
    return;
  }

  if (now < m_NextSearch || m_bSteppedOut)
    return;

  // searched again every few seconds: the enemy moves, and a better point may open up
  m_NextSearch = now + plTime::MakeFromSeconds(m_Random.DoubleMinMax(4.0, 6.0));

  const plVec3 vPosition = GetOwner()->GetGlobalPosition();
  const float fRange = plMath::Clamp(m_fPreferredDistance, 6.0f, 16.0f);
  plAiTacticalQueryDesc desc = plAiTacticalQueryDesc::MakeFromPreset(plAiTacticalQueryPreset::TakeCoverFromTarget, vPosition, m_vThreat, true, 0.0f, fRange);
  desc.m_hClaimant = hSelf;

  // cover right next to the enemy is no cover, and too far away to hit it is no fight
  plAiTacticalScorerDesc& band = desc.m_Scorers.ExpandAndGetRef();
  band.m_Type = plAiTacticalScorerDesc::Type::DistanceBandToThreat;
  band.m_fParam0 = plMath::Max(4.0f, m_fPreferredDistance * 0.5f);
  band.m_fParam1 = m_fPreferredDistance * 1.5f + 4.0f;
  band.m_fWeight = 0.5f;

  m_uiQuery = pTactical->SubmitQuery(desc);
}

void plFpsAiCoverComponent::Update()
{
  if (!m_bDrivenByBrain)
    Step((float)GetWorld()->GetClock().GetTimeDiff().GetSeconds());
}
