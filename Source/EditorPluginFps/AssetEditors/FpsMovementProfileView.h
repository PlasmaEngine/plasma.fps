#pragma once

#include <EditorPluginFps/AssetEditors/FpsToolView.h>
#include <FpsPlugin/Character/FpsMovementProfile.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/Tools/FpsMovementMath.h>

/// \brief The main view of an FPS Movement Profile document: the profile drawn to scale from the side (the property
/// grid is the window's Properties panel on the right).
///
/// The character state strip, the jump arc from a walk or sprint run-up with its coyote time and jump buffer windows,
/// whether a ledge the user drags can be mantled (and why not), how far a slide from a sprint carries, and every speed
/// side by side. Play runs the jump and the slide with the character states they pass through. Every change of the
/// document redraws the views.
class PL_EDITORPLUGINFPS_DLL plFpsMovementProfileView : public plFpsToolView
{
public:
  plFpsMovementProfileView(plDocument* pDocument);
  ~plFpsMovementProfileView();

protected:
  virtual void BuildContent(plUiPanel* pRoot, const plVec2& vSize) override;
  virtual void Refresh() override;
  virtual void OnDataChanged() override;
  virtual void OnCanvasPointer(plStringView sCanvas, const plEditorUiPointerEvent& e, const plVec2& vLocal) override;
  virtual void OnViewUpdate() override;

private:
  /// One coloured piece of a result line.
  struct Piece
  {
    plString m_sText;
    plColorGammaUB m_Color;
    bool m_bCode = false;
  };

  /// A titled view: the header, the stage with its canvas, and the bar or result line below (fFooter high). The canvas
  /// keeps the proportions of vDesign (the mockup's canvas size), centred on the stage. Returns the canvas rect.
  plRectFloat BuildView(plUiPanel* pRoot, const plRectFloat& rect, plStringView sTitle, plStringView sCanvas, float fFooter, const plVec2& vDesign);

  /// Draws a result line of coloured pieces into the canvas sCanvas.
  void DrawLine(plStringView sCanvas, plArrayPtr<const Piece> pieces);

  void Play();

  /// \a fJumpTime and \a fSlideTime place the character while Play runs (below -100: not playing).
  void DrawStates();
  void DrawJump(float fJumpTime);
  void DrawSlide(float fSlideTime);
  void DrawMantle();
  void DrawSpeeds();

  float GetRunUpSpeed() const;
  plFpsMovementState::Enum GetRunUpState() const;

  plUniquePtr<plFpsMovementProfile> m_pProfile;

  bool m_bSprintRunUp = true;

  // the ledge of the mantle view, in metres from the capsule's front and above the feet
  float m_fLedgeDistance = 0.35f;
  float m_fLedgeHeight = 1.1f;
  bool m_bLedgeDrag = false;

  // Play
  bool m_bPlaying = false;
  plTime m_PlayStart;
  plFpsMovementState::Enum m_State = plFpsMovementState::Idle;
};
