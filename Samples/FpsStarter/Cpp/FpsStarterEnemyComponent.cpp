// FPS-STARTER-PCH (Create FPS Player puts your plugin's precompiled header here)

#include "FpsStarterEnemyComponent.h"

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(FpsStarterEnemyComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("PreferredDistance", m_fPreferredDistance)->AddAttributes(new plDefaultValueAttribute(10.0f), new plClampValueAttribute(0.0f, 100.0f)),
    PL_MEMBER_PROPERTY("UseCover", m_bUseCover)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("InvestigateSpeed", m_fInvestigateSpeed)->AddAttributes(new plDefaultValueAttribute(0.6f), new plClampValueAttribute(0.0f, 1.0f)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgFpsAiTargetSpotted, OnTargetSpotted),
    PL_MESSAGE_HANDLER(plMsgFpsAiTargetLost, OnTargetLost),
    PL_MESSAGE_HANDLER(plMsgFpsAiHeardNoise, OnHeardNoise),
    PL_MESSAGE_HANDLER(plMsgFpsAiArrived, OnArrived),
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

FpsStarterEnemyComponent::FpsStarterEnemyComponent() = default;
FpsStarterEnemyComponent::~FpsStarterEnemyComponent() = default;

void FpsStarterEnemyComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s << m_fPreferredDistance;
  s << m_bUseCover;
  s << m_fInvestigateSpeed;
}

void FpsStarterEnemyComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s >> m_fPreferredDistance;
  s >> m_bUseCover;
  s >> m_fInvestigateSpeed;
}

// the senses' events switch the state; Update acts on it every frame

void FpsStarterEnemyComponent::OnTargetSpotted(plMsgFpsAiTargetSpotted& msg)
{
  PL_IGNORE_UNUSED(msg);
  m_State = State::Fight;
}

void FpsStarterEnemyComponent::OnTargetLost(plMsgFpsAiTargetLost& msg)
{
  // walk to where it was last seen
  PL_IGNORE_UNUSED(msg);
  m_State = State::Investigate;
}

void FpsStarterEnemyComponent::OnHeardNoise(plMsgFpsAiHeardNoise& msg)
{
  // the senses keep the noise as the last known position
  PL_IGNORE_UNUSED(msg);
  if (m_State != State::Fight)
    m_State = State::Investigate;
}

void FpsStarterEnemyComponent::OnArrived(plMsgFpsAiArrived& msg)
{
  PL_IGNORE_UNUSED(msg);
  if (m_State != State::Investigate)
    return;

  // nothing here: forget the place and wait
  plFpsAiSensesComponent* pSenses = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pSenses))
    pSenses->ClearLastKnownPosition();

  m_State = State::Idle;
}

void FpsStarterEnemyComponent::Update()
{
  plFpsAiSensesComponent* pSenses = nullptr;
  plFpsAiMoverComponent* pMover = nullptr;
  plFpsAiGunnerComponent* pGunner = nullptr;
  if (!GetOwner()->TryGetComponentOfBaseType(pSenses) || !GetOwner()->TryGetComponentOfBaseType(pMover) || !GetOwner()->TryGetComponentOfBaseType(pGunner))
    return;

  plFpsAiCoverComponent* pCover = nullptr;
  if (m_bUseCover)
    GetOwner()->TryGetComponentOfBaseType(pCover);

  if (m_State == State::Fight)
  {
    pGunner->AimAtObject(pSenses->GetTarget());
    pGunner->SetEngaging(true);
    pMover->FaceTowards(pSenses->GetAimPoint());

    if (pCover != nullptr)
      pCover->FindCover(pSenses->GetThreatPosition());

    if (pCover != nullptr && pCover->HasCover())
    {
      // behind cover: duck while the gun rests or reloads, stand to fire over it
      pMover->MoveTo(pCover->GetStandPosition(), 0.35f, 1.0f);
      pCover->SetCrouched(pCover->IsAtCover() && pGunner->IsResting());
    }
    else
    {
      // in the open: close in to the preferred distance and hold it
      pMover->MoveTo(pSenses->GetThreatPosition(), m_fPreferredDistance, 1.0f);
    }

    return;
  }

  // not fighting: the gun rests and cover is given up
  pGunner->SetEngaging(false);
  pGunner->StopAiming();
  pMover->ClearFacing();

  if (pCover != nullptr)
  {
    pCover->ReleaseCover();
    pCover->SetCrouched(false);
  }

  if (m_State == State::Investigate && pSenses->HasLastKnownPosition())
    pMover->MoveTo(pSenses->GetLastKnownPosition(), 1.2f, m_fInvestigateSpeed);
  else if (pSenses->HasGameGoal())
    pMover->MoveTo(pSenses->GetGameGoal(), 2.0f, 1.0f); // the game mode's goal: hunt or capture
  else
    pMover->Stop();
}
