#include <FpsPlugin/FpsPCH.h>

#include <Core/Interfaces/PhysicsWorldModule.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Items/FpsInteractableComponent.h>
#include <FpsPlugin/Items/FpsInteractorComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsInteractorComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("InteractionLayer", m_uiInteractionLayer)->AddAttributes(new plDynamicEnumAttribute("PhysicsCollisionLayer")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(SetUseHeld, In, "Held"),
    PL_SCRIPT_FUNCTION_PROPERTY(Use),
    PL_SCRIPT_FUNCTION_PROPERTY(GetFocusedObject),
    PL_SCRIPT_FUNCTION_PROPERTY(GetPrompt),
    PL_SCRIPT_FUNCTION_PROPERTY(GetUseProgress),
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

plFpsInteractorComponent::plFpsInteractorComponent() = default;
plFpsInteractorComponent::~plFpsInteractorComponent() = default;

void plFpsInteractorComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  inout_stream.GetStream() << m_uiInteractionLayer;
}

void plFpsInteractorComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  inout_stream.GetStream() >> m_uiInteractionLayer;
}

void plFpsInteractorComponent::SetUseHeld(bool bHeld)
{
  m_bUseHeld = bHeld;
}

bool plFpsInteractorComponent::Use()
{
  plFpsInteractableComponent* pFocus = GetFocused();
  if (pFocus == nullptr || !pFocus->HasRequiredItem(GetOwner()))
    return false;

  return pFocus->Use(GetOwner()->GetHandle());
}

plFpsInteractableComponent* plFpsInteractorComponent::GetFocused() const
{
  plFpsInteractableComponent* p = nullptr;
  if (!const_cast<plWorld*>(GetWorld())->TryGetComponent(m_hFocused, p))
    return nullptr;
  return p;
}

plGameObjectHandle plFpsInteractorComponent::GetFocusedObject() const
{
  const plFpsInteractableComponent* p = GetFocused();
  return p ? p->GetOwner()->GetHandle() : plGameObjectHandle();
}

void plFpsInteractorComponent::SetFocus(plFpsInteractableComponent* pFocus, plStringView sPrompt)
{
  const plComponentHandle hFocus = pFocus ? pFocus->GetHandle() : plComponentHandle();
  if (hFocus == m_hFocused && m_sPrompt == sPrompt)
    return;

  if (hFocus != m_hFocused)
    m_fUseProgress = 0.0f;

  m_hFocused = hFocus;
  m_sPrompt = sPrompt;

  plMsgFpsFocusChanged msg;
  msg.m_hInteractable = pFocus ? pFocus->GetOwner()->GetHandle() : plGameObjectHandle();
  msg.m_sPrompt = m_sPrompt;
  GetOwner()->SendMessage(msg);
}

