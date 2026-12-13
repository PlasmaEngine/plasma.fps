#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Player/FpsAimAssistComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsAimAssistComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Slowdown", m_fSlowdown)->AddAttributes(new plDefaultValueAttribute(0.55f), new plClampValueAttribute(0.1f, 1.0f)),
    PL_MEMBER_PROPERTY("Magnetism", m_fMagnetism)->AddAttributes(new plDefaultValueAttribute(35.0f), new plClampValueAttribute(0.0f, 180.0f)),
    PL_MEMBER_PROPERTY("Range", m_fRange)->AddAttributes(new plDefaultValueAttribute(35.0f), new plClampValueAttribute(1.0f, 200.0f)),
    PL_MEMBER_PROPERTY("ConeDegrees", m_fConeDegrees)->AddAttributes(new plDefaultValueAttribute(8.0f), new plClampValueAttribute(0.5f, 45.0f)),
    PL_MEMBER_PROPERTY("TargetHeight", m_fTargetHeight)->AddAttributes(new plDefaultValueAttribute(1.1f)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(Compute, In, "StickMagnitude"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetSensitivityScale),
    PL_SCRIPT_FUNCTION_PROPERTY(GetYawPull),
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

plFpsAimAssistComponent::plFpsAimAssistComponent() = default;
plFpsAimAssistComponent::~plFpsAimAssistComponent() = default;

void plFpsAimAssistComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  inout_stream.GetStream() << m_fSlowdown << m_fMagnetism << m_fRange << m_fConeDegrees << m_fTargetHeight;
}

void plFpsAimAssistComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  inout_stream.GetStream() >> m_fSlowdown >> m_fMagnetism >> m_fRange >> m_fConeDegrees >> m_fTargetHeight;
}

bool plFpsAimAssistComponent::Compute(float fStickMagnitude)
{
  m_fSensitivityScale = 1.0f;
  m_fYawPull = 0.0f;

  if (fStickMagnitude <= 0.05f)
    return false;

  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  if (pModule == nullptr)
    return false;

  const plFpsActorComponent* pActor = plFpsActorComponent::FindActor(GetOwner());
  const plGameObject* pSelf = pActor ? pActor->GetOwner() : GetOwner();
  const plGameObject* pEye = pActor ? pActor->GetViewObjectOrSelf() : GetOwner();
  const plVec3 vViewPos = pEye->GetGlobalPosition();
  const plVec3 vViewFwd = pEye->GetGlobalDirForwards();
  const float fDelta = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds();

  float fBestDistSq = plMath::MaxValue<float>();
  bool bFound = false;

  for (const plComponentHandle& hHealth : pModule->GetHealthComponents())
  {
    const plFpsHealthComponent* pOther = nullptr;
    if (!GetWorld()->TryGetComponent(hHealth, pOther) || pOther->IsDead() || pOther->GetOwner() == pSelf)
      continue;
    if (!pModule->CanDamage(pOther->GetOwner(), pSelf))
      continue;

    const plVec3 vTargetPos = pOther->GetOwner()->GetGlobalPosition() + plVec3(0.0f, 0.0f, m_fTargetHeight);
    const Result res = ComputeForTarget(vViewPos, vViewFwd, vTargetPos, m_fRange, m_fConeDegrees, m_fSlowdown, m_fMagnetism, fStickMagnitude, fDelta);
    if (!res.m_bTargetInCone)
      continue;

    const float fDistSq = (vTargetPos - vViewPos).GetLengthSquared();
    if (fDistSq < fBestDistSq)
    {
      fBestDistSq = fDistSq;
      m_fSensitivityScale = res.m_fSlowdownScale;
      m_fYawPull = res.m_fYawPullRadians;
      bFound = true;
    }
  }

  return bFound;
}

plFpsAimAssistComponent::Result plFpsAimAssistComponent::ComputeForTarget(const plVec3& vViewPos, const plVec3& vViewForward, const plVec3& vTargetPos,
  float fRange, float fConeDegrees, float fSlowdown, float fMagnetismDegPerSec, float fStickMagnitude, float fDelta)
{
  Result out;
  if (fRange <= 0.0f || fConeDegrees <= 0.0f || fStickMagnitude <= 0.01f)
    return out;

  const plVec3 vTo = vTargetPos - vViewPos;
  const float fDist = vTo.GetLength();
  if (fDist < 0.25f || fDist > fRange)
    return out;

  plVec3 vFwd = vViewForward;
  if (vFwd.NormalizeIfNotZero().Failed())
    return out;

  const plVec3 vDir = vTo / fDist;
  const float fDot = plMath::Clamp(vFwd.Dot(vDir), -1.0f, 1.0f);
  const float fAngleDeg = plMath::ACos(fDot).GetDegree();
  if (fAngleDeg > fConeDegrees)
    return out;

  out.m_bTargetInCone = true;
  const float fCenterFactor = 1.0f - plMath::Clamp(fAngleDeg / fConeDegrees, 0.0f, 1.0f);
  out.m_fSlowdownScale = plMath::Lerp(1.0f, plMath::Clamp(fSlowdown, 0.1f, 1.0f), fCenterFactor);

  // horizontal signed angle from the view towards the target (positive turns left, a +Z yaw)
  plVec2 vFwd2(vFwd.x, vFwd.y);
  plVec2 vDir2(vDir.x, vDir.y);
  if (vFwd2.NormalizeIfNotZero().Succeeded() && vDir2.NormalizeIfNotZero().Succeeded())
  {
    const float fYawErr = plMath::ATan2(vFwd2.x * vDir2.y - vFwd2.y * vDir2.x, vFwd2.Dot(vDir2)).GetRadian();
    const float fMaxStep = plAngle::MakeFromDegree(fMagnetismDegPerSec * plMath::Clamp(fStickMagnitude, 0.0f, 1.0f) * fCenterFactor * plMath::Max(0.0f, fDelta)).GetRadian();
    out.m_fYawPullRadians = plMath::Clamp(fYawErr, -fMaxStep, fMaxStep);
  }

  return out;
}
