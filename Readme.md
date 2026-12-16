# FPS Framework (`plasma.fps`)

Building blocks for first-person shooters in Plasma Engine: a physics character with movement abilities, health and
damage, weapons, equipment, inventory, interaction, view feedback, aim assist and a viewmodel. Each block takes
commands, answers queries and raises events. Your game decides what the input does, in C++, C#, AngelScript or Visual
Script.

A second, optional plugin brings ready-made game rules on top: game modes, missions, AI shooters, a HUD and menus.

## What is in it

| Plugin | Area | Contents |
| --- | --- | --- |
| `plFpsPlugin` | **Actor** | `plFpsActorComponent`: who a character is (a local player or not), what it sees through, match statistics, and whether input is allowed now. |
| | **Character** | Walk, sprint, crouch and jump on a Jolt character, fall damage. Slide, mantle, ladder, swim, lean and stamina are ability components: add one to get it. |
| | **Damage** | Health and armour, damage types, hit zones, damage falloff. |
| | **Weapons** | Data-driven hitscan (with penetration), projectiles that bounce or fuse, melee, select-fire and alt-fire, spread, recoil patterns, reload and aim-down-sights zoom. Quick melee and throwables on `plFpsEquipmentComponent`. |
| | **Items** | Inventory with weapon drops and world visuals, pickups, interactables (doors) and `plFpsInteractorComponent`, which finds them and uses them. |
| | **View** | View feedback (zoom, lean roll, shake), gamepad aim assist, a procedural viewmodel that retracts at walls. |
| `plFpsGameFramework` | **Game modes** | Deathmatch, Team Deathmatch, Waves, Domination, King of the Hill and Elimination, with multi-squad waves, missions and multiplayer authority hooks. |
| | **AI** | Shooter bots that move on `plasma.ai` navmesh paths with crowd avoidance, take cover and fire within squad budgets. They drive the same blocks as a player. |
| | **HUD and menus** | An aspect-aware HUD with markers, a scoreboard and accessibility options, and the menus, built on Game UI. |
| Editor | **Tools** | Weapon Lab, Movement, Waves and Damage Trace panels, and **Create FPS Player**. |

## Starter controllers

The blocks read no input. A controller does: it reads your input map and calls the blocks' commands.
`Samples/FpsStarter` has the same starter player controller in four languages:

| Language | File |
| --- | --- |
| C# | `Samples/FpsStarter/CSharp/FpsStarterPlayer.cs` |
| C++ | `Samples/FpsStarter/Cpp/FpsStarterPlayerComponent.h/.cpp` |
| AngelScript | `Samples/FpsStarter/AngelScript/FpsStarterPlayer.as` |
| Visual Script | `Samples/FpsStarter/VisualScript/FpsStarterPlayer.plVisualScriptClassAsset` |

**Tools > Create FPS Player** (in a scene window) copies the controller in the language you pick, the starter input
map (`FpsStarterInput`) and the starter player prefab (`Samples/FpsStarter/Prefabs/FpsStarterPlayer.plPrefab`, a player
with every block, a first-person camera and a Jolt character) into your project. When the project names no Input
Action Map in its startup settings, the starter input map becomes it. **Tools > Create FPS Enemy**, **Create FPS
Objective** and **Create FPS Rules** copy the starter enemy brain, mission objective and game mode rules the same way.
All four starters exist in all four languages. The copies are yours to change; the package never overwrites them.

## Packages it needs

| Package | Why |
| --- | --- |
| `plasma.jolt` | The character, ragdolls and triggers. |
| `plasma.cameras` | Gameplay camera modifiers, such as the camera shake when the player is hit. |
| `plasma.ai` | Doors carve the navmesh; navigation, perception, squads and cover for the bots. |
| `plasma.gameui` | The HUD and menus. |
| `plasma.particles` | Particle effects in the weapon and impact effect prefabs. |

## Layout

```
Source/FpsPlugin/          runtime plugin (plFpsPlugin): the building blocks
Source/FpsGameFramework/   runtime plugin (plFpsGameFramework): game modes, AI shooters, HUD, menus, scene validation
Source/EnginePluginFps/    editor engine plugin: the Damage Trace view
Source/EditorPluginFps/    editor plugin: asset editors, game mode and waves editors, tool panels, Create FPS Player
Samples/FpsStarter/        starter controllers in four languages and the starter input map
Tests/FpsTest/             headless tests
Assets/                    starter damage types, movement profiles, game modes, editor shape icons
EditorIcons/               component icons for the editor UI
Utilities/GenerateIcons.py regenerates the icon sets
Documentation/             manual pages, including the 1.x to 2.0 migration
```

## Building

```bash
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build FpsPlugin
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build FpsGameFramework
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build EnginePluginFps
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build EditorPluginFps
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build FpsTest
```

The packages it needs must be built first, side by side with this one.
