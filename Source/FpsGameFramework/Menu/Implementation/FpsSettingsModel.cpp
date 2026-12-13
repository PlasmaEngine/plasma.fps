#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Foundation/Strings/StringBuilder.h>
#include <Foundation/Utilities/ConversionUtils.h>
#include <FpsGameFramework/Menu/FpsSettingsModel.h>

namespace
{
  using Row = plFpsSettingRow;
  using Context = plFpsSettingsContext;

  constexpr plFpsSettingSource::Enum Game = plFpsSettingSource::GameSetting;
  constexpr plFpsSettingSource::Enum Control = plFpsSettingSource::ControlValue;

  // id, page, key, source, kind, format, min, max, step, default, options, values
  constexpr Row s_Rows[] = {
    {"Look_Sensitivity", "Controls", "Camera.LookSensitivity", Control, plFpsSettingKind::Slider, plFpsSettingFormat::Times, 0.1, 3.0, 0.05, 1.0},
    {"Look_InvertY", "Controls", "Camera.InvertY", Control, plFpsSettingKind::Toggle},
    {"Look_Fov", "Controls", "Camera.FieldOfViewOffset", Control, plFpsSettingKind::Slider, plFpsSettingFormat::Degrees, -10.0, 20.0, 1.0, 0.0},
    {"Look_Assist", "Controls", "Camera.GamepadAssist", Control, plFpsSettingKind::Slider, plFpsSettingFormat::Percent, 0.0, 1.0, 0.05, 1.0},
    {"Move_Crouch", "Controls", "Fps.ToggleCrouch", Control, plFpsSettingKind::Choice, plFpsSettingFormat::Plain, 0.0, 1.0, 1.0, 0.0, "Hold|Toggle"},
    {"Move_Aim", "Controls", "Fps.ToggleAim", Control, plFpsSettingKind::Choice, plFpsSettingFormat::Plain, 0.0, 1.0, 1.0, 0.0, "Hold|Toggle"},

    // Display.Mode is plWindowMode: 1 resizable window, 2 borderless at the desktop resolution, 3 exclusive fullscreen
    {"Display_Mode", "Display", "Display.Mode", Game, plFpsSettingKind::Choice, plFpsSettingFormat::Plain, 0.0, 3.0, 1.0, 1.0, "Windowed|Borderless|Fullscreen", "1|2|3"},
    {"Display_Monitor", "Display", "Display.Monitor", Game, plFpsSettingKind::Monitor},
    {"Display_Resolution", "Display", "Display.Width", Game, plFpsSettingKind::Resolution},
    {"Display_Refresh", "Display", "Display.RefreshRate", Game, plFpsSettingKind::Refresh},
    {"Display_VSync", "Display", "Display.VSync", Game, plFpsSettingKind::Toggle},
    {"Display_FpsCap", "Display", "Display.FpsCap", Game, plFpsSettingKind::Choice, plFpsSettingFormat::Plain, 0.0, 1000.0, 1.0, 0.0, "Off|30|60|120|144|240", "0|30|60|120|144|240"},
    // Display.HDR: 0 off, 1 follows Windows, 2 on
    {"Display_HDR", "Display", "Display.HDR", Game, plFpsSettingKind::Choice, plFpsSettingFormat::Plain, 0.0, 2.0, 1.0, 1.0, "Auto|On|Off", "1|2|0"},
    {"Display_Calibrate", "Display", "Display.HDR.PeakNits", Game, plFpsSettingKind::Action},
    {"Display_HDR_Peak", "Calibrate", "Display.HDR.PeakNits", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Plain, 400.0, 2000.0, 50.0},
    {"Display_HDR_Paper", "Calibrate", "Display.HDR.PaperWhiteNits", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Plain, 80.0, 400.0, 10.0},
    {"Display_HDR_Ui", "Calibrate", "Display.HDR.UIBrightnessNits", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Plain, 80.0, 400.0, 10.0},

    {"Quality_Preset", "Graphics", "Quality.Preset", Game, plFpsSettingKind::Preset},
    {"Quality_Shadows", "Graphics", "Rendering.Shadows.;Rendering.Culling.GPU.Meshlets.ShadowLOD", Game, plFpsSettingKind::Quality},
    {"Quality_Contact", "Graphics", "Rendering.ContactShadows.", Game, plFpsSettingKind::Quality},
    {"Quality_GI", "Graphics", "Rendering.GI.RTGI.;Rendering.GI.RT.;Rendering.AO.", Game, plFpsSettingKind::Quality},
    {"Quality_Reflections", "Graphics", "Rendering.GI.Specular.", Game, plFpsSettingKind::Quality},
    {"Quality_Fog", "Graphics", "Rendering.VolumetricFog.", Game, plFpsSettingKind::Quality},
    {"Quality_Clouds", "Graphics", "Rendering.VolumetricClouds.", Game, plFpsSettingKind::Quality},
    {"Quality_DoF", "Graphics", "Rendering.DepthOfField.", Game, plFpsSettingKind::Quality},
    {"Quality_MotionBlur", "Graphics", "Rendering.MotionBlur.", Game, plFpsSettingKind::Quality},

    {"Audio_Master", "Audio", "Audio.Master", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Percent, 0.0, 1.0, 0.05},
    {"Audio_Effects", "Audio", "Audio.Effects", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Percent, 0.0, 1.0, 0.05},
    {"Audio_Music", "Audio", "Audio.Music", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Percent, 0.0, 1.0, 0.05},
    {"Audio_Dialogue", "Audio", "Audio.Dialogue", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Percent, 0.0, 1.0, 0.05},
    {"Audio_Mute", "Audio", "Audio.Mute", Game, plFpsSettingKind::Toggle},

    {"Access_Subtitles", "Accessibility", "Accessibility.Subtitles", Game, plFpsSettingKind::Toggle},
    {"Access_TextScale", "Accessibility", "Accessibility.TextScale", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Percent, 0.8, 1.5, 0.05},
    {"Access_UiScale", "Accessibility", "Accessibility.UiScale", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Percent, 0.8, 1.3, 0.05},
    {"Access_ReducedMotion", "Accessibility", "Accessibility.ReducedMotion", Game, plFpsSettingKind::Toggle},
    {"Access_ScreenShake", "Accessibility", "Accessibility.ScreenShake", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Percent, 0.0, 1.0, 0.05},
    {"Access_MotionBlur", "Accessibility", "Accessibility.MotionBlur", Game, plFpsSettingKind::Slider, plFpsSettingFormat::Percent, 0.0, 1.0, 0.05},
    {"Access_FilmGrain", "Accessibility", "Accessibility.FilmGrain", Game, plFpsSettingKind::Toggle},
  };

