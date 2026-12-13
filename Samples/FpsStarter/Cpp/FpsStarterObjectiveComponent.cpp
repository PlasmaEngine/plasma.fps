// FPS-STARTER-PCH (Create FPS Player puts your plugin's precompiled header here)

#include "FpsStarterObjectiveComponent.h"

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsGameFramework/GameMode/FpsMission.h>
#include <FpsPlugin/Core/FpsMessages.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(FpsStarterObjectiveComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("UsesNeeded", m_uiUsesNeeded)->AddAttributes(new plDefaultValueAttribute(3), new plClampValueAttribute(1, 100)),
    PL_MEMBER_PROPERTY("Noun", m_sNoun)->AddAttributes(new plDefaultValueAttribute(plStringView("uploads"))),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgFpsObjectiveStarted, OnStarted),
    PL_MESSAGE_HANDLER(plMsgFpsUse, OnUse),
  }
  PL_END_MESSAGEHANDLERS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS Starter"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

FpsStarterObjectiveComponent::FpsStarterObjectiveComponent() = default;
FpsStarterObjectiveComponent::~FpsStarterObjectiveComponent() = default;

void FpsStarterObjectiveComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s << m_uiUsesNeeded;
  s << m_sNoun;
}

void FpsStarterObjectiveComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s >> m_uiUsesNeeded;
  s >> m_sNoun;
}

void FpsStarterObjectiveComponent::OnStarted(plMsgFpsObjectiveStarted& msg)
{
  // the mission made this objective current: show where the player stands
  PL_IGNORE_UNUSED(msg);
  ShowProgress();
}

void FpsStarterObjectiveComponent::OnUse(plMsgFpsUse& msg)
{
  PL_IGNORE_UNUSED(msg);

  plFpsObjectiveComponent* pObjective = nullptr;
  if (!GetOwner()->TryGetComponentOfBaseType(pObjective))
    return;

  // uses before the objective is current do not count
  if (!pObjective->IsActive() || pObjective->IsComplete())
    return;

  ++m_uiUses;
  ShowProgress();

  if (m_uiUses >= m_uiUsesNeeded)
    pObjective->Complete();
}

void FpsStarterObjectiveComponent::ShowProgress()
{
  plFpsObjectiveComponent* pObjective = nullptr;
  if (!GetOwner()->TryGetComponentOfBaseType(pObjective))
    return;

  const plUInt32 uiNeeded = plMath::Max(m_uiUsesNeeded, 1u);
  pObjective->SetProgress((float)m_uiUses / (float)uiNeeded);

  plStringBuilder sText;
  sText.SetFormat("{} of {} {}", m_uiUses, uiNeeded, m_sNoun);
  pObjective->SetProgressText(sText);
}
