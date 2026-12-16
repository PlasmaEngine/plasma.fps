# Moving from FPS Framework 1.x to 2.0

2.0 takes the player apart. In 1.x one component, `plFpsPlayerComponent`, read about thirty input actions and drove
the movement, weapon, inventory, melee, throws, Use and aim assist. In 2.0 those are separate blocks, and a controller
that you own reads the input and drives them. 2.0 is a major version: a project that used 1.x needs the steps below.

## The short way

1. Open the player prefab and remove the **Fps Player** component (it no longer exists, so the editor shows it as an
   unknown component).
2. Add the blocks it used to do the work of (table below).
3. Run **Tools > Create FPS Player**, pick a language, and put the copied controller on your player. The tool also
   copies a starter player prefab (`FpsStarter/FpsStarterPlayer`) with all the blocks, to compare with yours or to use
   instead.

## Where each part went

| 1.x on `plFpsPlayerComponent` | 2.0 |
| --- | --- |
| Player index, camera object, lock mouse, input enabled, match statistics | `plFpsActorComponent` (Player Index, View Object, Lock Mouse; `SetInputEnabled`, `IsInputAllowed`) |
| Input action names, look input, toggle crouch and aim, sprint cancel | The starter controller in your project |
| Interaction layer, Use, prompts and hold-to-use | `plFpsInteractorComponent` |
| Quick melee and throw settings | `plFpsEquipmentComponent` |
| Gamepad aim assist settings | `plFpsAimAssistComponent` |
| Camera zoom, lean roll and hit shake | `plFpsViewFeedbackComponent` on the actor's object |
| Controls asset (`DefaultControls`) | The starter input map (`FpsStarterInput`), copied into your project |

## Movement abilities

Slide, mantle, ladder climbing, swimming, lean and stamina are ability components in 2.0. The character only walks,
sprints, crouches and jumps until you add them:

| Ability | Component |
| --- | --- |
| Slide | `plFpsSlideAbilityComponent` |
| Mantle | `plFpsMantleAbilityComponent` |
| Ladders | `plFpsLadderAbilityComponent` |
| Swim and dive | `plFpsSwimAbilityComponent` |
| Lean | `plFpsLeanAbilityComponent` |
| Stamina | `plFpsStaminaAbilityComponent` |

Their tuning stays in the movement profile.

## Two runtime plugins

The game rules moved into a second plugin, `plFpsGameFramework`: game modes, missions, objectives, the AI shooter, the
HUD, the menus and the scene validator. The package loads both, so scenes keep working. C++ that included these
headers changes `FpsPlugin/GameMode/`, `FpsPlugin/Hud/` and `FpsPlugin/Menu/` to `FpsGameFramework/...`, and
`FpsPlugin/Core/FpsSceneValidator.h` to `FpsGameFramework/Validation/FpsSceneValidator.h`.

| 1.x call | 2.0 |
| --- | --- |
| `plFpsWorldModule::GetActiveMode()` | `plFpsGameSession::Get().GetMode(pWorld)` |
| `plFpsWorldModule::GetCaptureZones()`, `GetCarryObjectives()` | the same on `plFpsGameWorldModule` |
| `plFpsWorldModule::FindPlayer()` returning `plFpsPlayerComponent*` | returns `plFpsActorComponent*` |
| `plFpsCharacterAnimationComponent` reading the AI | `SetAimTarget(hTarget)`; the AI shooter calls it |

## Events

Blocks raise their events on the actor's root object, where a controller listens: `plMsgFpsJumped`, `plMsgFpsLanded`,
`plMsgFpsMovementStateChanged`, `plMsgFpsWeaponFired`, `plMsgFpsReloaded`, `plMsgFpsWeaponEquipped`,
`plMsgFpsMeleeSwing`, `plMsgFpsThrown`, `plMsgFpsFocusChanged`, plus the 1.x damage and death messages. There are no
ammunition or inventory change messages: read `GetAmmoInMagazine()`, `GetReserveAmmo()` and the inventory's queries
when you need them.

## Scripted play tests

`Fps.Debug.Input`, `Fps.Debug.Reload`, `Fps.Debug.IgnoreDevices` and `Fps.Debug.Stats` work as before. While scripted
input runs, `IsInputAllowed()` is false, so a controller stands aside and the test input drives the blocks.
