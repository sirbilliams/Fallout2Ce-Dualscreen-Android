# 3D view spike (F2_VIEW3D)

Throwaway spike, not production. A read-only second SDL window with its own
OpenGL 3.3 core context draws the live map as real geometry (floors, walls) plus
camera-facing billboards (critters, items, scenery). The game simulation is not
touched: the renderer only reads the engine's structures.

Build: `cmake -DF2_VIEW3D=ON ...` (default OFF; desktop only, needs a GL 3.3
driver). Code: `src/view3d.cc`, `src/view3d.h`. Hooks: `view3dTick()` after
`renderPresent()` in `mainLoop()`, `view3dHandleEvent()` in the input pump, and
four small read-only accessors in `tile.cc` / `tile.h`. All guarded by `F2_VIEW3D`.

## Controls (3D window)

| Key | Action |
| --- | --- |
| F11 (any window) | open / close the 3D window |
| F | toggle free-fly (off = first person at the player) |
| W A S D | move (free-fly only), Shift = fast |
| E / Space, Q / Ctrl | up / down (free-fly only) |
| hold right mouse + move | look |
| R | toggle roofs |
| P | save a PNG screenshot (`view3d_NNN.png` in the cwd) |
| Esc | close |

First person follows the player's hex (and the walking sub-hex offset) at eye
height; it never moves the player. WASD and mouse only act inside the 3D window.
Auto mode: `F2_VIEW3D_AUTO=<dir>` opens the window after the map loads, saves the
proof screenshots into `<dir>` and exits (see `run-spike.sh`).

## Coordinates

Everything is derived from the engine's own screen helpers, so no map or art
specifics are baked in.

* Ground reference: `squareTileToScreenXY(0)` gives the screen point of square
  tile 0 each frame (cancels the 2D view's scroll).
* The 2D lattice: one square-tile column step is the screen vector (48,-12), one
  row step is (32,24). Inverting that 2x2 matrix turns any screen point (hex
  centre from `tileToScreenXY` + 16,8 + `obj->x/y`; floor art rect corners) into
  ground coordinates: `x = 2*(24*dx - 32*dy)/1536`, `z = 2*(12*dx + 48*dy)/1536`.
* World units: 1 unit = 1 hex (a square tile is 2 units). x right, y up, z toward
  the original 2D camera (screen-down). So the 3D ground is the 2D map seen from
  the original camera direction, in true plan view, not squashed.
* Heights: 24 screen pixels = 1 unit. A 60 px critter is 2.5 units, eye height 2.2,
  walls 4.0 (a 96 px wall sprite). Roofs sit 96 px up (4 units), as in the 2D draw.
* Floors: each floor tile's art rectangle is un-projected onto the ground, so
  the texture lands exactly where the 2D renderer draws it.
* Walls: an upright 1.6 x 1.6 x 4.0 box at the wall's hex, all four sides use
  the whole wall sprite (crude: no orientation, no per-side art).
* Critters, items, scenery: quad facing the camera, bottom centre at the hex
  (plus `obj->x/y` and the art offsets). Flat objects lie on the ground.
* Critter rotation: the art of the six rotations whose angle best matches
  `facing + (original camera angle - camera-to-critter angle)` is used.
* Palette: `_cmap` through `_currentGammaTable`, index 0 transparent; textures
  cached by FID / frame / rotation. Alpha test, no blending.

## Not done / next

See SPIKE-REPORT.md.

## Sky, fog, interior (follow-up)
Procedural sky from `gameTimeGetHour()` + `lightGetAmbientIntensity()`; key H cycles the debug hour. No sky when the map is roofed over (roof coverage > 0.5) or mostly void floor (< 0.6): black with dark fog. Walls are oriented slabs (axis from wall neighbours); art under 4x4 px (invisible blockers) is skipped; Invalid floor tiles are holes; stippled sprites get dither-hole fill and haze overlays are drawn translucent. See SPIKE-REPORT.md.

## Playable first person (control mode, v1)

The simulation stays authoritative: the 3D window only issues the same engine
requests as the 2D mouse (`playerMoveTo`, `playerPrimaryAction`, `playerLook`);
it never teleports or edits object state.

| Key / input | Action in control mode |
| --- | --- |
| Tab | toggle control mode (mouse captured, mouse-look, crosshair) |
| W A S D | step to the neighbouring hex closest to that direction relative to camera yaw (hold = keep stepping, gated on the walk animation finishing); Shift = run |
| mouse | look (yaw/pitch independent of the critter's facing) |
| E / left click | default action on the hovered object (talk, pick up, open/use, loot); a click on bare floor = move there |
| Q / right click | examine the hovered object |
| Esc | releases the capture first, then closes |

Picking casts a ray from the screen centre against wall slabs, billboard quads
(alpha-tested with the art's own pixels, so empty pixels do not hit) and the floor
plane; the nearest hit's name (`objectGetName`) shows under the crosshair.
Combat (`isInCombat()`) releases the mouse and shows "COMBAT: use the 2D view";
control mode resumes afterwards. While any 2D menu (dialogue, inventory, loot,
barter, Pip-Boy: `isoIsDisabled()`) is open, capture is released and 3D input
paused. The camera follows the player's smoothed position at eye height.

Env for tests: `F2_VIEW3D_SIZE=WxH`, `F2_VIEW3D_POS=x,y` (3D window geometry),
`F2_VIEW3D_PLAY=1` (with `F2_VIEW3D_AUTO`: scripted walk / pick up / talk, see
`run-play.sh`; start the game on a map with `--dev-map=ARVILLAG.MAP`).
