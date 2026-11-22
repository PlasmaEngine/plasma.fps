#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Character/FpsLadderComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsLadderComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("HalfExtents", m_vHalfExtents)->AddAttributes(new plDefaultValueAttribute(plVec3(0.3f, 0.4f, 2.0f)), new plClampValueAttribute(plVec3(0.05f), plVariant())),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plBoxVisualizerAttribute("HalfExtents", 2.0f, plColorScheme::LightUI(plColorScheme::Orange)),
    new plBoxManipulatorAttribute("HalfExtents", 2.0f, true),
    new plDirectionVisualizerAttribute(plBasisAxis::PositiveX, 0.6f, plColorScheme::LightUI(plColorScheme::Orange)),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsLadderComponent::plFpsLadderComponent() = default;
plFpsLadderComponent::~plFpsLadderComponent() = default;

void plFpsLadderComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  inout_stream.GetStream() << m_vHalfExtents;
}

void plFpsLadderComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  inout_stream.GetStream() >> m_vHalfExtents;
}

void plFpsLadderComponent::OnActivated()
{
  SUPER::OnActivated();
  GetWorld()->GetOrCreateModule<plFpsWorldModule>()->RegisterLadder(this);
}

void plFpsLadderComponent::OnDeactivated()
{
  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    pModule->UnregisterLadder(this);

  SUPER::OnDeactivated();
}

bool plFpsLadderComponent::ContainsPoint(const plVec3& vFootPosition, float fRadius) const
{
  const plTransform t = GetOwner()->GetGlobalTransform();
  const plVec3 vLocal = t.GetInverse().TransformPosition(vFootPosition);
  // the inverse transform also removes the object's scale, so the box is compared in unscaled local units, and the
  // radius (world units) and the step below the box are scaled into them as well
  const plVec3 vHalf = m_vHalfExtents;
  const float fScaleX = plMath::Max(plMath::Abs(t.m_vScale.x), 0.0001f);
  const float fScaleZ = plMath::Max(plMath::Abs(t.m_vScale.z), 0.0001f);

  // the foot may start slightly below the box (standing on the floor in front of it)
  return plMath::Abs(vLocal.x) <= vHalf.x + fRadius / fScaleX && plMath::Abs(vLocal.y) <= vHalf.y && vLocal.z >= -vHalf.z - 0.1f / fScaleZ && vLocal.z <= vHalf.z;
}

plVec3 plFpsLadderComponent::GetClimbDirection() const
{
  plVec3 vDir = -(GetOwner()->GetGlobalRotation() * plVec3::MakeAxisX());
  vDir.z = 0.0f;
  vDir.NormalizeIfNotZero(plVec3::MakeAxisX()).IgnoreResult();
  return vDir;
}

float plFpsLadderComponent::GetTopHeight() const
{
  return GetOwner()->GetGlobalPosition().z + m_vHalfExtents.z * GetOwner()->GetGlobalScaling().z;
}

float plFpsLadderComponent::GetBottomHeight() const
{
  return GetOwner()->GetGlobalPosition().z - m_vHalfExtents.z * GetOwner()->GetGlobalScaling().z;
}