  const char* const s_TierIds[] = {"low", "medium", "high", "max"};

  double Number(const plVariantDictionary& values, plStringView sKey, double fFallback)
  {
    const plVariant* pValue = values.GetValue(sKey);
    return (pValue != nullptr && pValue->CanConvertTo<double>()) ? pValue->ConvertTo<double>() : fFallback;
  }

  /// Stores a number with the type the dictionary already has for the key (the engine's settings are typed).
  void StoreNumber(plVariantDictionary& ref_values, plStringView sKey, double fValue)
  {
    const plVariant* pOld = ref_values.GetValue(sKey);

    if (pOld != nullptr && pOld->IsA<bool>())
      ref_values.Insert(sKey, fValue > 0.5);
    else if (pOld != nullptr && pOld->IsA<plInt32>())
      ref_values.Insert(sKey, static_cast<plInt32>(plMath::Round(fValue)));
    else
      ref_values.Insert(sKey, static_cast<float>(fValue));
  }

  void SplitList(const char* szList, plHybridArray<plStringView, 8>& out_parts)
  {
    out_parts.Clear();

    if (szList != nullptr)
      plStringView(szList).Split(false, out_parts, "|");
  }

  /// The value of every option of a Choice row.
  void OptionValues(const Row& row, plUInt32 uiCount, plHybridArray<double, 8>& out_values)
  {
    plHybridArray<plStringView, 8> parts;
    SplitList(row.m_szValues, parts);

    out_values.Clear();
    for (plUInt32 i = 0; i < uiCount; ++i)
    {
      double fValue = i;
      if (i < parts.GetCount())
        plConversionUtils::StringToFloat(parts[i], fValue).IgnoreResult();

      out_values.PushBack(fValue);
    }
  }

