#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/Interfaces/PhysicsWorldModule.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>

plCVarBool cvar_FpsDebugAiPaths("Fps.Debug.AiPaths", false, plCVarFlags::None, "Draws the navmesh path, cover point and peek position of every FPS AI.");

namespace
{
  /// The agent as the plasma.ai crowd sees it.
  constexpr float s_fAgentRadius = 0.3f;
  constexpr float s_fAgentSpeed = 4.0f;
} // namespace

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsAiMoverComponent, 1, plComponentMode::Dynamic)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("TurnSpeed", m_TurnSpeed)->AddAttributes(new plDefaultValueAttribute(plAngle::MakeFromDegree(220.0f))),
    PL_MEMBER_PROPERTY("AvoidObstacles", m_bAvoidObstacles)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("VisibilityLayer", m_uiVisibilityLayer)->AddAttributes(new plDynamicEnumAttribute("PhysicsCollisionLayer")),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(MoveTo, In, "Goal", In, "ArriveDistance", In, "Speed"),
    PL_SCRIPT_FUNCTION_PROPERTY(Stop),
    PL_SCRIPT_FUNCTION_PROPERTY(Strafe, In, "Direction"),
    PL_SCRIPT_FUNCTION_PROPERTY(FaceTowards, In, "Point"),
    PL_SCRIPT_FUNCTION_PROPERTY(ClearFacing),
    PL_SCRIPT_FUNCTION_PROPERTY(IsMoving),
    PL_SCRIPT_FUNCTION_PROPERTY(HasArrived),
    PL_SCRIPT_FUNCTION_PROPERTY(HasPath),
    PL_SCRIPT_FUNCTION_PROPERTY(GetDistanceToGoal),
    PL_SCRIPT_FUNCTION_PROPERTY(GetMoveDirection),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS/AI"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsAiMoverComponent::plFpsAiMoverComponent() = default;
plFpsAiMoverComponent::~plFpsAiMoverComponent() = default;

void plFpsAiMoverComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_TurnSpeed;
  s << m_bAvoidObstacles;
  s << m_uiVisibilityLayer;
}

void plFpsAiMoverComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_TurnSpeed;
  s >> m_bAvoidObstacles;
  s >> m_uiVisibilityLayer;
}

void plFpsAiMoverComponent::OnDeactivated()
{
  m_Mover.Release(GetWorld());
  m_bHasGoal = false;
  m_bMoving = false;

  plFpsCharacterComponent* pCharacter = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pCharacter))
    pCharacter->SetMoveInput(0, 0);

  SUPER::OnDeactivated();
}

void plFpsAiMoverComponent::MoveTo(const plVec3& vGoal, float fArriveDistance, float fSpeed)
{
  // a new goal: arrival and path failure are reported again
  if (!m_bHasGoal || (vGoal - m_vGoal).GetLengthSquared() > 0.01f)
  {
    m_bArrived = false;
    m_bPathFailed = false;
  }

  m_vGoal = vGoal;
  m_fArrive = plMath::Max(0.1f, fArriveDistance);
  m_fSpeed = plMath::Clamp(fSpeed, 0.0f, 1.0f);
  m_bHasGoal = true;
}

void plFpsAiMoverComponent::Stop()
{
  m_bHasGoal = false;
  m_bArrived = false;
  m_bPathFailed = false;
}

void plFpsAiMoverComponent::Strafe(float fDirection)
{
  m_fStrafe = plMath::Clamp(fDirection, -1.0f, 1.0f);
}

void plFpsAiMoverComponent::FaceTowards(const plVec3& vPoint)
{
  m_vFacing = vPoint;
  m_bHasFacing = true;
}

void plFpsAiMoverComponent::ClearFacing()
{
  m_bHasFacing = false;
}

float plFpsAiMoverComponent::GetDistanceToGoal() const
{
  if (!m_bHasGoal)
    return 0.0f;

  return (m_vGoal - GetOwner()->GetGlobalPosition()).GetAsVec2().GetLength();
}

