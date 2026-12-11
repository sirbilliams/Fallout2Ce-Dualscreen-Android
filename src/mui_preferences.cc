#include "mui.h"
#include "mui_screens.h"
#include "mui_skin.h"

#include <stdio.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "db.h"
#include "dbox.h"
#include "debug.h"
#include "dev_autotest.h"
#include "fps_limiter.h"
#include "game.h"
#include "game_sound.h"
#include "gamepad.h"
#include "input.h"
#include "kb.h"
#include "loadsave.h"
#include "message.h"
#include "platform/git_version.h"
#include "platform_compat.h"
#include "preferences.h"
#include "settings.h"
#include "svga.h"
#include "world_view.h"
#include "xfile.h"

#include <SDL.h>

#ifdef __ANDROID__
#include <jni.h>
#endif

namespace fallout {

namespace {

    const MuiColor kBackground = muiRgb(0x070A06);
    const MuiColor kPanel = muiRgb(0x0C0F09);
    const MuiColor kRowLine = muiRgb(0x3A3020);
    const MuiColor kChanged = muiRgb(0xFFB000);
    const MuiColor kPortBadge = muiRgb(0xFFB000);

    // Texts in `game\ce.msg`.
    constexpr int kTextSectionGame = 245;
    constexpr int kTextSectionCombat = 246;
    constexpr int kTextSectionSound = 247;
    constexpr int kTextSectionDisplay = 248;
    constexpr int kTextPortBadge = 249;
    constexpr int kTextGameDifficulty = 250;
    constexpr int kTextViolenceLevel = 251;
    constexpr int kTextRunning = 252;
    constexpr int kTextSubtitles = 253;
    constexpr int kTextLanguageFilter = 254;
    constexpr int kTextTextDelay = 255;
    constexpr int kTextConvenience = 256;
    constexpr int kTextAutoOpenDoors = 257;
    constexpr int kTextWalkWhenSneaking = 258;
    constexpr int kTextFastAmmoLoad = 259;
    constexpr int kTextPartyMembers = 260;
    constexpr int kTextPartyTradeFromMenu = 261;
    constexpr int kTextPartyLootAndBarter = 262;
    constexpr int kTextPartyMemberExtraInfo = 263;
    constexpr int kTextCombatDifficulty = 264;
    constexpr int kTextCombatSpeed = 265;
    constexpr int kTextPlayerSpeedup = 266;
    constexpr int kTextAllAnimations = 267;
    constexpr int kTextAllAnimationsNote = 268;
    constexpr int kTextCombatLooks = 269;
    constexpr int kTextCombatMessages = 270;
    constexpr int kTextCombatTaunts = 271;
    constexpr int kTextTargetHighlight = 272;
    constexpr int kTextMasterVolume = 273;
    constexpr int kTextMusicVolume = 274;
    constexpr int kTextSoundEffectsVolume = 275;
    constexpr int kTextSpeechVolume = 276;
    constexpr int kTextBrightness = 277;
    constexpr int kTextItemHighlight = 278;
    constexpr int kTextInterfaceSize = 279;
    constexpr int kTextMapFilter = 280;
    constexpr int kTextFilterNearest = 281;
    constexpr int kTextFilterLinear = 282;
    constexpr int kTextFilterSharp = 283;
    constexpr int kTextResetAll = 284;
    constexpr int kTextApply = 285;
    constexpr int kTextResetTitle = 286;
    constexpr int kTextResetBody = 287;
    constexpr int kTextApplyTitle = 288;
    constexpr int kTextSeconds = 289;
    constexpr int kTextMainMenuContinue = 311;
    constexpr int kTextMainMenuContinueNote = 312;
    constexpr int kTextWorldmapFollow = 322;
    constexpr int kTextWorldmapFollowNote = 323;
    constexpr int kTextTacticalView = 373;
    constexpr int kTextDashboardLayout = 920;
    constexpr int kTextScreenNav = 924;
    constexpr int kTextDialogueLayout = 940;
    constexpr int kTextDialogueOptionSize = 944;
    constexpr int kTextBarterLayout = 947;
    constexpr int kTextDialogueTapSkip = 950;
    constexpr int kTextBarterConfirm = 951;
    constexpr int kTextBottomTheme = 960;
    // Screen placement (docs/screen-placement.md, ce.msg 1200-1216).
    constexpr int kTextScreenPlacement = 1200;
    constexpr int kTextPlaceBottom = 1211;
    constexpr int kTextPlaceTop = 1212;
    constexpr int kTextCreationLayout = 1213;
    constexpr int kTextCreationEditorTop = 1214;
    constexpr int kTextCreationSheetTop = 1215;

    // A row of the screen placement group: its setting and label.
    struct PlaceRow {
        int TouchSettings::* field;
        int textId;
        const char* fallback;
    };

    constexpr PlaceRow kPlaceRows[] = {
        { &TouchSettings::place_creation, 1201, "Character creation" },
        { &TouchSettings::place_character, 1202, "Character" },
        { &TouchSettings::place_inventory, 1203, "Inventory" },
        { &TouchSettings::place_pipboy, 1204, "Pip-Boy" },
        { &TouchSettings::place_automap, 1205, "Map" },
        { &TouchSettings::place_loot, 1206, "Loot" },
        { &TouchSettings::place_worldmap, 1207, "World map" },
        { &TouchSettings::place_elevator, 1208, "Elevator" },
        { &TouchSettings::place_loadsave, 1209, "Load / save" },
        { &TouchSettings::place_preferences, 1210, "Settings (in a game)" },
    };

    constexpr int kPlaceRowCount = sizeof(kPlaceRows) / sizeof(kPlaceRows[0]);
    constexpr int kTextDualScreen = 900;
    constexpr int kTextDualScreenNote = 901;
    constexpr int kTextTacticalViewNote = 374;
    constexpr int kTextSaveCompatibility = 327;
    constexpr int kTextSaveCompatibilityNote = 328;
    constexpr int kTextSectionFiles = 336;
    constexpr int kTextFilesInstalled = 337;
    constexpr int kTextReplaceGame = 338;
    constexpr int kTextReplaceGameNote = 339;
    constexpr int kTextImportSaves = 340;
    constexpr int kTextImportSavesNote = 341;
    constexpr int kTextExportSaves = 342;
    constexpr int kTextExportSavesNote = 343;
    constexpr int kTextDeleteSaves = 344;
    constexpr int kTextDeleteSavesNote = 345;
    constexpr int kTextCloseGameTitle = 346;
    constexpr int kTextCloseGameInGame = 347;
    constexpr int kTextCloseGameMenu = 348;
    constexpr int kTextDeleteSavesTitle = 349;
    constexpr int kTextDeleteSavesBody = 350;
    constexpr int kTextDeleteSavesFailed = 351;
    constexpr int kTextReplaceButton = 352;
    constexpr int kTextImportButton = 353;
    // Setup guide row (pipboy lane, ce.msg 1100-1119).
    constexpr int kTextSetupGuide = 1100;
    constexpr int kTextSetupGuideNote = 1101;
    constexpr int kTextSetupGuideButton = 1102;
    constexpr int kTextHdPack = 1110;
    constexpr int kTextHdPackNote = 1111;
    constexpr int kTextHdPackButton = 1112;
    constexpr int kTextExportButton = 354;
    constexpr int kTextDeleteButton = 355;
    constexpr int kTextKarmaChanges = 356;
    constexpr int kTextKarmaChangesNote = 357;
    constexpr int kTextBonusDamage = 358;
    constexpr int kTextBonusDamageNote = 359;
    constexpr int kTextQuickSaves = 360;
    constexpr int kTextQuickSavesNote = 361;
    constexpr int kTextQuickSavesOff = 362;
    constexpr int kTextQuickSavesOldest = 363;
    constexpr int kTextQuickSavesAll = 364;
    constexpr int kTextQuickSavesButton = 365;
    constexpr int kTextQuickSavesFailed = 366;
    constexpr int kTextSectionAbout = 367;
    constexpr int kTextAboutVersion = 368;
    constexpr int kTextAboutNotice = 369;
    constexpr int kTextAboutSource = 370;
    constexpr int kTextAboutOpen = 371;
    constexpr int kTextAboutLicenses = 372;

    // Where the port's source is (the about section, README).
    constexpr const char* kSourceUrl = "https://github.com/imbaner/fallout2-ce-mobile";

    // The engine's and its components' licenses (ce.dat), shown in full: the
    // engine's license asks every copy to come with it.
    struct LicenseFile {
        const char* title;
        const char* path;
    };
    const LicenseFile kLicenseFiles[] = {
        { "Fallout 2 Community Edition - Sustainable Use License 1.0", "licenses\\fallout2-ce.txt" },
        { "SDL 2 - zlib License", "licenses\\sdl2.txt" },
        { "zlib - zlib License", "licenses\\zlib.txt" },
        { "libarchive - BSD License", "licenses\\libarchive.txt" },
        { "XZ Utils (liblzma) - BSD Zero Clause License", "licenses\\xz.txt" },
        { "LodePNG - zlib License", "licenses\\lodepng.txt" },
        { "stb_truetype, stb_vorbis - MIT / Public Domain", "licenses\\stb.txt" },
        { "fpattern", "licenses\\fpattern.txt" },
        { "PT Mono - SIL Open Font License 1.1", "fonts\\OFL.txt" },
    };

#ifndef FALLOUT_APP_VERSION
#define FALLOUT_APP_VERSION "1.3.0"
#endif

    // The port's number of quick saves (one page, the phone's config); CE's
    // own default is none.
    constexpr int kDefaultQuickSaves = 10;

    const MuiColor kDanger = muiRgb(0xFF8E72);
    const MuiColor kDangerFill = muiRgb(0x1B100E);
    const MuiColor kDangerPressed = muiRgb(0x47211D);

    // Texts in OPTIONS.MSG (the game's window: values).
    constexpr int kMessageOn = 201;
    constexpr int kMessageOff = 202;
    constexpr int kMessageEasy = 203;
    constexpr int kMessageNormal = 204;
    constexpr int kMessageHard = 205;
    constexpr int kMessageWimpy = 206;
    constexpr int kMessageRough = 208;
    constexpr int kMessageVerbose = 211;
    constexpr int kMessageBrief = 212;
    constexpr int kMessageTargetingOnly = 213;
    constexpr int kMessageNone = 214;
    constexpr int kMessageMinimal = 215;
    constexpr int kMessageMaximumBlood = 216;
    constexpr int kMessageAlways = 219;

    // Interface size range, %.
    constexpr int kInterfaceSizeMin = 60;
    constexpr int kInterfaceSizeMax = 150;

