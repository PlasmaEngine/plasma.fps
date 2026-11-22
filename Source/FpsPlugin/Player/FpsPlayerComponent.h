#pragma once

#include <CamerasPlugin/Core/CameraInput.h>
#include <FpsPlugin/Core/FpsTypes.h>

class plInputComponent;
class plFpsCharacterComponent;
class plFpsWeaponComponent;
class plFpsHealthComponent;
class plFpsInventoryComponent;
class plFpsInteractableComponent;
struct plMsgFpsDied;
struct plMsgFpsRevived;
struct plMsgFpsMovementStateChanged;

/// \brief The input action names the FPS player reads. Defaults match the FPS input action map shipped with the package.
struct PL_FPS_DLL plFpsPlayerActions
{
  plString m_sMoveForward = "MoveForward";
  plString m_sMoveBackward = "MoveBackward";
  plString m_sStrafeLeft = "StrafeLeft";
  plString m_sStrafeRight = "StrafeRight";

  /// A 2D action (x right, y forward), e.g. a stick. Added to the four keys.
  plString m_sMove = "Move";

  plString m_sJump = "Jump";
  plString m_sSprint = "Sprint";
  plString m_sCrouch = "Crouch";
  plString m_sFire = "Fire";
  plString m_sAim = "Aim";
  plString m_sReload = "Reload";
  plString m_sUse = "Use";
  plString m_sNextWeapon = "NextWeapon";
  plString m_sPreviousWeapon = "PreviousWeapon";

  /// Slot keys are this name plus 1-9 ("Weapon1" ...).
  plString m_sWeaponSlotPrefix = "Weapon";
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsPlayerActions);

using plFpsPlayerComponentManager = plComponentManagerSimple<class plFpsPlayerComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Turns a player's input into FPS actions: moves the plFpsCharacterComponent on this object, turns it with the
/// look input, fires and reloads the plFpsWeaponComponent, switches weapons in the plFpsInventoryComponent and uses
/// what the player looks at.
///
/// Reads actions through a plInputComponent on this object. Looking up and down is the camera's job (the first person
/// view's own look input); this component only turns the body.
class PL_FPS_DLL plFpsPlayerComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsPlayerComponent, plComponent, plFpsPlayerComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnActivated() override;
  virtual void OnDeactivated() override;
  virtual void OnSimulationStarted() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsPlayerComponent

public:
  plFpsPlayerComponent();
  ~plFpsPlayerComponent();

  /// Which local player this is (input and camera director).
  plUInt8 m_uiPlayerIndex = 0; // [ property ]

  /// The camera object: shots and Use go where it looks.
  void SetCameraObjectReference(const char* szReference); // [ property ]

  /// A Controls asset. Set: its action names replace Actions when the simulation starts.
  plString m_sControls; // [ property ]

  plFpsPlayerActions m_Actions; // [ property ]

  /// Turns the body. Same actions as the camera's look input (only x is used here).
  plCameraLookInput m_LookInput; // [ property ]

  /// Crouch and Aim toggle on press instead of being held.
  bool m_bToggleCrouch = false; // [ property ]
  bool m_bToggleAim = false;    // [ property ]

  /// Turn off to ignore input (cut scenes, menus). Death turns input off by itself.
  bool m_bInputEnabled = true; // [ property ]

  /// Hides the mouse cursor and locks it in place while the player has control, so looking around has no edge.
  bool m_bLockMouse = true; // [ property ]

  plFpsCharacterComponent* GetCharacter() const;
  plFpsWeaponComponent* GetWeapon() const;
  plFpsHealthComponent* GetHealth() const;
  plFpsInventoryComponent* GetInventory() const;

  plGameObjectHandle GetCameraObject() const { return m_hCamera; }

  /// \brief The interactable in reach the player looks at, or nullptr.
  plFpsInteractableComponent* GetFocusedInteractable() const;

  /// \brief The prompt for the focused interactable ("Open door", "Locked"), empty when there is none.
  const plString& GetInteractionPrompt() const { return m_sPrompt; }

  /// \brief 0 to 1 while holding Use on an interactable with a hold time.
  float GetUseProgress() const { return m_fUseProgress; }

  /// \brief Score in the current match (the game mode keeps it up to date).
  plInt32 m_iScore = 0;

  plInt32 m_iKills = 0;
  plInt32 m_iDeaths = 0;

private:
  const char* DummyGetter() const { return nullptr; }

  void Update();
  void UpdateInteraction(const plInputComponent* pInput, bool bUsePressed, bool bUseHeld, float fDelta);
  void OnMsgDied(plMsgFpsDied& msg);
  void OnMsgRevived(plMsgFpsRevived& msg);

  float Read(const plInputComponent* pInput, const plString& sAction) const;

  /// Input held by the cvar Fps.Debug.Input, for scripted play tests ("forward sprint fire slot3 turn=45").
  struct ScriptedInput
  {
    float m_fForward = 0.0f;
    float m_fRight = 0.0f;
    float m_fTurnDegreesPerSecond = 0.0f; ///< positive turns left
    plUInt8 m_uiSlot = 0;
    bool m_bJump = false;
    bool m_bSprint = false;
    bool m_bCrouch = false;
    bool m_bAim = false;
    bool m_bFire = false;
    bool m_bReload = false;
    bool m_bUse = false;
    bool m_bAutoAim = false;
  };

  static ScriptedInput ReadScriptedInput();

  /// Writes the player's state to plStats under "Fps/Player/" (cvar Fps.Debug.Stats), where tools can read it.
  void PublishDebugStats() const;

  /// Shows or hides and locks the cursor on every mouse and keyboard device (the game window's, or the editor's
  /// forwarded one while playing in the editor).
  void SetMouseLocked(bool bLocked);
  bool m_bMouseLocked = false;

  plGameObjectHandle m_hCamera;

  bool m_bDead = false;
  bool m_bCrouchToggled = false;
  bool m_bAimToggled = false;

  // previous frame's buttons, for presses
  bool m_bPrevJump = false;
  bool m_bPrevCrouch = false;
  bool m_bPrevAim = false;
  bool m_bPrevReload = false;
  bool m_bPrevUse = false;
  bool m_bPrevNext = false;
  bool m_bPrevPrevious = false;
  plUInt16 m_uiPrevSlots = 0;

  /// The weapon slot action names ("WeaponSlot1" ...), built for m_sSlotActionPrefix.
  plString m_sSlotActionPrefix;
  plString m_SlotActions[9];

  mutable plComponentHandle m_hCachedWeapon;

  plComponentHandle m_hFocused;
  plString m_sPrompt;
  float m_fUseProgress = 0.0f;
};
