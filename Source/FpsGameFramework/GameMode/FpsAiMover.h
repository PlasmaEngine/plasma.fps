#pragma once

#include <Core/World/World.h>
#include <Foundation/Types/UniquePtr.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

class plAiNavigation;

/// \brief Walks an FPS AI along plasma.ai navmesh paths.
///
/// Each update takes the AI's position and goal and returns the horizontal direction to move in: along the navmesh path
/// corridor, bent by the plasma.ai crowd so agents step around each other. An AI that makes no progress for a while
/// side-steps briefly and searches its path again. Without a navmesh (no static geometry yet, goal off the mesh) the
/// result is NoPath and the direction is straight at the goal.
class PL_FPSGAME_DLL plFpsAiMover
{
  PL_DISALLOW_COPY_AND_ASSIGN(plFpsAiMover);

public:
  plFpsAiMover();
  ~plFpsAiMover();

  enum class Result
  {
    Moving,    ///< out_vDirection follows the path
    Arrived,   ///< within the arrive distance of the goal; out_vDirection is zero
    Searching, ///< the path is being searched; out_vDirection keeps the last direction
    NoPath,    ///< no navmesh path; out_vDirection points straight at the goal
  };

  /// \brief Moves toward \a vGoal. \a fMaxSpeed and \a fRadius describe the agent to the crowd.
  Result Update(plWorld* pWorld, const plVec3& vPosition, const plVec2& vForward, const plVec3& vGoal, float fArriveDistance, float fMaxSpeed, float fRadius, plVec3& out_vDirection);

  /// \brief Stands still: the agent stays in the crowd as an obstacle others walk around.
  void Stand(plWorld* pWorld, const plVec3& vPosition, float fRadius);

  /// \brief Leaves the crowd and drops the path.
  void Release(plWorld* pWorld);

  /// \brief The goal of the current path.
  const plVec3& GetGoal() const { return m_vGoal; }

  /// \brief Whether a navmesh path to the goal exists.
  bool HasPath() const { return m_bHasPath; }

  /// \brief How often this agent got stuck and had to side-step since it was created.
  plUInt32 GetStuckCount() const { return m_uiStuckCount; }

  /// \brief The path's waypoints from the agent to the goal (empty without a path).
  void GetWaypoints(plDynamicArray<plVec3>& out_waypoints) const;

  /// \brief Draws the path line (debug).
  void DebugDraw(const plWorld* pWorld, const plColor& color) const;

private:
  bool BindNavmesh(plWorld* pWorld);
  void SubmitToCrowd(plWorld* pWorld, const plVec3& vPosition, const plVec3& vDesiredVelocity, float fMaxSpeed, float fRadius, bool bObstacleOnly);

  plUniquePtr<plAiNavigation> m_pNavigation;
  plVec3 m_vGoal = plVec3::MakeZero();
  bool m_bHasGoal = false;
  bool m_bHasPath = false;
  plTime m_NextRetry;
  plTime m_SearchingSince;

  plUInt16 m_uiCrowdAgent = 0xFFFF;
  plVec3 m_vVelocity = plVec3::MakeZero();
  plVec3 m_vLastDirection = plVec3::MakeZero();
  plVec3 m_vLastPosition = plVec3::MakeZero();
  bool m_bHasLastPosition = false;

  // stuck detection: how long the agent tried to move without getting further than a short distance from the sample
  plVec3 m_vProgressSample = plVec3::MakeZero();
  float m_fNoProgressSeconds = 0.0f;
  plTime m_UnstickUntil;
  plVec3 m_vUnstickDirection = plVec3::MakeZero();
  plUInt32 m_uiStuckCount = 0;
};