plFpsInteractableComponent* plFpsInteractorComponent::FindTarget(const plVec3& vEye, const plVec3& vDir) const
{
  const plWorld* pWorld = GetWorld();
  const plFpsWorldModule* pModule = pWorld->GetModule<plFpsWorldModule>();
  if (pModule == nullptr)
    return nullptr;

  float fMaxUseRay = 5.0f;
  for (const plComponentHandle& h : pModule->GetInteractables())
  {
    const plFpsInteractableComponent* pInteractable = nullptr;
    if (pWorld->TryGetComponent(h, pInteractable) && pInteractable->IsActiveAndSimulating())
      fMaxUseRay = plMath::Max(fMaxUseRay, plMath::Min(pInteractable->m_fUseDistance, 50.0f));
  }

  const plPhysicsWorldModuleInterface* pPhysics = pWorld->GetModule<plPhysicsWorldModuleInterface>();

  // 1. what the actor looks at
  if (pPhysics != nullptr)
  {
    plPhysicsQueryParameters params(m_uiInteractionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic | plPhysicsShapeType::Query | plPhysicsShapeType::Trigger);
    params.m_bIgnoreInitialOverlap = true;

    plPhysicsCastResultArray hits;
    pPhysics->RaycastAll(hits, vEye, vDir, fMaxUseRay, params);

    float fBest = plMath::MaxValue<float>();
    plFpsInteractableComponent* pBest = nullptr;
    for (const plPhysicsCastResult& hit : hits.m_Results)
    {
      const plGameObject* pObject = nullptr;
      if (hit.m_fDistance >= fBest || !pWorld->TryGetObject(hit.m_hShapeObject, pObject))
        continue;

      // skip the actor's own shapes
      bool bOwn = false;
      for (const plGameObject* p = pObject; p != nullptr; p = p->GetParent())
        bOwn |= (p == GetOwner());
      if (bOwn)
        continue;

      plFpsInteractableComponent* pInteractable = plFpsUtils::FindComponentInParents<plFpsInteractableComponent>(const_cast<plGameObject*>(pObject));
      fBest = hit.m_fDistance;
      pBest = (pInteractable != nullptr && pInteractable->IsActiveAndSimulating() && hit.m_fDistance <= pInteractable->m_fUseDistance) ? pInteractable : nullptr;
    }

    if (pBest != nullptr)
      return pBest;
  }

  // 2. without a shape: the interactable closest to the view direction within its distance, if nothing is in between
  auto IsVisible = [&](const plFpsInteractableComponent* pInteractable, const plVec3& vToDir, float fDist) -> bool
  {
    if (pPhysics == nullptr)
      return true;

    plPhysicsQueryParameters params(m_uiInteractionLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
    params.m_bIgnoreInitialOverlap = true;

    plPhysicsCastResultArray hits;
    pPhysics->RaycastAll(hits, vEye, vToDir, fDist, params);

    for (const plPhysicsCastResult& hit : hits.m_Results)
    {
      const plGameObject* pObject = nullptr;
      if (!pWorld->TryGetObject(hit.m_hShapeObject, pObject))
        continue;

      // the actor's own shapes and the interactable's own shapes do not block it
      bool bIgnore = false;
      for (const plGameObject* p = pObject; p != nullptr; p = p->GetParent())
        bIgnore |= (p == GetOwner() || p == pInteractable->GetOwner());

      if (!bIgnore)
        return false;
    }

    return true;
  };

  plFpsInteractableComponent* pBest = nullptr;
  float fBestAngle = 0.95f;
  for (const plComponentHandle& h : pModule->GetInteractables())
  {
    plFpsInteractableComponent* pInteractable = nullptr;
    if (!const_cast<plWorld*>(pWorld)->TryGetComponent(h, pInteractable) || !pInteractable->IsActiveAndSimulating())
      continue;

    plVec3 vTo = pInteractable->GetOwner()->GetGlobalPosition() - vEye;
    const float fDist = vTo.GetLengthAndNormalize();
    const float fDot = vTo.Dot(vDir);

    if (fDist <= pInteractable->m_fUseDistance && fDot > fBestAngle && IsVisible(pInteractable, vTo, fDist))
    {
      fBestAngle = fDot;
      pBest = pInteractable;
    }
  }

  return pBest;
}

void plFpsInteractorComponent::Update()
{
  const float fDelta = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds();

  const bool bHeld = m_bUseHeld;
  const bool bPressed = bHeld && !m_bUseHeldBefore;
  m_bUseHeldBefore = bHeld;
  m_bUseHeld = false;

  if (!bHeld)
    m_bUseReleaseRequired = false;

  const plFpsActorComponent* pActor = plFpsActorComponent::FindActor(GetOwner());
  if (pActor != nullptr && pActor->IsDead())
  {
    SetFocus(nullptr, plStringView());
    m_fUseProgress = 0.0f;
    return;
  }

  const plGameObject* pEye = pActor ? pActor->GetViewObjectOrSelf() : GetOwner();
  plFpsInteractableComponent* pBest = FindTarget(pEye->GetGlobalPosition(), pEye->GetGlobalDirForwards().GetNormalized());

  if (pBest == nullptr || !pBest->IsUsable())
  {
    SetFocus(nullptr, plStringView());
    m_fUseProgress = 0.0f;
    return;
  }

  const bool bHasItem = pBest->HasRequiredItem(GetOwner());
  SetFocus(pBest, bHasItem ? pBest->m_sPrompt.GetView() : pBest->m_sMissingItemPrompt.GetView());

  if (!bHasItem)
    return;

  if (pBest->m_HoldTime.IsPositive())
  {
    if (bHeld && !m_bUseReleaseRequired)
    {
      m_fUseProgress += fDelta / pBest->m_HoldTime.AsFloatInSeconds();
      if (m_fUseProgress >= 1.0f)
      {
        pBest->Use(GetOwner()->GetHandle());
        m_fUseProgress = 0.0f;
        m_bUseReleaseRequired = true;
      }
    }
    else if (!bHeld)
    {
      m_fUseProgress = 0.0f;
    }
  }
  else if (bPressed)
  {
    pBest->Use(GetOwner()->GetHandle());
  }
}
