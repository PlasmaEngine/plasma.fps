#pragma once

#include <EditorPluginFps/DamageTrace/FpsDamageWhatIf.h>
#include <EditorPluginFps/WavesEditor/FpsEngineUiPanel.h>
#include <GuiFoundation/UIServices/UIServices.h>
#include <ToolsFoundation/Document/DocumentManager.h>

class plGameObjectDocument;
class plEditorEngineDocumentMsg;

/// \brief The Damage Trace application panel ("Panel.FpsDamageTrace"): registered with plEditorUiApplicationPanels
/// while the editor plugin is loaded. It docks at the right from the Panels menu; the action "Fps.Panel.DamageTrace"
/// opens it beside the active scene's viewport, as the mockup lays them out, and turns on the Damage Trace view.
namespace plFpsDamageTracePanel
{
  void Register();
  void Unregister();

  /// Opens the panel beside the active scene and turns the Damage Trace view on.
  void Open();
} // namespace plFpsDamageTracePanel

/// \brief The Damage Trace panel (mockup 2 of the FPS editor tools): the hits of the scene that plays in the editor,
/// each step of the selected hit's damage calculation, the verdict and a "what if" strip that recomputes it.
///
/// While it is open it polls the active scene's engine process context four times a second
/// (plFpsDamageTraceProtocol); every poll keeps hit recording on there for a few seconds, so hits are recorded while
/// the panel is open and not otherwise. The steps are the recorded trace; the What if column runs
/// plFpsDamage::Compute on the recorded input with the strip's distance, armour, damage type and zone
/// (plFpsDamageWhatIfMath).
///
/// The bar at the top drives the viewport's Damage Trace view through cvars: View switches Fps.Debug.DamageTrace
/// (markers on the hits, drawn by plFpsWorldModule), Hit zones switches Fps.Debug.DamageTraceZones, and the selected
/// hit goes to Fps.Debug.DamageTraceSelected, which rings it in the viewport.
class plFpsDamageTraceView : public plFpsEngineUiPanel
{
public:
  plFpsDamageTraceView();
  ~plFpsDamageTraceView();

  /// Switches the viewport's Damage Trace view (cvar Fps.Debug.DamageTrace) and the View dropdown with it.
  void ShowViewMode(bool bOn);

protected:
  virtual void BuildContent(plUiPanel* pRoot, const plVec2& vSize) override;
  virtual void OnViewPointer(const plEditorUiPointerEvent& e) override;
  virtual void OnViewUpdate() override;

private:
  void AttachDocument(plGameObjectDocument* pDocument);
  void DetachDocument();
  void OnDocumentManagerEvent(const plDocumentManager::Event& e);
  void OnTick(const plEditorUiServices::TickEvent& e);
  void OnProcessMessage(const plEditorEngineDocumentMsg* pMsg);
  void SendPoll();

  const plFpsDamageRecord* GetSelected() const;
  void Select(plUInt32 uiRecordId);
  void ResetWhatIf();
  void SetCVar(plStringView sName, const plVariant& value);
  bool GetCVarBool(plStringView sName, bool bDefault) const;
  float GetMaxDistance() const;
  float GetMaxArmor() const;
  plUInt32 GetKillCount() const;

  void PublishAll();
  void PublishFrame();
  void PublishBarInfo();
  void PublishHits();
  void PublishTrace();
  void PublishVerdict();
  void PublishWhatIfLabels();

  plGameObjectDocument* m_pDocument = nullptr;

  // what the engine process sent
  plDynamicArray<plFpsDamageRecord> m_Records; ///< oldest first
  plUInt32 m_uiNewestId = 0;
  bool m_bSimulating = false;
  bool m_bConnected = false;
  double m_fWorldTime = 0.0;
  plTime m_LastPoll;
  plTime m_LastAnswer;
  bool m_bWaiting = false;

  plUInt32 m_uiSelectedId = 0;
  bool m_bFollowLatest = true;
  bool m_bViewTrace = false; ///< Fps.Debug.DamageTrace as this panel last saw or set it
  bool m_bViewZones = false; ///< Fps.Debug.DamageTraceZones
  float m_fHitsScroll = 0.0f; ///< rows scrolled away at the top of the hits table

  plFpsDamageWhatIf m_WhatIf;
  plDynamicArray<plFpsDamageTypeInfo> m_DamageTypes;

  // layout, in surface units
  plRectFloat m_BarInfoRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_HitsRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_TraceRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_VerdictRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_WhatIfRect = plRectFloat(0, 0, 0, 0);
  plRectFloat m_DistanceLabel = plRectFloat(0, 0, 0, 0);
  plRectFloat m_ArmorLabel = plRectFloat(0, 0, 0, 0);
};
