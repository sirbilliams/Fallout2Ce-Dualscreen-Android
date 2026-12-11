#include "scan_unimplemented_settings.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include <string>

namespace fallout {

namespace {

    // Every key of sfall v4.5.1's ddraw.ini (github.com/sfall-team/sfall,
    // artifacts/ddraw.ini at tag v4.5.1), what Fallout 2 Dualscreen does with it, and
    // why. Maintain these classifications against sfall's source and the
    // engine's config readers. For Missing keys, record the value sfall uses
    // when the key isn't set, and the values under which sfall behaves as the
    // Fallout 2 Dualscreen does.
    // clang-format off
    const ScanSettingRow kRows[] = {
        { "ddraw.ini", "Main", "HiResMode", "1", ScanSettingStatus::NotApplicable, "Original-exe hi-res patch integration; Fallout 2 Dualscreen has native resolution in fallout2.cfg [screen] and migrates f2_res.ini (game_config_migration.cc)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Main", "UseCommandLine", "0", ScanSettingStatus::NotApplicable, "sfall ini plumbing, always on in sfall; Fallout 2 Dualscreen parses argv itself (sfallConfigInit/configParseCommandLineArguments)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Main", "TranslationsINI", "", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen for sfall's party order attack replies (sfall_translate_game.cc)", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "ExtraPatches", "PatchFile0", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "ExtraPatches", "PatchFile1", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "Enable", "1", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti0", "50", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "50", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti1", "100", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "100", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti2", "200", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "200", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti3", "300", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "300", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti4", "400", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "400", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti5", "500", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "500", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti6", "600", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "600", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti7", "700", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "700", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti8", "800", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "800", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMulti9", "900", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "900", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Speed", "SpeedMultiInitial", "100", ScanSettingStatus::NotApplicable, "sfall speed hack of the original game timer; no counterpart in the SDL engine (no Speed* reader in src/)", "100", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Graphics", "Mode", "0", ScanSettingStatus::NotApplicable, "DirectDraw/DX9 backend selection; Fallout 2 Dualscreen renders via SDL (fallout2.cfg [screen] windowed)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Graphics", "GraphicsWidth", "0", ScanSettingStatus::NotApplicable, "DX9 stretch resolution; Fallout 2 Dualscreen uses fallout2.cfg [screen] resolution_x/scale", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Graphics", "GraphicsHeight", "0", ScanSettingStatus::NotApplicable, "DX9 stretch resolution; Fallout 2 Dualscreen uses fallout2.cfg [screen] resolution_y/scale", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Graphics", "WindowData", "-1", ScanSettingStatus::NotApplicable, "sfall DX9 window position storage; Windows-only", "-1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Graphics", "GlobalShaderFile", "", ScanSettingStatus::NotApplicable, "DX9 .fx shader; no D3D in Fallout 2 Dualscreen (shader opcodes not supported per SFALL_COMPATIBILITY.md)", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Graphics", "TextureFilter", "1", ScanSettingStatus::NotApplicable, "DX9 texture filtering; Fallout 2 Dualscreen has its own scaling ([world_view] filter)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Graphics", "GPUBlt", "0", ScanSettingStatus::NotApplicable, "DX9 palette-conversion path; not applicable to SDL renderer", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Graphics", "Use32BitHeadGraphics", "0", ScanSettingStatus::Missing, "sfall TalkingHeads.cpp:308 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (no 32-bit head loader in game_dialog.cc/lips.cc)", "0", "0", "Graphics", "Mode", 4 },
        { "ddraw.ini", "Graphics", "AllowDShowMovies", "0", ScanSettingStatus::Missing, "sfall Movies.cpp:564 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (game_movie.cc plays .mve only)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Graphics", "FadeMultiplier", "100", ScanSettingStatus::Supported, "Fade speed scaled by fallout2.cfg [ui] anim_speed (palette.cc gPaletteFadeDurationMs)", "100", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Interface", "ActionPointsBar", "0", ScanSettingStatus::Supported, "fallout2.cfg [ui] extend_ap_bar (iface_apbar_e.frm)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Interface", "ExpandBarter", "0", ScanSettingStatus::Supported, "fallout2.cfg [ui] expand_barter_window (barter_e.frm/trade_e.frm)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Interface", "ExpandInventory", "0", ScanSettingStatus::Missing, "sfall Interface.cpp:1502 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (no INVBOX_E layout in inventory.cc)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Interface", "ExpandWorldMap", "0", ScanSettingStatus::Missing, "sfall Interface.cpp:923 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (no 890x720 layout in worldmap.cc)", "0", "0", "Main", "HiResMode", 1 },
        { "ddraw.ini", "Interface", "WorldMapTravelMarkers", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Interface", "TravelMarkerColor", "", ScanSettingStatus::Missing, "sfall Interface.cpp:932 default 134 (clamped 1..228); Fallout 2 Dualscreen worldmap.cc:1069 Color(134)", "134", "134", "Interface", "WorldMapTravelMarkers", 1 },
        { "ddraw.ini", "Interface", "TravelMarkerStyles", "", ScanSettingStatus::Missing, "sfall Interface.cpp:936 default empty = 2:2 for every terrain (DotStyleDefault, Interface.cpp:590); Fallout 2 Dualscreen worldmap.cc:1070 styles {1,2},{2,1},{1,3},{1,2} with the same min/reset algorithm", "", "1:2,2:1,1:3,1:2", "Interface", "WorldMapTravelMarkers", 1 },
        { "ddraw.ini", "Interface", "WorldMapTerrainInfo", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "NumSoundBuffers", "8", ScanSettingStatus::Supported, "fallout2.cfg [sound] sfx_channels (4-16; sfall allows up to 32)", "8", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "AllowSoundForFloats", "0", ScanSettingStatus::Supported, "fallout2.cfg [sound] float_speech; floatSoundPlay also searches sound\\sfx\\ like sfall (game_sound.cc)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "AllowDShowSound", "0", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (game_sound.cc, lips.cc; WAV and MP3 - the scan names wma files it can't play)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "OverrideMusicDir", "1", ScanSettingStatus::Supported, "fallout2.cfg [sound] music_path1/music_path2 (default sound\\music\\, resolved through master_patches=data)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "AutoSearchSFX", "1", ScanSettingStatus::Supported, "Built in: sound_effects_list.cc scans *.ACM at startup instead of sndlist.lst", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "MainMenuMusic", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "WorldMapMusic", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "WorldMapCarMusic", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "EndGameMovieMusic0", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "EndGameMovieMusic1", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Sound", "MapLoadingSound", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "UseScrollWheel", "1", ScanSettingStatus::Supported, "Built in: mouse wheel scrolls inventory lists (inventory.cc MOUSE_EVENT_WHEEL)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "ScrollMod", "0", ScanSettingStatus::NotApplicable, "DirectInput wheel-delta divisor; SDL reports wheel in clicks", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "MouseSensitivity", "100", ScanSettingStatus::Supported, "Preferences mouse_sensitivity (fallout2.cfg [preferences]); negative/inverted axis not supported", "100", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "MiddleMouse", "48", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (input.cc)", "48", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "ReverseMouseButtons", "0", ScanSettingStatus::Missing, "sfall InputFuncs.cpp:449 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (no button swap in mouse.cc/input.cc)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "BackgroundKeyboard", "0", ScanSettingStatus::NotApplicable, "DirectInput background access mode; SDL input", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "BackgroundMouse", "0", ScanSettingStatus::NotApplicable, "DirectInput background access mode; SDL input", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedModKey", "-1", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "-1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedToggleKey", "0", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey0", "0x52", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x52", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey1", "0x4f", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x4f", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey2", "0x50", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x50", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey3", "0x51", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x51", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey4", "0x4b", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x4b", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey5", "0x4c", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x4c", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey6", "0x4d", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x4d", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey7", "0x00", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x00", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey8", "0x00", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x00", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "SpeedKey9", "0x00", ScanSettingStatus::NotApplicable, "Hotkey for sfall's timer speed hack ([Speed]); not applicable", "0x00", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "WindowScrollKey", "0", ScanSettingStatus::NotApplicable, "Moves the DX9 mode-5 window; Windows/DX9 only", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "ReloadWeaponKey", "0", ScanSettingStatus::Missing, "sfall Inventory.cpp:902 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (no Reload command in game_commands.h)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "ItemFastMoveKey", "42", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (inventory.cc; Ctrl too, as CE)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "FastMoveFromContainer", "0", ScanSettingStatus::Missing, "sfall Inventory.cpp:928 default 0; Fallout 2 Dualscreen inventory.cc:6206-6219 passes askQuantity=!Ctrl to inventoryLootTransfer, so containers still ask", "0", "0", "Input", "ItemFastMoveKey", 1 },
        { "ddraw.ini", "Input", "ItemMoveSkipDragKey", "29", ScanSettingStatus::Supported, "Built in on Ctrl (= sfall default 29), not rebindable (inventory.cc _ctrl_pressed immediate)", "29", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "DebugEditorKey", "0", ScanSettingStatus::NotApplicable, "Opens external FalloutDebug.exe via sfall debug mode; Windows tool", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Input", "XltKey", "0", ScanSettingStatus::NotApplicable, "Keyboard-layout toggle for DOS-charset typing; SDL text input uses the OS layout", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Fallout1Behavior", "0", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] endgame_play_after_slideshow/endgame_movie_male/female (game_config_migration.cc)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "TimeLimit", "13", ScanSettingStatus::Missing, "sfall Worldmap.cpp:361 default 13 (values >=13 or < -3 also leave vanilla); Fallout 2 Dualscreen scripts.cc:409 year>=13 hardcoded", "13", "13", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "WorldMapTimeMod", "100", ScanSettingStatus::Missing, "sfall Worldmap.cpp:187 default 100 (read unconditionally, PathfinderFix always on); Fallout 2 Dualscreen has no config multiplier (only script set_map_time_multi)", "100", "100", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "WorldMapFPSPatch", "1", ScanSettingStatus::Supported, "Migrated with WorldMapDelay2 to game.cfg [worldmap] travel_delay", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "WorldMapDelay2", "66", ScanSettingStatus::Supported, "Migrated to game.cfg [worldmap] travel_delay", "66", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "WorldMapEncounterFix", "0", ScanSettingStatus::Missing, "sfall Worldmap.cpp:433 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (worldmap.cc has no speed-independent encounter rate)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "WorldMapEncounterRate", "5", ScanSettingStatus::Missing, "sfall Worldmap.cpp:435 default 5, read only inside the WorldMapEncounterFix branch; no effect while Fix=0, which is Fallout 2 Dualscreen's state", "5", "none", "Misc", "WorldMapEncounterFix", 1 },
        { "ddraw.ini", "Misc", "WorldMapSlots", "0", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (worldmap.cc; never scrolls past the art)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "StartingMap", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "VersionString", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ConfigFile", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "UseFileSystemOverride", "0", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (sfall_filesystem.cc)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PatchFile", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "NumberPatchLoop", "", ScanSettingStatus::Supported, "game.cc loads PatchFile template indices up to 1000 (stops at first missing index)", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DataLoadOrderPatch", "1", ScanSettingStatus::Supported, "Built in: game.cc order master_patches > critter_patches > mods > patchXXX > ce.dat > f2_res > critter > master", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "FemaleDialogMsgs", "0", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (scripts.cc, game_movie.cc, endgame.cc, main.cc)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DialogGenderWords", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MaleStartModel", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MaleDefaultModel", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "FemaleStartModel", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "FemaleDefaultModel", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie1", "iplogo.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "iplogo.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie2", "intro.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "intro.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie3", "elder.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "elder.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie4", "vsuit.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "vsuit.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie5", "afailed.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "afailed.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie6", "adestroy.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "adestroy.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie7", "car.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "car.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie8", "cartucci.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "cartucci.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie9", "timeout.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "timeout.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie10", "tanker.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "tanker.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie11", "enclave.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "enclave.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie12", "derrick.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "derrick.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie13", "artimer1.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "artimer1.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie14", "artimer2.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "artimer2.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie15", "artimer3.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "artimer3.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie16", "artimer4.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "artimer4.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Movie17", "credits.mve", ScanSettingStatus::Supported, "Migrated to game.cfg [movies] movieN (game_config_migration.cc)", "credits.mve", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "StartYear", "", ScanSettingStatus::Supported, "Migrated to game.cfg [start] year", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "StartMonth", "", ScanSettingStatus::Supported, "Migrated to game.cfg [start] month", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "StartDay", "", ScanSettingStatus::Supported, "Migrated to game.cfg [start] day", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "StartTime", "", ScanSettingStatus::Supported, "Migrated to game.cfg [start] time", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "LocalMapXLimit", "", ScanSettingStatus::Missing, "sfall Worldmap.cpp:387 default 0 = keep vanilla 480 (any value <=0 skipped); Fallout 2 Dualscreen tile.cc:670 dx >= 480", "0", "0|480", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "LocalMapYLimit", "", ScanSettingStatus::Missing, "sfall Worldmap.cpp:393 default 0 = keep vanilla 400 (any value <=0 skipped); Fallout 2 Dualscreen tile.cc:670 dy >= 400", "0", "0|400", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PipBoyAvailableAtGameStart", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ExtraKillTypes", "0", ScanSettingStatus::Missing, "sfall KillCounter.cpp:76 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (critter.cc gKillsByType fixed at KILL_TYPE_DEFAULT_COUNT)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DamageFormula", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DialogueFix", "1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "TownMapHotkeysFix", "1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DisableHorrigan", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PartyMemberNonRandomLevelUp", "0", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (party_member.cc)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "StartXPos", "-1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "-1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "StartYPos", "-1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "-1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ViewXPos", "-1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "-1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ViewYPos", "-1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "-1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SingleCore", "0", ScanSettingStatus::NotApplicable, "Windows CPU affinity", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "OverrideArtCacheSize", "0", ScanSettingStatus::NotApplicable, "Memory plumbing; Fallout 2 Dualscreen uses fallout2.cfg [system] art_cache_size (32-512)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SaveInCombatFix", "1", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (loadsave.cc)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "XPTable", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "AdditionalWeaponAnims", "1", ScanSettingStatus::Supported, "Built in: WeaponAnimation SfallS/O/P/Q/T (art_defs.h)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BodyHit_Head", "", ScanSettingStatus::Missing, "sfall Combat.cpp:472 default -40; Fallout 2 Dualscreen combat.cc:186 hit_location_penalty_default[0] = -40", "-40", "-40", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BodyHit_Left_Arm", "", ScanSettingStatus::Missing, "sfall Combat.cpp:473 default -30; Fallout 2 Dualscreen combat.cc:186 hit_location_penalty_default[1] = -30", "-30", "-30", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BodyHit_Right_Arm", "", ScanSettingStatus::Missing, "sfall Combat.cpp:474 default -30; Fallout 2 Dualscreen combat.cc:186 hit_location_penalty_default[2] = -30", "-30", "-30", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BodyHit_Torso", "", ScanSettingStatus::Missing, "sfall Combat.cpp:475 default 0; Fallout 2 Dualscreen combat.cc:186 hit_location_penalty_default[3] = 0", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BodyHit_Right_Leg", "", ScanSettingStatus::Missing, "sfall Combat.cpp:476 default -20; Fallout 2 Dualscreen combat.cc:186 hit_location_penalty_default[4] = -20", "-20", "-20", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BodyHit_Left_Leg", "", ScanSettingStatus::Missing, "sfall Combat.cpp:477 default -20; Fallout 2 Dualscreen combat.cc:186 hit_location_penalty_default[5] = -20", "-20", "-20", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BodyHit_Eyes", "", ScanSettingStatus::Missing, "sfall Combat.cpp:478 default -60; Fallout 2 Dualscreen combat.cc:186 hit_location_penalty_default[6] = -60", "-60", "-60", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BodyHit_Groin", "", ScanSettingStatus::Missing, "sfall Combat.cpp:479 default -30; Fallout 2 Dualscreen combat.cc:186 hit_location_penalty_default[7] = -30", "-30", "-30", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BodyHit_Torso_Uncalled", "", ScanSettingStatus::Missing, "sfall Combat.cpp:480 default 0; Fallout 2 Dualscreen combat.cc:186 hit_location_penalty_default[8] = 0", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "OverrideCriticalTable", "2", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "2", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DisplayKarmaChanges", "0", ScanSettingStatus::Supported, "fallout2.cfg [ui] display_karma_changes", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "AlwaysReloadMsgs", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:279 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (message.cc has no reload option)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PlayIdleAnimOnReload", "0", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (interface.cc)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CorpseDeleteTime", "6", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (map.cc; CE uses 14/21 days when absent)", "6", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ProcessorIdle", "1", ScanSettingStatus::NotApplicable, "Original input-loop CPU idle hack; Fallout 2 Dualscreen paces frames itself", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "EnableHeroAppearanceMod", "0", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (hero_appearance.cc)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SkipOpeningMovies", "0", ScanSettingStatus::Supported, "fallout2.cfg [ui] skip_opening_movies", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "NPCsTryToSpendExtraAP", "0", ScanSettingStatus::Supported, "fallout2.cfg [combat_ai] npcs_try_to_spend_extra_ap", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MoreTiles", "1", ScanSettingStatus::Supported, "14-bit tile support is built in. An explicit 1 selects 14-bit encoding for unmarked maps.", "always", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Lockpick", "293", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "293", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Steal", "293", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "293", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Traps", "293", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "293", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "FirstAid", "293", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "293", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Doctor", "293", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "293", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Science", "293", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "293", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Repair", "293", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "293", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "UseScrollingQuestsList", "1", ScanSettingStatus::Supported, "Built in: pipboy.cc paginates the quest list (back/more, no per-area limit)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "QuestsScrollButtonsX", "", ScanSettingStatus::NotApplicable, "Fallout 2 Dualscreen's quest list pages with its own buttons", "140", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "QuestsScrollButtonsY", "", ScanSettingStatus::NotApplicable, "Fallout 2 Dualscreen's quest list pages with its own buttons", "334", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PremadePaths", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PremadeFIDs", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CityRepsList", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ConsoleOutputPath", "", ScanSettingStatus::Supported, "fallout2.cfg [debug] console_output_path", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ExtraSaveSlots", "1", ScanSettingStatus::Supported, "Built in: 100 save pages (loadsave.cc saveLoadPages)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "AutoQuickSave", "0", ScanSettingStatus::Supported, "fallout2.cfg [ui] auto_quick_save", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "AutoQuickSavePage", "1", ScanSettingStatus::Supported, "fallout2.cfg [ui] auto_quick_save_page", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SpeedInterfaceCounterAnims", "0", ScanSettingStatus::Supported, "HP/AC counter speed scaled by fallout2.cfg [ui] anim_speed (interface.cc counterAnimationBaseDelayMs)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "KarmaFRMs", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "KarmaPoints", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ScienceOnCritters", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SpeedInventoryPCRotation", "166", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (inventory.cc; held in 0..1000 as sfall)", "166", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BoxBarCount", "5", ScanSettingStatus::Missing, "sfall BarBoxes.cpp:265 default 5 extra boxes (clamped 1..95); Fallout 2 Dualscreen interface.cc:116 kCustomIndicatorDefaultCount = 5 (more only via add_iface_tag)", "5", "5", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BoxBarColours", "", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (interface.cc)", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BonusHtHDamageFix", "1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DisplayBonusDamage", "0", ScanSettingStatus::Supported, "fallout2.cfg [ui] display_bonus_damage", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "AnimationsAtOnceLimit", "64", ScanSettingStatus::Missing, "sfall Animations.cpp:40,639 default sfall::animationLimit = 32 (values <32 -> 32, >127 -> 127; shipped ini says 64); Fallout 2 Dualscreen animation.cc:51 ANIMATION_SEQUENCE_LIST_CAPACITY 64", "32", "64", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "RemoveCriticalTimelimits", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MainMenuFontColour", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MainMenuBigFontColour", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "FastShotFix", "0", ScanSettingStatus::Missing, "sfall Perks.cpp:1184 default 0 (any value not 1..3 same as 0): AP -1 for ranged with range>=2 (game/items.cpp:141), aiming blocked; Fallout 2 Dualscreen item.cc:1771 range>2 and critterCanAim item.cc:1916 block aim (differs only for range-exactly-2 ranged weapons)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SmallFrameFix", "0", ScanSettingStatus::Missing, "sfall game/stats.cpp:127 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (trait.cc:399 uses base Strength)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BoostScriptDialogLimit", "0", ScanSettingStatus::Supported, "Built in: SCRIPT_DIALOG_MESSAGE_LIST_CAPACITY 10000 (scripts.cc:61)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CritterInvSizeLimitMode", "0", ScanSettingStatus::Missing, "sfall Inventory.cpp:840 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (no item size limit in inventory code)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CritterInvSizeLimit", "200", ScanSettingStatus::Missing, "sfall Inventory.cpp:848 default 100 (not the shipped 200), read only when CritterInvSizeLimitMode is 1..7; Fallout 2 Dualscreen has no size limit", "100", "none", "Misc", "CritterInvSizeLimitMode", 1 },
        { "ddraw.ini", "Misc", "MotionScannerFlags", "1", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (automap.cc, item.cc)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "EncounterTableSize", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:426 default 0, patch only when >40 (any value <=40 equivalent); Fallout 2 Dualscreen worldmap.cc EncounterTableEntry entries[41] fixed", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DisablePipboyAlarm", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:441 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (pipboy.cc pipboyHandleAlarmClock always present)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MainMenuOffsetX", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MainMenuOffsetY", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MainMenuCreditsOffsetX", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MainMenuCreditsOffsetY", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SuperStimExploitFix", "0", ScanSettingStatus::Missing, "sfall Inventory.cpp:897 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (no full-health check in proto_instance.cc)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "InventoryApCost", "4", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "4", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "QuickPocketsApCostReduction", "2", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "2", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ComputeSpray_CenterMult", "1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ComputeSpray_CenterDiv", "3", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "3", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ComputeSpray_TargetMult", "1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ComputeSpray_TargetDiv", "2", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "2", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ExplosionsEmitLight", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Dynamite_DmgMax", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "Dynamite_DmgMin", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PlasticExplosive_DmgMax", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PlasticExplosive_DmgMin", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MovieTimer_artimer1", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MovieTimer_artimer2", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MovieTimer_artimer3", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "MovieTimer_artimer4", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CheckWeaponAmmoCost", "1", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CombatPanelAnimDelay", "1000", ScanSettingStatus::Supported, "Scaled globally by fallout2.cfg [ui] anim_speed (interface.cc interfaceBarBaseDelayMs)", "1000", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DialogPanelAnimDelay", "33", ScanSettingStatus::Supported, "Scaled globally by fallout2.cfg [ui] anim_speed (game_dialog.cc:3486)", "33", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PipboyTimeAnimDelay", "50", ScanSettingStatus::Supported, "Scaled globally by fallout2.cfg [ui] anim_speed (pipboy.cc:2437)", "50", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ReloadReserve", "-1", ScanSettingStatus::Missing, "sfall Inventory.cpp:916 default -1 (any negative = vanilla Move Items window); Fallout 2 Dualscreen reload by drag asks quantity unless [qol] fast_ammo_load", "-1", "-1", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ItemCounterDefaultMax", "0", ScanSettingStatus::Missing, "sfall Inventory.cpp:931 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (inventoryQuantitySelect starts at 1)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ItemCounterAutoCaps", "0", ScanSettingStatus::Supported, "Built in: barter money auto-balancing (inventory.cc barterGetMovedQuantity)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "EnableMusicInDialogue", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:519 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (game_dialog.cc always stops music for talking heads)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DontTurnOffSneakIfYouRun", "0", ScanSettingStatus::Supported, "fallout2.cfg [qol] walk_when_sneaking", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "UseWalkDistance", "3", ScanSettingStatus::Supported, "fallout2.cfg [qol] use_walk_distance", "3", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "RadEffectsRemovalMsg", "3003", ScanSettingStatus::Missing, "sfall BugFixes.cpp:2181,4413 default radEffectsMsgNum 3003; Fallout 2 Dualscreen critter.cc:349,571 message 3003", "3003", "3003", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ActiveGeigerMsgs", "1", ScanSettingStatus::Supported, "Built in: critter.cc checks GeigerCounter and ActivatedGeigerCounter", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CanSellUsedGeiger", "1", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (inventory.cc barter, item.cc)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "InstantWeaponEquip", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:570 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (no equip-anim skip in actions.cc/animation.cc)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ExtraGameMsgFileList", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "NumbersInDialogue", "0", ScanSettingStatus::Supported, "fallout2.cfg [ui] numbers_in_dialogue", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "WorldMapFontPatch", "0", ScanSettingStatus::Supported, "Built in always on: worldmap.cc:5207 uses font 101 for city names; cannot revert (cosmetic)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DeathScreenFontPatch", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:1097 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (endgame.cc death subtitles use vanilla font)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "FullItemDescInBarter", "0", ScanSettingStatus::Missing, "sfall BugFixes.cpp:4320 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (inventory.cc barter examine unchanged)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PartyMemberExtraInfo", "0", ScanSettingStatus::Supported, "fallout2.cfg [ui] party_member_extra_info", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SkipLoadingGameSettings", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:811 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (preferences.cc:1021 always restores saved settings)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "KnockoutTime", "35", ScanSettingStatus::Missing, "sfall Combat.cpp:599 SimplePatch default 35, range 35..100 (out of range -> 35) patches the 35 in 10*(35-3*EN); Fallout 2 Dualscreen combat.cc:5014 10 * (35 - 3 * endurance)", "35", "35", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CarChargingFix", "1", ScanSettingStatus::Missing, "sfall BugFixes.cpp:4009 default 1 (only car/trunk pids accept cells, BugFixes.cpp:281); Fallout 2 Dualscreen proto_instance.cc:1283 same check always on", "1", "1", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CarPlacedTileFix", "1", ScanSettingStatus::Supported, "read by Fallout 2 Dualscreen (worldmap.cc)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ObjCanSeeObj_ShootThru_Fix", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:512 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (interpreter_extra.cc:1810 uses path flag 16)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ObjCanHearObjFix", "0", ScanSettingStatus::Supported, "Fallout 2 Dualscreen enables this fix when the key is absent. An explicit 0 restores vanilla.", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "StartGDialogFix", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "AttackComplexFix", "0", ScanSettingStatus::Missing, "sfall BugFixes.cpp:4449 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (interpreter_extra.cc opAttackComplex vanilla)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "CreateObjectSidFix", "0", ScanSettingStatus::Missing, "sfall BugFixes.cpp:4711 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (interpreter_extra.cc opCreateObject vanilla)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "GraveContainersFix", "0", ScanSettingStatus::Missing, "sfall Animations.cpp:691 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (no grave use_p_proc fix in proto_instance.cc/actions.cc)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "AIBestWeaponFix", "1", ScanSettingStatus::Supported, "Built in: sfall best-weapon fixes (combat_ai.cc:2008-2062); cannot be turned off", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "AIDrugUsePerfFix", "1", ScanSettingStatus::Missing, "sfall game/combatAI.cpp:205 default 1 (chem_primary_desire as preference list); Fallout 2 Dualscreen combat_ai.cc:1060-1125 primary/secondary buckets = preference behaviour (random order within bucket, not identical)", "1", "1", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PartyMemberSkillFix", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:794 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (actions.cc has no First Aid/Doctor distance fix)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SpecialDeathGVAR", "491", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:1075 SimplePatch default GVAR_MODOC_SHITTY_DEATH (491); Fallout 2 Dualscreen endgame.cc:1279 GVAR_MODOC_SHITTY_DEATH hardcoded", "491", "491", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DisableSpecialMapIDs", "0", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DisableSpecialAreas", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:1084 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (worldmap.cc:3930 fake Vault 13 swap hardcoded)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DisableArroyoEvents", "0", ScanSettingStatus::Missing, "sfall MiscPatches.cpp:1090 GetConfigInt default 0; Fallout 2 Dualscreen lacks it (scripts.cc:488 Arroyo events hardcoded)", "0", "0", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DivisionOperatorFix", "1", ScanSettingStatus::Supported, "Built in: signed integer division (interpreter.cc opDivide) plus div (sfall_opcodes.cc op_div)", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "OverrideCriticalFile", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DerivedStats", "", ScanSettingStatus::Missing, "sfall Stats.cpp:328 GetConfigString default empty; Fallout 2 Dualscreen has no Stats.ini loader", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "SkillsFile", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "PerksFile", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "BooksFile", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "DrugsFile", "", ScanSettingStatus::Missing, "sfall Drugs.cpp:286 GetConfigString default empty; Fallout 2 Dualscreen has no Drugs.ini loader (item.cc:3209 TODO)", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "ElevatorsFile", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "UnarmedFile", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "TweaksFile", "", ScanSettingStatus::Missing, "sfall EngineTweaks.cpp:61 GetConfigString default empty; Fallout 2 Dualscreen has no Tweaks.ini loader", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Scripts", "IniConfigFolder", "", ScanSettingStatus::Supported, "migrated/read by Fallout 2 Dualscreen", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "Enable", "0", ScanSettingStatus::NotApplicable, "sfall debugging mode switch; Fallout 2 Dualscreen debug output via fallout2.cfg [debug]", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "AllowUnsafeScripting", "0", ScanSettingStatus::Supported, "Enables writes and calls at supported mapped offsets", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "ExtraCRC", "", ScanSettingStatus::NotApplicable, "Original exe CRC check", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "SkipCompatModeCheck", "0", ScanSettingStatus::NotApplicable, "Windows compatibility-mode check", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "DebugMode", "0", ScanSettingStatus::Supported, "Engine debug output via fallout2.cfg [debug] mode (debug.cc debugModeInit)", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "DebugWindowFont", "0", ScanSettingStatus::NotApplicable, "Font of the internal debug window; debug-output cosmetics only", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "DebugWindowWidth", "300", ScanSettingStatus::Supported, "fallout2.cfg [debug] window_width (window_manager_private.cc:824)", "300", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "DebugWindowHeight", "192", ScanSettingStatus::Supported, "fallout2.cfg [debug] window_height", "192", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "HideObjIsNullMsg", "0", ScanSettingStatus::NotApplicable, "Debug-log message filtering only", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "MapGridToggleKey", "0", ScanSettingStatus::Missing, "sfall DebugEditor.cpp:633 GetIntDefaultConfig default 0; Fallout 2 Dualscreen has no in-game hex grid toggle", "0", "0", "Debugging", "Enable", 1 },
        { "ddraw.ini", "Debugging", "DontDeleteProtos", "0", ScanSettingStatus::Missing, "sfall DebugEditor.cpp:579 GetIntDefaultConfig default 0; Fallout 2 Dualscreen loadsave.cc always erases non-RO protos", "0", "0", "Debugging", "Enable", 1 },
        { "ddraw.ini", "Debugging", "InjectAllGameHooks", "0", ScanSettingStatus::NotApplicable, "sfall hook-injection plumbing for the original exe", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "AlwaysFindScripts", "0", ScanSettingStatus::Missing, "sfall ScriptExtender.cpp:958 GetIntDefaultConfig default 0; Fallout 2 Dualscreen game.cc sfall_gl_scr_init finds global scripts once", "0", "0", "Debugging", "Enable", 1 },
        { "ddraw.ini", "Debugging", "Test_ForceFloats", "0", ScanSettingStatus::Missing, "sfall Sound.cpp:1053 GetIntDefaultConfig default 0; Fallout 2 Dualscreen has no forced combat floats", "0", "0", "Debugging", "Enable", 1 },
        { "ddraw.ini", "Debugging", "Init", "1", ScanSettingStatus::NotApplicable, "sfall-log.txt channel", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "Hook", "0", ScanSettingStatus::NotApplicable, "sfall-log.txt channel", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "Script", "0", ScanSettingStatus::NotApplicable, "sfall-log.txt channel", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "Criticals", "1", ScanSettingStatus::NotApplicable, "sfall-log.txt channel", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "Fixes", "1", ScanSettingStatus::NotApplicable, "sfall-log.txt channel", "1", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "ConsoleWindow", "0b0000", ScanSettingStatus::NotApplicable, "sfall debug console window", "0b0000", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "ConsoleWindowData", "", ScanSettingStatus::NotApplicable, "sfall debug console window position", "", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Debugging", "ConsoleCodePage", "0", ScanSettingStatus::NotApplicable, "sfall debug console window code page", "0", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Scripts", "GlobalScriptPaths", "scripts\\gl*.int", ScanSettingStatus::Supported, "sfall 4.4.8 (RPU's); read by Fallout 2 Dualscreen (sfall_global_script_list.cc)", "scripts\\gl*.int", "", nullptr, nullptr, 0 },
        { "ddraw.ini", "Misc", "AllowLargeTiles", "0", ScanSettingStatus::Missing, "sfall 4.4.8 (RPU's): large tile art; off is Fallout 2 Dualscreen's behaviour", "0", "0", nullptr, nullptr, 0 },
    };
    // clang-format on

    constexpr int kRowsLength = static_cast<int>(sizeof(kRows) / sizeof(kRows[0]));

    bool equalsIgnoreCase(const char* a, const char* b)
    {
        for (; *a != '\0' && *b != '\0'; a++, b++) {
            if (tolower(static_cast<unsigned char>(*a)) != tolower(static_cast<unsigned char>(*b))) {
                return false;
            }
        }
        return *a == *b;
    }

    // [text] as a whole number ("48", "0x30", "-40"), as sfall reads them.
    bool parseNumber(const char* text, long* value)
    {
        if (*text == '\0') {
            return false;
        }
        char* end;
        errno = 0;
        *value = strtol(text, &end, 0);
        return errno == 0 && *end == '\0';
    }

    bool sameValue(const char* a, const char* b)
    {
        long numberA;
        long numberB;
        if (parseNumber(a, &numberA) && parseNumber(b, &numberB)) {
            return numberA == numberB;
        }
        return equalsIgnoreCase(a, b);
    }

    // [value] is one of [values] ('|'-separated).
    bool oneOf(const char* value, const char* values)
    {
        std::string list = values;
        size_t start = 0;
        while (true) {
            size_t end = list.find('|', start);
            if (sameValue(value, list.substr(start, end - start).c_str())) {
                return true;
            }
            if (end == std::string::npos) {
                return false;
            }
            start = end + 1;
        }
    }

    const ScanSettingRow* findRow(const char* file, const char* section, const char* key)
    {
        for (const ScanSettingRow& row : kRows) {
            if (equalsIgnoreCase(row.file, file) && equalsIgnoreCase(row.section, section) && equalsIgnoreCase(row.key, key)) {
                return &row;
            }
        }
        return nullptr;
    }

    // The value sfall works with: the user's, or sfall's own when unset.
    const char* effectiveValue(const ScanSettingRow& row, const char* value)
    {
        return value != nullptr ? value : row.sfallAbsent;
    }

} // namespace

const ScanSettingRow* scanSettingRows(int* count)
{
    *count = kRowsLength;
    return kRows;
}

bool scanSettingIsGap(const char* file, const char* section, const char* key, const char* value, ScanSettingValueOf valueOf)
{
    const ScanSettingRow* row = findRow(file, section, key);
    if (row == nullptr) {
        // Not an sfall key: a typo, or an older sfall's.
        return value != nullptr;
    }
    if (row->status != ScanSettingStatus::Missing) {
        return false;
    }

    if (row->dependsKey != nullptr) {
        const ScanSettingRow* dependency = findRow(file, row->dependsSection, row->dependsKey);
        const char* dependencyValue = valueOf != nullptr ? valueOf(row->dependsSection, row->dependsKey) : nullptr;
        if (dependency != nullptr) {
            dependencyValue = effectiveValue(*dependency, dependencyValue);
        }
        long number;
        if (dependencyValue == nullptr || !parseNumber(dependencyValue, &number) || number < row->dependsAtLeast) {
            // sfall doesn't read this key in this setup.
            return false;
        }
    }

    if (strcmp(row->forkValues, "any") == 0) {
        return false;
    }
    if (strcmp(row->forkValues, "none") == 0) {
        return true;
    }
    return !oneOf(effectiveValue(*row, value), row->forkValues);
}

} // namespace fallout
