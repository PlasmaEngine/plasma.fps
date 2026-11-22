#include <FpsPlugin/FpsPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Items/FpsInteractableComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsInteractableComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Prompt", m_sPrompt)->AddAttributes(new plDefaultValueAttribute(plStringView("Use"))),
    PL_MEMBER_PROPERTY("UseDistance", m_fUseDistance)->AddAttributes(new plDefaultValueAttribute(2.0f), new plClampValueAttribute(0.1f, 50.0f)),
    PL_MEMBER_PROPERTY("HoldTime", m_HoldTime),
    PL_MEMBER_PROPERTY("SingleUse", m_bSingleUse),
    PL_MEMBER_PROPERTY("Enabled", m_bEnabled)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("RequiredItem", m_sRequiredItem),
    PL_MEMBER_PROPERTY("MissingItemPrompt", m_sMissingItemPrompt)->AddAttributes(new plDefaultValueAttribute(plStringView("Locked"))),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plSphereVisualizerAttribute("UseDistance", plColorScheme::LightUI(plColorScheme::Cyan)),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(IsUsable),
    PL_SCRIPT_FUNCTION_PROPERTY(SetEnabled, In, "Enabled"),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsInteractableComponent::plFpsInteractableComponent() = default;
plFpsInteractableComponent::~plFpsInteractableComponent() = default;

void plFpsInteractableComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_sPrompt;
  s << m_fUseDistance;
  s << m_HoldTime;
  s << m_bSingleUse;
  s << m_bEnabled;
  s << m_sRequiredItem;
  s << m_sMissingItemPrompt;
}

void plFpsInteractableComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_sPrompt;
  s >> m_fUseDistance;
  s >> m_HoldTime;
  s >> m_bSingleUse;
  s >> m_bEnabled;
  s >> m_sRequiredItem;
  s >> m_sMissingItemPrompt;
}

void plFpsInteractableComponent::OnActivated()
{
  SUPER::OnActivated();
  m_bUsed = false;
  GetWorld()->GetOrCreateModule<plFpsWorldModule>()->RegisterInteractable(this);
}

void plFpsInteractableComponent::OnDeactivated()
{
  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    pModule->UnregisterInteractable(this);

  SUPER::OnDeactivated();
}

bool plFpsInteractableComponent::HasRequiredItem(plGameObject* pUser) const
{
  if (m_sRequiredItem.IsEmpty())
    return true;

  const plFpsInventoryComponent* pInventory = plFpsUtils::FindComponentInParents<plFpsInventoryComponent>(pUser);
  return pInventory != nullptr && pInventory->GetItemCount(m_sRequiredItem) > 0;
}

bool plFpsInteractableComponent::Use(plGameObjectHandle hUser)
{
  if (!IsUsable())
    return false;

  plGameObject* pUser = nullptr;
  GetWorld()->TryGetObject(hUser, pUser);

  if (!HasRequiredItem(pUser))
    return false;

  m_bUsed = true;

  plMsgFpsUse msg;
  msg.m_hUser = hUser;
  GetOwner()->SendMessage(msg);
  return true;
}