  /// The option whose value is closest to the stored one.
  plUInt32 CurrentOption(const Row& row, const plVariantDictionary& values, plUInt32 uiCount)
  {
    plHybridArray<double, 8> optionValues;
    OptionValues(row, uiCount, optionValues);

    const double fValue = plFpsSettingsModel::GetNumber(row, values);
    plUInt32 uiBest = 0;

    for (plUInt32 i = 1; i < optionValues.GetCount(); ++i)
    {
      if (plMath::Abs(optionValues[i] - fValue) < plMath::Abs(optionValues[uiBest] - fValue))
        uiBest = i;
    }

    return uiBest;
  }

  struct ResolutionLess
  {
    PL_ALWAYS_INLINE bool Less(const plVec2I32& a, const plVec2I32& b) const
    {
      const plInt64 iAreaA = static_cast<plInt64>(a.x) * a.y;
      const plInt64 iAreaB = static_cast<plInt64>(b.x) * b.y;
      return iAreaA != iAreaB ? iAreaA < iAreaB : a.x < b.x;
    }
  };

  /// Every resolution the displays report, smallest first.
  void Resolutions(const Context& context, plDynamicArray<plVec2I32>& out_resolutions)
  {
    out_resolutions.Clear();

    for (const plVec3I32& mode : context.m_DisplayModes)
    {
      const plVec2I32 size(mode.x, mode.y);
      if (!out_resolutions.Contains(size))
        out_resolutions.PushBack(size);
    }

    out_resolutions.Sort(ResolutionLess());
  }

  /// 0 (the display's own rate) followed by every rate the resolution supports, lowest first.
  void RefreshRates(const Context& context, plInt32 iWidth, plInt32 iHeight, plDynamicArray<plInt32>& out_rates)
  {
    out_rates.Clear();

    for (const plVec3I32& mode : context.m_DisplayModes)
    {
      if (mode.x == iWidth && mode.y == iHeight && mode.z > 0 && !out_rates.Contains(mode.z))
        out_rates.PushBack(mode.z);
    }

    out_rates.Sort();
    out_rates.InsertAt(0, 0);
  }

  const plFpsSettingsPreset* FindPreset(const Context& context, plStringView sId)
  {
    for (const plFpsSettingsPreset& preset : context.m_Presets)
    {
      if (preset.m_sId.IsEqual_NoCase(sId))
        return &preset;
    }

    return nullptr;
  }

  /// The standard presets a Quality row steps through: low, medium, high, max, as far as the project has them.
  void Tiers(const Context& context, plHybridArray<const plFpsSettingsPreset*, 4>& out_tiers)
  {
    out_tiers.Clear();

    for (const char* szId : s_TierIds)
    {
      if (const plFpsSettingsPreset* pPreset = FindPreset(context, szId))
        out_tiers.PushBack(pPreset);
    }
  }

  plString PresetId(const plVariantDictionary& values)
  {
    const plVariant* pValue = values.GetValue("Quality.Preset");
    return (pValue != nullptr && pValue->CanConvertTo<plString>()) ? pValue->ConvertTo<plString>() : plString();
  }

  /// The preset the quality rows start from: the chosen one, or the first when it is unknown.
  const plFpsSettingsPreset* BasePreset(const Context& context, const plVariantDictionary& values)
  {
    if (const plFpsSettingsPreset* pPreset = FindPreset(context, PresetId(values)))
      return pPreset;

    return context.m_Presets.IsEmpty() ? nullptr : &context.m_Presets[0];
  }

  plVariantDictionary Overrides(const plVariantDictionary& values)
  {
    const plVariant* pValue = values.GetValue("Quality.Overrides");
    return (pValue != nullptr && pValue->IsA<plVariantDictionary>()) ? pValue->Get<plVariantDictionary>() : plVariantDictionary();
  }

