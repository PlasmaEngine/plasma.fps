#pragma once

#include <Foundation/Containers/DynamicArray.h>
#include <Foundation/Strings/String.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

class plWorld;

/// \brief One diagnostic emitted by plFpsSceneValidator.
struct PL_FPSGAME_DLL plFpsValidationIssue
{
  enum class Severity : plUInt8
  {
    Info,
    Warning,
    Error
  };

  Severity m_Severity = Severity::Warning;
  plString m_sCode;
  plString m_sMessage;
  plString m_sObjectName;
};

/// \brief Validates an FPS level world for common authoring issues: missing plFpsLevelComponent,
/// deprecated plFpsGameModeComponent, missing player/enemy spawn points, missing HUD blackboards,
/// invalid objective zones, or out-of-range physics collision layers.
class PL_FPSGAME_DLL plFpsSceneValidator
{
public:
  /// \brief Inspects \a world and appends all discovered issues to \a out_Issues.
  /// Returns the number of Error-severity issues found.
  static plUInt32 ValidateWorld(const plWorld& world, plDynamicArray<plFpsValidationIssue>& out_Issues);

  /// \brief Formats all issues into a concise human-readable multi-line report.
  static plString FormatReport(const plDynamicArray<plFpsValidationIssue>& issues);
};
