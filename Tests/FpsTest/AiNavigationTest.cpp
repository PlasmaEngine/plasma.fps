#include <FpsTest/FpsTestPCH.h>

#include <Core/Interfaces/NavmeshGeoWorldModule.h>
#include <Core/World/World.h>
#include <Foundation/Math/BoundingBox.h>
#include <FpsGameFramework/GameMode/FpsAiMover.h>

// The FPS AI walks plasma.ai navmesh paths: on a U-shaped floor the straight line from start to goal crosses a gap,
// and the agent has to walk round through the connecting strip. The floor comes from a navmesh geometry module of
// this test, so no physics engine is involved.

namespace
{
  using CheckFunc = void (*)(bool, const char*, double);

  struct FloorRect
  {
    plVec2 m_vMin;
    plVec2 m_vMax;
  };

  // two bays joined by a strip at the far end: x [0, 10], bays y [0, 4] and [8, 12], strip x [8, 10]
  const FloorRect s_Floor[] = {
    {plVec2(0, 0), plVec2(10, 4)},
    {plVec2(0, 8), plVec2(10, 12)},
    {plVec2(8, 4), plVec2(10, 8)},
  };

  bool IsOnFloor(const plVec3& vPosition, float fTolerance)
  {
    for (const FloorRect& rect : s_Floor)
    {
      if (vPosition.x >= rect.m_vMin.x - fTolerance && vPosition.x <= rect.m_vMax.x + fTolerance && vPosition.y >= rect.m_vMin.y - fTolerance && vPosition.y <= rect.m_vMax.y + fTolerance)
        return true;
    }
    return false;
  }
} // namespace

/// \brief The U-shaped test floor as navmesh input geometry.
class plFpsTestNavGeoWorldModule : public plNavmeshGeoWorldModuleInterface
{
  PL_DECLARE_WORLD_MODULE();
  PL_ADD_DYNAMIC_REFLECTION(plFpsTestNavGeoWorldModule, plNavmeshGeoWorldModuleInterface);

public:
  plFpsTestNavGeoWorldModule(plWorld* pWorld)
    : plNavmeshGeoWorldModuleInterface(pWorld)
  {
  }

  virtual void RetrieveGeometryInArea(plUInt32 uiCollisionLayer, const plBoundingBox& box, plDynamicArray<plNavmeshTriangle>& out_triangles) const override
  {
    for (const FloorRect& rect : s_Floor)
    {
      const plBoundingBox floor = plBoundingBox::MakeFromMinMax(rect.m_vMin.GetAsVec3(0.0f), rect.m_vMax.GetAsVec3(0.0f));
      if (!floor.Overlaps(box))
        continue;

      // clipped to the query box; counter-clockwise seen from above, so the triangles face up
      const plVec3 a(plMath::Max(floor.m_vMin.x, box.m_vMin.x), plMath::Max(floor.m_vMin.y, box.m_vMin.y), 0.0f);
      const plVec3 c(plMath::Min(floor.m_vMax.x, box.m_vMax.x), plMath::Min(floor.m_vMax.y, box.m_vMax.y), 0.0f);
      const plVec3 b(c.x, a.y, 0.0f);
      const plVec3 d(a.x, c.y, 0.0f);

      plNavmeshTriangle& first = out_triangles.ExpandAndGetRef();
      first.m_Vertices[0] = a;
      first.m_Vertices[1] = b;
      first.m_Vertices[2] = c;

      plNavmeshTriangle& second = out_triangles.ExpandAndGetRef();
      second.m_Vertices[0] = a;
      second.m_Vertices[1] = c;
      second.m_Vertices[2] = d;
    }
  }
};

// clang-format off
PL_IMPLEMENT_WORLD_MODULE(plFpsTestNavGeoWorldModule);
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsTestNavGeoWorldModule, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

namespace
{
  void TestPathAroundGap(CheckFunc check)
  {
    {
      plWorldDesc desc("FpsAiNavigationTest");
      plWorld world(desc);

      PL_LOCK(world.GetWriteMarker());
      world.SetWorldSimulationEnabled(true);
      world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));

      check(world.GetOrCreateModule<plNavmeshGeoWorldModuleInterface>() != nullptr, "Ai/Nav: the test floor is the navmesh input", 0);