plVec2 plFpsAiMoverComponent::ComputeWhiskerAvoidance(const plVec2& vDesiredLocal, float fCenterClear, float fLeftClear, float fRightClear)
{
  plVec2 vOut = vDesiredLocal;
  const float fBlock = plMath::Clamp(1.0f - fCenterClear, 0.0f, 1.0f);
  if (fBlock > 0.05f && vOut.x > 0.0f)
  {
    // slow the forward push as the obstacle gets closer and steer toward the more open whisker
    vOut.x *= plMath::Lerp(1.0f, -0.15f, fBlock);
    const float fSideBias = (fRightClear >= fLeftClear) ? 1.0f : -1.0f;
    vOut.y = plMath::Clamp(vOut.y + fSideBias * (0.65f + 0.35f * fBlock), -1.0f, 1.0f);
  }
  else
  {
    // a gentle push away from close side walls
    if (fLeftClear < 0.65f)
      vOut.y = plMath::Clamp(vOut.y + (0.65f - fLeftClear), -1.0f, 1.0f);
    if (fRightClear < 0.65f)
      vOut.y = plMath::Clamp(vOut.y - (0.65f - fRightClear), -1.0f, 1.0f);
  }
  return vOut;
}

void plFpsAiMoverComponent::ApplyWhiskerAvoidance(float& inout_fForward, float& inout_fRight) const
{
  if (!m_bAvoidObstacles || (plMath::Abs(inout_fForward) < 0.05f && plMath::Abs(inout_fRight) < 0.05f))
    return;

  const plPhysicsWorldModuleInterface* pPhysics = GetWorld()->GetModule<plPhysicsWorldModuleInterface>();
  if (pPhysics == nullptr)
    return;

  const plVec3 vOrigin = GetOwner()->GetGlobalPosition() + plVec3(0.0f, 0.0f, 0.85f);
  plVec3 vFwd = GetOwner()->GetGlobalDirForwards();
  vFwd.z = 0.0f;
  if (!vFwd.NormalizeIfNotZero(plVec3::MakeAxisX()).Succeeded())
    return;

  constexpr float fWhiskerRange = 1.8f;
  auto CastWhisker = [&](plAngle yawOffset) -> float
  {
    const plVec3 vDir = plQuat::MakeFromAxisAndAngle(plVec3::MakeAxisZ(), yawOffset) * vFwd;
    plPhysicsQueryParameters params(m_uiVisibilityLayer, plPhysicsShapeType::Static | plPhysicsShapeType::Dynamic);
    params.m_bIgnoreInitialOverlap = true;
    plPhysicsCastResult hit;
    if (!pPhysics->Raycast(hit, vOrigin, vDir, fWhiskerRange, params))
      return 1.0f;
    const plGameObject* pObj = nullptr;
    if (GetWorld()->TryGetObject(hit.m_hShapeObject, pObj))
    {
      for (const plGameObject* p = pObj; p != nullptr; p = p->GetParent())
        if (p == GetOwner())
          return 1.0f;
    }
    return plMath::Clamp(hit.m_fDistance / fWhiskerRange, 0.0f, 1.0f);
  };

  const float fCenter = CastWhisker(plAngle());
  const float fLeft = CastWhisker(plAngle::MakeFromDegree(35.0f));
  const float fRight = CastWhisker(plAngle::MakeFromDegree(-35.0f));
  const plVec2 vSteered = ComputeWhiskerAvoidance(plVec2(inout_fForward, inout_fRight), fCenter, fLeft, fRight);
  inout_fForward = vSteered.x;
  inout_fRight = vSteered.y;
}

