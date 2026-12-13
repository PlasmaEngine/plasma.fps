#pragma once

#include <Foundation/Containers/DynamicArray.h>
#include <Foundation/Strings/String.h>
#include <Foundation/Time/Time.h>
#include <Foundation/Types/VariantType.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>
#include <FpsGameFramework/Menu/FpsSettingsModel.h>

class plFpsMenuComponent;
class plGameSettings;

/// \brief Collaborator owning the FPS settings screen: draft/apply/revert transactions, HDR calibration step,
/// session-scoped settings persistence in editor play mode, and blackboard publication.
class PL_FPSGAME_DLL plFpsSettingsController
{
public:
  plFpsSettingsController() = default;
  ~plFpsSettingsController() = default;

  void Reset();
  void ShutdownCalibration();

  bool IsSettingsOpen(const plFpsMenuComponent& host) const;
  bool IsDraftDirty() const;
  void RefreshContext(plFpsMenuComponent& host);
  void EnterSettings(plFpsMenuComponent& host);
  void LeaveSettings(plFpsMenuComponent& host);
  void SetTab(plFpsMenuComponent& host, plStringView sTab);
  void StepRow(plFpsMenuComponent& host, const plFpsSettingRow& row, plInt32 iDirection);
  void RowChanged(plFpsMenuComponent& host, const plFpsSettingRow& row);
  void ApplyDraft(plFpsMenuComponent& host);
  bool CanSaveSettings(const plFpsMenuComponent& host) const;
  plVariantDictionary GetAppliedSettings(const plFpsMenuComponent& host) const;
  void DiscardDraft();
  void ResetPage(plFpsMenuComponent& host);
  void UpdateApplyState(plFpsMenuComponent& host);
  void UpdateSettings(plFpsMenuComponent& host);
  void PublishSettings(plFpsMenuComponent& host);

  /// \brief Handles settings UI events ("Menu_Tab_*", "Set_*"). Returns true if consumed.
  bool HandleEvent(plFpsMenuComponent& host, plStringView sEvent);

  plVariantDictionary& ValuesOf(const plFpsSettingRow& row);

  const plString& GetTab() const { return m_sTab; }
  bool IsOpen() const { return m_bSettingsOpen; }
  plUInt64 GetTransaction() const { return m_uiTransaction; }

  plString m_sTab = "Controls";
  bool m_bSettingsOpen = false;
  plFpsSettingsContext m_Context;
  plVariantDictionary m_Draft;
  plVariantDictionary m_Confirmed;
  plVariantDictionary m_Controls;
  plUInt64 m_uiTransaction = 0;
  bool m_bAwaitingKeep = false;
  bool m_bLeaveAfterApply = false;
  plString m_sState;
  plTime m_LastContextRefresh;
  plString m_sFocusRow;
  plString m_sLastActive;
  plString m_sStepHeld;
  plDynamicArray<float> m_PublishedPositions;
  plUInt32 m_uiCalibrationStep = 0;
};
