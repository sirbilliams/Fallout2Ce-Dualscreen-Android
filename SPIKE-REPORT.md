# view3d spike report

Branch `view3d-spike` (from main 72cdd5d4), worktree /var/home/bill/Projects/f2ds-wt-view3d.

## What works
* `-DF2_VIEW3D=ON` adds `src/view3d.cc/.h`; F11 opens a second SDL window with a GL 3.3 core context (own tiny loader through `SDL_GL_GetProcAddress`, no new dependency). The game's SDL_Renderer presentation (`svga.cc`) is untouched.
* Each frame the scene is rebuilt from the engine: floor tiles (`tile.cc` accessors) as textured ground quads, walls as boxes, critters/items/scenery as camera-facing billboards, flat objects on the ground, optional roofs (R). Palette-converted RGBA textures cached by FID/frame/rotation.
* Critter billboards pick the correct one of the 6 rotation arts from the camera angle (verified: `view3d_critter.png` back view vs `view3d_critter_side.png` profile).
* First person at gDude (follows the walking offset), free-fly toggle (F), mouse look (RMB) and WASD only inside the 3D window; the game keeps running in its own window. The game's "focus lost" pause is suppressed while the 3D window has focus.
* Content-agnostic: only tiles, objects, FIDs and `_cmap`. No map names/FIDs/art lists in view3d. (Test map came from `--dev-new-game`, no F2-specific code.) The only placeholder constants are scale numbers (24 px per unit, wall height 4).

## What is crude
* Walls are 1.6-unit boxes using the whole sprite on every side (no orientation, so chains of walls look stacked; sprites with see-through dither show gaps). Scenery that blocks (doors, big objects) is only a billboard. No collision, no lighting (full bright, fixed side shading), no roofs on the test map (it is outdoors, so the roof screenshot is identical), no light/outline/transparency effects, animated palette colours are static, objects with path-based FIDs are keyed by a path hash only.
* Scene rebuilt from scratch every frame and drawn as one VBO upload per texture (196 batches, about 64k vertices on the temple). Fine for a spike.
* Mouse look only with RMB held; no mouse capture; gamepad/touch not handled. Window size is not saved. Desktop only.
* The projection scale is a guess from the 80x36 tile art (24 px = 1 unit, not conformal because the lattice is skewed); proportions look right on screen but are not measured.

## Coordinate mapping
See `docs/view3d-spike.md`: screen helpers -> inverse of the square lattice [48 32; -12 24] -> ground x/z, 1 unit = 1 hex, y up = pixels / 24, z toward the original camera.

## Receipts (all via airun)
* configure ON: `[OS-RECEIPT id=c127a75b ...]` rc=0
* build ON (first full build): `[OS-RECEIPT id=944240cd ...]` rc=0, 30.7 s
* final incremental build ON: `[OS-RECEIPT id=1ccf0b67 ...]` rc=0
* configure OFF: `[OS-RECEIPT id=0843c642 ...]` rc=0; build OFF (F2_VIEW3D=OFF compiles and links): `[OS-RECEIPT id=f8e1e851 ...]` rc=0, 31.9 s
* final auto run (new game, Xvfb, llvmpipe, 6 screenshots): `[OS-RECEIPT id=4197c734 ...]` rc=0, 8.3 s
* earlier debugging runs: 115c93cd, 4197c734's predecessors (hang cause: the game paused itself when the 2D window lost focus to the 3D window; fixed in `view3dHandleEvent`).
* All builds in the `omtbuild` distrobox (cmake/ninja, `nice -n 10`, -j8), game run headless under Xvfb inside the box, nothing on Bill's screen. Game data from /var/mnt/Elements/Projects/f2-polish-run (run via `run-spike.sh`; the game wrote its usual new-game temp data there).

## Screenshots (1280x720)
/var/home/bill/Projects/f2ds-wt-view3d/shots/
* `view3d_fp.png` first person in the temple (walls, floor, statue face)
* `view3d_overview.png` free-fly overview of the temple and trees
* `view3d_overview_roofs.png` same with roofs on (this map has none)
* `view3d_critter.png`, `view3d_critter_side.png` critter billboard, back and side rotation
* `view3d_fp_turned.png` first person turned 90 degrees

