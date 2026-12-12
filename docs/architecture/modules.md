# Modules

How a module is declared, configured and run.

## Catalog

Modules and their settings are declared in `native/generated_catalog.hpp` (id, name, description, category, and each
setting's kind, bounds, default and visibility rule). Run `python tools/sync_catalog.py` to validate the definitions
and regenerate `ui/catalog.js` and `desktop/CatalogStamp.g.cs`. The launcher verifies the catalog hash and the self-test
checks the counts. Use `--check` to detect stale generated files without writing them.

`native/catalog/module_catalog.cpp` builds the list once. It reserves space for up to 1,024 script modules, so
cached pointers to built-in modules remain valid across script registration and graphics device recreation.
Register scripts through `ModuleRegistry::Add`. Never replace the vector or cache pointers into a module's settings
across a config reload. The editor adds its private fields in `catalog/editor_defaults.hpp`. The preferences reader
in `native/config/module_preferences.cpp` restores the defaults in place and then reads each INI section.
The `nickel_catalog` target builds and tests this code independently of ImGui and the game.

## Lifecycle

1. **Render thread**. `DrawHud` reads shared options once with `runtime::ReadFrameOptions`.
   `runtime::ApplyModuleFrame` in `native/runtime/module_frame.hpp` calls the feature groups in dependency order.
   Each group reads settings via `catalog/setting_access.hpp`, publishes the state needed by its feature and
   collects shared hook requests. These groups are still compiled with the menu and share its game callbacks.
   Highlight readers hold an immutable snapshot. The writer only allocates a new snapshot when its values change.
   The `FrameUi` reference is valid for this frame only. Use it for key state, saving changes, dialogs and
   notifications. The adapter in `native/menu_frame_ui.hpp` owns the interaction with the menu. The boundary
   checks cover every runtime header, including new ones.
2. **Game thread**: the feature runs from a hook callback (game update, tick, screen render, packet send or receive)
   using its snapshot of the settings.
3. **Pause**: while the Nickel menu is open, modules that click, attack or rotate the view do nothing
   (`game::menuPause`).

## Shared building blocks

| Header | Provides |
| --- | --- |
| `game_read.hpp`, `game_events.hpp` | Safe memory reads, the local player context, entity components |
| `game_actions.hpp` | The action queue: slot changes, item use, swings, block placement |
| `game_rotation.hpp` | The rotation manager: prioritized rotation requests, silent rotations, reached callbacks |
| `game_combat.hpp` | Click scheduling, the shared target filter, attack transactions |
| `game_inventory.hpp` | Inventory transactions and item stack requests |
| `game_visual_entities.hpp` | Entity snapshots for Visuals, team and bot rules |

## Adding a module

1. Add it to `native/generated_catalog.hpp`, then run `python tools/sync_catalog.py`.
2. Keep the behavior in a focused header under its domain in `native/`, with its shared state behind a mutex.
3. Add the settings block to the relevant group in `native/runtime/`. Keep drawing in the HUD or menu.
4. Add offline checks for independent logic. Test the behavior in a local world or on a local server.
