#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <AiPlugin/Navigation/CrowdWorldModule.h>
#include <AiPlugin/Navigation/Navigation.h>
#include <AiPlugin/Navigation/NavMeshWorldModule.h>
#include <FpsGameFramework/GameMode/FpsAiMover.h>
#include <RendererCore/Debug/DebugRendererContext.h>

namespace
{
  /// A goal that moved further than this starts a new path search.
  constexpr float s_fGoalMoveTolerance = 1.0f;

  /// Moving less than this within s_StuckTime counts as stuck.
  constexpr float s_fStuckDistance = 0.3f;
  const plTime s_StuckTime = plTime::MakeFromSeconds(1.2);
  const plTime s_UnstickTime = plTime::MakeFromSeconds(0.6);

  /// Moving further than this between two updates is a teleport, not walking.
  constexpr float s_fTeleportDistance = 2.0f;

  /// How long to wait before searching again after a search found nothing.
  const plTime s_RetryTime = plTime::MakeFromSeconds(1.0);

  /// A search that takes longer than this (the agent is off the mesh, the sector has no floor) counts as no path.
  const plTime s_SearchTimeout = plTime::MakeFromSeconds(1.5);
} // namespace

plFpsAiMover::plFpsAiMover() = default;
plFpsAiMover::~plFpsAiMover() = default;

bool plFpsAiMover::BindNavmesh(plWorld* pWorld)
{
  plAiNavMeshWorldModule* pNavModule = pWorld->GetOrCreateModule<plAiNavMeshWorldModule>();
  if (pNavModule == nullptr || pNavModule->GetConfig().m_NavmeshConfigs.IsEmpty())
    return false;

  // the first navmesh config is the one sized for human characters
  plAiNavMesh* pNavMesh = pNavModule->GetNavMesh(pNavModule->GetConfig().m_NavmeshConfigs[0].m_sName);
  if (pNavMesh == nullptr)
    return false;

  if (m_pNavigation == nullptr)
  {
    m_pNavigation = PL_DEFAULT_NEW(plAiNavigation);

    // a character that stepped slightly off the mesh (pushed by physics) still finds itself on it
    m_pNavigation->m_fPolySearchRadius = 1.0f;
  }

  if (m_pNavigation->GetNavmesh() != pNavMesh)
  {
    m_pNavigation->SetNavmesh(pNavMesh);
    m_bHasGoal = false;
  }

  m_pNavigation->SetQueryFilter(pNavModule->GetPathSearchFilter(""));
  return true;
}

