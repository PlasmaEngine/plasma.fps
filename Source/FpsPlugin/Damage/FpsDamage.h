#pragma once

#include <Foundation/Containers/HybridArray.h>
#include <Foundation/Strings/String.h>
#include <FpsPlugin/Core/FpsTypes.h>

/// \brief One step of a damage calculation, for the Damage Trace debug view.
struct PL_FPS_DLL plFpsDamageTraceStep
{
  plString m_sStep;   ///< What happened, e.g. "Falloff at 32 m".
  plString m_sSource; ///< Which asset or component supplied the number.
  plString m_sValue;  ///< The result, e.g. "x0.82 -> 23.0".
};

/// \brief Every step of one hit's damage calculation.
struct PL_FPS_DLL plFpsDamageTrace
{
  plHybridArray<plFpsDamageTraceStep, 8> m_Steps;

  void Add(plStringView sStep, plStringView sSource, plStringView sValue);
  void Clear() { m_Steps.Clear(); }
};

/// \brief Everything that decides how much a hit hurts. Filled by plFpsHealthComponent from the message, the
/// damage type, the hit zone and itself.
struct PL_FPS_DLL plFpsDamageInput
{
  float m_fBaseDamage = 0.0f;

  /// Distance falloff. Off when End <= Start or when the damage type ignores falloff.
  bool m_bUseFalloff = false;
  float m_fDistance = 0.0f;
  float m_fFalloffStart = 0.0f;
  float m_fFalloffEnd = 0.0f;
  float m_fFalloffMinFraction = 1.0f;

  plEnum<plFpsHitZone> m_Zone;
  float m_fZoneMultiplier = 1.0f;

  /// The target's resistance to this damage type. 0.5 halves it, 2 doubles it.
  float m_fResistance = 1.0f;

  /// Share of the damage armour takes instead of health (0-1), before penetration.
  float m_fArmorAbsorb = 0.6f;

  /// Share of the damage that ignores armour (0-1).
  float m_fArmorPenetration = 0.0f;

  /// Armour the target has right now.
  float m_fArmor = 0.0f;

  /// Names for the trace.
  plString m_sDamageSource;
  plString m_sDamageTypeName;
  plString m_sZoneSource;
  plString m_sResistanceSource;
};

struct PL_FPS_DLL plFpsDamageResult
{
  /// Damage after falloff, zone and resistance, before armour.
  float m_fTotal = 0.0f;
  float m_fArmorDamage = 0.0f;
  float m_fHealthDamage = 0.0f;
};

namespace plFpsDamage
{
  /// \brief 1 up to \a fStart, \a fMinFraction from \a fEnd, a smooth step between. 1 everywhere when fEnd <= fStart.
  PL_FPS_DLL float ComputeFalloff(float fDistance, float fStart, float fEnd, float fMinFraction);

  /// \brief Runs the damage pipeline: base, falloff, zone, resistance, armour. Records each step in \a pTrace if given.
  PL_FPS_DLL plFpsDamageResult Compute(const plFpsDamageInput& input, plFpsDamageTrace* pTrace = nullptr);

  /// \brief How many identical hits a target with \a fHealth and \a fArmor survives, plus one. Caps at 999.
  PL_FPS_DLL plUInt32 ComputeHitsToKill(plFpsDamageInput input, float fHealth);
} // namespace plFpsDamage