  bool InGroup(plStringView sKey, const char* szPrefixes)
  {
    plHybridArray<plStringView, 8> prefixes;
    plStringView(szPrefixes).Split(false, prefixes, ";");

    for (plStringView sPrefix : prefixes)
    {
      if (sKey.StartsWith(sPrefix))
        return true;
    }

    return false;
  }

  /// What a quality setting is set to: its override, or the base preset's value.
  plVariant Effective(const plFpsSettingsPreset& base, const plVariantDictionary& overrides, const plString& sKey)
  {
    if (const plVariant* pOverride = overrides.GetValue(sKey))
      return *pOverride;

    const plVariant* pBase = base.m_Values.GetValue(sKey);
    return pBase != nullptr ? *pBase : plVariant();
  }

  plString FormatNumber(const Row& row, double fValue)
  {
    plStringBuilder s;

    switch (row.m_Format)
    {
      case plFpsSettingFormat::Percent:
        s.SetFormat("{}%", static_cast<plInt32>(plMath::Round(fValue * 100.0)));
        break;
      case plFpsSettingFormat::Times:
        s.SetFormat("{} x", plArgF(fValue, 2));
        break;
      case plFpsSettingFormat::Degrees:
        s.SetFormat("{}{}\xC2\xB0", fValue > 0.0 ? "+" : "", static_cast<plInt32>(plMath::Round(fValue)));
        break;
      default:
        s.SetFormat("{}", static_cast<plInt32>(plMath::Round(fValue)));
        break;
    }

    return s;
  }

  plInt32 Wrap(plInt32 iIndex, plInt32 iCount)
  {
    return ((iIndex % iCount) + iCount) % iCount;
  }
} // namespace

plArrayPtr<const plFpsSettingRow> plFpsSettingsModel::GetRows()
{
  return plMakeArrayPtr(s_Rows);
}

const plFpsSettingRow* plFpsSettingsModel::FindRow(plStringView sId)
{
  for (const Row& row : s_Rows)
  {
    if (sId == row.m_szId)
      return &row;
  }

  return nullptr;
}

double plFpsSettingsModel::GetNumber(const plFpsSettingRow& row, const plVariantDictionary& values)
{
  return Number(values, row.m_szKey, row.m_fDefault);
}

plString plFpsSettingsModel::Format(const plFpsSettingRow& row, const plFpsSettingsContext& context, const plVariantDictionary& values)
{
  switch (row.m_Kind)
  {
    case plFpsSettingKind::Choice:
    {
      plHybridArray<plStringView, 8> options;
      SplitList(row.m_szOptions, options);
      return options.IsEmpty() ? plString() : plString(options[CurrentOption(row, values, options.GetCount())]);
    }

    case plFpsSettingKind::Slider:
      return FormatNumber(row, GetNumber(row, values));

    case plFpsSettingKind::Toggle:
      return GetNumber(row, values) > 0.5 ? "On" : "Off";

    case plFpsSettingKind::Preset:
    {
      const plFpsSettingsPreset* pBase = BasePreset(context, values);
      if (pBase == nullptr)
        return "None";

      return Overrides(values).IsEmpty() ? pBase->m_sLabel : plString("Custom");
    }

    case plFpsSettingKind::Quality:
    {
      plHybridArray<const plFpsSettingsPreset*, 4> tiers;
      Tiers(context, tiers);

      const plInt32 iTier = GetQualityTier(row, context, values);
      return iTier >= 0 ? tiers[iTier]->m_sLabel : plString("Custom");
    }

    case plFpsSettingKind::Monitor:
    {
      const plInt32 iMonitor = static_cast<plInt32>(Number(values, row.m_szKey, -1.0));
      if (iMonitor < 0)
        return "Primary";

      if (static_cast<plUInt32>(iMonitor) < context.m_Monitors.GetCount())
        return context.m_Monitors[iMonitor];

      plStringBuilder s;
      s.SetFormat("Display {}", iMonitor + 1);
      return s;
    }

    case plFpsSettingKind::Resolution:
    {
      plStringBuilder s;
      s.SetFormat("{} x {}", static_cast<plInt32>(Number(values, "Display.Width", 0.0)), static_cast<plInt32>(Number(values, "Display.Height", 0.0)));
      return s;
    }

    case plFpsSettingKind::Refresh:
    {
      const plInt32 iRate = static_cast<plInt32>(Number(values, row.m_szKey, 0.0));
      if (iRate <= 0)
        return "Auto";

      plStringBuilder s;
      s.SetFormat("{} Hz", iRate);
      return s;
    }

    case plFpsSettingKind::Action:
      break;
  }

  return plString();
}