    // Everything the screen edits: the game's preferences (also kept in
    // saves) and this port's / CE's settings from fallout2.cfg.
    struct Values {
        PreferenceValues preferences;
        bool allAnimations;
        bool mainMenuContinue;
        bool worldmapFollow;
        bool mapTapMove;
        bool tacticalView;
        bool dualScreen;
        int dashboardLayout;
        int screenNav;
        int dialogueLayout;
        int dialogueOptionSize;
        int barterLayout;
        bool dialogueTapSkip;
        bool barterConfirm;
        // Screen placement, in `kPlaceRows` order: 0 - bottom, 1 - top.
        int place[kPlaceRowCount];
        int creationLayout;
        int bottomTheme;
        bool reduceMotion;
        int perfMode;
        int bottomDimSeconds;
        int bottomTextSize;
        bool colourBlindSafe;
        bool topScanlines;
        std::vector<int> bindings;
        bool padCursor;
        int padR3HoldMs;
        bool touchCursor;
        bool twoFingerClick;
        int touchHoldMs;
        int cursorSpeed;

        bool saveCompatibility;
        bool suspendSave;
        int interfaceSize;
        int mapFilter;
        bool autoOpenDoors;
        bool walkWhenSneaking;
        bool fastAmmoLoad;
        bool partyTradeFromMenu;
        bool partyLootAndBarter;
        bool partyMemberExtraInfo;
        bool karmaChanges;
        bool bonusDamage;
        // Tens, 0 - none (`lsgSetQuickSaveCount`).
        int quickSaves;
    };

    Values currentValues()
    {
        Values values;
        values.preferences = preferencesGetValues();
        values.allAnimations = settings.enhancements.combat_speed_all_animations;
        values.mainMenuContinue = settings.enhancements.main_menu_continue;
        values.worldmapFollow = settings.enhancements.worldmap_follow_party;
        values.mapTapMove = settings.touch.map_tap_move;
        values.tacticalView = settings.enhancements.tactical_view;
        values.dualScreen = settings.touch.dual_screen;
        values.dashboardLayout = settings.touch.dashboard_layout;
        values.screenNav = settings.touch.screen_nav;
        values.dialogueLayout = settings.touch.dialogue_layout;
        values.dialogueOptionSize = settings.touch.dialogue_option_size;
        values.barterLayout = settings.touch.barter_layout;
        values.dialogueTapSkip = settings.touch.dialogue_tap_skip;
        values.barterConfirm = settings.touch.barter_confirm;
        for (int index = 0; index < kPlaceRowCount; index++) {
            values.place[index] = settings.touch.*kPlaceRows[index].field;
        }
        values.creationLayout = settings.touch.creation_layout;
        values.perfMode = settings.touch.perf_mode == "saver" ? 1 : 0;
        values.bottomDimSeconds = settings.touch.bottom_dim_seconds;
        values.bottomTextSize = settings.touch.bottom_text_size;
        values.colourBlindSafe = settings.touch.colour_blind_safe;
        values.topScanlines = settings.touch.top_scanlines;
        values.bindings = gamepadCurrentBindings();
        values.padCursor = settings.touch.pad_cursor;
        values.padR3HoldMs = settings.touch.pad_r3_hold_ms;
        values.touchCursor = settings.touch.touch_cursor;
        values.twoFingerClick = settings.touch.two_finger_click;
        values.touchHoldMs = settings.touch.touch_hold_ms;
        values.cursorSpeed = settings.touch.cursor_speed;
        values.bottomTheme = settings.touch.bottom_theme;
        values.reduceMotion = settings.touch.reduce_motion;
        values.saveCompatibility = settings.enhancements.save_compatibility;
        values.suspendSave = settings.enhancements.auto_quicksave_on_suspend;
        values.interfaceSize = settings.touch.hud_scale;
        values.mapFilter = settings.world_view.filter;
        values.autoOpenDoors = settings.qol.auto_open_doors;
        values.walkWhenSneaking = settings.qol.walk_when_sneaking;
        values.fastAmmoLoad = settings.qol.fast_ammo_load;
        values.partyTradeFromMenu = settings.qol.party_trade_from_menu;
        values.partyLootAndBarter = settings.qol.party_loot_and_barter;
        values.partyMemberExtraInfo = settings.ui.party_member_extra_info;
        values.karmaChanges = settings.ui.display_karma_changes;
        values.bonusDamage = settings.ui.display_bonus_damage;
        values.quickSaves = lsgQuickSaveCount();
        return values;
    }

    // The game's window's defaults; ours are the settings' own.
    Values defaultValues()
    {
        Values values;
        values.preferences = preferencesGetDefaults();
        values.allAnimations = EnhancementSettings().combat_speed_all_animations;
        values.mainMenuContinue = EnhancementSettings().main_menu_continue;
        values.worldmapFollow = EnhancementSettings().worldmap_follow_party;
        values.mapTapMove = TouchSettings().map_tap_move;
        values.tacticalView = EnhancementSettings().tactical_view;
        values.dualScreen = TouchSettings().dual_screen;
        values.dashboardLayout = TouchSettings().dashboard_layout;
        values.screenNav = TouchSettings().screen_nav;
        values.dialogueLayout = TouchSettings().dialogue_layout;
        values.dialogueOptionSize = TouchSettings().dialogue_option_size;
        values.barterLayout = TouchSettings().barter_layout;
        values.dialogueTapSkip = TouchSettings().dialogue_tap_skip;
        values.barterConfirm = TouchSettings().barter_confirm;
        for (int index = 0; index < kPlaceRowCount; index++) {
            values.place[index] = TouchSettings().*kPlaceRows[index].field;
        }
        values.creationLayout = TouchSettings().creation_layout;
        values.perfMode = 0;
        values.bottomDimSeconds = 60;
        values.bottomTextSize = 100;
        values.colourBlindSafe = false;
        values.topScanlines = false;
        values.bindings = gamepadBindings("");
        values.padCursor = TouchSettings().pad_cursor;
        values.padR3HoldMs = TouchSettings().pad_r3_hold_ms;
        values.touchCursor = TouchSettings().touch_cursor;
        values.twoFingerClick = TouchSettings().two_finger_click;
        values.touchHoldMs = TouchSettings().touch_hold_ms;
        values.cursorSpeed = TouchSettings().cursor_speed;
        values.bottomTheme = TouchSettings().bottom_theme;
        values.reduceMotion = TouchSettings().reduce_motion;
        values.saveCompatibility = EnhancementSettings().save_compatibility;
        values.suspendSave = true;
        values.interfaceSize = TouchSettings().hud_scale;
        values.mapFilter = WorldViewSettings().filter;
        QolSettings qol;
        values.autoOpenDoors = qol.auto_open_doors;
        values.walkWhenSneaking = qol.walk_when_sneaking;
        values.fastAmmoLoad = qol.fast_ammo_load;
        values.partyTradeFromMenu = qol.party_trade_from_menu;
        values.partyLootAndBarter = qol.party_loot_and_barter;
        UISettings ui;
        values.partyMemberExtraInfo = ui.party_member_extra_info;
        values.karmaChanges = ui.display_karma_changes;
        values.bonusDamage = ui.display_bonus_damage;
        values.quickSaves = kDefaultQuickSaves;
        return values;
    }

    // Lines for the confirmation of [values]' number of quick saves: quick
    // saves becoming permanent, the quick save button opening the save
    // screen; none - nothing to confirm.
    std::vector<std::string> quickSavesWarning(const Values& values)
    {
        std::vector<std::string> lines;
        int current = lsgQuickSaveCount();
        if (values.quickSaves == current) {
            return lines;
        }

        int over = lsgQuickSavesOverCount(values.quickSaves);
        char text[512];
        if (over > 0) {
            snprintf(text, sizeof(text), values.quickSaves == 0 ? muiText(kTextQuickSavesAll, "All quick saves (%d) become permanent and stay where they are in the list.") : muiText(kTextQuickSavesOldest, "The oldest quick saves (%d) become permanent: they stay where they are in the list but are no longer replaced by new ones."),
                over);
            lines.push_back(text);
        }
        if (values.quickSaves == 0 && current > 0) {
            lines.push_back(muiText(kTextQuickSavesButton, "The quick save button will open the save screen, like a manual save."));
        }
        return lines;
    }

    // Asks to apply [values] ([always] - even when nothing needs a warning,
    // leaving the screen); the quick saves' warning is in the question.
    bool confirmApply(const Values& values, bool always)
    {
        std::vector<std::string> lines = quickSavesWarning(values);
        if (lines.empty() && !always) {
            return true;
        }

        std::vector<const char*> body;
        for (const std::string& line : lines) {
            body.push_back(line.c_str());
        }
        return showDialogBox(muiText(kTextApplyTitle, "Apply the changes?"), body.empty() ? nullptr : body.data(), static_cast<int>(body.size()), 0, 0, COLOR_AMBER, nullptr, COLOR_AMBER, DIALOG_BOX_YES_NO) != 0;
    }

    // Sets [values] as the game's window's Done does, then this port's and
    // CE's settings; all written to fallout2.cfg. Asked first
    // (`confirmApply`).
    void applyValues(const Values& values)
    {
        // The saves rearranged first: the setting is written only when they
        // are (`lsgSetQuickSaveCount`).
        if (values.quickSaves != lsgQuickSaveCount() && !lsgSetQuickSaveCount(values.quickSaves)) {
            soundPlayFile("iisxxxx1");
            const char* body[] = { muiText(kTextQuickSavesFailed, "Could not rearrange the quick saves, their number stays.") };
            showDialogBox(muiText(kTextQuickSaves, "Quick saves"), body, 1, 0, 0, COLOR_AMBER, nullptr, COLOR_AMBER, 0);
        }

        settings.enhancements.combat_speed_all_animations = values.allAnimations;
        settings.enhancements.main_menu_continue = values.mainMenuContinue;
        settings.enhancements.worldmap_follow_party = values.worldmapFollow;
        settings.touch.map_tap_move = values.mapTapMove;
        settings.enhancements.tactical_view = values.tacticalView;
        settings.touch.dual_screen = values.dualScreen;
        settings.touch.dashboard_layout = values.dashboardLayout;
        settings.touch.screen_nav = values.screenNav;
        settings.touch.dialogue_layout = values.dialogueLayout;
        settings.touch.dialogue_option_size = values.dialogueOptionSize;
        settings.touch.barter_layout = values.barterLayout;
        settings.touch.dialogue_tap_skip = values.dialogueTapSkip;
        settings.touch.barter_confirm = values.barterConfirm;
        for (int index = 0; index < kPlaceRowCount; index++) {
            settings.touch.*kPlaceRows[index].field = values.place[index];
        }
        settings.touch.creation_layout = values.creationLayout;
        settings.touch.bottom_theme = values.bottomTheme;
        settings.touch.reduce_motion = values.reduceMotion;
        settings.touch.perf_mode = values.perfMode ? "saver" : "balanced";
        settings.touch.bottom_dim_seconds = values.bottomDimSeconds;
        settings.touch.bottom_text_size = values.bottomTextSize;
        settings.touch.colour_blind_safe = values.colourBlindSafe;
        settings.touch.top_scanlines = values.topScanlines;
        settings.touch.gamepad_bindings = gamepadBindingOverrides(values.bindings);
        settings.touch.pad_cursor = values.padCursor;
        settings.touch.pad_r3_hold_ms = values.padR3HoldMs;
        settings.touch.touch_cursor = values.touchCursor;
        settings.touch.two_finger_click = values.twoFingerClick;
        settings.touch.touch_hold_ms = values.touchHoldMs;
        settings.touch.cursor_speed = values.cursorSpeed;

        settings.enhancements.save_compatibility = values.saveCompatibility;
        settings.enhancements.auto_quicksave_on_suspend = values.suspendSave;
        settings.touch.hud_scale = values.interfaceSize;
        settings.world_view.filter = values.mapFilter;
        worldViewSetFilter(values.mapFilter);
        settings.qol.auto_open_doors = values.autoOpenDoors;
        settings.qol.walk_when_sneaking = values.walkWhenSneaking;
        settings.qol.fast_ammo_load = values.fastAmmoLoad;
        settings.qol.party_trade_from_menu = values.partyTradeFromMenu;
        settings.qol.party_loot_and_barter = values.partyLootAndBarter;
        settings.ui.party_member_extra_info = values.partyMemberExtraInfo;
        // Both read when shown (the karma message, the damage line), so they
        // apply at once.
        settings.ui.display_karma_changes = values.karmaChanges;
        settings.ui.display_bonus_damage = values.bonusDamage;

        // Writes the settings file too.
        preferencesApply(values.preferences);
    }

