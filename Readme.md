# FPS Framework (`plasma.fps`)

A first-person shooter framework for Plasma Engine: a physics character, health and damage, weapons, inventory,
pickups, interaction, a viewmodel, a HUD, AI opponents and game modes. A project builds an FPS by placing components
and authoring weapon, damage and game mode assets; the package brings the code and starter assets.

## What is in it

| Area | Contents |
| --- | --- |
| **Character** | Walk, sprint, crouch, slope-aware slide, jump, fall damage, ladders, mantle, swim, stamina and lean on a Jolt character. Layered character animation and ragdoll death. |
| **Damage** | Health and armour, damage types, hit zones, damage falloff. |
| **Weapons** | Data-driven hitscan (with penetration), projectiles that bounce or fuse, melee, select-fire and alt-fire, spread, recoil patterns, reload and aim-down-sights zoom. |
| **Items** | Inventory with weapon drops and world visuals, pickups and Use interaction, such as doors. |
| **Player** | Input actions, a procedural viewmodel that retracts at walls, gamepad aim assist. |
| **HUD and menus** | An aspect-aware HUD with markers, a scoreboard and accessibility options, built on Game UI. |
| **AI** | Bots that move on `plasma.ai` navmesh paths with crowd avoidance, take cover, and fire within squad budgets. |
| **Game modes** | Deathmatch, Team Deathmatch, Waves, Domination, King of the Hill and Elimination, with multi-squad waves, missions and multiplayer authority hooks. |
| **Editor tools** | Weapon Lab, Movement, Waves and Damage Trace panels. |

## Packages it needs

| Package | Why |
| --- | --- |
| `plasma.jolt` | The character, ragdolls and triggers. |
| `plasma.cameras` | Gameplay camera modifiers, such as the camera shake when the player is hit. |
| `plasma.ai` | Navigation, perception, squads and cover for the bots. |
| `plasma.gameui` | The HUD and menus. |
| `plasma.particles` | Particle effects in the weapon and impact effect prefabs. |

## Layout

```
Source/FpsPlugin/          runtime plugin (plFpsPlugin): Character, Damage, Weapons, Items, Player, Hud, Menu, GameMode
Source/EnginePluginFps/    editor engine plugin: the Damage Trace view
Source/EditorPluginFps/    editor plugin: asset editors, game mode and waves editors, tool panels
Tests/FpsTest/             headless tests
Assets/                    starter damage types, movement and controls profiles, game modes, editor shape icons
EditorIcons/               component icons for the editor UI
Utilities/GenerateIcons.py regenerates the icon sets
```

## Building

```bash
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build FpsPlugin
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build EnginePluginFps
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build EditorPluginFps
PLASMA_SDK_ROOT=<engine checkout> plasmabuild build FpsTest
```

The packages it needs must be built first, side by side with this one.