plFpsAiMover::Result plFpsAiMover::Update(plWorld* pWorld, const plVec3& vPosition, const plVec2& vForward, const plVec3& vGoal, float fArriveDistance, float fMaxSpeed, float fRadius, plVec3& out_vDirection)
{
  const plTime now = pWorld->GetClock().GetAccumulatedTime();

  plVec3 vStraight = vGoal - vPosition;
  vStraight.z = 0.0f;
  const float fGoalDistance = vStraight.GetLength();

  if (fGoalDistance <= fArriveDistance)
  {
    out_vDirection.SetZero();
    Stand(pWorld, vPosition, fRadius);
    return Result::Arrived;
  }

  vStraight /= fGoalDistance;

  if ((vPosition - m_vProgressSample).GetLengthSquared() > s_fStuckDistance * s_fStuckDistance)
  {
    m_vProgressSample = vPosition;
    m_fNoProgressSeconds = 0.0f;
  }

  if (now < m_UnstickUntil)
  {
    out_vDirection = m_vUnstickDirection;
    SubmitToCrowd(pWorld, vPosition, out_vDirection * fMaxSpeed, fMaxSpeed, fRadius, false);
    return Result::Moving;
  }

  if (!BindNavmesh(pWorld))
  {
    m_bHasPath = false;
    out_vDirection = vStraight;
    m_vLastDirection = vStraight;
    return Result::NoPath;
  }

  // a jump no walking explains (a respawn, a teleport): the corridor cannot slide there, search from the new place
  if (m_bHasLastPosition && (vPosition - m_vLastPosition).GetLengthSquared() > plMath::Square(s_fTeleportDistance))
  {
    m_pNavigation->CancelNavigation();
    m_bHasGoal = false;
    m_bHasPath = false;
  }

  m_vLastPosition = vPosition;
  m_bHasLastPosition = true;

  m_pNavigation->SetCurrentPosition(vPosition);

  const bool bGoalMoved = !m_bHasGoal || (vGoal - m_vGoal).GetLengthSquared() > s_fGoalMoveTolerance * s_fGoalMoveTolerance;
  const bool bRetry = !m_bHasPath && now >= m_NextRetry;
  if (bGoalMoved || bRetry)
  {
    m_vGoal = vGoal;
    m_bHasGoal = true;
    m_pNavigation->SetTargetPosition(vGoal);
  }

  m_pNavigation->Update();

  Result result = Result::Moving;
  plVec3 vDirection = vStraight;

  switch (m_pNavigation->GetState())
  {
    case plAiNavigation::State::StartNewSearch:
    case plAiNavigation::State::Searching:
      if (m_SearchingSince.IsZero())
        m_SearchingSince = now;

      if (now - m_SearchingSince < s_SearchTimeout)
      {
        result = Result::Searching;
        vDirection = m_vLastDirection.IsZero(0.01f) ? vStraight : m_vLastDirection;
      }
      else
      {
        // searching for too long: off the mesh - head straight for the goal meanwhile; until a path is found, later
        // searches count as no path right away
        m_bHasPath = false;
        m_NextRetry = now + s_RetryTime;
        result = Result::NoPath;
      }
      break;

    case plAiNavigation::State::FullPathFound:
    case plAiNavigation::State::PartialPathFound:
    {
      m_bHasPath = true;
      m_SearchingSince = plTime::MakeZero();

      plAiSteeringInfo info;
      m_pNavigation->ComputeSteeringInfo(info, vForward, 3.0f);

      plVec3 vToWaypoint = info.m_vNextWaypoint - vPosition;
      vToWaypoint.z = 0.0f;

      if (vToWaypoint.NormalizeIfNotZero(plVec3::MakeZero()).Succeeded())
        vDirection = vToWaypoint;
      break;
    }

    default:
      // no path (yet): head straight for the goal and search again shortly
      m_bHasPath = false;
      m_NextRetry = now + s_RetryTime;
      result = Result::NoPath;
      break;
  }

  // the crowd bends the direction around other agents; its solve lags one frame behind
  SubmitToCrowd(pWorld, vPosition, vDirection * fMaxSpeed, fMaxSpeed, fRadius, false);

  if (m_uiCrowdAgent != plAiCrowdWorldModule::InvalidAgentID)
  {
    plVec3 vAdjusted;
    if (pWorld->GetOrCreateModule<plAiCrowdWorldModule>()->TryGetAdjustedVelocity(m_uiCrowdAgent, vAdjusted))
    {
      vAdjusted.z = 0.0f;
      if (vAdjusted.GetLengthSquared() > plMath::Square(0.2f * fMaxSpeed))
        vDirection = vAdjusted.GetNormalized();
    }
  }

  // stuck: trying to move without progress (waiting for a path does not count) - side-step for a moment, then search
  // the path again
  if (result != Result::Searching)
  {
    m_fNoProgressSeconds += (float)pWorld->GetClock().GetTimeDiff().GetSeconds();

    if (m_fNoProgressSeconds > s_StuckTime.AsFloatInSeconds())
    {
      ++m_uiStuckCount;
      m_UnstickUntil = now + s_UnstickTime;

      // alternate the side, so a second attempt tries the other way round
      const float fSide = (m_uiStuckCount & 1) ? 1.0f : -1.0f;
      m_vUnstickDirection = (plVec3(-vDirection.y, vDirection.x, 0.0f) * fSide - vDirection * 0.3f).GetNormalized();

      m_vProgressSample = vPosition;
      m_fNoProgressSeconds = 0.0f;
      m_bHasGoal = false;

      // the last direction stays the path's, so the next side-step bases on it as well
      out_vDirection = m_vUnstickDirection;
      return Result::Moving;
    }
  }

  m_vLastDirection = vDirection;
  out_vDirection = vDirection;
  return result;
}

