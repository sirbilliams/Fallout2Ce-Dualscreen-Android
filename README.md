# Fallout 2 Dualscreen

[Русская версия](README.ru.md) · [Download stable APK](https://github.com/sirbilliams/Fallout2Ce-Dualscreen-Android/releases/latest) · [Development previews](https://github.com/sirbilliams/Fallout2Ce-Dualscreen-Android/releases) · [Report a bug](https://github.com/sirbilliams/Fallout2Ce-Dualscreen-Android/issues)

An unofficial Android port of [Fallout 2 Community Engine](https://github.com/fallout2-ce/fallout2-ce), built for touch, controllers, and dual-screen handhelds like the AYN Thor. On Thor, the world stays on the top screen while the lower screen handles your live map, inventory, character, Pip-Boy, dialogue choices, and barter. The base game is playable on a single Android screen too.

**Bring your own Fallout 2 files.** The APK contains the engine and interface, not the game or expansion data. You can use a copy from [GOG](https://www.gog.com/game/fallout_2), [Steam](https://store.steampowered.com/app/38410), or [Epic Games](https://store.epicgames.com/p/fallout-2).

## What you can play today

- **Fallout 2 on Android:** a landscape touch interface, optional on-screen mouse controls, and remappable physical controller buttons.
- **Dual-screen companion:** choose how much space the live map, HUD, and navigation get. The default Pip-Boy 2000 theme can be switched to Classic in Settings → Display.
- **Mod Organizer:** add ZIP mods, change their order and activation, and keep a separate save and mod setup for each named profile.
- **Restoration Project Updated:** [RPU 2.4.34](https://github.com/BGforgeNet/Fallout2_Restoration_Project) is the documented stable setup. Install it into your legal Fallout 2 copy on a computer, then import that game folder or archive.

This is a fan project, not affiliated with or endorsed by Bethesda Softworks, ZeniMax Media, or Interplay. Fallout is a trademark of its owners.

## Screenshots

See the new [Mod Organizer](#mod-organizer) and [Game Picker](#game-picker-and-community-expansions) captures below. These earlier gameplay shots show how the top and bottom screens work together.

<p><img src="docs/screenshots/v2-exploring-klamath.jpg" alt="Exploring Klamath on both screens (2.0)" width="49%"> <img src="docs/screenshots/v2-inventory.jpg" alt="Inventory on the bottom screen (2.0)" width="49%"></p>

<p><img src="docs/screenshots/v2-pipboy-quests.jpg" alt="Pip-Boy 2000 quests (2.0)" width="49%"> <img src="docs/screenshots/v2-world-map.jpg" alt="World map travel on the bottom screen (2.0)" width="49%"></p>

<details>
<summary>More dual-screen gameplay and layout examples</summary>

<p><img src="docs/screenshots/thor-dialogue.jpg" alt="Arroyo Elder dialogue on both screens" width="49%"> <img src="docs/screenshots/thor-barter.jpg" alt="Barter on both screens" width="49%"></p>

<p><img src="docs/screenshots/thor-combat.jpg" alt="Temple combat and bottom console" width="49%"> <img src="docs/screenshots/live-map-columns.jpg" alt="Live map in columns" width="49%"></p>

<p><img src="docs/screenshots/live-map-map-first.jpg" alt="Map first layout" width="49%"> <img src="docs/screenshots/live-map-slim.jpg" alt="Live map with slim navigation" width="49%"></p>

<p><img src="docs/screenshots/inventory-slim-actions.jpg" alt="Slim inventory item actions" width="49%"> <img src="docs/screenshots/fallout-theme.jpg" alt="Fallout theme dashboard" width="49%"></p>

</details>

## Mod Organizer

Open **MODS** from the main menu. Add a mod from a ZIP, toggle it on or off, and drag it to change load order. A mod lower in the list wins when two enabled mods replace the same file. The organizer keeps installed mods in a shared store without overwriting the base game.

A **named profile** remembers its own mod list, load order, INI settings, and saves. Keep a separate run for a different mod setup and return to **Vanilla** for your existing base-game setup. Leaving the organizer restarts the game at the main menu so the changes take effect.

<p><img src="docs/screenshots/stable-main-menu.png" alt="Fallout 2 main menu with the Mods button" width="49%"> <img src="docs/screenshots/stable-mod-list.png" alt="Mods panel with enabled and disabled demo mods, order controls, and Add from zip" width="49%"></p>
<p><img src="docs/screenshots/stable-profiles.png" alt="Choose a profile or use New, Rename, and Delete" width="49%"> <img src="docs/screenshots/stable-new-profile.png" alt="Profile name entry dialog" width="49%"></p>

*Screens captured from the stable v2.1.0 interface in a desktop test run, using demo mods and profiles.*

The built-in save ZIP covers the default save folder only. Back up named profiles and the shared mod store separately before moving devices or uninstalling. If you still have v2.1.0, avoid **Replace game** when you use named profiles.

## Game Picker and community expansions

The **Game Picker** is the front door in the development builds. Swipe through the game cards to choose the base game or browse fan-made campaigns and overhauls. On supported builds, **Intro** (X on a controller) takes you back to the picker. In the installer test build, supported entries can be set up separately instead of replacing your main Fallout 2 game. Once the required files are in place, the picker offers **Play**.

**Choose the right build:** download the [stable APK](https://github.com/sirbilliams/Fallout2Ce-Dualscreen-Android/releases/latest) for Fallout 2 and compatible mods such as RPU. For the Game Picker and experimental expansion installers, download [Game Picker Preview 1 (Build 70)](https://github.com/sirbilliams/Fallout2Ce-Dualscreen-Android/releases/tag/picker-preview-1). This preview also fixes **Replace game** so it preserves expansion installs and their saves. Full playthroughs of the conversions have not been verified.

<p><img src="docs/screenshots/picker-preview-ettu.png" alt="Et Tu game card asking for Fallout 1 files" width="32%"> <img src="docs/screenshots/picker-preview-sonora.png" alt="Sonora game card with language information and Install button" width="32%"> <img src="docs/screenshots/picker-preview-yesterday.png" alt="Yesterday game card with Install button" width="32%"></p>

*Bottom-screen captures from the [picker-step2 development preview](https://github.com/sirbilliams/Fallout2Ce-Dualscreen-Android/tree/99530cb7d452e2d222532e49e9b32bcf1a8ae96b), on a simulated dual-screen display. These show the menu before installation, not gameplay.*

<details>
<summary>See all eight cards in the public picker preview</summary>

These are the simulated bottom screens from the public catalog preview at [2a4339a](https://github.com/sirbilliams/Fallout2Ce-Dualscreen-Android/tree/2a4339ab82a017582ba691407aaa76096bc7b633), not the separate expansion installer build.

<p><img src="docs/screenshots/picker-catalog-fallout2.png" alt="Fallout 2 card with Play and Mods" width="24%"> <img src="docs/screenshots/picker-catalog-ettu.png" alt="Fallout 1 Et Tu card" width="24%"> <img src="docs/screenshots/picker-catalog-sonora.png" alt="Fallout Sonora card" width="24%"> <img src="docs/screenshots/picker-catalog-resurrection.png" alt="Fallout 1.5 Resurrection card" width="24%"></p>
<p><img src="docs/screenshots/picker-catalog-nevada.png" alt="Fallout Nevada card linking to its project page" width="24%"> <img src="docs/screenshots/picker-catalog-olympus.png" alt="Olympus 2207 card linking to its project page" width="24%"> <img src="docs/screenshots/picker-catalog-megamod.png" alt="Fallout 2 Megamod card" width="24%"> <img src="docs/screenshots/picker-catalog-yesterday.png" alt="Fallout Yesterday card" width="24%"></p>

</details>

| Game or conversion | Support |
| --- | --- |
| **Fallout 2 / Restoration Project Updated** | Base game and documented RPU setup on stable. |
| **[Fallout 1 (Et Tu)](https://github.com/rotators/Fo1in2)** | Play the original Fallout campaign on the Fallout 2 engine. Experimental installer; bring your own Fallout 1 and Fallout 2 files. |
| **[Fallout: Sonora](https://github.com/NovaRain/Fallout-Sonora-English), [Fallout: Nevada](https://github.com/HogLord69/fallout-english-localization), [Fallout 1.5: Resurrection](https://resurrection.cz/en/), [Fallout: Yesterday](https://gitlab.com/falloutfans/fallouty)** | Community campaigns with installers in the experimental build. Each has its own data requirements; do not use your only save to test a preview. |
| **[Olympus 2207](https://olympus2207.com/), [Fallout 2 Megamod](https://www.moddb.com/mods/mib88-megamod)** | Catalog entries only in the documented test build. No supported installer is advertised. |

## Pip-Boy 2000 theme

The bottom screen uses the Pip-Boy 2000 theme by default on first launch; switch back to Classic in Settings. It has a phosphor CRT look drawn from the game's own art.

The map got an upgrade too:
- Pinch and drag to zoom and pan, with a recenter button.
- A legend, and elevation switching.
- Your zoom level is remembered.
- A town area list to jump between a town's maps.

<p><img src="docs/screenshots/pipboy2000-quests.jpg" alt="Pip-Boy 2000 quests" width="32%"> <img src="docs/screenshots/pipboy2000-map.jpg" alt="Pip-Boy 2000 map with area list" width="32%"> <img src="docs/screenshots/pipboy2000-data.jpg" alt="Pip-Boy 2000 holodisk data" width="32%"></p>

## Dual screen (AYN Thor)

On a two-screen device the world gets the whole top screen and the bottom screen becomes a live console: the HUD, a live map that follows you, and the game's screens (inventory, character, Pip-Boy, map) open there while the world waits on top. Settings → Display has the **bottom screen layout** (Classic, Map first, Two columns) and **screen navigation** (Rail, Slim rail, Top bar).

Details: [docs/dualscreen.md](docs/dualscreen.md).

## Controls

- **Touch:** tap to act, long press for the action menu, drag to move items, two fingers to zoom the map. Optionally the cursor follows your finger on the top screen (tap = click, hold = right click).
- **Bottom-screen TOUCHPAD** (dashboard tool column): drag to move the cursor, tap to click, two-finger tap to right click, hold then drag to carry.
- **Controller:** right stick moves a cursor (A / R3 click, B / R3 held right click), left stick and d-pad move focus on screens, and every button has a map action (inventory, Pip-Boy, sneak, quick use...).
- **Direct character control.** On builds with direct steering, connect a controller and open **Settings → Controls → Left stick on map → Move character**, then select **Apply**. Tilt the left stick lightly to walk or farther to run. The right stick pans the camera. Press R3 for a precision cursor and B to exit it.
- **Nearby interaction.** A acts on the focused object. X opens its action menu. Press Select to cycle when several objects are nearby. **Show nearby interact prompts** controls the on-screen label.
- **Combat.** The left stick moves a hex cursor. A confirms a move or attacks the selected enemy. B clears the selection. D-pad right cycles visible enemies with the default bindings. Select still ends the turn on a tap or requests the end of combat on a hold.
- **Remapping:** Settings → Controls has a picker for each of the 16 buttons and a reset. Stored in `[touch] gamepad_bindings`.

Details: [docs/mouse-controls.md](docs/mouse-controls.md), [docs/gamepad-stage3.md](docs/gamepad-stage3.md).

## What is changed (modified software notice)

On top of CE (its engine, fixes and sfall compatibility are kept and updated from upstream):

- **Touch UI.** The game's screens are replaced with screens made for fingers and the phone's resolution: dialogue, barter, inventory, loot, character and level-up, character creation, Pip-Boy (quests, holodisks with their voice, maps, videos, rest), automap, world map and town maps, skills, game menu, settings, save/load, main menu, dialog boxes, called shots. Tap to act, long press for the action menu, drag to move items, two fingers to zoom the map; mouse and controller controls are optional (see [Controls](#controls)).
- **HUD.** Buttons anchored to the screen's edges (sized in dp), the attack modes with reload, the message log, end turn/combat.
- **Tactical view in combat** (a button, can be turned off in the settings): figures turn see-through, the hexes you can reach and everyone's hex are drawn on the ground, so a tile behind an enemy can be picked and an enemy chosen by its hex.
- **Mod features built in** where the mods can't run on CE: Inventory Filter's filters and party tabs in loot and barter.
- **Saves.** A save list sorted by when saves were made, quick saves that never overwrite manual ones (their number is a setting), "Continue" in the main menu, saves interrupted midway are restored, optional marks for saves made with other game files or mods.
- **Android app.** The game's files are imported from a folder or any archive (.zip, .7z, .rar, .tar...) copied from a computer, with RPU and other mods and the saves; "Replace game" for new builds and mod updates; export and import of saves.
- **Dual screen.** The bottom-screen companion above (`[touch] dual_screen`, `dashboard_layout`, `screen_nav`). Dialogue and barter use the bottom screen too: head and reply on top, large numbered options (and the Barter / End shortcuts) below; barter gets the whole bottom screen with the head on top. Settings: `dialogue_layout` (0 top, 1 split, 2 split with the options mirrored dimmed on top), `dialogue_option_size`, `barter_layout` (0 top, 1 bottom), `dialogue_tap_skip`, `barter_confirm`. The layouts only apply while the bottom screen is in use.
- **The port's own improvements** are settings (`[enhancements]` in `fallout2.cfg`).

The full list of changes is the git history over upstream.

## Install on Android

1. Download **Fallout2-Dualscreen.apk** from the [latest stable release](https://github.com/sirbilliams/Fallout2Ce-Dualscreen-Android/releases/latest). When updating, install over your existing copy; don't uninstall as a shortcut if Android rejects the update.
2. Copy your owned Fallout 2 folder to your device, as a folder or an archive. If you use [RPU](https://github.com/BGforgeNet/Fallout2_Restoration_Project), apply it to the game folder before copying.
3. Open the app and select the folder or archive. For named profiles, keep a separate backup as described above.

Android 7.0 or newer. The port has been used on the Redmi 15C and is designed to use both displays on the AYN Thor.

## Known limitations

- Landscape only; portrait is planned.
- Android is the supported release platform. The separate [Linux 3D view test](https://github.com/sirbilliams/Fallout2Ce-Dualscreen-Android/releases/tag/view3d-fp1) is experimental, not a stable desktop release. No supported macOS or iOS releases.
- Mods with their own script windows are not covered by the touch UI (none of the popular ones use them).

## Building

Android: JDK 17, Android SDK with NDK 27.3.13750724.

```
cd os/android
./gradlew assembleRelease -PabiFilters=arm64-v8a
```

A release build is signed with your own key: point the Gradle property `fallout2ce.releaseKeystoreProperties` to a properties file with `storeFile`, `storePassword`, `keyAlias`, `keyPassword` (never commit it). Desktop builds are as upstream's (CMake).

## License

The engine is under the [Sustainable Use License](LICENSE.md), as upstream: free, non-commercial distribution only, with the license and notices kept. Third-party components: SDL 2, zlib, LodePNG (zlib license), libarchive (BSD), liblzma from XZ Utils (0BSD), stb (MIT / public domain), fpattern, PT Mono font (SIL OFL 1.1). The app shows all of them in Settings → About.

Credits: Alexander Batalov and the Fallout 2 CE contributors for the engine; Ocherk for the controller A / R3 world-click fix and its touch gesture tests; the sfall, RPU and Inventory Filter authors, whose features are reimplemented here by their behavior (no code taken).


Engine documentation (configuration options, sfall compatibility, desktop platforms): see the upstream [Fallout 2: Community Engine README](https://github.com/fallout2-ce/fallout2-ce#readme).
