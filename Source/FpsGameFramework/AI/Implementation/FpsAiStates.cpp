#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/Utils/Blackboard.h>
#include <Core/World/World.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/AI/FpsAiStates.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>

namespace
{
  const plHashedString& SeesTargetEntry()
  {
    static const plHashedString s = plMakeHashedString("Fps_SeesTarget");
    return s;
  }

  const plHashedString& HasLastKnownEntry()
  {
    static const plHashedString s = plMakeHashedString("Fps_HasLastKnown");
    return s;
  }

  constexpr plInt32 ResultWorking = 0;
  constexpr plInt32 ResultDone = 1;
  constexpr plInt32 ResultFailed = 2;
} // namespace

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plStateMachineState_FpsAiBase, 1, plRTTINoAllocator)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ACCESSOR_PROPERTY("ResultEntry", GetResultEntry, SetResultEntry),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS AI"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plStateMachineState_FpsAiEngage, 1, plRTTIDefaultAllocator<plStateMachineState_FpsAiEngage>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("PreferredDistance", m_fPreferredDistance)->AddAttributes(new plDefaultValueAttribute(10.0f), new plClampValueAttribute(0.0f, 100.0f)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plStateMachineState_FpsAiTakeCover, 1, plRTTIDefaultAllocator<plStateMachineState_FpsAiTakeCover>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("ReleaseOnExit", m_bReleaseOnExit)->AddAttributes(new plDefaultValueAttribute(true)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plStateMachineState_FpsAiInvestigate, 1, plRTTIDefaultAllocator<plStateMachineState_FpsAiInvestigate>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Speed", m_fSpeed)->AddAttributes(new plDefaultValueAttribute(0.6f), new plClampValueAttribute(0.0f, 1.0f)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plStateMachineState_FpsAiGoToModeGoal, 1, plRTTIDefaultAllocator<plStateMachineState_FpsAiGoToModeGoal>)
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

//////////////////////////////////////////////////////////////////////////
// base

plStateMachineState_FpsAiBase::plStateMachineState_FpsAiBase(plStringView sName)
  : plStateMachineState(sName)
{
  m_sResultEntry.Assign("Fps_AiResult");
}

plStateMachineState_FpsAiBase::~plStateMachineState_FpsAiBase() = default;

bool plStateMachineState_FpsAiBase::GetBlocks(plStateMachineInstance& ref_instance, Blocks& out_blocks)
{
  plComponent* pComponent = plDynamicCast<plComponent*>(&ref_instance.GetOwner());
  if (pComponent == nullptr)
    return false;

  out_blocks.m_pOwner = pComponent->GetOwner();
  out_blocks.m_pOwner->TryGetComponentOfBaseType(out_blocks.m_pCover);

  return out_blocks.m_pOwner->TryGetComponentOfBaseType(out_blocks.m_pSenses) && out_blocks.m_pOwner->TryGetComponentOfBaseType(out_blocks.m_pMover) &&
         out_blocks.m_pOwner->TryGetComponentOfBaseType(out_blocks.m_pGunner);
}

void plStateMachineState_FpsAiBase::SetResult(plStateMachineInstance& ref_instance, plInt32 iResult) const
{
  if (m_sResultEntry.IsEmpty())
    return;

  if (const plSharedPtr<plBlackboard>& pBlackboard = ref_instance.GetBlackboard())
    pBlackboard->SetEntryValue(m_sResultEntry, iResult);
}

void plStateMachineState_FpsAiBase::OnEnter(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pFromState) const
{
  PL_IGNORE_UNUSED(pInstanceData);
  PL_IGNORE_UNUSED(pFromState);

  Blocks blocks;
  if (!GetBlocks(ref_instance, blocks))
  {
    SetResult(ref_instance, ResultFailed);
    return;
  }

  SetResult(ref_instance, Step(ref_instance, blocks, true));
}

void plStateMachineState_FpsAiBase::Update(plStateMachineInstance& ref_instance, void* pInstanceData, plTime deltaTime) const
{
  PL_IGNORE_UNUSED(pInstanceData);
  PL_IGNORE_UNUSED(deltaTime);

  Blocks blocks;
  if (!GetBlocks(ref_instance, blocks))
  {
    SetResult(ref_instance, ResultFailed);
    return;
  }

  // what the senses know, for the transitions
  if (const plSharedPtr<plBlackboard>& pBlackboard = ref_instance.GetBlackboard())
  {
    pBlackboard->SetEntryValue(SeesTargetEntry(), blocks.m_pSenses->CanSeeTarget());
    pBlackboard->SetEntryValue(HasLastKnownEntry(), blocks.m_pSenses->HasLastKnownPosition());
  }

  SetResult(ref_instance, Step(ref_instance, blocks, false));
}

