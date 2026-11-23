#include <FpsPlugin/FpsPCH.h>

#include <AiPlugin/Navigation/Components/NavBlockerComponent.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Items/FpsDoorComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsDoorComponent, 2, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("OpenOffset", m_vOpenOffset)->AddAttributes(new plDefaultValueAttribute(plVec3(0.0f, 0.0f, 2.2f)), new plSuffixAttribute(" m")),
    PL_MEMBER_PROPERTY("OpenTime", m_OpenTime)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(0.6)), new plClampValueAttribute(plTime::MakeZero(), plVariant())),
    PL_MEMBER_PROPERTY("AutoClose", m_AutoClose)->AddAttributes(new plClampValueAttribute(plTime::MakeZero(), plVariant())),
    PL_MEMBER_PROPERTY("StartOpen", m_bStartOpen),
    PL_ACCESSOR_PROPERTY("MovePrefab", GetMovePrefabFile, SetMovePrefabFile)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_Prefab", plDependencyFlags::Package)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgFpsUse, OnMsgUse),
  }
  PL_END_MESSAGEHANDLERS;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(Open),
    PL_SCRIPT_FUNCTION_PROPERTY(Close),
    PL_SCRIPT_FUNCTION_PROPERTY(IsOpen),
    PL_SCRIPT_FUNCTION_PROPERTY(GetOpenAmount),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsDoorComponent::plFpsDoorComponent() = default;
plFpsDoorComponent::~plFpsDoorComponent() = default;

void plFpsDoorComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_vOpenOffset;
  s << m_OpenTime;
  s << m_AutoClose;
  s << m_bStartOpen;
  s << m_hMovePrefab;
}

void plFpsDoorComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_vOpenOffset;
  s >> m_OpenTime;
  s >> m_AutoClose;
  s >> m_bStartOpen;

  if (inout_stream.GetComponentTypeVersion(GetStaticRTTI()) >= 2)
    s >> m_hMovePrefab;
}

plVec3 plFpsDoorComponent::ComputeOffset(const plVec3& vOpenOffset, float fAmount)
{
  const float t = plMath::Saturate(fAmount);
  return vOpenOffset * (t * t * (3.0f - 2.0f * t));
}

void plFpsDoorComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  plFpsUtils::PreloadEffectPrefab(m_hMovePrefab);

  m_vClosedPosition = GetOwner()->GetLocalPosition();
  m_bWantOpen = m_bStartOpen;
  m_fAmount = m_bStartOpen ? 1.0f : 0.0f;
  m_OpenSince = GetWorld()->GetClock().GetAccumulatedTime();

  GetOwner()->SetLocalPosition(m_vClosedPosition + ComputeOffset(m_vOpenOffset, m_fAmount));
}

void plFpsDoorComponent::UpdateNavBlocker()
{
  // mostly shut counts as shut: an agent cannot get through the gap
  const bool bBlock = m_fAmount < 0.75f;

  plAiNavBlockerComponent* pBlocker = nullptr;
  if (!GetWorld()->TryGetComponent(m_hNavBlocker, pBlocker))
  {
    // one placed with the door: on it or on a direct child
    if (!GetOwner()->TryGetComponentOfBaseType(pBlocker))
    {
      for (auto it = GetOwner()->GetChildren(); it.IsValid() && pBlocker == nullptr; ++it)
        it->TryGetComponentOfBaseType(pBlocker);
    }

    // none placed: one the size of the door, on a child at the centre of its bounds (the mesh need not be centred on
    // the door's origin), so it moves with the door
    if (pBlocker == nullptr)
    {
      const plBoundingBoxSphere bounds = GetOwner()->GetGlobalBounds();
      if (!bounds.IsValid())
        return; // the mesh has not loaded yet

      const plBoundingBox box = bounds.GetBox();

      plGameObjectDesc desc;
      desc.m_sName.Assign("NavBlocker");
      desc.m_hParent = GetOwner()->GetHandle();
      desc.m_bDynamic = true;
      desc.m_LocalPosition = GetOwner()->GetGlobalTransform().GetInverse().TransformPosition(box.GetCenter());

      // the box is sized from world-aligned bounds, so it stays world-aligned however the door is turned
      desc.m_LocalRotation = GetOwner()->GetGlobalRotation().GetInverse();

      // and unscaled: a grey-box door is often a cube scaled to size
      const plVec3 vScale = GetOwner()->GetGlobalScaling();
      desc.m_LocalScaling.Set(1.0f / plMath::Max(vScale.x, 0.001f), 1.0f / plMath::Max(vScale.y, 0.001f), 1.0f / plMath::Max(vScale.z, 0.001f));

      plGameObject* pChild = nullptr;
      GetWorld()->CreateObject(desc, pChild);

      plAiNavBlockerComponent::CreateComponent(pChild, pBlocker);
      pBlocker->m_vBoxSize = box.GetHalfExtents() * 2.0f;
      pBlocker->m_Mode = plAiNavBlockerMode::Block;
    }

    m_hNavBlocker = pBlocker->GetHandle();
  }

  pBlocker->SetBlocked(bBlock);
}

