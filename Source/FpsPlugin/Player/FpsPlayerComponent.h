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

  plString m_sLastWeapon = "LastWeapon";
  plString m_sQuickMelee = "QuickMelee";
  plString m_sFireMode = "FireMode";
  plString m_sAltFire = "AltFire";
  plString m_sDropWeapon = "DropWeapon";
  plString m_sThrow = "Throw";
  plString m_sLeanLeft = "LeanLeft";
  plString m_sLeanRight = "LeanRight";
  plString m_sScoreboard = "Scoreboard";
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

  /// Physics collision layer used for interactable raycasts and obstruction checks.
  plUInt8 m_uiInteractionLayer = 0; // [ property ]

  /// Pressing Fire cancels sprint immediately so shots feel responsive.
  bool m_bSprintCancelOnFire = true; // [ property ]

  /// Pressing Aim cancels sprint immediately.
  bool m_bSprintCancelOnAim = true; // [ property ]

  /// Allows aiming and firing while sliding.
  bool m_bAllowFireWhileSliding = true; // [ property ]

  /// Quick-melee damage, reach, cooldown, and damage type.
  float m_fQuickMeleeDamage = 45.0f;    // [ property ]
  float m_fQuickMeleeRange = 2.0f;      // [ property ]
  float m_fQuickMeleeCooldown = 0.65f;  // [ property ]
  plString m_sQuickMeleeDamageType = "Melee"; // [ property ]

  /// Quick-throw (grenade / equipment) settings. Leave ThrowAmmoItem empty for unlimited throws.
  plString m_sThrowProjectilePrefab; // [ property ]
  plString m_sThrowAmmoItem;         // [ property ]
  float m_fThrowSpeed = 18.0f;       // [ property ]
  float m_fThrowFuseSeconds = 3.0f;  // [ property ]
  float m_fThrowDamage = 110.0f;     // [ property ]
  float m_fThrowRadius = 5.5f;       // [ property ]
  float m_fThrowCooldown = 0.75f;    // [ property ]

  /// Optional gamepad aim assist: slows aim near hostile targets and applies gentle rotational pull while stick is active.
  bool m_bGamepadAimAssist = true;       // [ property ]
  float m_fAimAssistSlowdown = 0.55f;    // [ property ]
  float m_fAimAssistMagnetism = 35.0f;   // [ property ]
  float m_fAimAssistRange = 35.0f;       // [ property ]
  float m_fAimAssistConeDegrees = 8.0f;  // [ property ]

  struct AimAssistResult
  {
    float m_fSlowdownScale = 1.0f;
    float m_fYawPullRadians = 0.0f;
    bool m_bTargetInCone = false;
  };

  /// \brief Pure aim-assist solver: computes look sensitivity scale and yaw pull toward a hostile target.
  static AimAssistResult ComputeAimAssist(const plVec3& vViewPos, const plVec3& vViewForward, const plVec3& vTargetPos,
    float fRange, float fConeDegrees, float fSlowdown, float fMagnetismDegPerSec, float fStickMagnitude, float fDelta);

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

  /// \brief Performs a quick melee strike from the camera. Returns false if on cooldown.
  bool TriggerQuickMelee(); // [ scriptable ]

  /// \brief Throws a grenade / equipment projectile from the camera with optional cook time already elapsed.
  bool ThrowEquipment(float fCookedSeconds = 0.0f); // [ scriptable ]

  /// \brief 0 to 1 while cooking a throwable; 0 when not cooking.
  float GetThrowCookProgress() const;

  bool IsCookingThrow() const { return m_bCookingThrow; }

  /// \brief Score in the current match (the game mode keeps it up to date).
  plInt32 m_iScore = 0;

  plInt32 m_iKills = 0;
  plInt32 m_iDeaths = 0;
  plInt32 m_iAssists = 0;

  /// \brief True while the player is holding the Scoreboard action (or Tab when unbound).
  bool IsScoreboardHeld() const;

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
  bool m_bPrevLastWeapon = false;
  bool m_bPrevQuickMelee = false;
  bool m_bPrevFireMode = false;
  bool m_bPrevDropWeapon = false;
  bool m_bPrevThrow = false;
  plUInt16 m_uiPrevSlots = 0;

  float m_fQuickMeleeTimer = 0.0f;
  float m_fThrowCooldownTimer = 0.0f;
  bool m_bCookingThrow = false;
  float m_fThrowCookTime = 0.0f;

  /// The weapon slot action names ("WeaponSlot1" ...), built for m_sSlotActionPrefix.
  plString m_sSlotActionPrefix;
  plString m_SlotActions[9];

  mutable plComponentHandle m_hCachedWeapon;

  plComponentHandle m_hFocused;
  plString m_sPrompt;
  float m_fUseProgress = 0.0f;
  bool m_bUseReleaseRequired = false;
};