plResult plStateMachineState_FpsAiBase::Serialize(plStreamWriter& inout_stream) const
{
  PL_SUCCEED_OR_RETURN(SUPER::Serialize(inout_stream));
  inout_stream << m_sResultEntry;
  return PL_SUCCESS;
}

plResult plStateMachineState_FpsAiBase::Deserialize(plStreamReader& inout_stream)
{
  PL_SUCCEED_OR_RETURN(SUPER::Deserialize(inout_stream));
  inout_stream >> m_sResultEntry;
  return PL_SUCCESS;
}

//////////////////////////////////////////////////////////////////////////
// engage

plStateMachineState_FpsAiEngage::plStateMachineState_FpsAiEngage(plStringView sName)
  : plStateMachineState_FpsAiBase(sName)
{
  m_sResultEntry.Assign("Fps_EngageResult");
}

plInt32 plStateMachineState_FpsAiEngage::Step(plStateMachineInstance& ref_instance, const Blocks& blocks, bool bEnter) const
{
  PL_IGNORE_UNUSED(ref_instance);
  PL_IGNORE_UNUSED(bEnter);

  if (!blocks.m_pSenses->CanSeeTarget())
  {
    blocks.m_pGunner->SetEngaging(false);
    return ResultFailed;
  }

  blocks.m_pGunner->AimAtObject(blocks.m_pSenses->GetTarget());
  blocks.m_pGunner->SetEngaging(true);
  blocks.m_pMover->FaceTowards(blocks.m_pSenses->GetAimPoint());
  blocks.m_pMover->MoveTo(blocks.m_pSenses->GetThreatPosition(), m_fPreferredDistance, 1.0f);
  return ResultWorking;
}

void plStateMachineState_FpsAiEngage::OnExit(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pToState) const
{
  PL_IGNORE_UNUSED(pInstanceData);
  PL_IGNORE_UNUSED(pToState);

  Blocks blocks;
  if (!GetBlocks(ref_instance, blocks))
    return;

  blocks.m_pGunner->SetEngaging(false);
  blocks.m_pGunner->StopAiming();
  blocks.m_pMover->ClearFacing();
  blocks.m_pMover->Stop();
}

plResult plStateMachineState_FpsAiEngage::Serialize(plStreamWriter& inout_stream) const
{
  PL_SUCCEED_OR_RETURN(SUPER::Serialize(inout_stream));
  inout_stream << m_fPreferredDistance;
  return PL_SUCCESS;
}

plResult plStateMachineState_FpsAiEngage::Deserialize(plStreamReader& inout_stream)
{
  PL_SUCCEED_OR_RETURN(SUPER::Deserialize(inout_stream));
  inout_stream >> m_fPreferredDistance;
  return PL_SUCCESS;
}

//////////////////////////////////////////////////////////////////////////
// take cover

plStateMachineState_FpsAiTakeCover::plStateMachineState_FpsAiTakeCover(plStringView sName)
  : plStateMachineState_FpsAiBase(sName)
{
  m_sResultEntry.Assign("Fps_CoverResult");
}

plInt32 plStateMachineState_FpsAiTakeCover::Step(plStateMachineInstance& ref_instance, const Blocks& blocks, bool bEnter) const
{
  PL_IGNORE_UNUSED(ref_instance);
  PL_IGNORE_UNUSED(bEnter);

  if (blocks.m_pCover == nullptr || !blocks.m_pSenses->HasThreat())
    return ResultFailed;

  // fire whenever the target is in sight, from cover or while running to it
  const bool bSeeing = blocks.m_pSenses->CanSeeTarget();
  if (bSeeing)
    blocks.m_pGunner->AimAtObject(blocks.m_pSenses->GetTarget());

  blocks.m_pGunner->SetEngaging(bSeeing);
  blocks.m_pMover->FaceTowards(bSeeing ? blocks.m_pSenses->GetAimPoint() : blocks.m_pSenses->GetThreatPosition() + plVec3(0.0f, 0.0f, 1.2f));

  blocks.m_pCover->FindCover(blocks.m_pSenses->GetThreatPosition());
  if (!blocks.m_pCover->HasCover())
    return ResultWorking;

  blocks.m_pMover->MoveTo(blocks.m_pCover->GetStandPosition(), 0.35f, 1.0f);

  const bool bAtCover = blocks.m_pCover->IsAtCover();
  blocks.m_pCover->SetCrouched(bAtCover && !blocks.m_pCover->IsHighCover() && blocks.m_pGunner->IsResting());
  return bAtCover ? ResultDone : ResultWorking;
}

