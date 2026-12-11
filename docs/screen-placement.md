# Screen placement (dual screen)

Which screen each of the game's own screens opens on while Dual screen is on. Settings ->
Display -> Screen placement, one row per screen, Bottom screen or Top screen. Stored in
`fallout2.cfg` under `[touch]` as `place_*` (0 - bottom, 1 - top).

| Row | Setting | Default |
|---|---|---|
| Character creation | `place_creation` | Bottom |
| Character | `place_character` | Bottom |
| Inventory (and the quick-use ring) | `place_inventory` | Bottom |
| Pip-Boy | `place_pipboy` | Bottom |
| Map | `place_automap` | Bottom |
| Loot | `place_loot` | Bottom |
| World map | `place_worldmap` | Bottom |
| Elevator | `place_elevator` | Bottom |
| Load / save | `place_loadsave` | Bottom |
| Settings (in a game) | `place_preferences` | Bottom |

Dialogue and barter keep their own layouts (`dialogue_layout`, `barter_layout`). The quantity
picker opens over the screen that asked for it: on top with the inventory, loot or barter there,
on the bottom with them there (barter's head on top only shows, the picker never opens over it).
The action menu (long press) opens on the screen it was pressed on.

By default, and in existing configurations, character creation is on the bottom screen as one
screen, the usual editor. Select Top screen for Character creation to use the larger screen for
the editor or the character sheet (see the layout below).
On desktop, `--dev-bottom-test` simulates a 1240×1080 secondary display at 2.6× density
when Dual screen is enabled.

## How it behaves

- With Dual screen off, or without a bottom screen (phones), every screen is on the top screen
  whatever its row says. Turning Dual screen off while a screen is open moves it to the top at
  once.
- A screen takes its row as it opens and stays there until it closes. Changing a row in
  Settings and applying it while Settings is open moves Settings the next time it opens, not
  while it is in use.
- A game screen placed on the top screen runs its own loop as always. Meanwhile the bottom screen
  keeps the dashboard, dimmed, and its buttons do nothing until the screen closes (the touchpad,
  when open, still moves the cursor on top); toasts move to the bottom so they don't cover the
  screen. Only the screens in the table above do this. Other screens on top (the game menu,
  dialog boxes, the action menu, dialogue with `dialogue_layout` 0) leave the dashboard as it
  is. When the bottom has its own screen too (split dialogue, barter, the editing of Sheet on
  top) nothing is dimmed. The bottom's idle dim replaces this dim, they never stack.
- Gamepad, with a screen on both: the focus starts on the bottom screen (barter, the editing of
  Sheet on top), the focus switch moves it to the top one and back. It never moves to a screen
  that only shows (barter's head, the character sheet).

Code: `src/mui_placement.{h,cc}` (the rules, tested in `tests/mui_placement_test.cc`),
`muiPlaceGameScreen`, `muiPlacedSurface` and `muiTopHoldsGame()` in `src/mui.cc`,
`muiPadUiTarget` / `muiPadSwitchFocus` in `src/mui_pad.cc`.

## Character creation layout

When character creation is on the top screen and Dual screen is on, making a character uses both
screens. Settings -> Display -> Character creation layout (`[touch] creation_layout`):

- **Editor on top** (0, default): the top screen keeps the editor (name, age, gender, Done; the
  Stats / Skills / Traits tabs) at full width. The bottom screen shows the picture card of whatever
  was touched last, with the character points, tag skills and traits left above it.
- **Sheet on top** (1): the top screen shows the whole character, read-only: S.P.E.C.I.A.L.,
  traits, derived stats and all skills in two columns, each with its picture from the game's
  skilldex; tagged skills have a gold star. The line being edited is lit. The bottom screen has
  all the editing: the name / age / gender / Done bar, the tabs and lists, and the card.

A button at the foot of the bottom screen's right column (the same place in both layouts) swaps
them. Editor on top also has a swap button on its editing surface for the controller.
The button shows the two screens with the one you edit on filled. The choice is saved.

Either way everything that changes the character is on one screen; the other only shows. The
pictures are the game's own (read from the player's data, none shipped). With creation on the
bottom screen, or on one screen, the editor is the usual one.