      const plVec3 vGoal(1.0f, 10.0f, 0.0f);
      plVec3 vPos(1.0f, 2.0f, 0.0f);
      plVec2 vForward(0.0f, 1.0f);

      plFpsAiMover mover;
      bool bArrived = false;
      bool bStayedOnFloor = true;
      bool bHadPath = false;
      float fMaxX = 0.0f;
      plUInt32 uiFrames = 0;
      plUInt32 uiStuckBeforePath = 0;

      // 20 seconds at walking speed: the way round is about 20 m, the navmesh builds in the first frames
      for (; uiFrames < 60 * 20 && !bArrived; ++uiFrames)
      {
        world.Update();

        plVec3 vDir;
        const plFpsAiMover::Result res = mover.Update(&world, vPos, vForward, vGoal, 0.5f, 4.0f, 0.3f, vDir);
        bArrived = (res == plFpsAiMover::Result::Arrived);
        if (!bHadPath && mover.HasPath())
          uiStuckBeforePath = mover.GetStuckCount();
        bHadPath |= mover.HasPath();

        // only walk once there is a path: without one the direction is the straight line over the gap
        if (res == plFpsAiMover::Result::Moving && mover.HasPath())
        {
          vPos += vDir * 4.0f / 60.0f;

          if (!vDir.IsZero(0.01f))
            vForward = vDir.GetAsVec2().GetNormalized();
        }

        bStayedOnFloor &= IsOnFloor(vPos, 0.25f);
        fMaxX = plMath::Max(fMaxX, vPos.x);
      }

      check(bHadPath, "Ai/Nav: a navmesh path to the goal is found", 0);
      check(bArrived, "Ai/Nav: the agent reaches the goal behind the gap", uiFrames / 60.0);
      check(bStayedOnFloor, "Ai/Nav: the agent never walks over the gap", 0);
      check(fMaxX > 7.5f, "Ai/Nav: the agent goes round through the far strip", fMaxX);
      check(mover.GetStuckCount() == uiStuckBeforePath, "Ai/Nav: the agent never gets stuck on the way", mover.GetStuckCount() - uiStuckBeforePath);

      mover.Release(&world);
    }
  }

  void TestStuckRecovery(CheckFunc check)
  {
    // off the floor there is no path: the agent heads straight for the goal, and when it does not move it side-steps
    plWorldDesc desc("FpsAiStuckTest");
    plWorld world(desc);

    PL_LOCK(world.GetWriteMarker());
    world.SetWorldSimulationEnabled(true);
    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));

    plFpsAiMover mover;
    const plVec3 vPos(-20.0f, -20.0f, 0.0f);
    plVec3 vDir;
    plVec3 vSideStep = plVec3::MakeZero();
    plUInt32 uiResults[4] = {};

    // pinned against a wall: the agent wants to move but never does
    for (plUInt32 i = 0; i < 60 * 4; ++i)
    {
      world.Update();
      const plFpsAiMover::Result res = mover.Update(&world, vPos, plVec2(1, 0), plVec3(-10, -20, 0), 0.5f, 4.0f, 0.3f, vDir);
      ++uiResults[(int)res];

      if (mover.GetStuckCount() > 0 && vSideStep.IsZero())
        vSideStep = vDir;
    }

    check(uiResults[(int)plFpsAiMover::Result::NoPath] > 0, "Ai/Nav: off the mesh a search that takes too long counts as no path", uiResults[(int)plFpsAiMover::Result::NoPath]);
    check(mover.GetStuckCount() > 0, "Ai/Nav: an agent that makes no progress counts as stuck", mover.GetStuckCount());
    check(plMath::Abs(vSideStep.y) > 0.5f, "Ai/Nav: a stuck agent side-steps", vSideStep.y);

    mover.Release(&world);
  }
} // namespace

void RunAiNavigationTests(CheckFunc check)
{
  // the test floor instead of Jolt's static geometry, for these tests only
  plWorldModuleFactory::GetInstance()->RegisterInterfaceImplementation("plNavmeshGeoWorldModuleInterface", "plFpsTestNavGeoWorldModule");

  TestPathAroundGap(check);
  TestStuckRecovery(check);

  plWorldModuleFactory::GetInstance()->RegisterInterfaceImplementation("plNavmeshGeoWorldModuleInterface", "plJoltNavmeshGeoWorldModule");
}
