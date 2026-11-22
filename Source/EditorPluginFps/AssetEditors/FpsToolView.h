#pragma once

#include <EditorPluginFps/EditorPluginFpsDLL.h>
#include <EditorUi/Content.h>
#include <EditorUi/Menu.h>
#include <EditorUi/Runtime.h>
#include <EditorUi/Surface.h>
#include <EditorUi/Widgets.h>
#include <Foundation/Containers/Map.h>
#include <Foundation/Strings/StringBuilder.h>
#include <GameUiPlugin/Elements/UiDrawList.h>
#include <ToolsFoundation/Document/DocumentManager.h>

#include <functional>
#include <memory>

class plDocument;
class plDocumentObject;
class plObjectAccessorBase;
struct plDocumentObjectPropertyEvent;
struct plDocumentObjectStructureEvent;
struct plMsgUiEvent;

/// \brief Colours, sizes and small painters shared by the FPS asset editors (the mockup's tokens on the editor theme).
namespace plFpsToolUi
{
  /// Spacing and the text sizes of the editors: names (13), labels and numbers (12), compact metadata (11), section
  /// headers and badges (10, the floor).
  inline constexpr float s_fPad = 10.0f;
  inline constexpr plUInt32 s_uiName = plEditorUi::FontSize;
  inline constexpr plUInt32 s_uiNormal = plEditorUi::FontSize - 1;
  inline constexpr plUInt32 s_uiSmall = plEditorUi::FontSize - 2;
  inline constexpr plUInt32 s_uiTiny = plEditorUi::MinFontSize;

  /// The height of a section header (the mockup's ".dh": uppercase 10 px title on a raised strip).
  inline constexpr float s_fHeaderHeight = 26.0f;

  /// The height of a tool bar row (the mockup's ".bar": 7 px padding around 24 px controls).
  inline constexpr float s_fBarRow = 30.0f;

  /// Formats into a string: Fmt("{} m", plArgF(fDistance, 1)).
  template <typename... ARGS>
  plString Fmt(const char* szFormat, ARGS&&... args)
  {
    plStringBuilder s;
    s.SetFormat(szFormat, std::forward<ARGS>(args)...);
    return s;
  }

  /// One line of text in a drawing, vertically centred on y. Left-aligned text starts at x, centred text is centred on
  /// it, right-aligned text ends there.
  void PutText(plUiDrawListWriter& ref_writer, float x, float y, plStringView sText, const plColorGammaUB& color, plUInt32 uiSize = s_uiSmall, plUiTextHAlign::Enum align = plUiTextHAlign::Left, bool bMonospace = false);

  /// The stage behind drawings, a little darker than the panels around it.
  plColorGammaUB StageColor();

  /// The faint lines of grids in drawings.
  plColorGammaUB GridColor();

  /// The system colours: Gameplay for weapons, Physics for movement, Animation for states, Rendering for presentation.
  plColorGammaUB GameplayColor();
  plColorGammaUB PhysicsColor();
  plColorGammaUB AnimationColor();

  /// Good and bad outcomes, and things to watch.
  plColorGammaUB GoodColor();
  plColorGammaUB BadColor();
  plColorGammaUB HoldColor();

  /// The dark text on a category colour.
  plColorGammaUB OnCategoryColor();

  plColorGammaUB WithAlpha(const plColorGammaUB& color, plUInt8 uiAlpha);
  plColorGammaUB Mix(const plColorGammaUB& a, const plColorGammaUB& b, float t);

  /// "1.5" with the given decimals.
  plString Format(double fValue, plUInt32 uiDecimals);

  /// Parses a number field's text; false when it is not a number.
  bool ParseNumber(plStringView sText, double& out_fValue);

  /// Places an element at rect, in offsets from its parent's top-left corner.
  void Place(plUiElement* pElement, const plRectFloat& rect);

  float TextWidth(plStringView sText, plUInt32 uiFontSize = s_uiNormal);
  float CodeWidth(plStringView sText, plUInt32 uiFontSize = s_uiNormal);

  /// A section header strip at rect: the uppercase title in the muted colour, a line below.
  void SectionHeader(plUiElement* pParent, const plRectFloat& rect, plStringView sTitle);

  /// A bar strip at rect (behind a row of controls): the panel colour and a line above.
  void BarStrip(plUiElement* pParent, const plRectFloat& rect);
} // namespace plFpsToolUi

/// \brief Places controls left to right and wraps to a new line when one does not fit.
class plFpsFlowLayout
{
public:
  plFpsFlowLayout(float fLeft, float fTop, float fRight, float fLineHeight, float fGap);

  /// The next control, vertically centred on the line.
  plRectFloat Take(float fWidth, float fHeight = plEditorUi::ControlHeight);

  /// Starts a new line unless the current one is empty.
  void NewLine();

