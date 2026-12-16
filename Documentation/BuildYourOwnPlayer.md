# Build your own FPS player

The FPS blocks read no input. A player is a game object with the blocks it needs and a controller that reads your
input map and tells the blocks what to do. The controller is yours, in the language you like.

## The quick way

Open a scene and pick **Tools > Create FPS Player** and a language. It copies into your project:

| File | What it is |
| --- | --- |
| `FpsStarter/FpsStarterInput` | The starter input map: move, look, jump, sprint, crouch, fire, aim, reload, use, weapon slots, melee, throw, lean. |
| `FpsStarter/FpsStarterPlayer` | A player prefab with the blocks, a first-person camera and the movement abilities. Your controller goes on its root object. |
| The controller | C#: `Scripts/FpsStarter/FpsStarterPlayer.cs`. C++: `FpsStarter/FpsStarterPlayerComponent.h/.cpp` in your C++ plugin. AngelScript: `Scripts/FpsStarter/FpsStarterPlayer.as`. Visual Script: `Scripts/FpsStarter/FpsStarterPlayer`. |

Nothing that is already in the project is overwritten, so you can run it again after deleting a file to get the
original back. The message at the end says the one step left for your language (build the C# project or the C++
plugin, then put the controller on the player).

The controller reads the actions of the **Gameplay** context of `FpsStarterInput`. When the project's startup settings
name no Input Action Map yet, Create FPS Player selects `FpsStarterInput`; when they name another map, select
`FpsStarterInput` there or add its actions to your map.

## The blocks a player uses

| Block | Commands the starter sends | Needed? |
| --- | --- | --- |
| `plFpsActorComponent` | asks `IsInputAllowed()` first; reads `GetInputSetting()` for the player's toggle and look settings | yes |
| `plFpsCharacterComponent` | `SetMoveInput`, `SetSprint`, `SetCrouch`, `RequestJump`, `AddYawDegrees`, `SetSwimInput` | yes |
| `plFpsWeaponComponent` | `SetTriggerDown`, `SetAltTriggerDown`, `SetAiming`, `SetLowered`, `Reload`, `CycleFireMode` | to shoot |
| `plFpsInventoryComponent` | `NextWeapon`, `PreviousWeapon`, `LastWeapon`, `SelectSlot`, `DropCurrentWeapon` | to carry weapons |
| `plFpsEquipmentComponent` | `QuickMelee`, `StartThrow`, `ReleaseThrow` | for melee and grenades |
| `plFpsInteractorComponent` | `SetUseHeld` | to open doors and use things |
| `plFpsAimAssistComponent` | `Compute`, then `GetSensitivityScale` and `GetYawPull` | for gamepads |
| `plFpsLeanAbilityComponent` | `SetLeanInput` | to lean |
| `plFpsViewFeedbackComponent` | none: the blocks send it zoom, lean and shake | for camera feedback |
| `plFpsHealthComponent` | none | to take damage |

Slide, mantle, ladders, swimming and stamina are ability components on the character. They need no commands: add
one and the character can do it.

## What every controller does each frame

1. Find the actor. If `IsInputAllowed()` is false (dead, a menu open, input turned off for a cut scene, or a scripted
   play test driving the blocks), let go of the trigger and the movement and stop.
2. Read the move actions and call `SetMoveInput(forward, right)`, scaled by the weapon's `GetAimMoveScale()`.
3. Turn the body with `AddYawDegrees`. The camera pitches by itself.
4. Pass held buttons as held (`SetSprint`, `SetCrouch`, `SetTriggerDown`, `SetAiming`, `SetUseHeld`) and pressed
   buttons as one call (`RequestJump`, `Reload`, `NextWeapon`, `QuickMelee`).

The four starters do exactly this, line for line, so the same changes work in each.

## Listening to events

The blocks raise their events on the actor's object, where your controller sits: `plMsgFpsJumped`, `plMsgFpsLanded`,
`plMsgFpsReloaded`, `plMsgFpsWeaponEquipped`, `plMsgFpsFocusChanged`, `plMsgFpsDamaged`, `plMsgFpsDied` and more.

C#:

```csharp
[MessageHandler]
private void OnLanded(in MsgFpsLanded message) { ... }
```

AngelScript:

```angelscript
void OnMsgFpsLanded(plMsgFpsLanded@ msg) { ... }
```

C++:

```cpp
PL_BEGIN_MESSAGEHANDLERS
{
  PL_MESSAGE_HANDLER(plMsgFpsLanded, OnMsgLanded),
}
PL_END_MESSAGEHANDLERS;
```

Visual Script: an **On Msg Fps Landed** node.

## Writing a movement ability in a script

`Samples/FpsStarter/CSharp/FpsDoubleJump.cs` adds a second jump in mid air without touching the character: it listens
to Jumped and Landed, and when Jump is pressed in the air it calls `Launch` with the character's own sideways
velocity (`GetVelocity()`) and a new upward speed.