    enum class Section {
        Game,
        Combat,
        Sound,
        Display,
        Controls,
        // The game's files and saves (Android: the app's import screen):
        // actions, not settings - no apply or reset there.
        Files,
        // Version, notices, the source and the licenses.
        About,
        Count,
    };

    // What the "Game files" section's buttons do.
    enum class FilesAction {
        None,
        ReplaceGame,
        ImportSaves,
        ExportSaves,
        DeleteSaves,
        SetupGuide,
        HdPack,
    };

    // The section is there on Android (the app's import screen does the
    // work); elsewhere for automated tests only.
    bool gameFilesAvailable()
    {
#ifdef __ANDROID__
        return true;
#else
        return devAutotestIsEnabled();
#endif
    }

    // Opens the app's first-run setup guide (Android only).
    void openSetupGuide()
    {
#ifdef __ANDROID__
        JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
        jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
        if (env == nullptr || activity == nullptr) {
            return;
        }
        jclass activityClass = env->GetObjectClass(activity);
        jmethodID method = env->GetMethodID(activityClass, "openSetupGuide", "()V");
        if (method != nullptr) {
            env->CallVoidMethod(activity, method);
        }
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
        env->DeleteLocalRef(activityClass);
        env->DeleteLocalRef(activity);
#else
        debugPrint("setup guide\n");
#endif
    }

    // Opens the app's import screen ([mode]: ImportActivity's; null -
    // replacing the game, the app closes this game then: MainActivity).
    void openGameFiles(const char* mode)
    {
#ifdef __ANDROID__
        JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
        jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
        if (env == nullptr || activity == nullptr) {
            return;
        }
        jclass activityClass = env->GetObjectClass(activity);
        jmethodID method = env->GetMethodID(activityClass, "openGameFiles", "(Ljava/lang/String;)V");
        if (method != nullptr) {
            jstring value = mode != nullptr ? env->NewStringUTF(mode) : nullptr;
            env->CallVoidMethod(activity, method, value);
            if (value != nullptr) {
                env->DeleteLocalRef(value);
            }
        }
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
        env->DeleteLocalRef(activityClass);
        env->DeleteLocalRef(activity);
#else
        debugPrint("game files: %s\n", mode != nullptr ? mode : "replace game");
#endif
    }

    enum class RowKind {
        Header,
        Binding,
        Choice,
        Toggle,
        Slider,
    };

    // Where a setting comes from: the game's window, Fallout 2 CE, this port.
    enum class Origin {
        Game,
        Ce,
        Port,
    };

    // Sample played when a volume slider is let go.
    enum class Sample {
        None,
        SoundEffect,
        Speech,
    };

    // A setting on the screen: its value as a number (choice index, 0/1,
    // slider value) read from and written to `Values`.
    struct Row {
        Section section;
        RowKind kind;
        int textId;
        const char* fallback;
        Origin origin = Origin::Game;
        int noteId = -1;
        const char* noteFallback = nullptr;
        // Choice: labels (OPTIONS.MSG, or ce.msg with `optionsFromCe`).
        std::vector<int> options;
        bool optionsFromCe = false;
        // Slider range and its value as text.
        float minValue = 0.0f;
        float maxValue = 1.0f;
        std::function<std::string(float)> format;
        Sample sample = Sample::None;
        std::function<float(const Values&)> get;
        std::function<void(Values&, float)> set;
    };

    std::string percentText(float value, float minValue, float maxValue)
    {
        char text[16];
        snprintf(text, sizeof(text), "%d%%", static_cast<int>(std::lround((value - minValue) * 100.0f / (maxValue - minValue))));
        return text;
    }

