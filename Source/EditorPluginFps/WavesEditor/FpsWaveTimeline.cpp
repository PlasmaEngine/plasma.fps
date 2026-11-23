#include <EditorPluginFps/WavesEditor/FpsWaveTimeline.h>

#include <Foundation/Strings/StringBuilder.h>

// No PCH include: the FpsTest program compiles this file too (the editor plugin force-includes its PCH anyway).

namespace FpsWaveTimelineDetail
{
  /// Tolerance for comparing simulated times, which are sums of steps.
  constexpr double s_fEpsilon = 1e-9;

  constexpr double s_fNever = 1e30;
} // namespace FpsWaveTimelineDetail

plStringView plFpsWaveTimeline::GetObjectiveAt(double fTime) const
{
  plStringView sText;

  for (const Objective& o : m_Objectives)
  {
    if (o.m_fTime > fTime + FpsWaveTimelineDetail::s_fEpsilon)
      break;

    sText = o.m_sText;
  }

  return sText;
}

plUInt32 plFpsWaveTimeline::GetAliveAt(double fTime) const
{
  plUInt32 uiAlive = 0;

  for (const Sample& s : m_Samples)
  {
    if (s.m_fTime > fTime + FpsWaveTimelineDetail::s_fEpsilon)
      break;

    uiAlive = s.m_uiAlive;
  }

  return uiAlive;
}

double plFpsWaveTimeline::GetHeldSeconds() const
{
  double fSum = 0.0;

  for (const Held& h : m_Held)
    fSum += h.m_fEnd - h.m_fStart;

  return fSum;
}

plString plFpsWaveSimulation::FormatObjective(plInt32 iWave, plUInt32 uiWaveCount, bool bWaiting, double fSecondsToNext, plUInt32 uiLeft)
{
  // the formats of plFpsGameModeComponent::GetObjectiveText
  plStringBuilder s;

  if (bWaiting)
  {
    const double fIn = plMath::Max(0.0, fSecondsToNext - FpsWaveTimelineDetail::s_fEpsilon);
    s.SetFormat("Wave {} in {}", iWave + 1, (plInt32)plMath::Ceil(fIn));
  }
  else if (iWave > 0)
  {
    s.SetFormat("Wave {} / {}  -  {} left", iWave, uiWaveCount, uiLeft);
  }

  return s;
}

