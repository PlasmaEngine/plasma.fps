#pragma once

#include <Foundation/Containers/DynamicArray.h>
#include <Foundation/Math/Vec3.h>
#include <Foundation/Strings/String.h>
#include <Foundation/Types/Variant.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

/// \brief How a row of the settings screen is edited and shown.
struct plFpsSettingKind
{
  enum Enum : plUInt8
  {
    Choice,     ///< a fixed list of options
    Slider,     ///< a number between Min and Max
    Toggle,     ///< on or off
    Preset,     ///< the quality preset; reads "Custom" once a quality row differs from it
    Quality,    ///< one group of quality settings (shadows, fog ...), set to the values of a preset
    Monitor,    ///< the display the game opens on
    Resolution, ///< Display.Width and Display.Height, stepped through the modes the display reports
    Refresh,    ///< Display.RefreshRate, stepped through the rates of the chosen resolution
    Action,     ///< a button
  };
};

/// \brief Where a row keeps its value.
struct plFpsSettingSource
{
  enum Enum : plUInt8
  {
    GameSetting,  ///< the engine's game settings (plGameSettings): edited as a draft, kept with Apply
    ControlValue, ///< a per-user number stored with the input bindings: kept as soon as it changes
  };
};

struct plFpsSettingFormat
{
  enum Enum : plUInt8
  {
    Plain,
    Percent, ///< 0.75 reads "75%"
    Times,   ///< 1.25 reads "1.25 x"
    Degrees, ///< 5 reads "+5 deg"
  };
};

/// \brief One row of the settings screen.
struct PL_FPSGAME_DLL plFpsSettingRow
{
  const char* m_szId = "";   ///< names the row in the UI document: "Display_Mode"
  const char* m_szPage = ""; ///< the tab it is on: "Display"
  /// The setting it edits: "Display.Mode", "Camera.LookSensitivity". For a Quality row: the prefixes of the quality
  /// settings in its group, separated by ';'.
  const char* m_szKey = "";
  plFpsSettingSource::Enum m_Source = plFpsSettingSource::GameSetting;
  plFpsSettingKind::Enum m_Kind = plFpsSettingKind::Choice;
  plFpsSettingFormat::Enum m_Format = plFpsSettingFormat::Plain;
  double m_fMin = 0.0;
  double m_fMax = 1.0;
  double m_fStep = 0.05;
  double m_fDefault = 0.0;            ///< ControlValue rows: the value while nothing is stored
  const char* m_szOptions = nullptr;  ///< Choice: the option names, separated by '|'
  const char* m_szValues = nullptr;   ///< Choice: the value of each option, separated by '|'; without it the index
};

/// \brief A quality preset as the settings screen needs it.
struct PL_FPSGAME_DLL plFpsSettingsPreset
{
  plString m_sId;
  plString m_sLabel;
  plVariantDictionary m_Values;
};

/// \brief What the rows need to know about the machine and the project. Filled from the engine by
/// plFpsMenuComponent, by hand in the FpsTest program.
struct PL_FPSGAME_DLL plFpsSettingsContext
{
  /// Settings the engine cannot change right now, and why: key to reason.
  plVariantDictionary m_Unsupported;
  plDynamicArray<plFpsSettingsPreset> m_Presets;
  /// Width, height and refresh rate of every mode the displays report.
  plDynamicArray<plVec3I32> m_DisplayModes;
  plDynamicArray<plString> m_Monitors;
  /// The engine's one line about HDR: why it is off, or what it is doing.
  plString m_sHdrStatus;
  bool m_bHdrActive = false;
};

/// \brief The rows of the settings screen and what a step, a slider drag or a toggle does to them.
///
/// Works on dictionaries only, so the same logic runs in the game (on the engine's settings) and in the FpsTest
/// program. Game settings and control values live in two dictionaries; each function takes the one its row uses.
class PL_FPSGAME_DLL plFpsSettingsModel
{
public:
  static plArrayPtr<const plFpsSettingRow> GetRows();
  static const plFpsSettingRow* FindRow(plStringView sId);

  /// \brief The value as the row shows it: "Borderless", "75%", "2560 x 1440", "Custom".
  static plString Format(const plFpsSettingRow& row, const plFpsSettingsContext& context, const plVariantDictionary& values);

  /// \brief One step up (iDirection 1) or down (-1): the next option, one slider step, the other toggle state.
  /// Returns whether the value changed. Does nothing for an unavailable row.
  static bool Step(const plFpsSettingRow& row, const plFpsSettingsContext& context, plVariantDictionary& inout_values, plInt32 iDirection);

  /// \brief A slider row's value as a fraction of its range, and the other way round (snapped to the row's step).
  static double GetFraction(const plFpsSettingRow& row, const plVariantDictionary& values);
  static bool SetFraction(const plFpsSettingRow& row, plVariantDictionary& inout_values, double fFraction);

  /// \brief Why the row cannot be changed right now, or an empty string.
  static plString GetUnavailableReason(const plFpsSettingRow& row, const plFpsSettingsContext& context, const plVariantDictionary& values);

  /// \brief The row's number: the stored value, or the row's default.
  static double GetNumber(const plFpsSettingRow& row, const plVariantDictionary& values);

  /// \brief Which of the standard presets (low, medium, high, max) a Quality row's settings all match: 0-3, or -1
  /// when they are mixed.
  static plInt32 GetQualityTier(const plFpsSettingRow& row, const plFpsSettingsContext& context, const plVariantDictionary& values);

  /// \brief Sets the rows of \a sPage that keep control values back to their defaults.
  static void ResetControlValues(plStringView sPage, plVariantDictionary& inout_values);
};