bool plFpsSettingsModel::Step(const plFpsSettingRow& row, const plFpsSettingsContext& context, plVariantDictionary& inout_values, plInt32 iDirection)
{
  if (iDirection == 0 || !GetUnavailableReason(row, context, inout_values).IsEmpty())
    return false;

  iDirection = iDirection > 0 ? 1 : -1;

  switch (row.m_Kind)
  {
    case plFpsSettingKind::Choice:
    {
      plHybridArray<plStringView, 8> options;
      SplitList(row.m_szOptions, options);
      if (options.GetCount() < 2)
        return false;

      plHybridArray<double, 8> optionValues;
      OptionValues(row, options.GetCount(), optionValues);

      const plInt32 iNext = Wrap(static_cast<plInt32>(CurrentOption(row, inout_values, options.GetCount())) + iDirection, options.GetCount());
      StoreNumber(inout_values, row.m_szKey, optionValues[iNext]);
      return true;
    }

    case plFpsSettingKind::Slider:
    {
      const double fOld = GetNumber(row, inout_values);
      const double fSteps = plMath::Round((fOld - row.m_fMin) / row.m_fStep) + iDirection;
      const double fNew = plMath::Clamp(row.m_fMin + fSteps * row.m_fStep, row.m_fMin, row.m_fMax);
      if (plMath::IsEqual(fNew, fOld, 1e-6))
        return false;

      StoreNumber(inout_values, row.m_szKey, fNew);
      return true;
    }

    case plFpsSettingKind::Toggle:
      StoreNumber(inout_values, row.m_szKey, GetNumber(row, inout_values) > 0.5 ? 0.0 : 1.0);
      return true;

    case plFpsSettingKind::Preset:
    {
      const plFpsSettingsPreset* pBase = BasePreset(context, inout_values);
      if (pBase == nullptr)
        return false;

      const plInt32 iCount = context.m_Presets.GetCount();
      const plInt32 iIndex = static_cast<plInt32>(pBase - context.m_Presets.GetData());
      // a customised preset first goes back to the preset itself
      const bool bCustom = !Overrides(inout_values).IsEmpty();
      const plInt32 iNext = bCustom && iDirection < 0 ? iIndex : Wrap(iIndex + iDirection, iCount);

      inout_values.Insert("Quality.Preset", context.m_Presets[iNext].m_sId);
      inout_values.Insert("Quality.Overrides", plVariantDictionary());
      return bCustom || iNext != iIndex;
    }

    case plFpsSettingKind::Quality:
    {
      plHybridArray<const plFpsSettingsPreset*, 4> tiers;
      Tiers(context, tiers);

      const plFpsSettingsPreset* pBase = BasePreset(context, inout_values);
      if (pBase == nullptr || tiers.GetCount() < 2)
        return false;

      const plInt32 iTier = GetQualityTier(row, context, inout_values);
      const plInt32 iCount = tiers.GetCount();
      const plInt32 iNext = iTier < 0 ? (iDirection > 0 ? 0 : iCount - 1) : Wrap(iTier + iDirection, iCount);

      plVariantDictionary overrides = Overrides(inout_values);

      for (auto it = tiers[iNext]->m_Values.GetIterator(); it.IsValid(); ++it)
      {
        if (!InGroup(it.Key(), row.m_szKey))
          continue;

        const plVariant* pBaseValue = pBase->m_Values.GetValue(it.Key());
        if (pBaseValue != nullptr && *pBaseValue == it.Value())
          overrides.Remove(it.Key());
        else
          overrides.Insert(it.Key(), it.Value());
      }

      inout_values.Insert("Quality.Overrides", overrides);
      return true;
    }

    case plFpsSettingKind::Monitor:
    {
      // -1 is the primary display, then each display by index
      const plInt32 iCount = static_cast<plInt32>(context.m_Monitors.GetCount()) + 1;
      if (iCount < 2)
        return false;

      const plInt32 iOld = plMath::Clamp(static_cast<plInt32>(Number(inout_values, row.m_szKey, -1.0)), -1, iCount - 2);
      StoreNumber(inout_values, row.m_szKey, Wrap(iOld + 1 + iDirection, iCount) - 1);
      return true;
    }

    case plFpsSettingKind::Resolution:
    {
      plDynamicArray<plVec2I32> resolutions;
      Resolutions(context, resolutions);
      if (resolutions.IsEmpty())
        return false;

      const plVec2I32 current(static_cast<plInt32>(Number(inout_values, "Display.Width", 0.0)), static_cast<plInt32>(Number(inout_values, "Display.Height", 0.0)));

      // from a size that is not in the list (a resized window) the step goes to its neighbour by area
      plInt32 iNext = -1;
      const plInt32 iCount = resolutions.GetCount();
      const plUInt32 uiIndex = resolutions.IndexOf(current);

      if (uiIndex != plInvalidIndex)
      {
        iNext = Wrap(static_cast<plInt32>(uiIndex) + iDirection, iCount);
      }
      else
      {
        const ResolutionLess less;
        plInt32 iAbove = 0;
        while (iAbove < iCount && less.Less(resolutions[iAbove], current))
          ++iAbove;

        iNext = iDirection > 0 ? plMath::Min(iAbove, iCount - 1) : plMath::Max(iAbove - 1, 0);
      }

      StoreNumber(inout_values, "Display.Width", resolutions[iNext].x);
      StoreNumber(inout_values, "Display.Height", resolutions[iNext].y);

      // a rate the new resolution does not have goes back to the display's own
      plDynamicArray<plInt32> rates;
      RefreshRates(context, resolutions[iNext].x, resolutions[iNext].y, rates);
      if (!rates.Contains(static_cast<plInt32>(Number(inout_values, "Display.RefreshRate", 0.0))))
        StoreNumber(inout_values, "Display.RefreshRate", 0.0);

      return true;
    }

    case plFpsSettingKind::Refresh:
    {
      plDynamicArray<plInt32> rates;
      RefreshRates(context, static_cast<plInt32>(Number(inout_values, "Display.Width", 0.0)), static_cast<plInt32>(Number(inout_values, "Display.Height", 0.0)), rates);
      if (rates.GetCount() < 2)
        return false;

      const plUInt32 uiIndex = rates.IndexOf(static_cast<plInt32>(Number(inout_values, row.m_szKey, 0.0)));
      const plInt32 iNext = Wrap((uiIndex == plInvalidIndex ? 0 : static_cast<plInt32>(uiIndex)) + iDirection, rates.GetCount());
      StoreNumber(inout_values, row.m_szKey, rates[iNext]);
      return true;
    }

    case plFpsSettingKind::Action:
      break;
  }

  return false;
}