    std::vector<Row> makeRows()
    {
        std::vector<Row> rows;

        auto choice = [&](Section section, int textId, const char* fallback, std::vector<int> options, int PreferenceValues::* field) {
            Row row { section, RowKind::Choice, textId, fallback };
            row.options = options;
            row.get = [field](const Values& values) { return static_cast<float>(values.preferences.*field); };
            row.set = [field](Values& values, float value) { values.preferences.*field = static_cast<int>(value); };
            rows.push_back(row);
        };

        // Off / on of the game's window (OPTIONS.MSG labels in that order).
        auto preferenceToggle = [&](Section section, int textId, const char* fallback, int PreferenceValues::* field) {
            Row row { section, RowKind::Toggle, textId, fallback };
            row.get = [field](const Values& values) { return static_cast<float>(values.preferences.*field); };
            row.set = [field](Values& values, float value) { values.preferences.*field = value != 0.0f ? 1 : 0; };
            rows.push_back(row);
        };

        auto toggle = [&](Section section, int textId, const char* fallback, Origin origin, bool Values::* field) {
            Row row { section, RowKind::Toggle, textId, fallback, origin };
            row.get = [field](const Values& values) { return values.*field ? 1.0f : 0.0f; };
            row.set = [field](Values& values, float value) { values.*field = value != 0.0f; };
            rows.push_back(row);
        };

        auto volume = [&](int textId, const char* fallback, int PreferenceValues::* field, Sample sample) {
            Row row { Section::Sound, RowKind::Slider, textId, fallback };
            row.minValue = 0.0f;
            row.maxValue = static_cast<float>(VOLUME_MAX);
            row.format = [](float value) { return percentText(value, 0.0f, static_cast<float>(VOLUME_MAX)); };
            row.sample = sample;
            row.get = [field](const Values& values) { return static_cast<float>(values.preferences.*field); };
            row.set = [field](Values& values, float value) { values.preferences.*field = static_cast<int>(std::lround(value)); };
            rows.push_back(row);
        };

        auto header = [&](Section section, int textId, const char* fallback) {
            rows.push_back({ section, RowKind::Header, textId, fallback });
        };

        // Game.
        choice(Section::Game, kTextGameDifficulty, "Game difficulty", { kMessageEasy, kMessageNormal, kMessageHard }, &PreferenceValues::gameDifficulty);
        choice(Section::Game, kTextViolenceLevel, "Violence level", { kMessageNone, kMessageMinimal, kMessageNormal, kMessageMaximumBlood }, &PreferenceValues::violenceLevel);
        choice(Section::Game, kTextRunning, "Running", { kMessageNormal, kMessageAlways }, &PreferenceValues::running);
        preferenceToggle(Section::Game, kTextSubtitles, "Subtitles", &PreferenceValues::subtitles);
        preferenceToggle(Section::Game, kTextLanguageFilter, "Language filter", &PreferenceValues::languageFilter);
        {
            // The window's knob: slow (6 s) at the left, faster (1 s) right.
            Row row { Section::Game, RowKind::Slider, kTextTextDelay, "Text delay" };
            row.minValue = 1.0f;
            row.maxValue = 6.0f;
            row.format = [](float value) {
                char text[32];
                snprintf(text, sizeof(text), "%.1f %s", 7.0f - value, muiText(kTextSeconds, "s"));
                return std::string(text);
            };
            row.get = [](const Values& values) { return static_cast<float>(7.0 - values.preferences.textBaseDelay); };
            row.set = [](Values& values, float value) { values.preferences.textBaseDelay = std::round((7.0 - value) * 10.0) / 10.0; };
            rows.push_back(row);
        }
        header(Section::Game, kTextConvenience, "Convenience");
        {
            Row row { Section::Game, RowKind::Toggle, kTextMainMenuContinue, "Continue in the main menu", Origin::Port, kTextMainMenuContinueNote, "Loads the save made last" };
            row.get = [](const Values& values) { return values.mainMenuContinue ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.mainMenuContinue = value != 0.0f; };
            rows.push_back(row);
        }
        {
            Row row { Section::Game, RowKind::Toggle, kTextSaveCompatibility, "Save compatibility", Origin::Port, kTextSaveCompatibilityNote, "Marks saves made with other game files or mods" };
            row.get = [](const Values& values) { return values.saveCompatibility ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.saveCompatibility = value != 0.0f; };
            rows.push_back(row);
        }
        {
            // sfall's AutoQuickSave pages: 0-10 of 10 slots.
            Row row { Section::Game, RowKind::Slider, kTextQuickSaves, "Quick saves", Origin::Ce, kTextQuickSavesNote, "The oldest are replaced by new ones. Of 1000 places the rest are for manual saves" };
            row.minValue = 0.0f;
            row.maxValue = 100.0f;
            row.format = [](float value) {
                int count = static_cast<int>(std::lround(value));
                return count == 0 ? std::string(muiText(kTextQuickSavesOff, "Off")) : std::to_string(count);
            };
            row.get = [](const Values& values) { return static_cast<float>(values.quickSaves); };
            row.set = [](Values& values, float value) { values.quickSaves = static_cast<int>(std::lround(value / 10.0f)) * 10; };
            rows.push_back(row);
        }
        toggle(Section::Game, 1060, "Quicksave on suspend", Origin::Port, &Values::suspendSave);
        toggle(Section::Game, kTextAutoOpenDoors, "Open unlocked doors on the way", Origin::Ce, &Values::autoOpenDoors);
        toggle(Section::Game, kTextWalkWhenSneaking, "Walk instead of leaving sneak", Origin::Ce, &Values::walkWhenSneaking);
        toggle(Section::Game, kTextFastAmmoLoad, "Fast ammo loading", Origin::Ce, &Values::fastAmmoLoad);
        {
            Row row { Section::Game, RowKind::Toggle, kTextKarmaChanges, "Karma change messages", Origin::Ce, kTextKarmaChangesNote, "In the log: \"You gained 5 karma.\"" };
            row.get = [](const Values& values) { return values.karmaChanges ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.karmaChanges = value != 0.0f; };
            rows.push_back(row);
        }
        header(Section::Controls, 1141, "Map button bindings");
        header(Section::Controls, 1158, "Right-stick mode overrides A / B / R3");
        for (int button = 0; button < gamepadButtonCount(); ++button) {
            Row row { Section::Controls, RowKind::Binding, 1142 + button, gamepadButtonLabel(button), Origin::Port };
            row.get = [button](const Values& v) { return float(v.bindings[button]); };
            row.set = [button](Values& v, float value) { v.bindings[button] = int(value); };
            rows.push_back(row);
        }

        header(Section::Controls, 1125, "Mouse controls");
        toggle(Section::Controls, 1126, "Right-stick cursor (R3 / A click, B right click)", Origin::Port, &Values::padCursor);
        toggle(Section::Controls, 1127, "Cursor at the finger", Origin::Port, &Values::touchCursor);
        toggle(Section::Controls, 1128, "Two-finger tap right clicks", Origin::Port, &Values::twoFingerClick);
        {
            Row row { Section::Controls, RowKind::Slider, 1129, "Cursor speed (%)", Origin::Port };
            row.minValue = 25;
            row.maxValue = 300;
            row.get = [](const Values& v) { return float(v.cursorSpeed); };
            row.set = [](Values& v, float n) { v.cursorSpeed = int(std::lround(n / 5.0f)) * 5; };
            row.format = [](float n) { return std::to_string(int(std::lround(n / 5.0f)) * 5); };
            rows.push_back(row);
        }
        {
            Row row { Section::Controls, RowKind::Slider, 1130, "Touch & hold right clicks after (ms, 0: system)", Origin::Port };
            row.minValue = 0;
            row.maxValue = 1000;
            row.get = [](const Values& v) { return float(v.touchHoldMs); };
            row.set = [](Values& v, float n) { v.touchHoldMs = int(std::lround(n / 50.0f)) * 50; };
            row.format = [](float n) { return std::to_string(int(std::lround(n / 50.0f)) * 50); };
            rows.push_back(row);
        }
        {
            Row row { Section::Controls, RowKind::Slider, 1131, "Hold R3 to right click after (ms)", Origin::Port };
            row.minValue = 200;
            row.maxValue = 1000;
            row.get = [](const Values& v) { return float(v.padR3HoldMs); };
            row.set = [](Values& v, float n) { v.padR3HoldMs = int(std::lround(n / 50.0f)) * 50; };
            row.format = [](float n) { return std::to_string(int(std::lround(n / 50.0f)) * 50); };
            rows.push_back(row);
        }
        header(Section::Game, kTextPartyMembers, "Party members");
        toggle(Section::Game, kTextPartyTradeFromMenu, "Trade from the action menu", Origin::Ce, &Values::partyTradeFromMenu);
        toggle(Section::Game, kTextPartyLootAndBarter, "Their items when looting and bartering", Origin::Ce, &Values::partyLootAndBarter);
        toggle(Section::Game, kTextPartyMemberExtraInfo, "Level, AC and addictions in control", Origin::Ce, &Values::partyMemberExtraInfo);

        // Combat.
        choice(Section::Combat, kTextCombatDifficulty, "Combat difficulty", { kMessageWimpy, kMessageNormal, kMessageRough }, &PreferenceValues::combatDifficulty);
        {
            Row row { Section::Combat, RowKind::Slider, kTextCombatSpeed, "Combat speed" };
            row.minValue = 0.0f;
            row.maxValue = 50.0f;
            row.format = [](float value) { return percentText(value, 0.0f, 50.0f); };
            row.get = [](const Values& values) { return static_cast<float>(values.preferences.combatSpeed); };
            row.set = [](Values& values, float value) { values.preferences.combatSpeed = static_cast<int>(std::lround(value)); };
            rows.push_back(row);
        }
        preferenceToggle(Section::Combat, kTextPlayerSpeedup, "Player speedup", &PreferenceValues::playerSpeedup);
        {
            Row row { Section::Combat, RowKind::Toggle, kTextAllAnimations, "All combat animations faster", Origin::Port, kTextAllAnimationsNote, "Running, attacks, hits and their sounds, up to 2x" };
            row.get = [](const Values& values) { return values.allAnimations ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.allAnimations = value != 0.0f; };
            rows.push_back(row);
        }
        {
            Row row { Section::Combat, RowKind::Toggle, kTextTacticalView, "Tactical view", Origin::Port, kTextTacticalViewNote, "Combat button: see-through figures, tiles and where you can walk" };
            row.get = [](const Values& values) { return values.tacticalView ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.tacticalView = value != 0.0f; };
            rows.push_back(row);
        }
        preferenceToggle(Section::Combat, kTextCombatLooks, "Combat looks", &PreferenceValues::combatLooks);
        choice(Section::Combat, kTextCombatMessages, "Combat messages", { kMessageVerbose, kMessageBrief }, &PreferenceValues::combatMessages);
        preferenceToggle(Section::Combat, kTextCombatTaunts, "Combat taunts", &PreferenceValues::combatTaunts);
        choice(Section::Combat, kTextTargetHighlight, "Target highlight", { kMessageOff, kMessageOn, kMessageTargetingOnly }, &PreferenceValues::targetHighlight);
        {
            Row row { Section::Combat, RowKind::Toggle, kTextBonusDamage, "Bonus damage in the stats", Origin::Ce, kTextBonusDamageNote, "Weapon damage with the bonus damage perks" };
            row.get = [](const Values& values) { return values.bonusDamage ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.bonusDamage = value != 0.0f; };
            rows.push_back(row);
        }

        // Sound.
        volume(kTextMasterVolume, "Master volume", &PreferenceValues::masterVolume, Sample::SoundEffect);
        volume(kTextMusicVolume, "Music and movies", &PreferenceValues::musicVolume, Sample::None);
        volume(kTextSoundEffectsVolume, "Sound effects", &PreferenceValues::soundEffectsVolume, Sample::SoundEffect);
        volume(kTextSpeechVolume, "Speech", &PreferenceValues::speechVolume, Sample::Speech);

        // Display.
        toggle(Section::Display, 1083, "Colour-blind safe palette", Origin::Port, &Values::colourBlindSafe);
        toggle(Section::Display, 1084, "Top screen CRT scanlines", Origin::Port, &Values::topScanlines);
        {
            Row row { Section::Display, RowKind::Choice, 1080, "Performance mode", Origin::Port };
            row.options = { 1085, 1086 };
            row.optionsFromCe = true;
            row.minValue = 0;
            row.maxValue = 1;
            row.get = [](const Values& v) { return float(v.perfMode); };
            row.set = [](Values& v, float n) { v.perfMode = int(std::lround(n)); };
            row.format = [](float n) { return std::to_string(int(std::lround(n))); };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Slider, 1081, "Dim bottom after seconds (0: never)", Origin::Port };
            row.minValue = 0;
            row.maxValue = 600;
            row.get = [](const Values& v) { return float(v.bottomDimSeconds); };
            row.set = [](Values& v, float n) { v.bottomDimSeconds = int(std::lround(n)); };
            row.format = [](float n) { return std::to_string(int(std::lround(n))); };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Slider, 1082, "Bottom text size (%)", Origin::Port };
            row.minValue = 100;
            row.maxValue = 130;
            row.get = [](const Values& v) { return float(v.bottomTextSize); };
            row.set = [](Values& v, float n) { v.bottomTextSize = int(std::lround(n)); };
            row.format = [](float n) { return std::to_string(int(std::lround(n))); };
            rows.push_back(row);
        }

