#pragma once

#include <Core/World/World.h>
#include <FpsGameFramework/FpsGameFrameworkDLL.h>

/// \brief State of a carryable objective (flag, intel, bomb).
struct PL_FPSGAME_DLL plFpsCarryState
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    AtHome,
    Carried,
    Dropped,

    Default = AtHome
  };
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPSGAME_DLL, plFpsCarryState);

using plFpsCaptureZoneComponentManager = plComponentManagerSimple<class plFpsCaptureZoneComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Reusable capture zone for Domination, King of the Hill, and scriptable objectives.
///
/// Tracks living characters (with plFpsHealthComponent) inside a cylinder around the owner object.
/// When a single team is present, the zone neutralizes any opposing ownership and advances capture progress.
/// When two or more teams are inside simultaneously, the zone is marked contested and progress pauses.
class PL_FPSGAME_DLL plFpsCaptureZoneComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsCaptureZoneComponent, plComponent, plFpsCaptureZoneComponentManager);

public:
  static constexpr plUInt16 NeutralTeam = 0xFFFFu;

  plFpsCaptureZoneComponent();
  ~plFpsCaptureZoneComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnActivated() override;
  virtual void OnDeactivated() override;
  virtual void OnSimulationStarted() override;

public:
  void Update();

  plString m_sZoneName = "A";           // [ property ]
  float m_fRadius = 4.0f;               // [ property ]
  float m_fHeight = 3.0f;               // [ property ]
  float m_fCaptureTime = 5.0f;          // [ property ]
  float m_fDecayRate = 0.25f;           // [ property ]
  plUInt16 m_uiInitialTeam = NeutralTeam; // [ property ]
  bool m_bActive = true;                // [ property ]
  float m_fPointsPerSecond = 1.0f;      // [ property ]

  /// \brief Advances capture progress given the distinct/duplicate team ids currently inside the zone.
  /// Returns true if the owning team changed on this step.
  bool StepCapture(float fDeltaSeconds, plArrayPtr<const plUInt16> presentTeams);

  /// The team holding the zone, NeutralTeam (65535) when nobody does. Scripts get plMsgFpsZoneCaptured when it changes
  /// and plMsgFpsZoneContested when two teams stand in it, on this object.
  plUInt16 GetOwnerTeam() const { return m_uiOwnerTeam; }    // [ scriptable ]
  plUInt16 GetCapturingTeam() const { return m_uiCapturingTeam; } // [ scriptable ]
  float GetCaptureProgress() const { return m_fProgress; }    // [ scriptable ]
  bool IsContested() const { return m_bContested; }           // [ scriptable ]
  bool IsActiveZone() const { return m_bActive; }             // [ scriptable ]
  void SetActiveZone(bool bActive);                           // [ scriptable ]
  void ResetZone();                                           // [ scriptable ]

private:
  plUInt16 m_uiOwnerTeam = NeutralTeam;
  plUInt16 m_uiCapturingTeam = NeutralTeam;
  float m_fProgress = 0.0f;
  bool m_bContested = false;
};

using plFpsCarryObjectiveComponentManager = plComponentManagerSimple<class plFpsCarryObjectiveComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Reusable carryable objective (CTF flag, payload core, bomb) supporting pickup, drop, auto-return, and scoring.
class PL_FPSGAME_DLL plFpsCarryObjectiveComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsCarryObjectiveComponent, plComponent, plFpsCarryObjectiveComponentManager);

public:
  static constexpr plUInt16 NeutralTeam = 0xFFFFu;

  plFpsCarryObjectiveComponent();
  ~plFpsCarryObjectiveComponent();

  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnActivated() override;
  virtual void OnDeactivated() override;
  virtual void OnSimulationStarted() override;

public:
  void Update();

  plString m_sObjectiveName = "Flag";                       // [ property ]
  plUInt16 m_uiOwnerTeam = 0;                               // [ property ]
  float m_fPickupRadius = 1.5f;                             // [ property ]
  float m_fCaptureRadius = 2.5f;                            // [ property ]
  plTime m_AutoReturnTime = plTime::MakeFromSeconds(15.0);  // [ property ]
  bool m_bReturnOnOwnerTouch = true;                        // [ property ]
  plVec3 m_vCarrierOffset = plVec3(0.0f, 0.0f, 1.8f);       // [ property ]

  /// \brief Attaches the objective to \a pCarrier. Returns false if already carried or carrier cannot pick it up.
  bool PickUp(plGameObject* pCarrier);

  /// \brief Drops the objective at its current world position and starts the auto-return timer.
  void Drop(); // [ scriptable ]

  /// \brief Immediately returns the objective to its home transform.
  void ReturnHome(); // [ scriptable ]

  /// Scripts get plMsgFpsCarryStateChanged on this object when it is picked up, dropped, returned or scored.
  bool IsAtHome() const { return m_State == plFpsCarryState::AtHome; }   // [ scriptable ]
  bool IsCarried() const { return m_State == plFpsCarryState::Carried; } // [ scriptable ]
  bool IsDropped() const { return m_State == plFpsCarryState::Dropped; } // [ scriptable ]

  /// \brief Scores a capture for \a uiScoringTeam, raises ObjectiveCaptured, and returns the objective home.
  void ScoreCapture(plUInt16 uiScoringTeam);

  plFpsCarryState::Enum GetState() const { return m_State; }
  plGameObjectHandle GetCarrier() const { return m_hCarrier; } // [ scriptable ]
  const plTransform& GetHomeTransform() const { return m_HomeTransform; }
  plUInt16 GetOwnerTeam() const { return m_uiOwnerTeam; } // [ scriptable ]

private:
  void RaiseStateEvent();

  plFpsCarryState::Enum m_State = plFpsCarryState::AtHome;
  plGameObjectHandle m_hCarrier;
  plTransform m_HomeTransform = plTransform::MakeIdentity();
  bool m_bHomeRecorded = false;
  plTime m_DroppedAt;
};