double plFpsSettingsModel::GetFraction(const plFpsSettingRow& row, const plVariantDictionary& values)
{
  if (row.m_fMax <= row.m_fMin)
    return 0.0;

  return plMath::Clamp((GetNumber(row, values) - row.m_fMin) / (row.m_fMax - row.m_fMin), 0.0, 1.0);
}

bool plFpsSettingsModel::SetFraction(const plFpsSettingRow& row, plVariantDictionary& inout_values, double fFraction)
{
  const double fRaw = row.m_fMin + plMath::Clamp(fFraction, 0.0, 1.0) * (row.m_fMax - row.m_fMin);
  const double fNew = plMath::Clamp(row.m_fMin + plMath::Round((fRaw - row.m_fMin) / row.m_fStep) * row.m_fStep, row.m_fMin, row.m_fMax);

  if (plMath::IsEqual(fNew, GetNumber(row, inout_values), 1e-6))
    return false;

  StoreNumber(inout_values, row.m_szKey, fNew);
  return true;
}

plString plFpsSettingsModel::GetUnavailableReason(const plFpsSettingRow& row, const plFpsSettingsContext& context, const plVariantDictionary& values)
{
  if (row.m_Source == plFpsSettingSource::GameSetting)
  {
    const char* szKey = (row.m_Kind == plFpsSettingKind::Quality) ? "Quality.Preset" : row.m_szKey;

    if (const plVariant* pReason = context.m_Unsupported.GetValue(szKey))
    {
      // the engine's wording for a missing sound group is a note to the developer
      const plStringView sKey = row.m_szKey;
      if (sKey == "Audio.Music")
        return "This project has no music.";
      if (sKey == "Audio.Dialogue")
        return "This project has no dialogue.";
      if (sKey == "Audio.Effects")
        return "This project has no Effects sound group.";

      return pReason->CanConvertTo<plString>() ? pReason->ConvertTo<plString>() : plString("Not available.");
    }
  }

  const plInt32 iMode = static_cast<plInt32>(Number(values, "Display.Mode", 1.0));

  switch (row.m_Kind)
  {
    case plFpsSettingKind::Resolution:
      if (iMode == 2)
        return "Borderless uses the desktop resolution.";
      if (context.m_DisplayModes.IsEmpty())
        return "The display reports no modes.";
      break;

    case plFpsSettingKind::Refresh:
      if (iMode != 3)
        return "Only Fullscreen can set the refresh rate.";
      break;

    case plFpsSettingKind::Monitor:
      if (context.m_Monitors.IsEmpty())
        return "There is one display.";
      break;

    case plFpsSettingKind::Preset:
      if (context.m_Presets.IsEmpty())
        return "This project has no quality presets.";
      break;

    case plFpsSettingKind::Quality:
    {
      plHybridArray<const plFpsSettingsPreset*, 4> tiers;
      Tiers(context, tiers);
      if (tiers.GetCount() < 2)
        return "This project has no quality presets.";
      break;
    }

    case plFpsSettingKind::Action:
      if (Number(values, "Display.HDR", 1.0) < 0.5)
        return "HDR output is off.";
      if (!context.m_bHdrActive)
        return context.m_sHdrStatus.IsEmpty() ? plString("HDR is not active on this display.") : context.m_sHdrStatus;
      break;

    default:
      break;
  }

  if (plStringView(row.m_szId) == "Access_MotionBlur" && Number(values, "Accessibility.ReducedMotion", 0.0) > 0.5)
    return "Reduced motion turns motion blur off.";

  return plString();
}