        {
            Row row { Section::Display, RowKind::Slider, kTextBrightness, "Brightness" };
            row.minValue = 1.0f;
            row.maxValue = 1.17999267578125f;
            row.format = [](float value) { return percentText(value, 1.0f, 1.17999267578125f); };
            row.get = [](const Values& values) { return static_cast<float>(values.preferences.brightness); };
            row.set = [](Values& values, float value) { values.preferences.brightness = value; };
            rows.push_back(row);
        }
        preferenceToggle(Section::Display, kTextItemHighlight, "Item highlight", &PreferenceValues::itemHighlight);
        {
            Row row { Section::Display, RowKind::Slider, kTextInterfaceSize, "Interface size", Origin::Port };
            row.minValue = static_cast<float>(kInterfaceSizeMin);
            row.maxValue = static_cast<float>(kInterfaceSizeMax);
            row.format = [](float value) {
                char text[16];
                snprintf(text, sizeof(text), "%d%%", static_cast<int>(std::lround(value)));
                return std::string(text);
            };
            row.get = [](const Values& values) { return static_cast<float>(values.interfaceSize); };
            row.set = [](Values& values, float value) { values.interfaceSize = static_cast<int>(std::lround(value / 5.0f) * 5); };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Toggle, kTextDualScreen, "Dual screen", Origin::Port, kTextDualScreenNote, "On two-screen devices: the HUD, map and game screens on the bottom screen, the world on top" };
            row.get = [](const Values& values) { return values.dualScreen ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.dualScreen = value != 0.0f; };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Choice, kTextDashboardLayout, "Bottom screen layout", Origin::Port };
            row.options = { 921, 922, 923 };
            row.optionsFromCe = true;
            row.get = [](const Values& values) { return static_cast<float>(values.dashboardLayout); };
            row.set = [](Values& values, float value) { values.dashboardLayout = static_cast<int>(value); };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Choice, kTextScreenNav, "Screen navigation", Origin::Port };
            row.options = { 925, 926, 927 };
            row.optionsFromCe = true;
            row.get = [](const Values& values) { return static_cast<float>(values.screenNav); };
            row.set = [](Values& values, float value) { values.screenNav = static_cast<int>(value); };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Choice, kTextDialogueLayout, "Dialogue layout", Origin::Port };
            row.options = { 941, 942, 943 };
            row.optionsFromCe = true;
            row.get = [](const Values& values) { return static_cast<float>(values.dialogueLayout); };
            row.set = [](Values& values, float value) { values.dialogueLayout = static_cast<int>(value); };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Choice, kTextDialogueOptionSize, "Dialogue option size", Origin::Port };
            row.options = { 945, 946 };
            row.optionsFromCe = true;
            row.get = [](const Values& values) { return static_cast<float>(values.dialogueOptionSize); };
            row.set = [](Values& values, float value) { values.dialogueOptionSize = static_cast<int>(value); };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Choice, kTextBarterLayout, "Barter layout", Origin::Port };
            row.options = { 948, 949 };
            row.optionsFromCe = true;
            row.get = [](const Values& values) { return static_cast<float>(values.barterLayout); };
            row.set = [](Values& values, float value) { values.barterLayout = static_cast<int>(value); };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Toggle, kTextDialogueTapSkip, "Tap the reply to skip it", Origin::Port };
            row.get = [](const Values& values) { return values.dialogueTapSkip ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.dialogueTapSkip = value != 0.0f; };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Toggle, kTextBarterConfirm, "Confirm lossy trades", Origin::Port };
            row.get = [](const Values& values) { return values.barterConfirm ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.barterConfirm = value != 0.0f; };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Choice, kTextBottomTheme, "Bottom screen theme", Origin::Port };
            row.options = { 961, 962, 963 };
            row.optionsFromCe = true;
            row.get = [](const Values& values) { return static_cast<float>(values.bottomTheme); };
            row.set = [](Values& values, float value) { values.bottomTheme = static_cast<int>(value); };
            rows.push_back(row);
        }
        {
            Row motion { Section::Display, RowKind::Toggle, 964, "Reduce motion", Origin::Port };
            motion.get = [](const Values& v) { return v.reduceMotion ? 1.0f : 0.0f; };
            motion.set = [](Values& v, float x) { v.reduceMotion = x != 0; };
            rows.push_back(motion);
            Row row { Section::Display, RowKind::Toggle, 1040, "Tap maps to walk or travel", Origin::Port };
            row.get = [](const Values& values) { return values.mapTapMove ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.mapTapMove = value != 0.0f; };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Toggle, kTextWorldmapFollow, "Camera follows the party on the world map", Origin::Port, kTextWorldmapFollowNote, "Moving the map pauses it until the next destination" };
            row.get = [](const Values& values) { return values.worldmapFollow ? 1.0f : 0.0f; };
            row.set = [](Values& values, float value) { values.worldmapFollow = value != 0.0f; };
            rows.push_back(row);
        }
        {
            Row row { Section::Display, RowKind::Choice, kTextMapFilter, "Map smoothing", Origin::Port };
            row.options = { kTextFilterNearest, kTextFilterLinear, kTextFilterSharp };
            row.optionsFromCe = true;
            row.get = [](const Values& values) { return static_cast<float>(values.mapFilter); };
            row.set = [](Values& values, float value) { values.mapFilter = static_cast<int>(value); };
            rows.push_back(row);
        }
        // Last in the section: a header groups the rows after it.
        // Which screen each game screen opens on while dual screen is on.
        header(Section::Display, kTextScreenPlacement, "Screen placement");
        for (int index = 0; index < kPlaceRowCount; index++) {
            Row row { Section::Display, RowKind::Choice, kPlaceRows[index].textId, kPlaceRows[index].fallback, Origin::Port };
            row.options = { kTextPlaceBottom, kTextPlaceTop };
            row.optionsFromCe = true;
            row.get = [index](const Values& values) { return static_cast<float>(values.place[index]); };
            row.set = [index](Values& values, float value) { values.place[index] = static_cast<int>(value); };
            rows.push_back(row);

            // Right under the character creation row: how creation uses both screens.
            if (kPlaceRows[index].field == &TouchSettings::place_creation) {
                Row layout { Section::Display, RowKind::Choice, kTextCreationLayout, "Character creation layout", Origin::Port };
                layout.options = { kTextCreationEditorTop, kTextCreationSheetTop };
                layout.optionsFromCe = true;
                layout.get = [](const Values& values) { return static_cast<float>(values.creationLayout); };
                layout.set = [](Values& values, float value) { values.creationLayout = static_cast<int>(value); };
                rows.push_back(layout);
            }
        }

        return rows;
    }

    // Settings: sections at the left, the section's settings to their right
    // with their origin (port, CE), Reset all and Apply under them, Back at
    // the right edge. Changes are kept until Apply (volumes and brightness
    // heard and seen meanwhile); Back with changes asks to apply them.
    class PreferencesScreen : public MuiScreen {
    public:
        explicit PreferencesScreen(bool inGame);
        ~PreferencesScreen() override;

        // In a game: where its placement setting put it when it opened, so
        // applying a new placement moves it the next time it opens.
        MuiSurface surface() override { return inGame ? muiPlacedSurface(this) : MuiSurface::Top; }
        bool gamePlacement(MuiGameScreen* which) override
        {
            *which = MuiGameScreen::Preferences;
            return inGame;
        }
        bool coversScreen() override { return true; }
        void build(MuiContext& ui) override;
        void back() override;

        void runPending();

    private:
        std::vector<Row> rows;
        Values applied;
        Values edited;
        // Opened from the game, not the main menu: there's a map to preview.
        bool inGame;
        Section section = Section::Game;
        bool resetScroll = true;
        // The about section's lines, wrapped for [aboutWidth].
        struct AboutLine {
            std::u32string text;
            float size;
            bool heading;
        };
        std::vector<AboutLine> aboutLines;
        float aboutWidth = -1.0f;

        MessageList optionsMessages;
        bool optionsLoaded = false;

        // A volume slider held last frame (its sample plays when let go).
        int heldSlider = -1;

        // Map preview of the display section (brightness).
        std::vector<unsigned char> preview;
        int previewWidth = 0;
        int previewHeight = 0;
        bool previewValid = false;
        unsigned int previewVersion = 0;

        bool pendingReset = false;
        bool pendingApply = false;
        bool pendingBack = false;
        FilesAction pendingFiles = FilesAction::None;

        std::u32string optionLabel(const Row& row, int index);
        float choiceNeeded(MuiContext& ui, const Row& row);
        float choiceLabelMin(MuiContext& ui, const Row& row, float width);
        float rowHeightOf(MuiContext& ui, const Row& row, float width);
        bool changed(const Row& row) const;
        bool anyChanged() const;
        void previewChanges(const Values& before);
        void capturePreview();

        void buildRows(MuiContext& ui, const MuiRect& rect);
        void buildFiles(MuiContext& ui, const MuiRect& rect);
        void buildAbout(MuiContext& ui, const MuiRect& rect);
        void runFilesAction(FilesAction action);
        void buildRow(MuiContext& ui, size_t index, const MuiRect& rect);
    };

    PreferencesScreen::PreferencesScreen(bool inGame)
        : inGame(inGame)
    {
        modal = true;
        rows = makeRows();
        applied = currentValues();
        edited = applied;

        if (messageListInit(&optionsMessages)) {
            char path[COMPAT_MAX_PATH];
            snprintf(path, sizeof(path), "%s%s", asc_5186C8, "options.msg");
            optionsLoaded = messageListLoad(&optionsMessages, path);
        }

        capturePreview();
    }

    PreferencesScreen::~PreferencesScreen()
    {
        Values before = edited;
        edited = applied;
        previewChanges(before);
        messageListFree(&optionsMessages);
    }

    // The strips' options come from several message files, some in capitals:
    // one case for all ("MAP FIRST" -> "Map first").
    static std::u32string optionCase(std::u32string text)
    {
        bool hasLower = false;
        bool hasUpper = false;
        for (char32_t ch : text) {
            hasLower = hasLower || (ch >= U'a' && ch <= U'z');
            hasUpper = hasUpper || (ch >= U'A' && ch <= U'Z');
        }
        if (hasLower || !hasUpper) {
            return text;
        }
        bool first = true;
        for (char32_t& ch : text) {
            if (ch >= U'A' && ch <= U'Z') {
                ch = first ? ch : ch - U'A' + U'a';
                first = false;
            }
        }
        return text;
    }

    // What a choice's strip needs at the standard size, and what its label
    // needs at least; when both don't fit side by side the strip goes below.
    float PreferencesScreen::choiceNeeded(MuiContext& ui, const Row& row)
    {
        std::vector<std::u32string> options;
        for (size_t option = 0; option < row.options.size(); option++) {
            options.push_back(optionLabel(row, static_cast<int>(option)));
        }
        return ui.segmentedWidth(options);
    }

    float PreferencesScreen::choiceLabelMin(MuiContext& ui, const Row& row, float width)
    {
        float badgeRoom = row.origin == Origin::Port ? ui.dp(40.0f) : row.origin == Origin::Ce ? ui.dp(28.0f)
                                                                                               : 0.0f;
        return std::min(muiTextWidth(muiDecodeGameText(muiText(row.textId, row.fallback)), ui.dp(13.0f)) + badgeRoom + ui.dp(20.0f), width * 0.4f);
    }

    float PreferencesScreen::rowHeightOf(MuiContext& ui, const Row& row, float width)
    {
        if (row.kind == RowKind::Header) {
            return ui.dp(30.0f);
        }
        if (row.kind == RowKind::Choice && choiceNeeded(ui, row) > width - choiceLabelMin(ui, row, width) - ui.dp(12.0f)) {
            return ui.dp(88.0f);
        }
        return ui.dp(50.0f);
    }

    std::u32string PreferencesScreen::optionLabel(const Row& row, int index)
    {
        int id = row.options[index];
        if (row.optionsFromCe) {
            static const char* const kFallbacks[] = { "Pixels", "Smooth", "Sharp" };
            static const char* const kDashboardFallbacks[] = { "Classic", "Map first", "Two columns" };
            static const char* const kNavFallbacks[] = { "Rail", "Slim rail", "Top bar" };
            static const char* const kDialogueFallbacks[] = { "Top", "Split", "Split, mirrored" };
            static const char* const kSizeFallbacks[] = { "Normal", "Large" };
            static const char* const kBarterFallbacks[] = { "Top", "Bottom" };
            static const char* const kThemeFallbacks[] = { "Fallout", "Classic", "Pip-Boy 2000" };
            bool placement = id == kTextPlaceBottom || id == kTextPlaceTop;
            bool creationLayout = id == kTextCreationEditorTop || id == kTextCreationSheetTop;
            const char* fallback = placement            ? muiPlacementChoiceName(id == kTextPlaceTop ? 1 : 0)
                : creationLayout                        ? (id == kTextCreationSheetTop ? "Sheet on top" : "Editor on top")
                : row.textId == 1080                    ? (index == 0 ? "Balanced (60)" : "Saver (30)")
                : row.textId == kTextDashboardLayout    ? kDashboardFallbacks[index]
                : row.textId == kTextScreenNav          ? kNavFallbacks[index]
                : row.textId == kTextDialogueLayout     ? kDialogueFallbacks[index]
                : row.textId == kTextDialogueOptionSize ? kSizeFallbacks[index]
                : row.textId == kTextBarterLayout       ? kBarterFallbacks[index]
                : row.textId == kTextBottomTheme        ? kThemeFallbacks[index]
                                                        : kFallbacks[std::min(index, 2)];
            return optionCase(muiDecodeGameText(muiText(id, fallback)));
        }

        MessageListItem item;
        item.num = id;
        if (optionsLoaded && messageListGetItem(&optionsMessages, &item)) {
            return optionCase(muiDecodeGameText(item.text));
        }
        return U"?";
    }

    bool PreferencesScreen::changed(const Row& row) const
    {
        return row.kind != RowKind::Header && row.get(edited) != row.get(applied);
    }

    bool PreferencesScreen::anyChanged() const
    {
        for (const Row& row : rows) {
            if (changed(row)) {
                return true;
            }
        }
        return false;
    }

    // Volumes and brightness are heard and seen while they change.
    void PreferencesScreen::previewChanges(const Values& before)
    {
        settings.touch.dashboard_layout = edited.dashboardLayout;
        settings.touch.screen_nav = edited.screenNav;
        settings.touch.dialogue_layout = edited.dialogueLayout;
        settings.touch.bottom_theme = edited.bottomTheme;
        settings.touch.reduce_motion = edited.reduceMotion;
        settings.touch.perf_mode = edited.perfMode ? "saver" : "balanced";
        settings.touch.bottom_dim_seconds = edited.bottomDimSeconds;
        settings.touch.bottom_text_size = edited.bottomTextSize;
        settings.touch.colour_blind_safe = edited.colourBlindSafe;
        settings.touch.top_scanlines = edited.topScanlines;
        settings.touch.cursor_speed = edited.cursorSpeed;

        const PreferenceValues& a = before.preferences;
        const PreferenceValues& b = edited.preferences;
        if (a.masterVolume != b.masterVolume || a.musicVolume != b.musicVolume
            || a.soundEffectsVolume != b.soundEffectsVolume || a.speechVolume != b.speechVolume
            || a.brightness != b.brightness) {
            preferencesPreview(b);
            if (a.brightness != b.brightness) {
                capturePreview();
            }
        }
    }

    void PreferencesScreen::capturePreview()
    {
        previewValid = inGame && worldViewCaptureView(&preview, &previewWidth, &previewHeight, 480);
        previewVersion++;
    }

    void PreferencesScreen::back()
    {
        if (anyChanged()) {
            pendingBack = true;
        } else {
            finished = true;
        }
    }

    void PreferencesScreen::build(MuiContext& ui)
    {
        const MuiTheme& theme = muiTheme();
        muiSkinBackdrop(ui, ui.screenRect());

        MuiRect content;
        MuiRect rail;
        muiDialogLayout(ui, &content, &rail);

        if (muiGameScreenTabs(ui, rail, "prefs", MuiGameScreenTab::None, false) == MuiGameScreenTab::Back) {
            back();
        }

        float gap = ui.dp(8.0f);
        float listWidth = std::max(ui.dp(130.0f), content.w * 0.22f);
        MuiRect list = { content.x, content.y, listWidth, content.h };
        MuiRect panel = { list.right() + gap, content.y, content.right() - list.right() - gap, content.h };

        // Sections, a dot where something changed.
        static const struct {
            int textId;
            const char* fallback;
        } kSections[] = {
            { kTextSectionGame, "Game" },
            { kTextSectionCombat, "Combat" },
            { kTextSectionSound, "Sound" },
            { kTextSectionDisplay, "Display" },
            { 1140, "Controls" },
        };
        std::vector<std::u32string> labels;
        std::vector<Section> shown;
        for (const auto& entry : kSections) {
            labels.push_back(muiDecodeGameText(muiText(entry.textId, entry.fallback)));
            shown.push_back(static_cast<Section>(shown.size()));
        }
        if (gameFilesAvailable()) {
            labels.push_back(muiDecodeGameText(muiText(kTextSectionFiles, "Game files")));
            shown.push_back(Section::Files);
        }
        labels.push_back(muiDecodeGameText(muiText(kTextSectionAbout, "About")));
        shown.push_back(Section::About);

        std::vector<bool> marked(shown.size(), false);
        for (const Row& row : rows) {
            if (changed(row)) {
                marked[static_cast<size_t>(row.section)] = true;
            }
        }

        muiSkinWell(ui, list);
        int current = static_cast<int>(std::find(shown.begin(), shown.end(), section) - shown.begin());
        int chosen = muiSectionList(ui, "prefs.sections", list, labels, current, marked);
        if (chosen != current && chosen >= 0 && chosen < static_cast<int>(shown.size())) {
            section = shown[chosen];
            resetScroll = true;
            if (section == Section::Display) {
                capturePreview();
            }
        }

        // Settings over the buttons.
        muiSkinWell(ui, panel);
        muiStrokeRoundRect(panel, ui.dp(7.0f), ui.dp(1.0f), theme.panelBorder);
        MuiRect inner = panel.inset(ui.dp(8.0f));
        if (section == Section::Files) {
            buildFiles(ui, inner);
            return;
        }
        if (section == Section::About) {
            buildAbout(ui, inner);
            return;
        }
        float buttonHeight = ui.dp(40.0f);
        MuiRect buttons = { inner.x, inner.bottom() - buttonHeight, inner.w, buttonHeight };
        MuiRect rowsRect = { inner.x, inner.y, inner.w, buttons.y - gap - inner.y };
        buildRows(ui, rowsRect);

        float buttonGap = ui.dp(8.0f);
        MuiRect reset = { buttons.x, buttons.y, (buttons.w - buttonGap) / 2.0f, buttons.h };
        MuiRect apply = { reset.right() + buttonGap, buttons.y, reset.w, buttons.h };
        if (ui.button("prefs.reset", reset, muiDecodeGameText((section == Section::Controls ? muiText(1159, "Reset controls") : muiText(kTextResetAll, "Reset all"))))) {
            pendingReset = true;
        }

        bool dirty = anyChanged();
        if (ui.button("prefs.apply", apply, muiDecodeGameText(muiText(kTextApply, "Apply")), dirty ? MuiButtonStyle::Primary : MuiButtonStyle::Normal) && dirty) {
            _gsound_red_butt_press(-1, 0);
            pendingApply = true;
        }
    }

    // The game's files and saves, laid out as the settings' rows: what is
    // installed as a header, then each action - its name and what it does at
    // the left, its button at the right.
    // What this build is, that it isn't official, where its source is, and
    // the licenses in full (scrolling).
    void PreferencesScreen::buildAbout(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();

        float buttonHeight = ui.dp(40.0f);
        MuiRect button = { rect.x, rect.bottom() - buttonHeight, rect.w, buttonHeight };
        MuiRect text = { rect.x, rect.y, rect.w, button.y - ui.dp(8.0f) - rect.y };
        float textWidth = text.w - ui.dp(8.0f);

        if (aboutWidth != textWidth) {
            aboutWidth = textWidth;
            aboutLines.clear();
            auto add = [&](const std::u32string& value, float size, bool heading) {
                for (const std::u32string& line : muiWrapText(value, textWidth, size)) {
                    aboutLines.push_back({ line, size, heading });
                }
            };
            auto gap = [&]() { aboutLines.push_back({ U"", ui.dp(6.0f), false }); };

            char version[160];
            snprintf(version, sizeof(version), muiText(kTextAboutVersion, "Version %s, build %s"), FALLOUT_APP_VERSION, _BUILD_HASH);
            add(U"Fallout 2 CE", ui.dp(16.0f), true);
            add(muiDecodeGameText(version), ui.dp(11.0f), false);
            gap();
            add(muiDecodeGameText(muiText(kTextAboutNotice, "An unofficial mobile version of Fallout 2 Community Edition: CE's engine changed for touch screens. Not affiliated with Bethesda Softworks, ZeniMax or Interplay. Needs your own copy of Fallout 2.")), ui.dp(12.0f), false);
            gap();
            add(muiDecodeGameText(muiText(kTextAboutSource, "Source and changes:")) + U" " + muiDecodeUtf8(kSourceUrl), ui.dp(12.0f), false);
            gap();
            add(muiDecodeGameText(muiText(kTextAboutLicenses, "Licenses")), ui.dp(14.0f), true);

            // As written (their lines are short), long ones wrapped.
            for (const LicenseFile& license : kLicenseFiles) {
                gap();
                add(muiDecodeUtf8(license.title), ui.dp(12.0f), true);
                File* stream = fileOpen(license.path, "rb");
                if (stream == nullptr) {
                    continue;
                }
                std::string contents(std::max(fileGetSize(stream), 0), '\0');
                contents.resize(fileRead(&contents[0], 1, contents.size(), stream));
                fileClose(stream);

                size_t start = 0;
                while (start <= contents.size()) {
                    size_t end = contents.find('\n', start);
                    if (end == std::string::npos) {
                        end = contents.size();
                    }
                    std::string line = contents.substr(start, end - start);
                    if (!line.empty() && line.back() == '\r') {
                        line.pop_back();
                    }
                    if (line.empty()) {
                        aboutLines.push_back({ U"", ui.dp(10.0f), false });
                    } else {
                        add(muiDecodeUtf8(line.c_str()), ui.dp(10.0f), false);
                    }
                    start = end + 1;
                }
            }
        }

        float height = 0.0f;
        for (const AboutLine& line : aboutLines) {
            height += line.size * 1.35f;
        }

        if (resetScroll) {
            ui.setScroll("prefs.about", 0.0f);
            resetScroll = false;
        }
        float offset = ui.scroll("prefs.about", text, height);
        muiPushClip(text);
        float y = text.y - offset;
        for (const AboutLine& line : aboutLines) {
            float lineHeight = line.size * 1.35f;
            if (y + lineHeight >= text.y && y <= text.bottom() && !line.text.empty()) {
                muiDrawTextAligned(line.text, { text.x + ui.dp(4.0f), y, textWidth, lineHeight }, line.size, line.heading ? theme.text : theme.textDim, MuiAlign::Start, MuiAlign::Center);
            }
            y += lineHeight;
        }
        muiPopClip();

        if (ui.button("prefs.about.source", button, muiDecodeGameText(muiText(kTextAboutOpen, "Open the source page")))) {
            SDL_OpenURL(kSourceUrl);
        }
    }

    void PreferencesScreen::buildFiles(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();

        int mods = 0;
        for (const XBase* base = xbaseGetFirst(); base != nullptr; base = base->next) {
            if (base->isDbase && compat_strnicmp(base->path, "mods", 4) == 0 && (base->path[4] == '\\' || base->path[4] == '/')) {
                mods++;
            }
        }
        int saves = static_cast<int>(lsgAllSaveDatPaths().size());
        char installed[128];
        snprintf(installed, sizeof(installed), muiText(kTextFilesInstalled, "Mods: %d - saves: %d"), mods, saves);

        struct Action {
            FilesAction action;
            const char* id;
            int textId;
            const char* fallback;
            int noteId;
            const char* noteFallback;
            int buttonId;
            const char* buttonFallback;
        };
        static const Action kActions[] = {
            { FilesAction::ReplaceGame, "prefs.files.replace", kTextReplaceGame, "Replace game", kTextReplaceGameNote, "New build or new mods; saves and settings stay", kTextReplaceButton, "Replace" },
            { FilesAction::ImportSaves, "prefs.files.import", kTextImportSaves, "Import saves", kTextImportSavesNote, "From a folder or an archive: add or replace all", kTextImportButton, "Import" },
            { FilesAction::ExportSaves, "prefs.files.export", kTextExportSaves, "Export saves", kTextExportSavesNote, "All saves in one archive", kTextExportButton, "Export" },
            { FilesAction::SetupGuide, "prefs.files.guide", kTextSetupGuide, "Setup guide", kTextSetupGuideNote, "Game files, layout, theme and controls, step by step", kTextSetupGuideButton, "Open" },
            { FilesAction::HdPack, "prefs.files.hdpack", kTextHdPack, "HD pack", kTextHdPackNote, "Install or remove the HD art, HD and lighting settings", kTextHdPackButton, "Open" },
            { FilesAction::DeleteSaves, "prefs.files.delete", kTextDeleteSaves, "Delete all saves", kTextDeleteSavesNote, "Export them first if they may be needed", kTextDeleteButton, "Delete" },
        };
        constexpr int kActionCount = sizeof(kActions) / sizeof(kActions[0]);

        // As the settings' rows (buildRows, buildRow).
        float rowHeight = ui.dp(50.0f);
        float headerHeight = ui.dp(30.0f);
        if (resetScroll) {
            ui.setScroll("prefs.files.rows", 0.0f);
            resetScroll = false;
        }
        float offset = ui.scroll("prefs.files.rows", rect, headerHeight + rowHeight * kActionCount);
        muiPushClip(rect);

        float y = rect.y - offset;
        muiDrawTextAligned(muiDecodeGameText(installed), { rect.x + ui.dp(4.0f), y + ui.dp(8.0f), rect.w, headerHeight - ui.dp(8.0f) }, ui.dp(12.0f), theme.textDim, MuiAlign::Start, MuiAlign::Center);
        y += headerHeight;

        for (const Action& action : kActions) {
            MuiRect row = { rect.x, y, rect.w, rowHeight };
            y += rowHeight;
            muiFillRect({ row.x, row.bottom() - ui.dp(1.0f), row.w, ui.dp(1.0f) }, kRowLine);

            MuiRect button = { row.right() - ui.dp(130.0f), row.y + ui.dp(9.0f), ui.dp(130.0f), row.h - ui.dp(18.0f) };
            float x = row.x + ui.dp(4.0f);
            float labelWidth = button.x - x - ui.dp(12.0f);

            std::u32string label = muiDecodeGameText(muiText(action.textId, action.fallback));
            MuiRect labelRect = { x, row.y + ui.dp(4.0f), labelWidth, ui.dp(24.0f) };
            muiDrawTextAligned(label, labelRect, muiFitTextSize(label, labelWidth, ui.dp(14.0f), ui.dp(11.0f)), theme.text, MuiAlign::Start, MuiAlign::Center);
            std::u32string note = muiDecodeGameText(muiText(action.noteId, action.noteFallback));
            MuiRect noteRect = { x, labelRect.bottom(), labelWidth, row.bottom() - labelRect.bottom() - ui.dp(4.0f) };
            muiDrawTextAligned(note, noteRect, muiFitTextSize(note, noteRect.w, ui.dp(11.0f), ui.dp(9.0f)), theme.textDim, MuiAlign::Start, MuiAlign::Center);

            std::u32string verb = muiDecodeGameText(muiText(action.buttonId, action.buttonFallback));
            if (action.action == FilesAction::DeleteSaves) {
                bool pressed = false;
                if (ui.touchable(action.id, button, &pressed)) {
                    pendingFiles = action.action;
                }
                // As the other buttons, in the danger colors.
                muiFillRoundRect(button, ui.dp(theme.radius), pressed ? kDangerPressed : kDangerFill);
                muiStrokeRoundRect(button, ui.dp(theme.radius), ui.dp(theme.borderWidth), kDanger);
                muiDrawTextAligned(verb, button, muiFitTextSize(verb, button.w - ui.dp(theme.padding), ui.dp(theme.buttonTextSize), ui.dp(10.0f)), kDanger, MuiAlign::Center, MuiAlign::Center);
            } else if (ui.button(action.id, button, verb)) {
                pendingFiles = action.action;
            }
        }

        muiPopClip();
    }

    // Replacing the game (the game closes first, said) and the saves'
    // import and export (over the game) are done by the app's screen;
    // deleting all saves here.
    void PreferencesScreen::runFilesAction(FilesAction action)
    {
        if (action == FilesAction::DeleteSaves) {
            std::vector<std::string> saves = lsgAllSaveDatPaths();
            if (saves.empty()) {
                return;
            }
            char body[512];
            snprintf(body, sizeof(body), muiText(kTextDeleteSavesBody, "All saves (%d) will be deleted permanently."), static_cast<int>(saves.size()));
            const char* lines[] = { body };
            if (showDialogBox(muiText(kTextDeleteSavesTitle, "Delete all saves?"), lines, 1, 0, 0, COLOR_AMBER, nullptr, COLOR_AMBER, DIALOG_BOX_YES_NO) == 0) {
                return;
            }
            bool all = true;
            lsgMobileRefreshSlots();
            for (int slot = 0; slot < lsgGetTotalSlotCount(); slot++) {
                MobileSaveSlotInfo info;
                if (lsgMobileGetSlotInfo(slot, &info) && info.state != MobileSaveSlotState::Empty && !lsgMobileDeleteSlot(slot)) {
                    all = false;
                }
            }
            if (!all) {
                const char* failure[] = { muiText(kTextDeleteSavesFailed, "Not all saves could be deleted.") };
                showDialogBox(muiText(kTextDeleteSavesTitle, "Delete all saves?"), failure, 1, 0, 0, COLOR_AMBER, nullptr, COLOR_AMBER, 0);
            }
            return;
        }

        if (action == FilesAction::SetupGuide) {
            openSetupGuide();
            return;
        }
        if (action == FilesAction::HdPack) {
            // The app's HD pack screen (HdPackActivity); the game closes behind it.
            openGameFiles("hdpack");
            return;
        }

        // The saves' import and export: the app's screen over the game (it
        // waits behind, paused; reads the saves again when back).
        if (action == FilesAction::ImportSaves) {
            openGameFiles("saves_import");
            return;
        }
        if (action == FilesAction::ExportSaves) {
            openGameFiles("saves_export");
            return;
        }

        // Replacing the game: its files can't change under it - it closes
        // (said first) and starts again after.
        const char* body[] = { inGame ? muiText(kTextCloseGameInGame, "The game closes for this and opens again after. Progress since the last save will be lost.")
                                      : muiText(kTextCloseGameMenu, "The game closes for this and opens again after.") };
        if (showDialogBox(muiText(kTextCloseGameTitle, "Close the game?"), body, 1, 0, 0, COLOR_AMBER, nullptr, COLOR_AMBER, DIALOG_BOX_YES_NO) == 0) {
            return;
        }
        // Settings changed here are kept.
        if (anyChanged() && confirmApply(edited, false)) {
            applyValues(edited);
        }
        openGameFiles(nullptr);
    }

    void PreferencesScreen::buildRows(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        bool showPreview = section == Section::Display;
        float previewSpace = showPreview ? std::min(rect.h * 0.45f, ui.dp(130.0f)) + ui.dp(8.0f) : 0.0f;

        float contentHeight = previewSpace;
        for (const Row& row : rows) {
            if (row.section == section) {
                contentHeight += rowHeightOf(ui, row, rect.w);
            }
        }

        if (resetScroll) {
            ui.setScroll("prefs.rows", 0.0f);
            resetScroll = false;
        }
        float offset = ui.scroll("prefs.rows", rect, contentHeight);

        muiPushClip(rect);

        float y = rect.y;
        if (showPreview) {
            // The map with the brightness being chosen.
            MuiRect frame = { rect.x, y, rect.w, previewSpace - ui.dp(8.0f) };
            SDL_Texture* texture = muiRgbaTexture("prefs.preview", preview.data(), previewWidth, previewHeight, previewVersion);
            muiSkinWell(ui, frame);
            MuiRect thumb = frame.inset(ui.dp(6));
            float nav = ui.dp(edited.screenNav == 1 ? 8 : 16);
            if (edited.screenNav == 2) {
                muiFillRect({ thumb.x, thumb.y, thumb.w, nav }, theme.panelBorder);
                thumb.y += nav + ui.dp(3);
                thumb.h -= nav + ui.dp(3);
            } else {
                muiFillRect({ thumb.right() - nav, thumb.y, nav, thumb.h }, theme.panelBorder);
                thumb.w -= nav + ui.dp(3);
            }
            float mapPart = edited.dashboardLayout == 1 ? 0.72f : edited.dashboardLayout == 2 ? 0.5f
                                                                                              : 0.38f;
            MuiRect map = { thumb.x, thumb.y, thumb.w * mapPart, thumb.h };
            if (texture != nullptr && previewValid)
                muiDrawTexture(texture, muiFitRect(map, float(previewWidth), float(previewHeight)));
            muiStrokeRoundRect(map, 0, ui.dp(1), theme.accent);
            MuiRect info = { map.right() + ui.dp(4), thumb.y, thumb.right() - map.right() - ui.dp(4), thumb.h };
            std::u32string label = edited.dashboardLayout == 1 ? U"MAP FIRST" : edited.dashboardLayout == 2 ? U"TWO COLUMNS"
                                                                                                            : U"CLASSIC";
            if (edited.bottomTheme == 2) label = U"PIP-BOY 2000";
            muiDrawText(label, info.x, info.y, muiFitTextSize(label, info.w, ui.dp(10), ui.dp(6)), theme.accent);
            muiDrawText(U"HP 42/60", info.x, info.y + ui.dp(18), muiFitTextSize(U"HP 42/60", info.w, ui.dp(10), ui.dp(6)), theme.text);
            std::u32string talk = edited.dialogueLayout == 0 ? U"DIALOGUE: TOP" : edited.dialogueLayout == 1 ? U"DIALOGUE: SPLIT"
                                                                                                             : U"DIALOGUE: MIRROR";
            muiDrawText(talk, info.x, info.y + ui.dp(36), muiFitTextSize(talk, info.w, ui.dp(9), ui.dp(6)), theme.text);
            y += previewSpace;
        }
        y -= offset;
        MuiRect rowsClip = { rect.x, rect.y + previewSpace, rect.w, rect.h - previewSpace };
        muiPushClip(rowsClip);

        for (size_t index = 0; index < rows.size(); index++) {
            const Row& row = rows[index];
            if (row.section != section) {
                continue;
            }

            float height = rowHeightOf(ui, row, rect.w);
            MuiRect rowRect = { rect.x, y, rect.w, height };
            if (rowRect.bottom() >= rowsClip.y && rowRect.y <= rowsClip.bottom()) {
                buildRow(ui, index, rowRect);
            }
            y += height;
        }

        muiPopClip();
        muiPopClip();
    }

    void PreferencesScreen::buildRow(MuiContext& ui, size_t index, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        Row& row = rows[index];
        std::u32string label = muiDecodeGameText(muiText(row.textId, row.fallback));

        if (row.kind == RowKind::Header) {
            muiDrawTextAligned(label, { rect.x + ui.dp(4.0f), rect.y + ui.dp(8.0f), rect.w - ui.dp(8.0f), rect.h - ui.dp(8.0f) }, muiFitTextSize(label, rect.w - ui.dp(8.0f), ui.dp(12.0f), ui.dp(8.0f)), theme.textDim, MuiAlign::Start, MuiAlign::Center);
            return;
        }

        muiFillRect({ rect.x, rect.bottom() - ui.dp(1.0f), rect.w, ui.dp(1.0f) }, kRowLine);

        // Label: a dot when changed, the origin badge, a note under it.
        // Choices get more room (several labels side by side).
        float controlWidth = (row.kind == RowKind::Choice || row.kind == RowKind::Binding) ? std::min(rect.w * 0.6f, ui.dp(400.0f)) : std::min(rect.w * 0.48f, ui.dp(300.0f));
        if (row.kind == RowKind::Toggle) {
            // Only the switch takes room: the label (and its badge) gets the rest.
            controlWidth = ui.dp(52.0f);
        } else if (row.kind == RowKind::Choice) {
            // Long options take room from the label, down to what the label
            // needs; past that the strip goes below the label.
            float needed = choiceNeeded(ui, row);
            controlWidth = std::max(controlWidth, std::min(needed, rect.w - choiceLabelMin(ui, row, rect.w) - ui.dp(12.0f)));
        }
        MuiRect control = { rect.right() - controlWidth, rect.y + ui.dp(8.0f), controlWidth, rect.h - ui.dp(16.0f) };
        bool stacked = row.kind == RowKind::Choice && rect.h > ui.dp(60.0f);
        if (stacked) {
            controlWidth = std::min(std::max(choiceNeeded(ui, row), controlWidth), rect.w - ui.dp(8.0f));
            control = { rect.right() - controlWidth, rect.y + ui.dp(38.0f), controlWidth, rect.h - ui.dp(38.0f) - ui.dp(8.0f) };
        }
        float x = rect.x + ui.dp(4.0f);
        float labelWidth = stacked ? rect.w - ui.dp(8.0f) : control.x - x - ui.dp(12.0f);

        bool hasNote = row.noteId != -1;
        float labelTop = rect.y + ui.dp(4.0f);
        float labelHeight = hasNote ? ui.dp(24.0f) : stacked ? ui.dp(30.0f)
                                                             : rect.h - ui.dp(8.0f);
        if (changed(row)) {
            float dot = ui.dp(4.0f);
            muiFillCircle(x + dot, labelTop + labelHeight / 2.0f, dot, kChanged);
            x += dot * 2.0f + ui.dp(8.0f);
            labelWidth -= dot * 2.0f + ui.dp(8.0f);
        }

        MuiRect labelRect = { x, labelTop, labelWidth, labelHeight };
        std::u32string badge;
        MuiColor badgeColor = theme.textDim;
        if (row.origin == Origin::Port && row.section != Section::Controls) {
            badge = muiDecodeGameText(muiText(kTextPortBadge, "port"));
            badgeColor = kPortBadge;
        } else if (row.origin == Origin::Ce) {
            badge = U"CE";
        }

        float badgeSize = ui.dp(10.0f);
        float badgeWidth = badge.empty() ? 0.0f : muiTextWidth(badge, badgeSize) + ui.dp(10.0f);
        // The badge follows the label; when label and badge do not fit side
        // by side at a legible size it goes on a line of its own below.
        bool badgeBelow = !badge.empty() && !hasNote && !stacked && muiTextWidth(label, ui.dp(11.0f)) + badgeWidth + ui.dp(6.0f) > labelRect.w;
        if (badgeBelow) {
            labelRect = { labelRect.x, rect.y + ui.dp(3.0f), labelRect.w, ui.dp(28.0f) };
        }
        float labelSize = muiFitTextSize(label, labelRect.w - (badge.empty() || badgeBelow ? 0.0f : badgeWidth + ui.dp(6.0f)), ui.dp(14.0f), ui.dp(8.0f));
        if (row.section == Section::Controls && row.kind != RowKind::Binding) {
            auto lines = muiWrapText(label, labelRect.w, ui.dp(11.0f));
            float lineHeight = std::max(ui.dp(12.0f), muiLineHeight(ui.dp(11.0f)));
            float lineY = labelRect.centerY() - lines.size() * lineHeight / 2.0f;
            for (const auto& line : lines) {
                muiDrawTextAligned(line, { labelRect.x, lineY, labelRect.w, lineHeight }, ui.dp(11.0f), theme.text, MuiAlign::Start, MuiAlign::Center);
                lineY += lineHeight;
            }
        } else {
            muiDrawTextAligned(label, labelRect, labelSize, theme.text, MuiAlign::Start, MuiAlign::Center);
        }

        if (!badge.empty()) {
            float textWidth = muiTextWidth(label, labelSize);
            MuiRect badgeRect = { std::min(labelRect.x + textWidth + ui.dp(6.0f), labelRect.right() - badgeWidth), labelRect.centerY() - ui.dp(9.0f), badgeWidth, ui.dp(18.0f) };
            if (badgeBelow) {
                badgeRect = { labelRect.x, labelRect.bottom() - ui.dp(2.0f), badgeWidth, ui.dp(16.0f) };
            }
            muiStrokeRoundRect(badgeRect, ui.dp(4.0f), ui.dp(1.0f), badgeColor);
            muiDrawTextAligned(badge, badgeRect, badgeSize, badgeColor, MuiAlign::Center, MuiAlign::Center);
        }

        if (hasNote) {
            std::u32string note = muiDecodeGameText(muiText(row.noteId, row.noteFallback));
            MuiRect noteRect = { x, labelRect.bottom(), labelWidth, rect.bottom() - labelRect.bottom() - ui.dp(4.0f) };
            if (row.kind == RowKind::Binding) {
                noteRect.w = rect.right() - x - ui.dp(4.0f);
            }
            muiDrawTextAligned(note, noteRect, muiFitTextSize(note, noteRect.w, ui.dp(11.0f), ui.dp(9.0f)), theme.textDim, MuiAlign::Start, MuiAlign::Center);
        }

        // By its name's text: stays when rows move (automated tests).
        std::string id = "prefs.rows." + std::to_string(row.textId);
        Values before = edited;
        float value = row.get(edited);

        switch (row.kind) {
        case RowKind::Binding: {
            int selected = static_cast<int>(value);
            auto action = muiDecodeGameText(muiText(1160 + selected, gamepadActionLabel(selected)));
            if (ui.button(id, control, action)) {
                row.set(edited, float((selected + 1) % gamepadActionCount()));
                _gsound_red_butt_press(-1, 0);
            }
            break;
        }
        case RowKind::Choice: {
            std::vector<std::u32string> options;
            for (size_t option = 0; option < row.options.size(); option++) {
                options.push_back(optionLabel(row, static_cast<int>(option)));
            }
            int selected = static_cast<int>(value);
            if (ui.segmented(id, control, options, &selected)) {
                _gsound_red_butt_press(-1, 0);
                row.set(edited, static_cast<float>(selected));
            }
            break;
        }
        case RowKind::Toggle: {
            bool on = value != 0.0f;
            MuiRect switchRect = { control.right() - ui.dp(52.0f), control.y, ui.dp(52.0f), control.h };
            if (ui.toggle(id, switchRect, &on)) {
                _gsound_red_butt_press(-1, 0);
                row.set(edited, on ? 1.0f : 0.0f);
            }
            break;
        }
        case RowKind::Slider: {
            float valueWidth = ui.dp(56.0f);
            MuiRect track = { control.x + ui.dp(10.0f), control.y, control.w - valueWidth - ui.dp(20.0f), control.h };
            bool dragging = false;
            float newValue = ui.slider(id, track, value, row.minValue, row.maxValue, &dragging);
            if (newValue != value) {
                row.set(edited, newValue);
            }

            // Numbers and the game's texts (its code page).
            std::u32string text = muiDecodeGameText(row.format(row.get(edited)).c_str());
            muiDrawTextAligned(text, { control.right() - valueWidth, control.y, valueWidth, control.h }, ui.dp(12.0f), theme.textDim, MuiAlign::End, MuiAlign::Center);

            // The window's samples once the finger lets go.
            if (dragging) {
                heldSlider = static_cast<int>(index);
            } else if (heldSlider == static_cast<int>(index)) {
                heldSlider = -1;
                if (row.sample == Sample::SoundEffect) {
                    preferencesPlaySoundEffectSample();
                } else if (row.sample == Sample::Speech) {
                    preferencesPlaySpeechSample();
                }
            }
            break;
        }
        case RowKind::Header:
            break;
        }

        previewChanges(before);
    }

    void PreferencesScreen::runPending()
    {
        if (pendingFiles != FilesAction::None) {
            FilesAction action = pendingFiles;
            pendingFiles = FilesAction::None;
            runFilesAction(action);
        }

        if (pendingReset) {
            pendingReset = false;
            const char* body[] = { section == Section::Controls ? muiText(1179, "Controls go back to their defaults. Apply to save.") : muiText(kTextResetBody, "Every setting goes back to its default.") };
            if (showDialogBox(section == Section::Controls ? muiText(1159, "Reset controls") : muiText(kTextResetTitle, "Reset all settings?"), body, 1, 0, 0, COLOR_AMBER, nullptr, COLOR_AMBER, DIALOG_BOX_YES_NO) != 0) {
                Values before = edited;
                Values defaults = defaultValues();
                if (section == Section::Controls) {
                    for (const Row& row : rows) {
                        if (row.section == Section::Controls && row.set)
                            row.set(edited, row.get(defaults));
                    }
                } else {
                    edited = defaults;
                }
                previewChanges(before);
            }
        }

        if (pendingApply) {
            pendingApply = false;
            if (confirmApply(edited, false)) {
                applyValues(edited);
                applied = currentValues();
                edited = applied;
            }
        }

        if (pendingBack) {
            pendingBack = false;
            if (confirmApply(edited, true)) {
                applyValues(edited);
                applied = edited;
            } else {
                // Volumes and brightness as they were.
                preferencesPreview(applied.preferences);
            }
            finished = true;
        }
    }

} // namespace

void muiPreferencesScreenRun(bool inGame)
{
    PreferencesScreen screen(inGame);
    muiPush(&screen);

    while (!screen.finished) {
        sharedFpsLimiter.mark();

        int keyCode = inputGetInput();
        if (keyCode == KEY_ESCAPE) {
            screen.back();
        }

        if (_game_user_wants_to_quit != GAME_QUIT_REQUEST_NONE) {
            screen.finished = true;
        }

        devAutotestTick();
        renderPresent();

        screen.runPending();

        sharedFpsLimiter.throttle();
    }

    muiRemove(&screen);
}

} // namespace fallout