void plStateMachineState_FpsAiTakeCover::OnExit(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pToState) const
{
  PL_IGNORE_UNUSED(pInstanceData);
  PL_IGNORE_UNUSED(pToState);

  Blocks blocks;
  if (!GetBlocks(ref_instance, blocks))
    return;

  blocks.m_pGunner->SetEngaging(false);
  blocks.m_pGunner->StopAiming();
  blocks.m_pMover->ClearFacing();

  if (blocks.m_pCover != nullptr)
  {
    blocks.m_pCover->SetCrouched(false);
    if (m_bReleaseOnExit)
      blocks.m_pCover->ReleaseCover();
  }
}

plResult plStateMachineState_FpsAiTakeCover::Serialize(plStreamWriter& inout_stream) const
{
  PL_SUCCEED_OR_RETURN(SUPER::Serialize(inout_stream));
  inout_stream << m_bReleaseOnExit;
  return PL_SUCCESS;
}

plResult plStateMachineState_FpsAiTakeCover::Deserialize(plStreamReader& inout_stream)
{
  PL_SUCCEED_OR_RETURN(SUPER::Deserialize(inout_stream));
  inout_stream >> m_bReleaseOnExit;
  return PL_SUCCESS;
}

//////////////////////////////////////////////////////////////////////////
// investigate

plStateMachineState_FpsAiInvestigate::plStateMachineState_FpsAiInvestigate(plStringView sName)
  : plStateMachineState_FpsAiBase(sName)
{
  m_sResultEntry.Assign("Fps_InvestigateResult");
}

plInt32 plStateMachineState_FpsAiInvestigate::Step(plStateMachineInstance& ref_instance, const Blocks& blocks, bool bEnter) const
{
  PL_IGNORE_UNUSED(ref_instance);

  if (!blocks.m_pSenses->HasLastKnownPosition())
    return bEnter ? ResultFailed : ResultDone;

  blocks.m_pMover->MoveTo(blocks.m_pSenses->GetLastKnownPosition(), 1.2f, m_fSpeed);

  // the mover reports the outcome of the goal it is given
  if (!bEnter && blocks.m_pMover->HasArrived())
  {
    blocks.m_pSenses->ClearLastKnownPosition();
    return ResultDone;
  }

  return ResultWorking;
}

void plStateMachineState_FpsAiInvestigate::OnExit(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pToState) const
{
  PL_IGNORE_UNUSED(pInstanceData);
  PL_IGNORE_UNUSED(pToState);

  Blocks blocks;
  if (GetBlocks(ref_instance, blocks))
    blocks.m_pMover->Stop();
}

plResult plStateMachineState_FpsAiInvestigate::Serialize(plStreamWriter& inout_stream) const
{
  PL_SUCCEED_OR_RETURN(SUPER::Serialize(inout_stream));
  inout_stream << m_fSpeed;
  return PL_SUCCESS;
}

plResult plStateMachineState_FpsAiInvestigate::Deserialize(plStreamReader& inout_stream)
{
  PL_SUCCEED_OR_RETURN(SUPER::Deserialize(inout_stream));
  inout_stream >> m_fSpeed;
  return PL_SUCCESS;
}

//////////////////////////////////////////////////////////////////////////
// go to the mode's goal

plStateMachineState_FpsAiGoToModeGoal::plStateMachineState_FpsAiGoToModeGoal(plStringView sName)
  : plStateMachineState_FpsAiBase(sName)
{
  m_sResultEntry.Assign("Fps_ModeGoalResult");
}

plInt32 plStateMachineState_FpsAiGoToModeGoal::Step(plStateMachineInstance& ref_instance, const Blocks& blocks, bool bEnter) const
{
  PL_IGNORE_UNUSED(bEnter);

  plWorld* pWorld = ref_instance.GetOwnerWorld();
  const plFpsGameMode* pMode = pWorld != nullptr ? plFpsGameSession::Get().GetMode(pWorld) : nullptr;

  // asked every update: a hunted enemy moves
  plVec3 vGoal;
  if (pMode == nullptr || !pMode->QueryAiGoal(blocks.m_pOwner, vGoal))
  {
    blocks.m_pMover->Stop();
    return ResultFailed;
  }

  blocks.m_pMover->MoveTo(vGoal, 1.5f, 1.0f);
  return blocks.m_pMover->HasArrived() ? ResultDone : ResultWorking;
}

void plStateMachineState_FpsAiGoToModeGoal::OnExit(plStateMachineInstance& ref_instance, void* pInstanceData, const plStateMachineState* pToState) const
{
  PL_IGNORE_UNUSED(pInstanceData);
  PL_IGNORE_UNUSED(pToState);

  Blocks blocks;
  if (GetBlocks(ref_instance, blocks))
    blocks.m_pMover->Stop();
}
