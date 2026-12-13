// FPS-STARTER-PCH (Create FPS Player puts your plugin's precompiled header here)

#include "FpsStarterRulesComponent.h"

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsGameFramework/GameMode/FpsRulesComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(FpsStarterRulesComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("TimeLimit", m_fTimeLimit)->AddAttributes(new plDefaultValueAttribute(300.0f), new plClampValueAttribute(10.0f, 3600.0f)),
    PL_MEMBER_PROPERTY("ScoreTarget", m_iScoreTarget)->AddAttributes(new plDefaultValueAttribute(1500), new plClampValueAttribute(1, 1000000)),
    PL_MEMBER_PROPERTY("KillPoints", m_iKillPoints)->AddAttributes(new plDefaultValueAttribute(100)),
    PL_MEMBER_PROPERTY("FreezeSeconds", m_fFreezeSeconds)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 60.0f)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgFpsMatchStarted, OnMatchStarted),
    PL_MESSAGE_HANDLER(plMsgFpsMatchEnded, OnMatchEnded),
    PL_MESSAGE_HANDLER(plMsgFpsGameEvent, OnGameEvent),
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

FpsStarterRulesComponent::FpsStarterRulesComponent() = default;
FpsStarterRulesComponent::~FpsStarterRulesComponent() = default;

void FpsStarterRulesComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s << m_fTimeLimit;
  s << m_iScoreTarget;
  s << m_iKillPoints;
  s << m_fFreezeSeconds;
}

void FpsStarterRulesComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s >> m_fTimeLimit;
  s >> m_iScoreTarget;
  s >> m_iKillPoints;
  s >> m_fFreezeSeconds;
}

plFpsRulesComponent* FpsStarterRulesComponent::GetRules()
{
  plFpsRulesComponent* pRules = nullptr;
  GetOwner()->TryGetComponentOfBaseType(pRules);
  return pRules;
}

void FpsStarterRulesComponent::OnMatchStarted(plMsgFpsMatchStarted& msg)
{
  PL_IGNORE_UNUSED(msg);

  plFpsRulesComponent* pRules = GetRules();
  if (pRules == nullptr)
    return;

  // the freeze counts against the clock: the match runs Time Limit after it
  m_bRunning = true;
  m_bFrozen = m_fFreezeSeconds > 0.0f;
  pRules->SetTimeLimit(m_fTimeLimit + m_fFreezeSeconds);
  pRules->SetDamageEnabled(!m_bFrozen);
}

void FpsStarterRulesComponent::OnMatchEnded(plMsgFpsMatchEnded& msg)
{
  PL_IGNORE_UNUSED(msg);
  m_bRunning = false;

  // the mode shows the result
  if (plFpsRulesComponent* pRules = GetRules())
    pRules->SetObjectiveText("");
}

void FpsStarterRulesComponent::OnGameEvent(plMsgFpsGameEvent& msg)
{
  if (!m_bRunning || msg.m_Type != plFpsGameEventType::Died)
    return;

  // no points for falling off the map or killing yourself
  if (msg.m_hInstigator.IsInvalidated() || msg.m_hInstigator == msg.m_hObject)
    return;

  plFpsRulesComponent* pRules = GetRules();
  if (pRules == nullptr)
    return;

  pRules->AddScore(msg.m_hInstigator, m_iKillPoints);

  if (pRules->GetScore(msg.m_hInstigator) >= m_iScoreTarget)
  {
    plStringBuilder sReason;
    sReason.SetFormat("Reached {} points", m_iScoreTarget);
    pRules->EndMatch(msg.m_hInstigator, sReason);
  }
}

void FpsStarterRulesComponent::Update()
{
  plFpsRulesComponent* pRules = GetRules();
  if (!m_bRunning || pRules == nullptr)
    return;

  const double fTimeLeft = pRules->GetTimeLeft();

  plStringBuilder sText;

  if (m_bFrozen)
  {
    // the freeze is the first Freeze Seconds of the clock
    const double fFight = fTimeLeft - m_fTimeLimit;
    if (fFight > 0.0)
    {
      sText.SetFormat("Fight in {}", (plInt32)plMath::Ceil(fFight));
      pRules->SetObjectiveText(sText);
      return;
    }

    m_bFrozen = false;
    pRules->SetDamageEnabled(true);
  }

  const plInt32 iSeconds = (plInt32)plMath::Ceil(plMath::Max(0.0, fTimeLeft));
  sText.SetFormat("First to {}  -  {}:{} left", m_iScoreTarget, iSeconds / 60, plArgI(iSeconds % 60, 2, true));
  pRules->SetObjectiveText(sText);
}