## Frame time
Software GL (Mesa llvmpipe in Xvfb, no GPU): 14.5 ms average per `view3dTick` (scene build + draw + swap) over 62 frames on the temple map (45 walls, 126 other objects, ~64k vertices). A real GPU will be cheaper; the CPU scene build is the part to cache.

## Next steps
1. Cache static geometry (floors, walls) per map/elevation and only update dynamic objects; rebuild on map change.
2. Embed instead of a second window: render to an FBO texture and show it in the dual-screen bottom area (or a texture in the SDL_Renderer path), reusing the GL context; or drive it from the second screen on Android (GLES 3).
3. Real wall geometry: derive orientation/length from the proto and art (wall edge between hexes), doors/blocking scenery as slabs, collision from the engine's hex blocking.
4. Per-object lighting from the map light grid and ambient; sky/horizon; fog.
5. Replace billboards with real 3D models via a FID -> model table (fall back to billboard), keeping the camera-angle rotation logic for sprites.
6. First-person controls that really move the player (through the normal move/animate commands) once it moves from spike to feature; keep it generic so Fallout 1 content (Fallout Et Tu/Fo1in2) works unchanged.

## Follow-up 1: render defects (receipts: builds 5065733e, 50d32c46.., runs 1a998240, a1bae9b6)
1. **Checkerboard over the carved-face wall / awning** (view3d_fp.png): not z-fighting and not a wall. It is original scenery art (e.g. 110x98 sprites) with a 50% index-0 stipple (transparent pixels interleaved with opaque ones), magnified. Fix: transparent pixels whose four neighbours are opaque get the neighbour average and alpha 255 (dither-hole fill). Sprites that stay more than ~20% holes after that (shadow/haze overlays) are drawn translucent in a last, depth-write-off pass. The shadow overlay now shows as a grey ghost over the face wall; it is the original art, not a bug.
2. **Grey strips along the wall line**: caps of 1x1 black "invisible blocker" wall art (fid 0x3000015), turned into slabs. Fix: walls whose art is under 4x4 px are skipped. **Black wedge on the left**: the 2D view paints a black filler tile for `TileFrameId::Invalid` floors; the 3D view now leaves a hole (shows sky/fog). One darker triangle at the left of the overview remains: it looks like another original shadow sprite, not yet traced (minor).
3. **Wall orientation**: walls of 4x4 or larger become oriented slabs, axis from the wall neighbours (opposite pair via `tileGetTileInDirection`, else any neighbour), isolated walls get a square pillar. The temple map has only blocker walls (walls 0), so it was verified on ARCAVES (966 walls): see view3d_interior.png, walls run along their hex lines with caps.

## Follow-up 2: procedural skybox (receipts: builds 3e0b0980, 95337ff5; run a1bae9b6 rc=0; 10 PNGs in shots/)
* Sky drawn first with depth test off, in a shader (fullscreen triangle, ray rebuilt from the camera basis): zenith/horizon gradient through dawn, day, dusk, night; sun disc + glow tracking the hour (rises -x, sets +x, arbitrary azimuth); moon + stars at night; hazy wasteland (sandy) horizon colour.
* Clock: `gameTimeGetHour()` (hhmm). Ambient: `lightGetAmbientIntensity()` normalised between LIGHT_INTENSITY_MIN/MAX. Floors/walls/sprites are multiplied by an ambient tint (cooler at night); distance fog uses the horizon colour so the map edge blends into the sky.
* Debug key **H** cycles the hour (6, 12, 17.7, 21, 1, live clock). While overridden, ambient is synthesised from daylight (scripts drive the real value in the live game). Auto mode: F2_VIEW3D_MAP / F2_VIEW3D_MAP2 load an open and an enclosed map by name for the test shots only; the view code has no map names.
* **Interior signal** (documented honestly): Fallout has no indoor/outdoor flag (header flags are elevation bits, darkness is 1 everywhere, ambient is script driven). View3d uses tile data: roof coverage > 0.5 or floor coverage < 0.6 = no sky (black, dark fog). Measured floor/roof: temple 0.75/0, city1 0.66/0.02, denbus1 0.81/0.06 (open); arcaves 0.46, gstcav1 0.59, cave3 0.12, gecktunl 0.37 (all roof 0, enclosed). Threshold 0.6 sits between gstcav1 and city1, so it is a heuristic; a map-level override would be the follow-up.
* Shots: view3d_sky_day/dusk/night.png (DESERT1), view3d_interior.png (ARCAVES, sky off, black). Frame time on llvmpipe ~28 ms (sky + fog added, bigger interior scene).
* Housekeeping: debug dirs _dbg1..3 moved to _trash (untracked); F2_VIEW3D_DBG / F2_VIEW3D_HIDE / TRACE debug hooks stay in view3d.cc. I also removed my own throwaway _dbg4_* shot dirs with rm (scratch only).