  float GetBottom() const { return m_fY + m_fLineHeight; }

private:
  float m_fLeft = 0.0f;
  float m_fRight = 0.0f;
  float m_fX = 0.0f;
  float m_fY = 0.0f;
  float m_fLineHeight = 0.0f;
  float m_fGap = 0.0f;
  bool m_bLineEmpty = true;
};

/// \brief Base of the views of the FPS asset document windows: an engine-drawn view of one document whose data object
/// (the document's top-level object, e.g. plFpsWeaponData) it reads into a native object and changes through the
/// document's undoable commands.
///
/// The view rebuilds its UI document when Invalidate is called or the size changes. Changes of the document's objects
/// read the data again (OnDataChanged) and redraw: Refresh republishes the drawings and the bound texts. Controls
/// register what they do under their element name while the UI document is built. Canvases are draw lists with an
/// invisible click area on top; the view gets their pointer events in OnCanvasPointer.
class PL_EDITORPLUGINFPS_DLL plFpsToolView : public plEditorUiContent
{
public:
  using Action = std::function<void()>;
  using TextAction = std::function<void(const plString&)>;
  using ValueAction = std::function<void(float)>;

  plFpsToolView(const char* szSurfaceName, plDocument* pDocument);
  ~plFpsToolView();

  /// Rebuilds the UI document in the next UI frame.
  void Invalidate();

  /// Republishes the drawings and texts in the next UI frame.
  void RequestRefresh();

  /// \name Reading reflected objects
  ///@{

  /// Copies the properties of a document object into a native object of its type. Prefab references are skipped (they
  /// would create resource handles in the editor).
  static bool ReadDocumentObject(const plDocumentObject* pObject, const plRTTI* pType, void* pNative);

  /// Reads an asset document file and copies its object of \a pType into a native object. False when the file has no
  /// object of that type.
  static bool ReadAssetFile(plStringView sAbsolutePath, const plRTTI* pType, void* pNative);

  /// Reads an asset by GUID or path (an FPS asset or a Custom Data asset): from its open document when there is one,
  /// else from its file.
  static bool ReadAsset(plStringView sAssetGuidOrPath, const plRTTI* pType, void* pNative);

  /// The data object of a document: the top-level object of an FPS asset document, or the object a Custom Data
  /// document's Type property points to. Null for other documents.
  static const plDocumentObject* FindDataObject(const plDocument* pDocument);

  ///@}

protected:
  /// Builds the content into the root panel, which fills the view.
  virtual void BuildContent(plUiPanel* pRoot, const plVec2& vSize) = 0;

  /// Republishes drawings and bound texts (after a rebuild, a data change or RequestRefresh).
  virtual void Refresh() = 0;

  /// The document's objects changed: read them again.
  virtual void OnDataChanged() = 0;

  /// Pointer events over a canvas registered with AddCanvas. vLocal is relative to the canvas.
  virtual void OnCanvasPointer(plStringView sCanvas, const plEditorUiPointerEvent& e, const plVec2& vLocal) {}

  /// Every UI frame, after a pending rebuild and refresh.
  virtual void OnViewUpdate() {}

  virtual void OnUiUpdate() override;
  virtual void OnUiEvent(const plMsgUiEvent& event) override;
  virtual void OnFocusLost() override;

  plBlackboard& GetBoard() { return GetSurface()->GetBlackboard(); }

  /// \name The document
  ///@{

  plDocument* GetDocument() const { return m_pDocument; }
  const plDocumentObject* GetDataObject() const;

  /// The document's file name without the extension, e.g. "Rifle".
  plString GetDocumentName() const;

  /// Sets one property of the data object as one undo step.
  void SetDataProperty(plStringView sProperty, const plVariant& value, plStringView sUndoText);

  /// Sets an element of an array property, or inserts or removes one, as one undo step.
  void SetDataArrayValue(plStringView sProperty, plUInt32 uiIndex, const plVariant& value, plStringView sUndoText);
  void InsertDataArrayValue(plStringView sProperty, plUInt32 uiIndex, const plVariant& value, plStringView sUndoText);
  void RemoveDataArrayValue(plStringView sProperty, plUInt32 uiIndex, plStringView sUndoText);

  /// A drag that changes properties while the pointer moves: one undo step for the whole drag.
  void BeginDataDrag(plStringView sUndoText);
  void DragSetProperty(plStringView sProperty, const plVariant& value);
  void DragSetArrayValue(plStringView sProperty, plUInt32 uiIndex, const plVariant& value);
  void EndDataDrag();
  bool IsDragging() const { return m_bDragging; }

  ///@}

  /// \name Controls
  /// Each one is placed at rect inside pParent and registered under sName.
  ///@{

  plUiText* AddLabel(plUiElement* pParent, const plRectFloat& rect, plStringView sText, const plColorGammaUB& color, plUInt32 uiFontSize = plFpsToolUi::s_uiNormal, bool bCode = false);

