#pragma once

#include <FpsPlugin/Core/FpsTypes.h>

class plCameraDirectorComponent;
class plFpsCharacterComponent;
class plFpsHealthComponent;
class plFpsInventoryComponent;
class plFpsWeaponComponent;
struct plMsgFpsViewFeedback;
struct plMsgFpsDied;

using plFpsActorComponentManager = plComponentManagerSimple<class plFpsActorComponent, plComponentUpdateType::WhenSimulating>;

/// \brief Says who a character is: a local player with a player index, or not a player (AI, a remote player, a turret),
/// and which object it sees through.
///
/// Put it on the root object of a character. The other FPS blocks on this object and below find the view object, the
/// player index and each other through it, and the game rules keep the match statistics here. It reads no input: a
/// controller (C++, C#, AngelScript or Visual Script) drives the blocks and asks IsInputAllowed() first.
class PL_FPS_DLL plFpsActorComponent : public plComponent
{
  PL_DECLARE_COMPONENT_TYPE(plFpsActorComponent, plComponent, plFpsActorComponentManager);

  //////////////////////////////////////////////////////////////////////////
  // plComponent

public:
  virtual void SerializeComponent(plWorldWriter& inout_stream) const override;
  virtual void DeserializeComponent(plWorldReader& inout_stream) override;

protected:
  virtual void OnActivated() override;
  virtual void OnDeactivated() override;

  //////////////////////////////////////////////////////////////////////////
  // plFpsActorComponent

public:
  plFpsActorComponent();
  ~plFpsActorComponent();

  /// A local player (camera director, HUD, input). Off for AI and remote players.
  bool m_bIsPlayer = true; // [ property ]

  /// Which local player this is, when it is one.
  plUInt8 m_uiPlayerIndex = 0; // [ property ]

  /// The object the actor sees through (the camera, or an eye object for AI). Shots, Use and aim assist go where it
  /// looks. Unset: the actor's own object.
  void SetViewObjectReference(const char* szReference); // [ property ]
  void SetViewObject(plGameObjectHandle hObject) { m_hViewObject = hObject; }
  plGameObjectHandle GetViewObject() const { return m_hViewObject; }

  /// Hides the mouse cursor and holds it in place while input is enabled and no menu is open, so looking around has no
  /// edge.
  bool m_bLockMouse = true; // [ property ]

  bool IsPlayer() const { return m_bIsPlayer; }                                            // [ scriptable ]
  plInt32 GetPlayerIndex() const { return m_bIsPlayer ? (plInt32)m_uiPlayerIndex : -1; } // [ scriptable ]

  /// \brief Whether a controller should act on the player's devices now: a player, input enabled, alive, no menu open
  /// and no scripted test input (cvars Fps.Debug.Input / Fps.Debug.IgnoreDevices) driving it.
  bool IsInputAllowed() const; // [ scriptable ]

  /// \brief Turns input off (cut scenes, menus of the game) or on again.
  void SetInputEnabled(bool bEnabled) { m_bInputEnabled = bEnabled; } // [ scriptable ]
  bool IsInputEnabled() const { return m_bInputEnabled; }             // [ scriptable ]

  /// \brief The view object's position and forward direction (the actor's own when there is no view object).
  plVec3 GetViewPosition() const;  // [ scriptable ]
  plVec3 GetViewDirection() const; // [ scriptable ]

  /// \brief The view object, or the actor's own object.
  const plGameObject* GetViewObjectOrSelf() const;

  /// \brief A value the player chose in the settings, stored with the input bindings (for example "Fps.ToggleCrouch"),
  /// or \a fDefault when there is none.
  float GetInputSetting(plStringView sName, float fDefault) const; // [ scriptable ]

  /// \brief Match statistics. The game rules keep them up to date; the HUD's scoreboard shows them.
  plInt32 m_iScore = 0;
  plInt32 m_iKills = 0;
  plInt32 m_iDeaths = 0;
  plInt32 m_iAssists = 0;

  plInt32 GetScore() const { return m_iScore; }     // [ scriptable ]
  plInt32 GetKills() const { return m_iKills; }     // [ scriptable ]
  plInt32 GetDeaths() const { return m_iDeaths; }   // [ scriptable ]
  plInt32 GetAssists() const { return m_iAssists; } // [ scriptable ]

  /// \brief The blocks on this actor: the character and health on its object, the inventory, and the weapon on its
  /// object or below. Nullptr when it has none.
  plFpsCharacterComponent* GetCharacter() const;
  plFpsHealthComponent* GetHealth() const;
  plFpsInventoryComponent* GetInventory() const;
  plFpsWeaponComponent* GetWeapon() const;

  /// \brief Whether the actor has health and it is dead.
  bool IsDead() const; // [ scriptable ]

  /// \brief The camera director of this player, or nullptr (not a player, or no director).
  plCameraDirectorComponent* FindCameraDirector() const;

  /// \brief The actor that \a pObject belongs to: the first one on it or its ancestors, or nullptr.
  static plFpsActorComponent* FindActor(const plGameObject* pObject);

  /// \brief Like FindActor, but only an actor that is a player.
  static plFpsActorComponent* FindPlayerActor(const plGameObject* pObject);

  /// \brief Sends \a msg to the object of the actor \a pFrom belongs to, where a plFpsViewFeedbackComponent applies it.
  /// Does nothing outside an actor.
  static void SendViewFeedback(const plGameObject* pFrom, plMsgFpsViewFeedback& msg);

  /// \brief Raises an event of a block on \a pFrom: sends \a ref_msg to the actor's object, where controllers listen,
  /// and to \a pFrom when that is another object. Outside an actor only \a pFrom gets it.
  static void SendToActor(plGameObject* pFrom, plMessage& ref_msg);

private:
  void Update();
  void OnMsgDied(plMsgFpsDied& msg);
  const char* DummyGetter() const { return nullptr; }

  /// Shows or hides and locks the cursor on every mouse and keyboard device (the game window's, or the editor's
  /// forwarded one while playing in the editor).
  void SetMouseLocked(bool bLocked);

  plGameObjectHandle m_hViewObject;
  bool m_bInputEnabled = true;
  bool m_bMouseLocked = false;
  plUInt32 m_uiScriptedInputPrevious = 0;
  mutable plComponentHandle m_hCachedWeapon;
};