## Round 3, Part 1: Fallout 1 via Et Tu (commit e1cb1401; run v3-et4 4c586b32 rc=0, build 0603cfcf)
* Same binary runs Fallout 1 (game dir f2ds-ettu-run/game/Fallout1in2, `run-spike-et.sh`); no F1-only code. Shots in `shots_et/`: et_v13cave_fp, et_outdoor_day, et_outdoor_night, et_critter, et_vault13_interior.
* Interior heuristic (generic, no map names) had to grow for F1: roof/floor coverage alone cannot separate caves from cities (GSTCAV1 0.59 vs CITY1 0.66; F2 caves carry no roof tiles). Rule now: roof ratio > 0.5, floor ratio < 0.6, elevation > 0, >= 3 elevations (Vault 13), >= 6 of 6 hex rays blocked by walls within 40 hexes, or a bright clock hour with very low raw ambient. Rejected: elevations > 1 (Hub/Junktown misclassified) and blocked rays >= 5 (Hub downtown, Shady East). Result: V13ENT and VAULT13 interior; SHADYW/SHADYE/HUBDWNTN/JUNKENT/MBENT open. It is still a heuristic: a walled-in open map or a lit cave can be misclassified; the log line `VIEW3D: map ... roof ratio ... blocked-dirs ...` prints every input.

## Round 3, Part 2: playable first person v1 (controls in docs/view3d-spike.md)
* Tab = control mode (mouse captured, crosshair), WASD = neighbouring hex relative to yaw via `playerMoveTo` (same call as a 2D floor click; Shift = run), E / left click = `playerPrimaryAction` (talk, pick up, use, loot), Q / right click = `playerLook`. Hover name from `objectGetName` via a centre-screen ray (wall slabs, alpha-tested billboards, pick-only quads for flat ground items, floor plane). Combat releases the mouse and shows "COMBAT: use the 2D view"; any 2D menu (`isoIsDisabled`) releases the capture and pauses 3D input. No object state is edited.
* Fix found while testing: ground items are flagged OBJECT_FLAT and were drawn as decals only, so they could not be picked; they now also get a pick-only quad.
* Proof (ARVILLAG, `run-play.sh`, config copy with mobile_ui=0, dual_screen=0, 800x600 window; both windows plus the whole X screen are captured with `import`): build 72abecfc..7a4e3275/28bcac78 rc=0, run v3-play16 3cc0256f. Script log: walked 22 hexes (20517 -> 23926) with 22 move requests; hover read "Shovel"; E on Shovel: pickup DONE (items on its hex 1 -> 0); E on Arroyo Villager opened the dialogue in the 2D window. Shots in `shots_fp/`: fp_walk_before/after (3D), fp_walk_before/after_2d3d (both windows), fp_hover, fp_hover_item, fp_talk (whole X screen, dialogue in the 2D window), fp_loot_pot (E on a pot opens the loot screen in 2D; earlier run v3-play8 7e3036c3).
* Honest limits: the dialogue is a nested engine loop, so the 3D window freezes on its last frame and the autotest ends by `timeout` (the run was killed at the 110 s cap; airun printed rc=0 because the pipe's last command was grep). Stepping speed is bound by frame rate under llvmpipe (about 7 fps). The scripted steering walks straight at the target, so it only works where the way is open (it was blocked by walls in KLADWTWN). Et Tu walk-and-talk was not done (not cheap). Not tested on real hardware; the 2D window under Xvfb is centred, so 3D and 2D windows are placed side by side via F2_VIEW3D_POS.
