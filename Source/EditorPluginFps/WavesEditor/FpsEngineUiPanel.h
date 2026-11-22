#pragma once

#include <EditorUi/Content.h>
#include <EditorUi/Controls.h>
#include <EditorUi/Menu.h>
#include <EditorUi/Surface.h>
#include <EditorUi/Widgets.h>
#include <Foundation/Containers/Map.h>
#include <GameUiPlugin/Elements/UiDrawList.h>

#include <functional>
#include <memory>

struct plMsgUiEvent;
class plGameObjectDocument;

/// \brief Colours and small painters of the FPS editor tools: neutral theme surfaces, one accent for selection and the
/// system category colours (Gameplay, Physics, AI).
namespace plFpsPanelUi
{
  plColorGammaUB Accent();   ///< selection: #6ea8fe
  plColorGammaUB Gameplay(); ///< #E1AF82: players, the HUD, spawning
  plColorGammaUB Physics();  ///< #D78278: hits, damage
  plColorGammaUB Ai();       ///< #CD8C96: enemies
  plColorGammaUB Hold();     ///< spawns held back, warnings: #e6c27a
  plColorGammaUB Good();     ///< #9ad08a
  plColorGammaUB Bad();      ///< #ef8a78

  plColorGammaUB WithAlpha(const plColorGammaUB& color, plUInt8 uiAlpha);
  plColorGammaUB Mix(const plColorGammaUB& a, const plColorGammaUB& b, float t);

  /// "1.5" with up to uiDecimals decimals and no trailing zeros.
  plString FormatNumber(double fValue, plUInt32 uiDecimals = 2);

  /// Parses a number field's text; false when it is not a number.
  bool ParseNumber(plStringView sText, double& out_fValue);

  /// A section header row across rect: a 3 px edge in color and the uppercase title.
  void Section(plUiElement* pParent, const plRectFloat& rect, plStringView sTitle, const plColorGammaUB& color);

  /// The scene (or prefab) document of the engine shell's active tab; nullptr when the active tab is something else.
  /// The engine shell has no event for tab changes, so the panels ask every tick.
  plGameObjectDocument* GetActiveSceneDocument();
} // namespace plFpsPanelUi

/// \brief Base of the engine-drawn FPS editor panels (Waves, Damage Trace).
///
/// The panel rebuilds its document when Invalidate is called or its size changes, but not while a pointer button is
/// held (a rebuild would drop the click). Controls register what they do under their element name while the document
/// is built: clicks, committed field text and slider values. Number fields commit on Enter or when focus leaves them.
/// Drawings are plUiDrawList elements; the panel publishes their contents at any time without a rebuild.
class plFpsEngineUiPanel : public plEditorUiContent
{
public:
  using Action = std::function<void()>;
  using TextAction = std::function<void(const plString&)>;
  using PickAction = std::function<void(plUInt32)>;
  using ValueAction = std::function<void(float)>;

  explicit plFpsEngineUiPanel(const char* szName);
  ~plFpsEngineUiPanel();

  /// Rebuilds the document in the next UI frame.
  void Invalidate();

protected:
  /// Builds the content into the root panel, which fills the view.
  virtual void BuildContent(plUiPanel* pRoot, const plVec2& vSize) = 0;

  /// Pointer events of the surface, after the controls saw them (drawings hit-test here).
  virtual void OnViewPointer(const plEditorUiPointerEvent& e) {}

  /// Every UI frame, after a pending rebuild.
  virtual void OnViewUpdate() {}

  virtual void OnUiUpdate() override;
  virtual void OnUiEvent(const plMsgUiEvent& event) override;
  virtual void OnFocusLost() override;

  plBlackboard& GetBoard() { return GetSurface()->GetBlackboard(); }

  plUiText* AddLabel(plUiElement* pParent, const plRectFloat& rect, plStringView sText, const plColorGammaUB& color, plUInt32 uiFontSize = plEditorUi::FontSize - 1, bool bCode = false);
  plUiButton* AddButton(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, plStringView sTooltip, Action onClick, bool bEnabled = true, bool bPrimary = false);
  plUiButton* AddIconButton(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plEditorUi::Icon icon, plStringView sTooltip, Action onClick, bool bEnabled = true);
  plUiButton* AddCheck(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, bool bChecked, plStringView sTooltip, Action onToggle);
  plUiButton* AddDropdown(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sText, plStringView sTooltip, Action onClick, plStringView sLead = {});
  plUiTextInput* AddNumberField(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sText, plStringView sUnit, plStringView sTooltip, TextAction onCommit);

  /// A slider over [fMin, fMax]; onValue runs while it is dragged.
  plUiSlider* AddSlider(plUiElement* pParent, const plRectFloat& rect, plStringView sName, float fMin, float fMax, float fValue, plStringView sTooltip, ValueAction onValue);
  void SetSliderValue(plStringView sName, float fValue);

  /// A drawing at rect that shows what Publish writes under sName.
  plUiDrawList* AddDrawList(plUiElement* pParent, const plRectFloat& rect, plStringView sName);
  void Publish(const plUiDrawListWriter& writer, plStringView sName);

  /// A menu below a rect of the surface.
  void ShowMenu(const plRectFloat& anchor, const plEditorUiMenu& menu, PickAction onPick);

  /// Runs after the current UI dispatch, while the panel lives.
  void Defer(Action action);

  /// The rect a control was built at; empty when there is none. The panels place their controls directly in the root,
  /// so this is in surface units.
  plRectFloat GetControlRect(plStringView sName) const;

  /// A pointer button is held over the surface (or was released a moment ago and the click is still on its way).
  bool IsPointerHeld() const;

private:
  enum class Kind : plUInt8
  {
    Button,
    Field,
    Slider,
  };

  struct Control
  {
    Kind m_Kind = Kind::Button;
    plString m_sBinding;
    plString m_sCommitted;
    float m_fValue = 0.0f;
    plRectFloat m_Rect = plRectFloat(0, 0, 0, 0);
    bool m_bEnabled = true;
    Action m_OnClick;
    TextAction m_OnCommit;
    ValueAction m_OnValue;
  };

  Control& Register(plStringView sName, Kind kind, const plRectFloat& rect, plStringView sTooltip, bool bEnabled);
  void Rebuild();
  void CommitField(const plString& sName);
  void PollFocus();
  void PollSliders();
  void OnPointer(const plEditorUiPointerEvent& e);
  void OnMenuPick(plUInt32 uiId);

  plMap<plString, Control> m_Controls;
  plString m_sFocusedField;
  plString m_sKeepFocus;
  PickAction m_MenuPick;
  plEventSubscriptionID m_PointerSubscription = 0;
  plVec2 m_vBuiltSize = plVec2::MakeZero();
  bool m_bRebuild = true;

  bool m_bPointerHeld = false;
  plTime m_PointerPressTime;
  plTime m_PointerReleaseTime;

  /// Deferred actions run only while the panel lives.
  std::shared_ptr<bool> m_pAlive;
};
