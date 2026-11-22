#pragma once

#include <EditorPluginFps/AssetEditors/FpsToolView.h>
#include <FpsPlugin/Damage/FpsDamageType.h>
#include <FpsPlugin/Tools/FpsWeaponLabMath.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

/// \brief The main view of an FPS Weapon document: the project's weapons on the left and four live views of the
/// weapon in the middle (the property grid is the window's Properties panel on the right).
///
/// Test Range fires a magazine at a dummy with the weapon's recoil pattern, spread, bloom and recovery; the drawing is
/// scaled so the dummy and every impact fit. Recoil Pattern shows the summed camera kick and lets the points be
/// dragged; Falloff shows damage over distance with draggable FalloffStart, FalloffEnd and MinDamagePercent handles;
/// Compare plots time to kill by distance for two weapons of the project. Edits go through the document's commands
/// (one undo step per drag) and show in the property grid at once.
class PL_EDITORPLUGINFPS_DLL plFpsWeaponEditorView : public plFpsToolView
{
public:
  plFpsWeaponEditorView(plDocument* pDocument);
  ~plFpsWeaponEditorView();

  /// Width of the weapon list on the left.
  static constexpr float ListWidth = 172.0f;

  enum class Tab : plUInt8
  {
    Range,
    Recoil,
    Falloff,
    Compare,
  };

protected:
  virtual void BuildContent(plUiPanel* pRoot, const plVec2& vSize) override;
  virtual void Refresh() override;
  virtual void OnDataChanged() override;
  virtual void OnCanvasPointer(plStringView sCanvas, const plEditorUiPointerEvent& e, const plVec2& vLocal) override;
  virtual void OnViewUpdate() override;

private:
  /// A weapon of the project, for the list and the compare pickers.
  struct Entry
  {
    plUuid m_Guid;
    plString m_sPath;
    plString m_sName;
    plString m_sMeta;
    plUInt32 m_uiSlot = 0;
  };

  void BuildList(plUiPanel* pRoot, float fHeight);
  float BuildTabs(plUiPanel* pRoot, float fLeft, float fWidth);
  /// The bar below the stage: its height for a width, and building it. The tab's bar functions lay their controls out
  /// between fLeft and fRight and return the height they took.
  float MeasureBar(float fWidth);
  float BuildBar(plUiPanel* pRoot, float fLeft, float fTop, float fWidth, bool bMeasureOnly);
  float BuildRangeBar(plUiPanel* pRoot, float fLeft, float fTop, float fRight, bool bMeasureOnly);
  float BuildRecoilBar(plUiPanel* pRoot, float fLeft, float fTop, float fRight, bool bMeasureOnly);
  float BuildFalloffBar(plUiPanel* pRoot, float fLeft, float fTop, float fRight, bool bMeasureOnly);
  float BuildCompareBar(plUiPanel* pRoot, float fLeft, float fTop, float fRight, bool bMeasureOnly);

  void SetTab(Tab tab);

  // the weapon list
  void ScanWeapons();
  static plString DescribeWeapon(const plFpsWeaponData& weapon);
  plString GetWeaponName() const;

  // test range

  /// Fires a magazine: with a new seed and animated, or (bAnimate false) again with the same seed, at once.
  void Fire(bool bAnimate = true);
  void DrawRange();
  void UpdateRangeStat();

  // recoil pattern
  void DrawRecoil();
  void UpdateRecoilFields();
  void AddRecoilEntry();
  void RemoveRecoilEntry();
  void SetRecoilEntry(bool bX, const plString& sText);
  plVec2 GetRecoilOrigin(const plRectFloat& canvas) const;

  // falloff
  void DrawFalloff();
  float GetFalloffRange() const;
  plVec2 FalloffToCanvas(const plRectFloat& canvas, float fDistance, float fDamage) const;
  bool UsesFalloff() const;

  // compare
  void LoadCompared(plUInt32 uiSide);
  void DrawCompare();

  const plFpsDamageType* GetDamageType() const { return m_pDamageType.Borrow(); }

  Tab m_Tab = Tab::Range;

  /// The document's weapon, read again whenever it changes.
  plUniquePtr<plFpsWeaponData> m_pWeapon;
  plUniquePtr<plFpsDamageType> m_pDamageType;
  plString m_sLoadedDamageType; ///< the DamageType reference m_pDamageType was read for
  plString m_sFireModeName;

  // the project's weapons, sorted by slot
  plDynamicArray<Entry> m_Weapons;
  plTime m_LastScan;

  // test range
  plFpsWeaponLab::RangeSettings m_Range;
  plFpsWeaponLab::RangeResult m_Result;
  bool m_bHasResult = false;
  bool m_bAnimating = false;
  plTime m_FireStart;
  float m_fElapsed = 0.0f;

  // recoil pattern
  plUInt32 m_uiSelectedEntry = 0;
  bool m_bRecoilDrag = false;
  float m_fRecoilPixelsPerDegree = 36.0f;

  // falloff
  float m_fFalloffDistance = 35.0f;
  plInt32 m_iFalloffHandle = -1; ///< 0 FalloffStart, 1 FalloffEnd and MinDamagePercent
  float m_fFalloffFrozenRange = 60.0f;

  // compare: A and B are weapons of the list (A starts as this one); their data and damage types
  plUuid m_Compared[2];
  plUniquePtr<plFpsWeaponData> m_pCompared[2];
  plUniquePtr<plFpsDamageType> m_pComparedDamageType[2];
  plString m_sComparedName[2];
  plFpsHitZone::Enum m_CompareZone = plFpsHitZone::Torso;
  bool m_bCompareArmor = false;
};