void plFpsWaveSimulation::Simulate(const plFpsWaveTimelineSettings& settings, plFpsWaveTimeline& out_timeline)
{
  using namespace FpsWaveTimelineDetail;

  out_timeline = plFpsWaveTimeline();

  const plUInt32 uiWaveCount = settings.m_Waves.GetCount();
  out_timeline.m_bNoEnemySpawnPoint = settings.m_uiEnemySpawnPoints == 0;

  if (settings.m_Rules != plFpsGameRules::Waves || uiWaveCount == 0)
  {
    out_timeline.m_bWavesUnused = true;
    return;
  }

  out_timeline.m_Waves.SetCount(uiWaveCount);

  const double fStep = plMath::Max(0.001, settings.m_fStep);
  const double fKill = settings.m_fKillInterval;

  // the state of plFpsGameModeComponent
  plInt32 iWave = 0;
  bool bWaiting = false;
  double fNextWave = 0.0;
  plUInt32 uiToSpawn = 0;
  double fNextSpawn = 0.0;
  plUInt32 uiSpawnIndex = 0;
  bool bMatchOver = false;

  // the simulation's stand-in for combat: the oldest enemy alive dies every fKill seconds
  plDynamicArray<plUInt32> alive;
  double fNextKill = s_fNever;

  plInt32 iOpenHeld = -1;

  auto startWave = [&](plInt32 iNewWave, double t)
  {
    iWave = iNewWave;
    bWaiting = false;
    uiToSpawn = settings.m_Waves[iNewWave - 1].GetTotalCount();
    fNextSpawn = t;
    out_timeline.m_Waves[iNewWave - 1].m_fStart = t;
  };

  auto spawnEnemy = [&](double t)
  {
    // the runtime gives up on a wave whose prefab is missing, or when no spawn point allows enemies
    const plFpsWave& curWave = settings.m_Waves[iWave - 1];
    bool bHasPrefab = !curWave.m_sEnemyPrefab.IsEmpty();
    for (const plFpsWaveGroup& g : curWave.m_Groups)
    {
      if (!g.m_sEnemyPrefab.IsEmpty() && g.m_uiCount > 0)
        bHasPrefab = true;
    }
    if (!bHasPrefab || settings.m_uiEnemySpawnPoints == 0)
    {
      uiToSpawn = 0;
      return;
    }

    plFpsWaveTimeline::Enemy& e = out_timeline.m_Enemies.ExpandAndGetRef();
    e.m_uiWave = iWave - 1;
    e.m_fSpawn = t;
    e.m_uiSpawnPoint = (uiSpawnIndex++) % settings.m_uiEnemySpawnPoints;

    alive.PushBack(out_timeline.m_Enemies.GetCount() - 1);
    --uiToSpawn;

    if (fNextKill >= s_fNever && fKill > 0.0)
      fNextKill = t + fKill;
  };

  plString sLastText;
  bool bFirstSample = true;

  for (plUInt64 uiStep = 0;; ++uiStep)
  {
    const double t = uiStep * fStep;

    if (t > settings.m_fMaxDuration + s_fEpsilon)
    {
      out_timeline.m_bCutOff = true;
      break;
    }

    out_timeline.m_fEnd = t;

    // plFpsGameModeComponent::Update
    if (settings.m_fTimeLimit > 0.0 && t >= settings.m_fTimeLimit - s_fEpsilon)
    {
      bMatchOver = true;
      out_timeline.m_sResult = "Out of time";
    }
    else
    {
      // plFpsGameModeComponent::UpdateWaves; it forgets dead enemies first, which is where the kills land
      if (!alive.IsEmpty() && t >= fNextKill - s_fEpsilon)
      {
        out_timeline.m_Enemies[alive[0]].m_fDeath = t;
        alive.RemoveAtAndCopy(0);
        fNextKill = alive.IsEmpty() ? s_fNever : t + fKill;
      }

      bool bHeld = false;

      if (iWave == 0)
      {
        if (!bWaiting)
        {
          bWaiting = true;
          fNextWave = t + settings.m_fWaveDelay;
          out_timeline.m_Waves[0].m_fDelayStart = t;
        }
        else if (t >= fNextWave - s_fEpsilon)
        {
          startWave(1, t);
        }
      }
      else if (uiToSpawn > 0)
      {
        const bool bDue = t >= fNextSpawn - s_fEpsilon;

        if (bDue && alive.GetCount() < settings.m_uiMaxAlive)
        {
          spawnEnemy(t);
          fNextSpawn = t + settings.m_fSpawnInterval;
        }
        else if (bDue)
        {
          bHeld = true;
        }
      }
      else if (alive.IsEmpty())
      {
        if (!bWaiting)
        {
          out_timeline.m_Waves[iWave - 1].m_fEnd = t;

          if (iWave >= (plInt32)uiWaveCount)
          {
            bMatchOver = true;
            out_timeline.m_sResult = "All waves cleared";
          }
          else
          {
            bWaiting = true;
            fNextWave = t + settings.m_fWaveDelay;
            out_timeline.m_Waves[iWave].m_fDelayStart = t;
          }
        }
        else if (t >= fNextWave - s_fEpsilon)
        {
          startWave(iWave + 1, t);
        }
      }

      if (bHeld && iOpenHeld < 0)
      {
        plFpsWaveTimeline::Held& h = out_timeline.m_Held.ExpandAndGetRef();
        h.m_uiWave = iWave - 1;
        h.m_fStart = t;
        h.m_fEnd = t;
        iOpenHeld = (plInt32)out_timeline.m_Held.GetCount() - 1;
      }
      else if (!bHeld && iOpenHeld >= 0)
      {
        out_timeline.m_Held[iOpenHeld].m_fEnd = t;
        iOpenHeld = -1;
      }
    }

    // what the HUD shows after this update
    plString sText = bMatchOver ? out_timeline.m_sResult : FormatObjective(iWave, uiWaveCount, bWaiting, fNextWave - t, alive.GetCount() + uiToSpawn);

    if (bFirstSample || sText != sLastText)
    {
      plFpsWaveTimeline::Objective& o = out_timeline.m_Objectives.ExpandAndGetRef();
      o.m_fTime = t;
      o.m_sText = sText;
      sLastText = sText;
      bFirstSample = false;
    }

    plFpsWaveTimeline::Sample& sample = out_timeline.m_Samples.ExpandAndGetRef();
    sample.m_fTime = t;
    sample.m_uiAlive = alive.GetCount();
    out_timeline.m_uiPeakAlive = plMath::Max(out_timeline.m_uiPeakAlive, alive.GetCount());

    if (bMatchOver)
    {
      out_timeline.m_bMatchOver = true;
      break;
    }
  }

  if (iOpenHeld >= 0)
    out_timeline.m_Held[iOpenHeld].m_fEnd = out_timeline.m_fEnd;
}