void plFpsAiMoverComponent::Step(float fDeltaSeconds)
{
  plWorld* pWorld = GetWorld();

  plFpsCharacterComponent* pCharacter = nullptr;
  if (!GetOwner()->TryGetComponentOfBaseType(pCharacter))
    return;

  const plFpsHealthComponent* pHealth = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pHealth) && pHealth->IsDead())
  {
    pCharacter->SetMoveInput(0, 0);
    m_Mover.Release(pWorld);
    m_bMoving = false;
    m_vMove.SetZero();
    return;
  }

  const plVec3 vPos = GetOwner()->GetGlobalPosition();

  plVec3 vFwd = GetOwner()->GetGlobalDirForwards();
  vFwd.z = 0.0f;
  vFwd.NormalizeIfNotZero(plVec3::MakeAxisX()).IgnoreResult();

  plVec3 vRight = GetOwner()->GetGlobalDirRight();
  vRight.z = 0.0f;
  vRight.NormalizeIfNotZero(plVec3::MakeAxisY()).IgnoreResult();

  plVec3 vPath = plVec3::MakeZero();
  bool bWhiskers = false;

  if (m_bHasGoal)
  {
    plFpsAiMover::Result res = plFpsAiMover::Result::Moving;
    plVec3 vDir;

    // a navigation provider bound by the game first, else plasma.ai
    plFpsWorldModule* pFpsModule = pWorld->GetOrCreateModule<plFpsWorldModule>();
    if ((m_vGoal - vPos).GetAsVec2().GetLength() > m_fArrive && pFpsModule->QueryAiNavigation(GetOwner(), m_vGoal, vDir) && !vDir.IsZero(0.01f))
    {
      vDir.z = 0.0f;
      vPath = vDir.GetNormalized();
    }
    else
    {
      res = m_Mover.Update(pWorld, vPos, vFwd.GetAsVec2(), m_vGoal, m_fArrive, s_fAgentSpeed, s_fAgentRadius, vDir);
      vPath = vDir;
      bWhiskers = (res == plFpsAiMover::Result::NoPath);
    }

    if (res == plFpsAiMover::Result::Arrived)
    {
      vPath.SetZero();

      if (!m_bArrived)
      {
        m_bArrived = true;
        plMsgFpsAiArrived msg;
        msg.m_vGoal = m_vGoal;
        GetOwner()->SendMessage(msg);
      }
    }
    else
    {
      m_bArrived = false;
    }

    if (res == plFpsAiMover::Result::NoPath && !m_bPathFailed)
    {
      m_bPathFailed = true;
      plMsgFpsAiPathFailed msg;
      msg.m_vGoal = m_vGoal;
      GetOwner()->SendMessage(msg);
    }
  }
  else
  {
    m_Mover.Stand(pWorld, vPos, s_fAgentRadius);
  }

  m_bMoving = !vPath.IsZero(0.01f);
  m_vMove = vPath * m_fSpeed;

  if (m_fStrafe != 0.0f)
  {
    m_vMove += vRight * m_fStrafe;
    bWhiskers = true;
  }

  // turn toward the facing point, or along the path
  plVec3 vLookAt = plVec3::MakeZero();
  bool bLook = false;
  if (m_bHasFacing)
  {
    vLookAt = m_vFacing;
    bLook = true;
  }
  else if (m_bMoving)
  {
    vLookAt = vPos + vPath;
    bLook = true;
  }

  if (bLook)
  {
    plVec3 vTo = vLookAt - vPos;
    vTo.z = 0.0f;

    if (!vTo.IsZero(0.01f))
    {
      vTo.Normalize();
      const float fAngle = plMath::ATan2(vFwd.x * vTo.y - vFwd.y * vTo.x, vFwd.Dot(vTo)).GetRadian();
      const float fMax = m_TurnSpeed.GetRadian() * fDeltaSeconds;
      pCharacter->AddYaw(plAngle::MakeFromRadian(plMath::Clamp(fAngle, -fMax, fMax)));
    }
  }

  float fForward = plMath::Clamp(m_vMove.Dot(vFwd), -1.0f, 1.0f);
  float fRight = plMath::Clamp(m_vMove.Dot(vRight), -1.0f, 1.0f);

  if (bWhiskers)
    ApplyWhiskerAvoidance(fForward, fRight);

  pCharacter->SetMoveInput(fForward, fRight);

  if (cvar_FpsDebugAiPaths)
    m_Mover.DebugDraw(pWorld, plColor::LightSkyBlue);
}

void plFpsAiMoverComponent::Update()
{
  if (!m_bDrivenByBrain)
    Step((float)GetWorld()->GetClock().GetTimeDiff().GetSeconds());
}