plInt32 plFpsSettingsModel::GetQualityTier(const plFpsSettingRow& row, const plFpsSettingsContext& context, const plVariantDictionary& values)
{
  plHybridArray<const plFpsSettingsPreset*, 4> tiers;
  Tiers(context, tiers);

  const plFpsSettingsPreset* pBase = BasePreset(context, values);
  if (pBase == nullptr || tiers.IsEmpty())
    return -1;

  const plVariantDictionary overrides = Overrides(values);

  for (plUInt32 uiTier = 0; uiTier < tiers.GetCount(); ++uiTier)
  {
    bool bAllMatch = true;

    for (auto it = tiers[uiTier]->m_Values.GetIterator(); it.IsValid(); ++it)
    {
      if (InGroup(it.Key(), row.m_szKey) && Effective(*pBase, overrides, it.Key()) != it.Value())
      {
        bAllMatch = false;
        break;
      }
    }

    if (bAllMatch)
      return static_cast<plInt32>(uiTier);
  }

  return -1;
}

void plFpsSettingsModel::ResetControlValues(plStringView sPage, plVariantDictionary& inout_values)
{
  for (const Row& row : s_Rows)
  {
    if (row.m_Source == plFpsSettingSource::ControlValue && sPage == row.m_szPage)
      inout_values.Insert(row.m_szKey, static_cast<float>(row.m_fDefault));
  }
}