void plFpsDoorComponent::Open()
{
  m_bWantOpen = true;
}

void plFpsDoorComponent::Close()
{
  m_bWantOpen = false;
}

void plFpsDoorComponent::OnMsgUse(plMsgFpsUse& msg)
{
  PL_IGNORE_UNUSED(msg);
  m_bWantOpen = !m_bWantOpen;
}

bool plFpsDoorComponent::IsDoorwayBlocked() const
{
  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  if (pModule == nullptr)
    return false;

  // the door's bounds where it is now and where it closes to, with room for a capsule around the feet
  plBoundingBoxSphere bounds = GetOwner()->GetGlobalBounds();
  if (!bounds.IsValid())
    return false;

  plBoundingBox box = bounds.GetBox();
  const plVec3 vToClosed = (GetOwner()->GetParent() ? GetOwner()->GetParent()->GetGlobalTransform().TransformPosition(m_vClosedPosition) : m_vClosedPosition) - GetOwner()->GetGlobalPosition();
  box.ExpandToInclude(box.m_vMin + vToClosed);
  box.ExpandToInclude(box.m_vMax + vToClosed);
  box.Grow(plVec3(0.35f, 0.35f, 0.0f));

  for (const plComponentHandle& h : pModule->GetHealthComponents())
  {
    const plFpsHealthComponent* pHealth = nullptr;
    if (!GetWorld()->TryGetComponent(h, pHealth) || pHealth->IsDead())
      continue;

    // a character's feet and middle
    const plVec3 vFeet = pHealth->GetOwner()->GetGlobalPosition();
    if (box.Contains(vFeet) || box.Contains(vFeet + plVec3(0, 0, 0.9f)))
      return true;
  }

  return false;
}

void plFpsDoorComponent::Update()
{
  UpdateNavBlocker();

  const float fTarget = m_bWantOpen ? 1.0f : 0.0f;
  const plTime now = GetWorld()->GetClock().GetAccumulatedTime();

  if (m_fAmount != fTarget)
  {
    if (!m_bMoving)
    {
      m_bMoving = true;
      plFpsUtils::SpawnEffect(GetWorld(), m_hMovePrefab, plTransform::MakeIdentity(), nullptr, GetOwner());
    }

    // a closing door does not crush: someone in the doorway opens it again, as a lift door does
    if (!m_bWantOpen && IsDoorwayBlocked())
    {
      m_bWantOpen = true;
      return;
    }

    const float fDelta = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds();
    const float fStep = m_OpenTime.IsPositive() ? fDelta / m_OpenTime.AsFloatInSeconds() : 1.0f;

    m_fAmount = m_bWantOpen ? plMath::Min(1.0f, m_fAmount + fStep) : plMath::Max(0.0f, m_fAmount - fStep);
    GetOwner()->SetLocalPosition(m_vClosedPosition + ComputeOffset(m_vOpenOffset, m_fAmount));

    if (m_fAmount == 1.0f)
      m_OpenSince = now;
  }
  else if (m_bMoving)
  {
    m_bMoving = false;
  }
  else if (m_bWantOpen && m_AutoClose.IsPositive() && now - m_OpenSince >= m_AutoClose)
  {
    m_bWantOpen = false;
  }
}