void plFpsAiMover::SubmitToCrowd(plWorld* pWorld, const plVec3& vPosition, const plVec3& vDesiredVelocity, float fMaxSpeed, float fRadius, bool bObstacleOnly)
{
  plAiCrowdWorldModule* pCrowd = pWorld->GetOrCreateModule<plAiCrowdWorldModule>();
  if (pCrowd == nullptr)
    return;

  if (m_uiCrowdAgent == plAiCrowdWorldModule::InvalidAgentID)
    m_uiCrowdAgent = pCrowd->RegisterAgent();

  if (m_uiCrowdAgent == plAiCrowdWorldModule::InvalidAgentID)
    return;

  // the velocity approaches the desired one at walking acceleration, so the solver sees a plausible current velocity
  const float fBlend = plMath::Min(1.0f, (float)pWorld->GetClock().GetTimeDiff().GetSeconds() * 8.0f);
  m_vVelocity = plMath::Lerp(m_vVelocity, vDesiredVelocity, fBlend);

  plAiCrowdAgentState state;
  state.m_vPosition = vPosition;
  state.m_vVelocity = m_vVelocity;
  state.m_vDesiredVelocity = vDesiredVelocity;
  state.m_fRadius = fRadius;
  state.m_fMaxSpeed = fMaxSpeed;
  state.m_bObstacleOnly = bObstacleOnly;

  if (m_pNavigation != nullptr && m_bHasPath)
  {
    state.m_pNavMesh = m_pNavigation->GetNavmesh();
    state.m_pFilter = m_pNavigation->GetFilter();
    state.m_CurrentPoly = m_pNavigation->GetCurrentPolyRef();
  }

  pCrowd->SubmitAgentState(m_uiCrowdAgent, state);
}

void plFpsAiMover::Stand(plWorld* pWorld, const plVec3& vPosition, float fRadius)
{
  m_vLastDirection.SetZero();

  // standing is no lack of progress: a later move starts its stuck timer fresh
  m_vProgressSample = vPosition;
  m_fNoProgressSeconds = 0.0f;

  SubmitToCrowd(pWorld, vPosition, plVec3::MakeZero(), 1.0f, fRadius, true);
}

void plFpsAiMover::Release(plWorld* pWorld)
{
  if (m_uiCrowdAgent != plAiCrowdWorldModule::InvalidAgentID)
  {
    if (plAiCrowdWorldModule* pCrowd = pWorld->GetModule<plAiCrowdWorldModule>())
      pCrowd->UnregisterAgent(m_uiCrowdAgent);

    m_uiCrowdAgent = plAiCrowdWorldModule::InvalidAgentID;
  }

  if (m_pNavigation != nullptr)
    m_pNavigation->CancelNavigation();

  m_bHasGoal = false;
  m_bHasPath = false;
  m_vVelocity.SetZero();
  m_vLastDirection.SetZero();
  m_fNoProgressSeconds = 0.0f;
  m_SearchingSince = plTime::MakeZero();
  m_bHasLastPosition = false;
}

void plFpsAiMover::GetWaypoints(plDynamicArray<plVec3>& out_waypoints) const
{
  out_waypoints.Clear();

  if (m_pNavigation != nullptr && m_bHasPath)
    m_pNavigation->ComputeAllWaypoints(out_waypoints);
}

void plFpsAiMover::DebugDraw(const plWorld* pWorld, const plColor& color) const
{
  if (m_pNavigation != nullptr && m_bHasPath)
    m_pNavigation->DebugDrawPathLine(plDebugRendererContext(pWorld), color);
}
