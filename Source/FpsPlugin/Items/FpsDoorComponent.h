#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/FpsDLL.h>

struct plMsgFpsUse;

using plFpsDoorComponentManager = plComponentManagerSimple<class plFpsDoorComponent, plComponentUpdateType::WhenSimulating>;

/// \brief A door, gate or hatch: slides its object by Open Offset when it is used.
///
/// Put it on the same object as a plFpsInteractableComponent (which shows the prompt, checks the key item and sends
/// plMsgFpsUse). Each use toggles the door; with Auto Close it shuts again by itself. The object needs a kinematic
/// physics actor with the door's shape so the collision moves with it.
///
/// While closed, the doorway is blocked on the AI navmesh through a plAiNavBlockerComponent (plasma.ai), so AI plans its
/// paths around a shut door instead of into it. Place one on the door or a child of it to size the blocked doorway; a door
/// without one gets one the size of its bounds.
class PL_FPS_DLL plFpsDoorComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsDoorComponent, plComponent, plFpsDoorComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnSimulationStarted() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsDoorComponent

public:
  plFpsDoorComponent();
  ~plFpsDoorComponent();

  /// Where the door is when open, relative to its closed position (in its parent's space).
  plVec3 m_vOpenOffset = plVec3(0.0f, 0.0f, 2.2f); // [ property ]

  /// How long opening or closing takes.
  plTime m_OpenTime = plTime::MakeFromSeconds(0.6); // [ property ]

  /// Closes by itself this long after it finished opening. Zero keeps it open until it is used again.
  plTime m_AutoClose; // [ property ]

  /// Starts the level open.
  bool m_bStartOpen = false; // [ property ]

  /// Spawned at the door when it starts to open or close (its sound).
  plPrefabResourceHandle m_hMovePrefab;

  void SetMovePrefabFile(plStringView sFile) { m_hMovePrefab = plFpsUtils::LoadEffectPrefab(sFile); } // [ property ]
  plStringView GetMovePrefabFile() const { return plFpsUtils::GetResourceId(m_hMovePrefab); }           // [ property ]

  void Open();                                 // [ scriptable ]
  void Close();                                // [ scriptable ]
  bool IsOpen() const { return m_bWantOpen; } // [ scriptable ]

  /// \brief 0 closed, 1 fully open.
  float GetOpenAmount() const { return m_fAmount; } // [ scriptable ]

  /// \brief Where a door is \a fAmount (0-1) of the way open: eased, so it starts and stops softly.
  static plVec3 ComputeOffset(const plVec3& vOpenOffset, float fAmount);

protected:
  void Update();
  void OnMsgUse(plMsgFpsUse& msg);

private:
  /// Whether a living character stands where the door closes (inside its bounds, a little enlarged).
  bool IsDoorwayBlocked() const;

  /// Blocks the doorway on the navmesh while the door is closed: finds (or adds) the nav blocker and switches it.
  void UpdateNavBlocker();

  plVec3 m_vClosedPosition = plVec3::MakeZero();
  float m_fAmount = 0.0f;
  bool m_bWantOpen = false;
  bool m_bMoving = false;
  plTime m_OpenSince;
  plComponentHandle m_hNavBlocker;
};