  /// A label whose text is the board entry sBinding (SetBoundText changes it without a rebuild).
  plUiText* AddBoundLabel(plUiElement* pParent, const plRectFloat& rect, plStringView sBinding, const plColorGammaUB& color, plUInt32 uiFontSize = plFpsToolUi::s_uiNormal, bool bCode = false);
  void SetBoundText(plStringView sBinding, plStringView sText);

  /// A button with a text label (the mockup's ".btn"); primary buttons are the view's main action, toggles that are on
  /// get the accent plate (".btn.on").
  plUiButton* AddTextButton(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, plStringView sTooltip, Action onClick, bool bPrimary = false, bool bEnabled = true, bool bOn = false);
  static float ButtonWidth(plStringView sLabel);

  /// A drop-down: the current choice and a chevron on a field; a press opens a menu of sChoices and calls onPick with
  /// the index picked.
  void AddSelect(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plArrayPtr<const plString> choices, plUInt32 uiCurrent, plStringView sTooltip, std::function<void(plUInt32)> onPick);
  static float SelectWidth(plArrayPtr<const plString> choices);

  /// A check box with its label after it.
  void AddCheckBox(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, bool bChecked, plStringView sTooltip, Action onToggle);
  static float CheckBoxWidth(plStringView sLabel);

  /// A tab of a tab bar: the accent underline marks the current one.
  plUiButton* AddTab(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sLabel, bool bCurrent, Action onClick);
  static float TabWidth(plStringView sLabel);

  /// A number field that commits on Enter or when focus leaves it, with a letter in front (x, y) and a unit after.
  plUiTextInput* AddNumberField(plUiElement* pParent, const plRectFloat& rect, plStringView sName, double fValue, plUInt32 uiDecimals, plStringView sLetter, plStringView sUnit, plStringView sTooltip, TextAction onCommit);

  /// A one-line text field that commits on Enter or when focus leaves it.
  plUiTextInput* AddTextField(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sText, plStringView sPlaceholder, plStringView sTooltip, TextAction onCommit, bool bEnabled = true);

  /// Shows a new value in a number field unless it is being edited.
  void SetNumberField(plStringView sName, double fValue, plUInt32 uiDecimals);

  /// A slider over [fMin, fMax] with the accent fill; onValue runs while it is dragged.
  plUiSlider* AddSlider(plUiElement* pParent, const plRectFloat& rect, plStringView sName, float fMin, float fMax, float fValue, plStringView sTooltip, ValueAction onValue);

  /// An invisible button over rect.
  plUiButton* AddClickArea(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sTooltip, Action onClick);

  /// A drawing at rect showing what Publish puts under sName, with an invisible area on top that reports pointer events
  /// to OnCanvasPointer. Its rect is remembered for GetCanvasRect. Canvases go into the root, so their rect is in
  /// the surface's coordinates.
  plUiDrawList* AddCanvas(plUiElement* pParent, const plRectFloat& rect, plStringView sName, plStringView sTooltip = {});
  plRectFloat GetCanvasRect(plStringView sName) const;

  /// Puts a drawing under a canvas's name.
  void Publish(const plUiDrawListWriter& writer, plStringView sName);

  /// An empty state filling the root: an icon, a title and a line.
  void AddEmptyState(plUiElement* pRoot, plEditorUi::Icon icon, plStringView sTitle, plStringView sLine);

  /// A menu below a control.
  void ShowMenu(plStringView sAnchor, const plEditorUiMenu& menu, std::function<void(plUInt32)> onPick);

  /// Runs after the current UI dispatch.
  void Defer(Action action);

  ///@}

private:
  enum class Kind : plUInt8
  {
    Button,
    Field,
    Slider,
    Canvas,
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
  bool IsPointerHeld() const;
  void OnMenuPick(plUInt32 uiId);

  void OnPropertyEvent(const plDocumentObjectPropertyEvent& e);
  void OnStructureEvent(const plDocumentObjectStructureEvent& e);
  plObjectAccessorBase* GetAccessor() const;

  plDocument* m_pDocument = nullptr;
  plEventSubscriptionID m_PropertySubscription = 0;
  plEventSubscriptionID m_StructureSubscription = 0;
  bool m_bDataDirty = true;
  bool m_bDragging = false;
  bool m_bDragChanged = false;

  plMap<plString, Control> m_Controls;
  plString m_sFocusedField;
  plString m_sKeepFocus;
  plString m_sPointerCanvas; ///< the canvas a press started on, until the release
  plString m_sPressedElement; ///< the element under the last press, and its rect on the surface
  plRectFloat m_PressedRect = plRectFloat(0, 0, 0, 0);
  plEventSubscriptionID m_PointerSubscription = 0;
  plVec2 m_vBuiltSize = plVec2::MakeZero();
  bool m_bRebuild = true;
  bool m_bRefresh = true;
  bool m_bPointerHeld = false;
  plTime m_PointerPressTime;
  plTime m_PointerReleaseTime;
  std::function<void(plUInt32)> m_MenuPick;

  /// Deferred actions run only while the view lives.
  std::shared_ptr<bool> m_pAlive;
};