void plFpsSpawnCheck::Compute(plArrayPtr<const plFpsSpawnPointInfo> points, float fMinDistance, plDynamicArray<plFpsSpawnDistance>& out_distances)
{
  out_distances.Clear();
  out_distances.SetCount(points.GetCount());

  for (plUInt32 i = 0; i < points.GetCount(); ++i)
  {
    const plFpsSpawnPointInfo& point = points[i];
    plFpsSpawnDistance& result = out_distances[i];

    for (plUInt32 j = 0; j < points.GetCount(); ++j)
    {
      if (i == j)
        continue;

      const plFpsSpawnUse::Enum other = points[j].m_Use;

      bool bOtherSide = false;
      switch (point.m_Use)
      {
        case plFpsSpawnUse::Players:
          bOtherSide = AllowsEnemies(other);
          break;
        case plFpsSpawnUse::Enemies:
          bOtherSide = AllowsPlayers(other);
          break;
        default:
          bOtherSide = true;
          break;
      }

      if (!bOtherSide)
        continue;

      const float fDistance = (points[j].m_vPosition - point.m_vPosition).GetLength();
      if (result.m_iNearest < 0 || fDistance < result.m_fDistance)
      {
        result.m_iNearest = (plInt32)j;
        result.m_fDistance = fDistance;
      }
    }

    result.m_bTooClose = result.m_iNearest >= 0 && result.m_fDistance < fMinDistance;
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsLevelMap

plFpsLevelBox::Kind plFpsLevelBox::GetKind(float fGroundZ) const
{
  // a slab under the ground counts as floor however thick it is
  if (m_fTop - m_fBottom < 0.6f || m_fTop <= fGroundZ + 0.3f)
    return Kind::Floor;

  const float fStanding = m_fTop - plMath::Max(m_fBottom, fGroundZ);
  return fStanding >= 1.8f ? Kind::Wall : Kind::Obstacle;
}

plFpsLevelBox plFpsLevelMap::MakeBox(const plTransform& transform, const plVec3& vNeg, const plVec3& vPos)
{
  plFpsLevelBox box;

  const plVec3 vMin(-vNeg.x, -vNeg.y, -vNeg.z);
  const plVec3 vMax = vPos;

  // the four bottom corners give the footprint; all eight the height range
  const plVec3 corners[8] = {
    plVec3(vMin.x, vMin.y, vMin.z),
    plVec3(vMax.x, vMin.y, vMin.z),
    plVec3(vMax.x, vMax.y, vMin.z),
    plVec3(vMin.x, vMax.y, vMin.z),
    plVec3(vMin.x, vMin.y, vMax.z),
    plVec3(vMax.x, vMin.y, vMax.z),
    plVec3(vMax.x, vMax.y, vMax.z),
    plVec3(vMin.x, vMax.y, vMax.z),
  };

  box.m_fBottom = 1e30f;
  box.m_fTop = -1e30f;

  for (plUInt32 i = 0; i < 8; ++i)
  {
    const plVec3 v = transform.TransformPosition(corners[i]);
    if (i < 4)
      box.m_vCorners[i] = v.GetAsVec2();

    box.m_fBottom = plMath::Min(box.m_fBottom, v.z);
    box.m_fTop = plMath::Max(box.m_fTop, v.z);
  }

  return box;
}

float plFpsLevelMap::ChooseGridStep(float fExtent, plUInt32 uiSquares)
{
  const float fWanted = plMath::Max(fExtent, 1.0f) / (float)plMath::Max(1u, uiSquares);

  // 1, 2, 3, 4, 5, 6, 8 per decade, and 1.2, 1.5, 2.5 above ten
  const float steps[] = {1.0f, 1.2f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f};

  for (float fDecade = 1.0f; fDecade < 1e6f; fDecade *= 10.0f)
  {
    for (float f : steps)
    {
      const float fStep = f * fDecade;

      // the in-between steps (1.2, 1.5, 2.5) only from 10 m on, so small levels get whole metres
      if (fDecade < 10.0f && (f == 1.2f || f == 1.5f || f == 2.5f))
        continue;

      if (fStep >= fWanted - 1e-4f)
        return fStep;
    }
  }

  return 1e6f;
}

float plFpsLevelMap::FitScale(const plVec2& vMin, const plVec2& vMax, const plVec2& vSize, float fMargin)
{
  const float fWidth = plMath::Max(10.0f, vMax.x - vMin.x);
  const float fHeight = plMath::Max(10.0f, vMax.y - vMin.y);
  const float fRoomX = plMath::Max(1.0f, vSize.x - fMargin * 2.0f);
  const float fRoomY = plMath::Max(1.0f, vSize.y - fMargin * 2.0f);
  return plMath::Min(fRoomX / fWidth, fRoomY / fHeight);
}

plString plFpsLevelMap::FormatScale(const plVec2& vExtent, float fGridStep)
{
  auto number = [](float f)
  {
    plStringBuilder s;
    if (plMath::IsEqual(f, plMath::Round(f), 0.01f))
      s.SetFormat("{}", (plInt32)plMath::Round(f));
    else
      s.SetFormat("{}", plArgF(f, 1));
    return plString(s);
  };

  plStringBuilder s;
  s.SetFormat("{} x {} m \xC2\xB7 1 square = {} m", number(plMath::Round(vExtent.x)), number(plMath::Round(vExtent.y)), number(fGridStep));
  return s;
}
