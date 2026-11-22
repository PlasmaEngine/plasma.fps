#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/FpsDLL.h>

using plFpsLadderComponentManager = plComponentManager<class plFpsLadderComponent, plBlockStorageType::Compact>;

/// \brief A climbable volume. An FPS character that walks into it while pushing forward climbs it.
///
/// The box is centred on the object, Z is up. The character climbs on the +X side, facing -X (the arrow points
/// away from the wall, toward where the player stands). At the top the character is pushed forward over the edge;
/// jumping lets go.
class PL_FPS_DLL plFpsLadderComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsLadderComponent, plComponent, plFpsLadderComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnActivated() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsLadderComponent

public:
  plFpsLadderComponent();
  ~plFpsLadderComponent();

  /// Half size of the climb volume: X depth, Y width, Z height.
  plVec3 m_vHalfExtents = plVec3(0.3f, 0.4f, 2.0f); // [ property ]

  /// \brief Whether a character with this radius standing at \a vFootPosition touches the climb volume.
  bool ContainsPoint(const plVec3& vFootPosition, float fRadius) const;

  /// \brief The direction a climbing character faces (into the ladder), in world space.
  plVec3 GetClimbDirection() const;

  /// \brief The world height of the top of the climb volume.
  float GetTopHeight() const;

  /// \brief The world height of the bottom of the climb volume.
  float GetBottomHeight() const;
};
