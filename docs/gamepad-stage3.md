# Gamepad stage 3: full pad control

Settings (`[touch]`): `gamepad_ui` (default 1) turns screen focus on; `gamepad_bindings` is a list
of `button=action` pairs over the defaults, e.g. `gamepad_bindings=rb=pipboy,left=skilldex`.
Buttons: a b x y start back lb rb ls rs up down left right lt rt. Actions: none click context back
menu inventory skilldex character pipboy automap sneak swap useitem combat focus quickuse zoomin zoomout
cyclenext cycleprev recenter.

## Model
- Screens (either surface, bottom first on a Thor): every touchable widget of the interactive screen is a
  focus target (`mui_pad.cc`). The d-pad or left stick moves a green phosphor ring by geometry; a list at its
  end scrolls and moves on. Held directions repeat. A = tap, X = long press (quantity picker, item menu),
  B / Start = back, left / right on a slider change it. Right stick scrolls lists and pans map views
  (automap, world map); L2/R2 zoom them. The ring starts on the screen's content (`ui.padPrefer`).
- When both surfaces hold a screen, `focus` (RB) switches between them. On the map RB gives the pad to the
  HUD / dashboard (nav rail, weapon, modes) and B returns it.
- Map (no screen): right stick moves a cursor on the top screen, A is a tap there (walk / click / talk),
  X a long press (the action ring), left stick pans, the cursor pushed to an edge pans too.
- Quick use: `quickuse` (d-pad left) opens a ring of drugs and medical kits (themed, modal on the game
  screen's surface), pad or touch picks one; it costs 2 AP in combat like the inventory's use.

## Default map bindings
| Button | Action | Button | Action |
|---|---|---|---|
| A | click / walk | Select | tap: end turn, held: end combat |
| X | context (long press) | Start | game menu |
| Y | inventory | B | back |
| LB | character | RB | focus (map / HUD) |
| L3 | sneak | R3 | automap |
| D-pad up / down | zoom | D-pad left / right | quick use / Pip-Boy |
| L2 | swap hands | R2 | use active item |
Left stick: pan view. Right stick: cursor.

In screens: d-pad / left stick = move focus, A tap, X long press, B / Start back, right stick scroll / pan,
RB switch surface (when two screens).

## Move character mode

Open **Settings → Controls**, set **Left stick on map** to **Move character**, and select **Apply**.
Pan camera is the default. You can also edit the game's `fallout2.cfg`.

| `[touch]` setting | Values |
|---|---|
| `left_stick_mode` | `0` pans with the left stick. `1` enables direct steering. |
| `stick_camera_follow` | `1` follows the player or combat hex selection. `0` leaves camera panning to the player. |
| `stick_interact_prompts` | `1` shows the nearby interaction label. `0` hides it. |

In exploration, tilt lightly to walk and farther to run. Carry weight, crippled legs, and sneak
settings still govern whether the player can run. Releasing the stick finishes the hex already
in progress. Right-stick panning pauses camera follow until the left stick is used again or a
button bound to **Recenter camera** is pressed. Recentering respects the map's scroll bounds.

| Map input | Exploration | Combat |
|---|---|---|
| A | Act on the focused object | Confirm the hex move or attack the selected enemy |
| X | Open the focused object's action ring | Open the selected enemy's action ring |
| B | Close the action ring or precision cursor | Clear the combat selection, close the ring, or exit the precision cursor |
| R3 | Toggle the precision cursor | Toggle the precision cursor |
| Select | Cycle nearby focus when multiple targets are available | Tap for End Turn, hold to request End Combat |
| D-pad right | Pip-Boy | Cycle visible enemies when available, otherwise Pip-Boy |

With the precision cursor enabled, the right stick moves the cursor, A clicks, and X opens a
context menu. In combat, the left stick steps the combat selection when the precision
cursor is off. Combat selection itself spends no AP. In the action ring, use the left stick
or D-pad to choose, A or X to confirm, and B to cancel. Bind `cyclenext` or `cycleprev` to
other map buttons for dedicated target cycling. Screen navigation still uses the regular
left-stick and D-pad bindings.

## Tests
Dev hook: autotest actions `DEV_AUTOTEST_ACTION_PAD` (SDL button number) and `..._PAD_STICK`
(`gamepadDevPress`, `gamepadDevStick`). Scenarios: `padtalk`, `padbarter` (`--dev-new-game`), `padmap`.
Shots in `.rig/shots/padtalk|padbarter|padmap`.

Run the steering and ranking tests on a Linux desktop build with CMake and a C++17 toolchain.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --target fallout2-ce stick_steering_test stick_interact_test
ctest --test-dir build -R '^stick_(steering|interact)_test$' --output-on-failure
```

The `stickmove` scenario drives the real engine. Copy a legal vanilla Fallout 2 installation
to a scratch directory before testing. Copy this checkout's `files/ce.dat` directory and
`files/f2_res.dat` into that directory. In the scratch copy of `fallout2.cfg`, set
`[ui] skip_opening_movies=2`, `[touch] controls=1` and `mobile_ui=0`, and
`[screen] resolution_x=640` and `resolution_y=480`. Build `fallout2-ce`, then run from the copy.

```sh
SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=offscreen SDL_RENDER_DRIVER=software \
  /path/to/build/fallout2-ce --dev-new-game --dev-autotest="$PWD/stick-results" \
  --dev-autotest-scenario=stickmove
```

`stick-results/log.txt` lists each assertion. The engine exits nonzero if any assertion fails.

## Remap UI
Settings → Controls lists all sixteen map buttons. Tap an action (or focus it with the
pad and press A) to cycle through the available actions, including None. The list scrolls
with touch or pad navigation in Classic and Pip-Boy 2000 themes. Apply saves only changes
from the defaults to `gamepad_bindings`; leaving without applying discards edits.
Reset controls to defaults resets the bindings and mouse controls in the editor; Apply
persists the reset and clears the override string. Controls also contains the mouse options
previously under Game.

With **Pan camera** and the right-stick cursor enabled, A clicks, B opens context menus, and R3 clicks
(or right-clicks when held), overriding their map bindings. Screen focus buttons remain fixed.
The `controls` (Pip-Boy 2000) and `controlsclassic` autotests capture the remap UI,
exercise touch and pad focus, and check minimal override round-trips.
