# Rendering

How the overlay draws the menu, the HUD and world-space visuals.

## Swap chain

`native/overlay.cpp` hooks DXGI `Present`, `Present1`, `ResizeBuffers` and `ResizeBuffers1`. On the first frame it detects
whether the game runs DX11 or DX12 and creates the matching Dear ImGui backend; on resize it releases its render targets
first so the game's resize succeeds. Each frame it starts an ImGui frame, draws the menu, the HUD and world overlays, then
presents.

Some overlays write the original bytes back at these functions and so remove Nickel's hooks. A check once a second notices
it and takes the four methods from the swap chain method table instead; a frame that meets both ways in is drawn once. When
the game window gets another swap chain, the renderer starts over on the new one.

## Full Bright

Full Bright reads its mode and intensity once per frame. Combined applies
game lighting and a shadow lift. Game light uses the existing light texture
callbacks and, on Vibrant Visuals, the frame effect. Neither lowers a
stronger night vision value. Shadows only leaves those callbacks inactive.

The shadow pass shares a single capture with Motion Blur and works with a
stationary camera or on the first frame. It draws back into the original
target at its actual pixel size before Nickel widgets. The shader scales
RGB together, preserving black and leaving highlights at or above 76%
unchanged. Stream Hide's separate DX12 surface cannot sample the scene.
Only game lighting is available on that path.

Run CTest with the full_bright and module_preferences filters to exercise
both light callbacks, profiles and the DX11 and DX12 pixel probes. Compare 0% and 100% in a dark
area after a world change and resize to check actual in-game lighting.

## Menu and HUD

- `native/menu.cpp` draws the in-game menu (Right Shift), the settings panels, Settings, Configs, Scripting and
  Schematics screens, and the HUD elements with their layout editor.
- `native/theme.hpp` holds the six themes, the animated backgrounds and the line icons; `desktop/Theme.cs` mirrors the
  same table for the launcher.
- Fonts are Satoshi, embedded as resources (`native/resources.rc.in`).

## World drawing

World-space features (ESP, nametags, trajectories, block outlines, breadcrumbs…) read the camera captured during the
game's level render preparation and project points with `include/nickel/visual_projection.hpp`. Depth-tested drawing
and highlight effects use the game's own passes (`game_highlight.hpp`, `game_materials.hpp`) rather than a second
renderer.

### True Sight

The visibility slider applies only to invisible players. Intermediate
values keep the game model hidden and submit a depth-tested figure with
the chosen opacity. Its pose follows render position, yaw and movement.
Changing world, dimension or actor clears the previous pose.

At 100%, the invisibility bit is cleared when level render preparation
starts and stays clear: the game also reads it outside that call. When the
module is turned off or the slider lowered, the next preparation puts the
bit back, only if the entity still has the same owner.
The visual entity rules checks cover opacity, geometry and motion resets.

## Stream Hide

With Stream Hide on and a DX12 renderer, the whole interface (menu, HUD and world overlays) is drawn in a separate window
excluded from screen capture, so recordings show the game without it. What the game itself draws for Nickel, such as item
icons in name tags and highlight outlines, stays visible. The window is on the screen only while the game is in front. With
DX11 nothing can be hidden, and the settings panel of the module says so.
