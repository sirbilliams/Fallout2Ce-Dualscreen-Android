#include "touch_hud.h"
#include "mui_pad.h"
#include "mui_touchpad.h"

#include <string.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

#include "animation.h"
#include "art.h"
#include "automap.h"
#include "combat.h"
#include "combat_ai.h"
#include "critter.h"
#include "dbox.h"
#include "dev_autotest.h"
#include "display_monitor.h"
#include "game.h"
#include "game_charset.h"
#include "game_commands.h"
#include "game_dialog.h"
#include "game_mouse.h"
#include "game_sound.h"
#include "input.h"
#include "interface.h"
#include "inventory.h"
#include "item.h"
#include "kb.h"
#include "map.h"
#include "map_defs.h"
#include "map_hints.h"
#include "message.h"
#include "mui.h"
#include "mui_combat_panel.h"
#include "mui_dual.h"
#include "mui_gameskin.h"
#include "mui_icons.h"
#include "mui_map_view.h"
#include "mui_notify.h"
#include "mui_screen_layouts.h"
#include "mui_screens.h"
#include "mui_skin.h"
#include "object.h"
#include "party_member.h"
#include "pipboy.h"
#include "player_commands.h"
#include "proto_types.h"
#include "scripts.h"
#include "settings.h"
#include "sfall_ini.h"
#include "sfall_kb_helpers.h"
#include "skill.h"
#include "stat.h"
#include "svga.h"
#include "tactical_view.h"
#include "tile.h"
#include "window_manager.h"

namespace fallout {

namespace {

    // HUD's own actions (`GameCommandType::Hud`; other buttons post the
    // game's commands, the same as the original bar buttons). Taps become
    // commands, so actions run in the game loop, not while drawing.
    constexpr int kEventQuickLoad = 1;
    constexpr int kEventHighlight = 2;
    constexpr int kEventCancelTarget = 3;
    constexpr int kEventTacticalView = 4;
    // Attack mode chip `index` - `kEventModeBase + index`.
    constexpr int kEventModeBase = 100;
    constexpr int kEventMapWalkBase = 10000;

    // Highlight follows dude's line of sight (the mod updates every 10
    // frames while its key is held).
    constexpr unsigned int kHighlightRefreshMs = 250;
    constexpr size_t kMessagesCapacity = 100;

    // Game modes of screens covering the map, HUD hides under them. "Use
    // item on" is a small panel next to the target in the mobile UI, the
    // map stays visible (like with the skills list).
    constexpr int kScreenGameModes = ~(GameMode::kCombat | GameMode::kPlayerTurn | GameMode::kSpecial | GameMode::kUseOn);

    // Texts in `game\ce.msg` (localized with game data), with English
    // fallbacks for data without them.
    struct HudText {
        int id;
        const char* fallback;
    };

    constexpr HudText kTextQuickLoadConfirm = { 116, "Load current session save?" };

    struct ElementInfo {
        GameCommand command;
        MuiIcon icon;
        // Shown on long press, and next to the icon on wide buttons.
        HudText name;
    };

    constexpr HudText kNoText = { -1, "" };

    // Indexed by `HudElementId`.
    const ElementInfo kElementInfos[static_cast<int>(HudElementId::Count)] = {
        { { GameCommandType::Menu }, MuiIcon::Menu, { 100, "Menu" } }, // Menu
        { { GameCommandType::QuickSave }, MuiIcon::QuickSave, { 101, "Quick save" } }, // QuickSave (game's quick save)
        { { GameCommandType::Hud, kEventQuickLoad }, MuiIcon::QuickLoad, { 102, "Quick load" } }, // QuickLoad
        { { GameCommandType::Inventory }, MuiIcon::Inventory, { 103, "Inventory" } }, // Inventory
        { { GameCommandType::Character }, MuiIcon::Character, { 104, "Character" } }, // Character
        { { GameCommandType::Pipboy }, MuiIcon::Pipboy, { 105, "Pip-Boy" } }, // Pipboy
        { { GameCommandType::Automap }, MuiIcon::Map, { 106, "Map" } }, // Map
        { { GameCommandType::Skilldex }, MuiIcon::Skills, { 107, "Skills" } }, // Skills
        { { GameCommandType::Hud, kEventHighlight }, MuiIcon::Highlight, { 108, "Highlight items" } }, // Highlight
        { { GameCommandType::Sneak }, MuiIcon::Sneak, { 109, "Sneak" } }, // Sneak
        { {}, MuiIcon::Log, { 110, "Messages" } }, // Log (HUD state only)
        { { GameCommandType::EndTurn }, MuiIcon::EndTurn, { 111, "END TURN" } }, // EndTurn
        { { GameCommandType::EndCombat }, MuiIcon::EndCombat, { 112, "END COMBAT" } }, // EndCombat
        { {}, MuiIcon::Count, kNoText }, // Status
        { {}, MuiIcon::Count, kNoText }, // Modes
        { { GameCommandType::SwapHands }, MuiIcon::SwapHands, { 113, "Swap hands" } }, // SwapHands
        { { GameCommandType::UseItem }, MuiIcon::Count, kNoText }, // Weapon (same as the bar item button)
        { {}, MuiIcon::Count, kNoText }, // Indicators
        { {}, MuiIcon::PartyOrders, { 160, "Party orders" } }, // PartyOrders (HUD state only)
        { { GameCommandType::Hud, kEventTacticalView }, MuiIcon::TacticalView, { 373, "Tactical view" } }, // TacticalView
        { {}, MuiIcon::Touchpad, { 1120, "TOUCHPAD" } }, // Touchpad (opens the bottom screen's page)
        { {}, MuiIcon::QuickSlots, { 114, "Quick slots" } }, // QuickSlots (HUD state only)
        { {}, MuiIcon::Menu, { 115, "More" } }, // More (opens the list)
        { {}, MuiIcon::Aim, { 1021, "AIM" } }, // Aim (the combat views' aim mode)
        { {}, MuiIcon::Map, { 970, "Switch view" } }, // CombatView (list or map)
    };

    // Orders of the Party Orders mod: the button presses the mod's hotkeys
    // from its ini (DirectInput codes, "35" or "48+29").
    struct PartyOrder {
        const char* iniKey;
        MuiIcon icon;
        HudText name;
    };

    const PartyOrder kPartyOrders[] = {
        { "SETTINGS|HolsterOrderKey", MuiIcon::Holster, { 161, "Holster weapons" } },
        { "SETTINGS|HealingOrderKey", MuiIcon::FilterDrugs, { 162, "Heal yourselves" } },
        { "SETTINGS|LootingOrderKey", MuiIcon::Inventory, { 163, "Loot bodies" } },
        { "SETTINGS|RegroupOrderKey", MuiIcon::Regroup, { 164, "Regroup" } },
        { "SETTINGS|SpreadOrderKey", MuiIcon::Spread, { 165, "Spread out" } },
        { "SETTINGS|PickUpKey", MuiIcon::Use, { 166, "Pick up items" } },
        { "SETTINGS|SwitchKey", MuiIcon::AutoLoot, { 167, "Auto loot by you" } },
        { "BURST_CONTROL|burst_key", MuiIcon::Burst, { 168, "Burst fire" } },
        { "SETTINGS|AmmoTypeOrderKey", MuiIcon::Reload, { 169, "Switch ammo type" } },
    };

    struct AvailableOrder {
        const PartyOrder* order;
        std::vector<int> keys;
    };

    // Names of item actions, the same as the text art of the item button.
    struct ActionName {
        InterfaceFrameId frameId;
        HudText text;
    };

    const ActionName kActionNames[] = {
        { InterfaceFrameId::SingleText, { 124, "SINGLE" } },
        { InterfaceFrameId::BurstText, { 125, "BURST" } },
        { InterfaceFrameId::ThrustText, { 126, "THRUST" } },
        { InterfaceFrameId::SwingText, { 127, "SWING" } },
        { InterfaceFrameId::ThrowText, { 128, "THROW" } },
        { InterfaceFrameId::PunchText, { 129, "PUNCH" } },
        { InterfaceFrameId::KickText, { 130, "KICK" } },
        { InterfaceFrameId::ReloadText, { 131, "RELOAD" } },
        { InterfaceFrameId::UseText, { 132, "USE" } },
        { InterfaceFrameId::UseOnText, { 133, "USE ON" } },
        { InterfaceFrameId::StrongPunch, { 134, "STRONG PUNCH" } },
        { InterfaceFrameId::HammerPunch, { 135, "HAMMER PUNCH" } },
        { InterfaceFrameId::LightningPunch, { 136, "HAYMAKER" } },
        { InterfaceFrameId::ChopPunch, { 137, "JAB" } },
        { InterfaceFrameId::DragonPunch, { 138, "PALM STRIKE" } },
        { InterfaceFrameId::ForcePunch, { 139, "PIERCING STRIKE" } },
        { InterfaceFrameId::StrongKick, { 140, "STRONG KICK" } },
        { InterfaceFrameId::SnapKick, { 141, "SNAP KICK" } },
        { InterfaceFrameId::RoundhouseKick, { 142, "POWER KICK" } },
        { InterfaceFrameId::HipKick, { 143, "HIP KICK" } },
        { InterfaceFrameId::JumpKick, { 144, "HOOK KICK" } },
        { InterfaceFrameId::DeathBlossomKick, { 145, "PIERCING KICK" } },
    };

    // HUD colors on top of the mobile UI theme.
    const MuiColor kPanelColor = muiRgb(0x0C0F09, 200);
    const MuiColor kActiveColor = muiRgb(0x4A3A1E, 230);
    const MuiColor kBulbGreen = muiRgb(0x3CE03C);
    const MuiColor kBulbYellow = muiRgb(0xF0D030);
    const MuiColor kBulbRed = muiRgb(0xE84030);
    const MuiColor kBulbEmpty = muiRgb(0x2A342C, 220);
    const MuiColor kHpWhite = muiRgb(0xF4F4F0);
    const MuiColor kHpYellow = muiRgb(0xFFE040);
    const MuiColor kHpRed = muiRgb(0xFF4A3A);
    const MuiColor kWarning = muiRgb(0xFFB000);

    enum class ButtonLook {
        Normal,
        Active,
        Disabled,
    };

    struct ModeChip {
        InterfaceItemAction action;
        MuiRect rect;
    };

    class HudScreen : public MuiScreen {
    public:
        HudScreen()
        {
            modal = false;
        }

        void build(MuiContext& ui) override;
        bool isActive() override;
        void back() override;
        // Dual-screen devices: on the bottom screen (the dashboard), the top
        // left to the world.
        MuiSurface surface() override { return muiHudSurface(); }
    };

    HudScreen gHudScreen;

    bool gInitialized = false;
    bool gVisible = false;
    bool gEnabled = true;
    bool gTickerAdded = false;

    bool gCombatButtonsVisible = false;
    bool gCombatButtonsEnabled = false;

    int gActionPoints = 0;
    int gBonusActionPoints = 0;
    int gMaxActionPoints = 10;

    bool gHighlightActive = false;
    unsigned int gHighlightTime = 0;

    // Name of the button held down (long press), drawn over everything.
    std::string gTooltipWidget;
    MuiRect gTooltipAnchor;
    std::u32string gTooltipText;
    bool gTooltipVisible = false;

    std::vector<InterfaceIndicator> gIndicators;

    std::deque<std::string> gMessages;
    bool gLogOpen = false;
    bool gLogScrollToEnd = false;

    std::vector<ModeChip> gModeChips;
    // Selected mode and how many there are when last brought into view.
    int gModeShownKey = -1;

    MessageList gMessageList;
    bool gMessageListLoaded = false;

    // Orders with keys, empty without the mod.
    std::vector<AvailableOrder> gPartyOrders;

    // The Full map dashboard (`[touch] dashboard_layout` 3): its quick slots
    // are a strip that opens over the row, and what has no button in the row
    // is in the More list. A choice there runs on the next frame, as a tap
    // on that button would (`HudElementId`, or `kMoreParty`).
    constexpr int kMoreParty = static_cast<int>(HudElementId::Count);
    bool gQuickSlotsOpen = false;
    std::vector<int> gMoreItems;
    std::vector<HudElementId> gCombatOverflow;
    std::vector<InterfaceItemAction> gModesListed;
    int gPendingElement = -1;
    // Which of the layouts that lay themselves out was built last: 0
    // none, 1 the Full map dashboard, 2 a combat view.
    int gOwnLayout = 0;
    // Buttons wide enough for a name show the icon alone (the combat
    // views' row).
    bool gButtonIconsOnly = false;
    struct CombatMapMarker {
        MuiRect rect;
        MuiCombatTarget target;
    };

    // A touch picks from the markers that were drawn before it started.
    int gLastCombatView = 0;
    std::vector<CombatMapMarker> gCombatMapMarkers;
    std::vector<CombatMapMarker> gCombatMapTap;
    bool gCombatMapFramed = false;
    float gCombatMapZoom = 0.0f;
    // A map of its own, so the dashboard's keeps its zoom and its place.
    MuiMapView gCombatMap;
    std::string gCombatMapKey;

    bool fullMapDashboard(const MuiContext& ui)
    {
        return ui.surface == MuiSurface::Bottom && settings.touch.dashboard_layout == 3;
    }

    // Dual-screen devices: the dashboard's live map (the automap of where
    // dude is, following him), between the HUD's groups on the bottom screen.
    // The view is taken again this often (it is what opening the automap
    // would show).
    constexpr unsigned int kLiveMapRefreshMs = 1000;
    // A finger moved the map: it stays where it was put this long before
    // following dude again.
    constexpr unsigned int kLiveMapHoldMs = 5000;
    const MuiColor kLiveMapDude = muiRgb(0xFF5A4A);

    MuiMapView gLiveMap;
    AutomapView gLiveMapView;
    unsigned int gLiveMapTime = 0;
    std::string gLiveMapKey;

    // Element rects of the last frame (output pixels) and output width, for
    // tests.
    std::unordered_map<int, MuiRect> gElementRects;
    float gOutputWidth = 1.0f;

    const char* text(const HudText& text)
    {
        if (gMessageListLoaded && text.id != -1) {
            MessageListItem item;
            item.num = text.id;
            if (messageListGetItem(&gMessageList, &item)) {
                return item.text;
            }
        }

        return text.fallback;
    }

    std::u32string actionName(const InterfaceFrmId& frmId)
    {
        for (const ActionName& name : kActionNames) {
            if (frmId == InterfaceFrmId(name.frameId)) {
                return muiDecodeGameText(text(name.text));
            }
        }
        return std::u32string();
    }

    void sendCommand(const GameCommand& command)
    {
        if (command.type == GameCommandType::None) {
            return;
        }

        _gsound_med_butt_press(-1, 0);
        gameCommandPost(command.type, command.value);
    }

    bool hudVisible()
    {
        return gVisible
            && (GameMode::getCurrentGameMode() & kScreenGameModes) == 0
            && !windowIsModalShown()
            && !muiHidesHud()
            && !mapIsLoading();
    }

    // MARK: Live map

    // Texts of the live map in `game\ce.msg`.
    constexpr HudText kTextYourTurn = { 908, "YOUR TURN" };
    constexpr HudText kTextEnemyTurn = { 909, "ENEMY TURN" };
    constexpr HudText kTextActionPointsShort = { 910, "%d AP" };
    constexpr HudText kTextAutomapPlate = { 918, "AUTOMAP" };

    const MuiColor kCombatAmber = muiRgb(0xFFB000);
    const MuiColor kCombatRed = muiRgb(0xFF4A3A);

    // The map's camera, eased towards dude (tiles), and when it last moved.
    float gLiveMapCameraX = 0.0f;
    float gLiveMapCameraY = 0.0f;
    bool gLiveMapFollowing = false;
    unsigned int gLiveMapCameraTime = 0;

    // Where dude faces on the map: the step from his tile to the next one his
    // way, as a unit vector in map tiles (the map's columns are mirrored).
    bool liveMapHeading(float* x, float* y)
    {
        if (gDude == nullptr || gDude->tile == -1) {
            return false;
        }
        int next = tileGetTileInDirection(gDude->tile, gDude->rotation, 1);
        if (next == -1) {
            return false;
        }
        float fromX = static_cast<float>(HEX_GRID_WIDTH - 1 - gDude->tile % HEX_GRID_WIDTH);
        float fromY = static_cast<float>(gDude->tile / HEX_GRID_WIDTH);
        float toX = static_cast<float>(HEX_GRID_WIDTH - 1 - next % HEX_GRID_WIDTH);
        float toY = static_cast<float>(next / HEX_GRID_WIDTH);
        float dx = toX - fromX;
        float dy = toY - fromY;
        float length = std::sqrt(dx * dx + dy * dy);
        if (length < 0.001f) {
            return false;
        }
        *x = dx / length;
        *y = dy / length;
        return true;
    }

    // Dude on the map: a ring pulsing out, the arrow of where he faces, a
    // dot.
    void drawLiveMapDude(MuiContext& ui, float x, float y)
    {
        float phase = static_cast<float>(ui.now % 1600) / 1600.0f;
        float ring = ui.dp(6.0f + 12.0f * phase);
        muiStrokeCircle(x, y, ring, ui.dp(2.0f), kLiveMapDude.withAlpha(static_cast<Uint8>(200.0f * (1.0f - phase))));

        float headingX;
        float headingY;
        if (liveMapHeading(&headingX, &headingY)) {
            float tip = ui.dp(13.0f);
            float back = ui.dp(5.0f);
            float half = ui.dp(5.5f);
            float sideX = -headingY;
            float sideY = headingX;
            muiFillConvex({
                              { x + headingX * tip, y + headingY * tip },
                              { x - headingX * back + sideX * half, y - headingY * back + sideY * half },
                              { x - headingX * back - sideX * half, y - headingY * back - sideY * half },
                          },
                kLiveMapDude);
        }

        muiFillCircle(x, y, ui.dp(4.0f), muiRgb(0xFFE0D8));
        muiStrokeCircle(x, y, ui.dp(4.0f), ui.dp(1.5f), kLiveMapDude);
    }

    void buildIndicators(MuiContext& ui, const MuiRect& rect);

    bool gPartyPanel = false;
    void buildPartyPanel(MuiContext& ui, const MuiRect& rect)
    {
        themedWell(ui, rect);
        auto members = get_all_party_members_objects(false);
        float offset = ui.scroll("hud.party", rect, std::max(0, static_cast<int>(members.size()) - 1) * ui.dp(178) + ui.dp(12));
        muiPushClip(rect);
        float y = rect.y + ui.dp(6) - offset;
        int count = 0;
        for (size_t index = 0; index < members.size(); ++index) {
            Object* member = members[index];
            if (member == gDude) continue;
            ++count;
            MuiRect row { rect.x + ui.dp(5), y, rect.w - ui.dp(10), ui.dp(172) };
            if (row.bottom() < rect.y || row.y > rect.bottom()) {
                y = row.bottom() + ui.dp(6);
                continue;
            }
            themedPanel(ui, row);
            bool pressed;
            if (ui.touchable("hud.party.member." + std::to_string(index), row, &pressed))
                gameCommandPost(GameCommandType::Hud, 500 + index);
            int w, h;
            SDL_Texture* portrait = muiArtTexture(FrmId(member, ANIM_STAND, ROTATION_SE), 0, &w, &h, ROTATION_SE);
            if (portrait && w > 0 && h > 0) {
                float scale = std::min(ui.dp(52) / w, ui.dp(70) / h);
                muiDrawTexture(portrait, { row.x + ui.dp(4), row.y + ui.dp(8), w * scale, h * scale });
            }
            float x = row.x + ui.dp(60);
            auto line = [&](const std::string& value, float dy) {
                themedText(muiDecodeGameText(value.c_str()), x, row.y + ui.dp(dy), ui.dp(12), muiTheme().text);
            };
            line(objectGetName(member), 5);
            int hp = critterGetHitPoints(member), maximum = critterGetStat(member, STAT_MAXIMUM_HIT_POINTS);
            const char* dispositions[] = { "Custom", "Coward", "Defensive", "Aggressive", "Berserk" };
            int disposition = aiGetDisposition(member);
            if (disposition >= 0 && disposition < 5)
                themedText(muiDecodeGameText(muiText(185 + disposition, dispositions[disposition])), row.right() - ui.dp(90), row.y + ui.dp(5), ui.dp(12), muiTheme().accent);
            line("HP " + std::to_string(hp) + "/" + std::to_string(maximum), 23);
            MuiRect bar { x, row.y + ui.dp(42), row.right() - x - ui.dp(8), ui.dp(5) };
            muiFillRect(bar, muiTheme().panelBorder);
            bar.w *= std::clamp(static_cast<float>(hp) / std::max(maximum, 1), 0.0f, 1.0f);
            muiFillRect(bar, muiTheme().text);
            Object* weapon = critterGetItem2(member);
            Object* armor = critterGetArmor(member);
            line(std::string(muiText(1043, "Weapon")) + ": " + (weapon ? objectGetName(weapon) : muiText(1046, "Unarmed")), 51);
            line(std::string(muiText(1044, "Armor")) + ": " + (armor ? objectGetName(armor) : muiText(1047, "None")), 68);
            line(std::string(muiText(1045, "Ammo")) + ": " + (weapon ? std::to_string(ammoGetQuantity(weapon)) + "/" + std::to_string(ammoGetCapacity(weapon)) : "--"), 85);
            int values[] = { aiGetAreaAttackMode(member), aiGetRunAwayMode(member), aiGetBestWeapon(member), aiGetDistance(member), aiGetAttackWho(member), aiGetChemUse(member) };
            for (int setting = 0; setting < 6; ++setting) {
                std::string label = std::string(gameDialogPartyControlSettingName(setting)) + ": " + (values[setting] >= 0 && values[setting] < gameDialogPartyControlValueCount(setting) ? gameDialogPartyControlValueName(setting, values[setting]) : gameDialogPartyControlNotApplicable());
                float tx = setting % 2 ? row.centerX() : row.x + ui.dp(8);
                themedText(muiDecodeGameText(label.c_str()), tx, row.y + ui.dp(106 + setting / 2 * 19), ui.dp(10), muiTheme().textDim);
            }
            y = row.bottom() + ui.dp(6);
        }
        if (!count) themedText(muiDecodeGameText(muiText(1042, "No companions in your party")), rect.x + ui.dp(12), y, ui.dp(14), muiTheme().text);
        muiPopClip();
    }

    void buildLiveMap(MuiContext& ui, const MuiRect& area)
    {
        MuiRect rect = area;
        const MuiTheme& theme = muiTheme();
        if (rect.w < ui.dp(120.0f) || rect.h < ui.dp(80.0f)) {
            return;
        }

        // The Full map dashboard has the party in its More list: the tabs are
        // there only while the party is shown, as the way back to the map.
        bool fullMap = fullMapDashboard(ui);
        bool pressed = false;
        if (!fullMap || gPartyPanel) {
            MuiRect nav { rect.x, rect.y, rect.w, ui.dp(30) };
            MuiRect mapTab { nav.x, nav.y, nav.w / 2, nav.h };
            MuiRect partyTab { nav.centerX(), nav.y, nav.w / 2, nav.h };
            if (ui.touchable("hud.nav.map", mapTab, &pressed)) gPartyPanel = false;
            themedButton(ui, mapTab, !gPartyPanel);
            muiDrawTextAligned(U"MAP", mapTab, ui.dp(13), theme.text, MuiAlign::Center, MuiAlign::Center);
            if (ui.touchable("hud.nav.party", partyTab, &pressed)) gPartyPanel = true;
            themedButton(ui, partyTab, gPartyPanel);
            muiDrawTextAligned(muiDecodeGameText(muiText(1041, "PARTY")), partyTab, ui.dp(13), theme.text, MuiAlign::Center, MuiAlign::Center);
            if (gPartyPanel) {
                buildPartyPanel(ui, { rect.x, nav.bottom() + ui.dp(3), rect.w, rect.bottom() - nav.bottom() - ui.dp(3) });
                return;
            }
            rect.y = nav.bottom() + ui.dp(3);
            rect.h = area.bottom() - rect.y;
        }
        Map map = mapGetCurrentMap();
        if (!mapIsValid(map)) {
            return;
        }

        std::string key = "hud.livemap." + std::to_string(map) + "." + std::to_string(gElevation);
        if (key != gLiveMapKey || gLiveMapTime == 0 || ui.now - gLiveMapTime >= kLiveMapRefreshMs) {
            automapGetLiveView(gElevation, &gLiveMapView);
            gLiveMapTime = ui.now != 0 ? ui.now : 1;
        }

        // In combat the panel takes its colors: amber on dude's turn, red on
        // the others'.
        bool combat = isInCombat();
        bool dudeTurn = combat && _combat_whose_turn() == gDude;
        MuiColor border = combat ? (dudeTurn ? kCombatAmber : kCombatRed) : theme.panelBorder;

        // A monitor set in a riveted metal bezel; in combat the bezel's rim
        // lights up.
        muiSkinPlate(ui, rect, true);
        if (combat) {
            muiSkinBevel(rect, std::max(ui.dp(2.0f), 1.0f), border, border, false);
        }
        float bezel = ui.dp(13.0f);
        muiSkinWell(ui, rect.inset(bezel));
        muiSkinLabel(ui, rect.centerX(), rect.y + bezel / 2.0f, muiDecodeGameText(text(kTextAutomapPlate)));

        MuiRect inner = rect.inset(bezel + ui.dp(3.0f));

        // Combat: whose turn, across the top.
        MuiRect banner;
        if (combat) {
            banner = { inner.x, inner.y, inner.w, ui.dp(26.0f) };
            std::u32string label = muiDecodeGameText(text(dudeTurn ? kTextYourTurn : kTextEnemyTurn));
            if (dudeTurn) {
                char points[32];
                snprintf(points, sizeof(points), text(kTextActionPointsShort), gActionPoints + gBonusActionPoints);
                label += U"  \u00B7  " + muiDecodeGameText(points);
            }
            MuiColor color = dudeTurn ? kCombatAmber : kCombatRed;
            muiFillRoundRect(banner, ui.dp(5.0f), color.withAlpha(46));
            muiStrokeRoundRect(banner, ui.dp(5.0f), ui.dp(1.0f), color.withAlpha(150));
            muiDrawTextAligned(label, banner, ui.dp(14.0f), color, MuiAlign::Center, MuiAlign::Center);
            inner.y = banner.bottom() + ui.dp(4.0f);
            inner.h = rect.bottom() - (bezel + ui.dp(3.0f)) - inner.y;
        }

        // Dude's HP: across the top edge in the Full map dashboard (nothing
        // else there shows it), along the bottom in the classic one.
        if (fullMap) {
            float barHeight = ui.dp(16.0f);
            muiDualHitPointsBar(ui, { inner.x, inner.y, inner.w, barHeight });
            inner.y += barHeight + ui.dp(4.0f);
            inner.h -= barHeight + ui.dp(4.0f);
        } else if (ui.surface != MuiSurface::Bottom || settings.touch.dashboard_layout == 0) {
            float barHeight = ui.dp(16.0f);
            MuiRect hitPoints = { inner.x, inner.bottom() - barHeight, inner.w, barHeight };
            muiDualHitPointsBar(ui, hitPoints);
            inner.h -= barHeight + ui.dp(4.0f);
        }

        gLiveMap.setTiles(key, gLiveMapView.tiles, HEX_GRID_WIDTH, HEX_GRID_HEIGHT);
        if (key != gLiveMapKey) {
            gLiveMapKey = key;
            gLiveMapFollowing = false;
            // Close enough to see the rooms around dude.
            if (!gLiveMap.hasRememberedView()) gLiveMap.zoomTo(5.0f);
        }

        gLiveMap.setFloors(gLiveMapView.floors, kAutomapFloorWidth, kAutomapFloorHeight);

        // Doors, containers, stairs, party, exits and where they lead (no
        // motion sensor here).
        std::vector<MuiMapMarker> markers;
        std::vector<MuiMapLabel> labels;
        muiAutomapDetail(gLiveMapView, false, &markers, &labels);

        // The camera follows dude, eased (no jumps as he walks), unless a
        // finger moved the map a moment ago.
        bool dudeShown = gLiveMapView.dudeX != -1;
        unsigned int touched = gLiveMap.lastTouchTime();
        // Freeze on finger-down, before panZoom records its first touch.
        bool follow = dudeShown && !ui.pointerDown() && (touched == 0 || ui.now - touched >= kLiveMapHoldMs);
        if (follow) {
            float targetX = gLiveMapView.dudeX + 0.5f;
            float targetY = gLiveMapView.dudeY + 0.5f;
            if (!gLiveMapFollowing) {
                // From where the map is (after a drag), or right on him
                // (a new map).
                bool fresh = gLiveMapCameraTime == 0 || key != gLiveMapKey || touched == 0;
                gLiveMapCameraX = fresh ? targetX : gLiveMap.viewCenterX();
                gLiveMapCameraY = fresh ? targetY : gLiveMap.viewCenterY();
                gLiveMapFollowing = true;
            } else {
                float seconds = std::min((ui.now - gLiveMapCameraTime) / 1000.0f, 0.1f);
                float ease = std::min(seconds * 6.0f, 1.0f);
                gLiveMapCameraX += (targetX - gLiveMapCameraX) * ease;
                gLiveMapCameraY += (targetY - gLiveMapCameraY) * ease;
            }
            gLiveMap.follow(gLiveMapCameraX, gLiveMapCameraY);
        } else {
            gLiveMapFollowing = false;
        }
        gLiveMapCameraTime = ui.now;

        float buttonSize = ui.dp(inner.h < ui.dp(150.0f) ? 30.0f : 40.0f);
        MuiRect open = { inner.right() - buttonSize - ui.dp(4.0f), inner.y + ui.dp(4.0f), buttonSize, buttonSize };
        bool openTapped = ui.touchable("hud.livemap.open", open, &pressed);

        muiPushClip(inner);
        gLiveMap.reservedRight = ui.dp(48.0f);
        gLiveMap.build(ui, "hud.livemap", inner, markers, &labels);
        if (gLiveMap.tappedTile >= 0) gameCommandPost(GameCommandType::Hud, kEventMapWalkBase + gLiveMap.tappedTile);
        float dudeX;
        float dudeY;
        if (dudeShown && gLiveMap.tileToScreen(static_cast<float>(gLiveMapView.dudeX), static_cast<float>(gLiveMapView.dudeY), &dudeX, &dudeY)) {
            drawLiveMapDude(ui, dudeX, dudeY);
        }
        muiPopClip();

        // Where and when: the map's name and the game's clock, top left.
        std::u32string chipText = muiDecodeGameText(mapGetName(map, gElevation));
        int hour = gameTimeGetHour();
        char clock[16];
        snprintf(clock, sizeof(clock), "%02d:%02d", hour / 100, hour % 100);
        chipText += (chipText.empty() ? U"" : U"  \u00B7  ") + muiDecodeUtf8(clock);
        // A thin map strip: smaller chip and button, so they cover less of it.
        bool thin = inner.h < ui.dp(150.0f);
        float size = ui.dp(thin ? 10.0f : 12.0f);
        float padding = ui.dp(thin ? 6.0f : 8.0f);
        float chipWidth = std::min(muiTextWidth(chipText, size) + padding * 2.0f, inner.w - buttonSize - ui.dp(16.0f));
        MuiRect chip = { inner.x + ui.dp(4.0f), inner.y + ui.dp(4.0f), chipWidth, ui.dp(thin ? 18.0f : 24.0f) };
        muiFillRoundRect(chip, chip.h / 2.0f, muiRgb(0x070A06, 215));
        muiStrokeRoundRect(chip, chip.h / 2.0f, ui.dp(1.0f), theme.panelBorder);
        muiPushClip(chip);
        muiDrawTextAligned(chipText, chip, size, theme.text, MuiAlign::Center, MuiAlign::Center);
        muiPopClip();

        // The full map screen (the game's automap, its details and motion
        // sensor), top right.
        if (openTapped) {
            sendCommand({ GameCommandType::Automap });
        }
        muiFillRoundRect(open, ui.dp(6.0f), pressed ? theme.buttonPressed : theme.button);
        muiStrokeRoundRect(open, ui.dp(6.0f), ui.dp(1.0f), theme.buttonBorder);
        muiDrawIcon(MuiIcon::Expand, open.centerX(), open.centerY(), buttonSize * 0.55f, ui.dp(2.0f), theme.buttonText);

        // SNEAK, LEVEL, POISONED...: on the caption's line, in what the
        // caption and the button leave.
        if (fullMap) {
            float left = chip.right() + ui.dp(6.0f);
            MuiRect indicators = { left, chip.y, open.x - ui.dp(6.0f) - left, chip.h };
            if (indicators.w > ui.dp(40.0f)) {
                buildIndicators(ui, indicators);
            }
        }
    }

    // MARK: Drawing

    void drawPanel(MuiContext& ui, const MuiRect& rect, MuiColor fill, MuiColor border)
    {
        float radius = ui.dp(6.0f);
        muiFillRoundRect(rect, radius, fill);
        muiStrokeRoundRect(rect, radius, ui.dp(1.0f), border);
    }

    // Label in the largest size (up to [maxSize] dp) that fits, two lines at
    // a space if needed.
    void drawLabel(MuiContext& ui, const MuiRect& rect, const std::u32string& label, MuiColor color, float maxSize)
    {
        float available = rect.w - ui.dp(6.0f);
        for (float size = maxSize; size >= 9.0f; size -= 1.0f) {
            float pixels = ui.dp(size);
            if (muiTextWidth(label, pixels) <= available) {
                muiDrawTextAligned(label, rect, pixels, color, MuiAlign::Center, MuiAlign::Center);
                return;
            }
        }

        float pixels = ui.dp(10.0f);
        size_t space = label.find(U' ');
        if (space != std::u32string::npos) {
            float lineHeight = muiLineHeight(pixels);
            MuiRect first = { rect.x, rect.centerY() - lineHeight, rect.w, lineHeight };
            MuiRect second = { rect.x, rect.centerY(), rect.w, lineHeight };
            muiDrawTextAligned(label.substr(0, space), first, pixels, color, MuiAlign::Center, MuiAlign::Center);
            muiDrawTextAligned(label.substr(space + 1), second, pixels, color, MuiAlign::Center, MuiAlign::Center);
        } else {
            muiDrawTextAligned(label, rect, pixels, color, MuiAlign::Center, MuiAlign::Center);
        }
    }

    // Skill the game waits for a target of (chosen in the skills list),
    // SKILL_INVALID otherwise.
    Skill targetingSkill()
    {
        return gameMouseGetModeSkill(gameMouseGetMode());
    }

    ButtonLook buttonLook(HudElementId id)
    {
        switch (id) {
        case HudElementId::Skills:
            return targetingSkill() != SKILL_INVALID ? ButtonLook::Active : ButtonLook::Normal;
        case HudElementId::Highlight:
            return gHighlightActive ? ButtonLook::Active : ButtonLook::Normal;
        case HudElementId::Sneak:
            return gDude != nullptr && dudeHasState(DUDE_STATE_SNEAKING) ? ButtonLook::Active : ButtonLook::Normal;
        case HudElementId::Log:
            return gLogOpen ? ButtonLook::Active : ButtonLook::Normal;
        case HudElementId::EndTurn:
        case HudElementId::EndCombat:
            return gCombatButtonsEnabled ? ButtonLook::Normal : ButtonLook::Disabled;
        case HudElementId::TacticalView:
            return tacticalViewIsOn() ? ButtonLook::Active : ButtonLook::Normal;
        case HudElementId::QuickSlots:
            return gQuickSlotsOpen ? ButtonLook::Active : ButtonLook::Normal;
        case HudElementId::Aim:
            if (!gCombatButtonsEnabled || !muiCombatCanAim()) {
                return ButtonLook::Disabled;
            }
            return muiCombatAimMode() ? ButtonLook::Active : ButtonLook::Normal;
        default:
            return ButtonLook::Normal;
        }
    }

    std::string elementWidgetId(HudElementId id)
    {
        return "hud." + std::to_string(static_cast<int>(id));
    }

    // Text with a dark shadow, readable over item art.
    void drawShadowedText(MuiContext& ui, const std::u32string& label, const MuiRect& rect, float size, MuiColor color, MuiAlign horizontal, MuiAlign vertical)
    {
        float offset = ui.dp(1.0f);
        MuiRect shadowRect = { rect.x + offset, rect.y + offset, rect.w, rect.h };
        muiDrawTextAligned(label, shadowRect, size, muiRgb(0x000000, static_cast<Uint8>(color.a * 0.8f)), horizontal, vertical);
        muiDrawTextAligned(label, rect, size, color, horizontal, vertical);
    }

    // Keys of an order ("35" or "48+29"), empty when the mod or the key is
    // missing.
    std::vector<int> partyOrderKeys(const char* iniKey)
    {
        std::string triplet = std::string("mods\\party_orders.ini|") + iniKey;
        char value[64];
        std::vector<int> keys;
        if (!sfall_ini_get_string(triplet.c_str(), value, sizeof(value))) {
            return keys;
        }

        const char* cursor = value;
        while (*cursor != '\0') {
            char* end;
            long key = strtol(cursor, &end, 10);
            if (end == cursor) {
                break;
            }
            if (key > 0 && key < 256) {
                keys.push_back(static_cast<int>(key));
            }
            cursor = *end == '+' ? end + 1 : end;
        }
        return keys;
    }

    void loadPartyOrders()
    {
        gPartyOrders.clear();
        for (const PartyOrder& order : kPartyOrders) {
            std::vector<int> keys = partyOrderKeys(order.iniKey);
            if (!keys.empty()) {
                gPartyOrders.push_back({ &order, keys });
            }
        }
    }

    // The Party Orders mod is installed and there is someone to order (a
    // living party member on the map).
    bool partyOrdersAvailable()
    {
        if (gPartyOrders.empty() || gDude == nullptr) {
            return false;
        }

        for (Object* member : get_all_party_members_objects(false)) {
            if (member != gDude) {
                return true;
            }
        }
        return false;
    }

    // List of orders next to the button; choosing one presses its hotkey.
    void openPartyOrders(const MuiRect& button)
    {
        if (muiIsActionListOpen("hud.orders")) {
            muiCloseActionList();
            return;
        }

        std::vector<MuiActionItem> items;
        for (const AvailableOrder& order : gPartyOrders) {
            items.push_back({ order.order->icon, muiDecodeGameText(text(order.order->name)) });
        }

        muiShowActionList(
            "hud.orders", items, button, button,
            [](int index) {
                if (index >= 0 && index < static_cast<int>(gPartyOrders.size())) {
                    _gsound_med_butt_press(-1, 0);
                    const std::vector<int>& keys = gPartyOrders[index].keys;
                    sfall_kb_press_hotkey(keys.data(), static_cast<int>(keys.size()));
                }
            },
            []() { return hudVisible(); });
    }

    // The Full map dashboard's list of what has no button in its row (the
    // party's and the touchpad's names as the others are written, not as
    // their tabs' capitals).
    constexpr HudText kTextMoreParty = { 964, "Party" };
    constexpr HudText kTextMoreTouchpad = { 965, "Touchpad" };
    void openMore(const MuiRect& button)
    {
        if (muiIsActionListOpen("hud.more")) {
            muiCloseActionList();
            return;
        }

        gMoreItems.clear();
        std::vector<MuiActionItem> items;
        auto add = [&](HudElementId id) {
            const ElementInfo& info = kElementInfos[static_cast<int>(id)];
            gMoreItems.push_back(static_cast<int>(id));
            items.push_back({ info.icon, muiDecodeGameText(text(info.name)) });
        };

        add(HudElementId::Skills);
        add(HudElementId::Sneak);
        add(HudElementId::Highlight);
        add(HudElementId::Map);
        add(HudElementId::Log);
        if (partyOrdersAvailable()) {
            add(HudElementId::PartyOrders);
        }
        if (muiCombatView() != 0) {
            for (HudElementId id : gCombatOverflow)
                add(id);
            // The combat views' row has no button for these; the party's
            // panel is the dashboard's.
            add(HudElementId::Character);
            add(HudElementId::Pipboy);
            if (settings.enhancements.tactical_view) {
                add(HudElementId::TacticalView);
            }
        } else {
            gMoreItems.push_back(kMoreParty);
            items.push_back({ MuiIcon::Party, muiDecodeGameText(text(kTextMoreParty)) });
        }
        add(HudElementId::Touchpad);
        items.back().label = muiDecodeGameText(text(kTextMoreTouchpad));
        add(HudElementId::QuickSave);
        add(HudElementId::QuickLoad);
        add(HudElementId::Menu);

        muiShowActionList(
            "hud.more", items, button, button,
            [](int index) {
                if (index >= 0 && index < static_cast<int>(gMoreItems.size())) {
                    gPendingElement = gMoreItems[index];
                }
            },
            []() { return hudVisible(); });
    }

    // What a tap on the element's button does ([rect] - the button, for
    // what opens next to it).
    void activateElement(HudElementId id, const MuiRect& rect)
    {
        if (id == HudElementId::Log) {
            _gsound_med_butt_press(-1, 0);
            gLogOpen = !gLogOpen;
            gLogScrollToEnd = true;
            return;
        }

        if (id == HudElementId::PartyOrders) {
            _gsound_med_butt_press(-1, 0);
            openPartyOrders(rect);
            return;
        }

        if (id == HudElementId::Touchpad) {
            _gsound_med_butt_press(-1, 0);
            muiTouchpadOpen();
            return;
        }

        if (id == HudElementId::QuickSlots) {
            _gsound_med_butt_press(-1, 0);
            gQuickSlotsOpen = !gQuickSlotsOpen;
            return;
        }

        if (id == HudElementId::More) {
            _gsound_med_butt_press(-1, 0);
            openMore(rect);
            return;
        }

        if (id == HudElementId::Aim) {
            _gsound_med_butt_press(-1, 0);
            muiCombatSetAimMode(!muiCombatAimMode());
            return;
        }

        if (id == HudElementId::CombatView) {
            // The other view, remembered.
            _gsound_med_butt_press(-1, 0);
            settings.touch.combat_view = settings.touch.combat_view == 2 ? 1 : 2;
            settingsSave();
            if (muiIsActionListOpen("hud.targets")) {
                muiCloseActionList();
            }
            return;
        }

        // Skills again while choosing the skill's target: cancel it.
        if (id == HudElementId::Skills && targetingSkill() != SKILL_INVALID) {
            sendCommand({ GameCommandType::Hud, kEventCancelTarget });
            return;
        }

        sendCommand(kElementInfos[static_cast<int>(id)].command);
    }

    // While the game waits for a skill's target: which skill, at the top.
    void buildTargetHint(MuiContext& ui)
    {
        Skill skill = targetingSkill();
        if (skill == SKILL_INVALID) {
            return;
        }

        const MuiTheme& theme = muiTheme();
        std::u32string name = muiDecodeGameText(skillGetName(skill));
        float size = ui.dp(14.0f);
        float iconSize = ui.dp(18.0f);
        float padding = ui.dp(10.0f);
        float width = padding + iconSize + ui.dp(8.0f) + muiTextWidth(name, size) + padding;
        float height = ui.dp(30.0f);
        MuiRect safe = ui.safeRect();
        MuiRect hint = { safe.centerX() - width / 2.0f, safe.y + ui.dp(38.0f), width, height };
        muiFillRoundRect(hint, ui.dp(6.0f), kPanelColor);
        muiStrokeRoundRect(hint, ui.dp(6.0f), ui.dp(1.0f), theme.accent);
        muiDrawIcon(MuiIcon::Target, hint.x + padding + iconSize / 2.0f, hint.centerY(), iconSize, ui.dp(1.6f), theme.accent);
        muiDrawTextAligned(name, { hint.x + padding + iconSize + ui.dp(8.0f), hint.y, width, hint.h }, size, theme.text, MuiAlign::Start, MuiAlign::Center);
    }

    // Long press on a button shows its name instead of acting.
    void updateTooltip(MuiContext& ui, const std::string& widget, const MuiRect& rect, bool pressed, bool longPressed, const HudText& name)
    {
        if (longPressed) {
            gTooltipWidget = widget;
        }

        if (gTooltipWidget != widget) {
            return;
        }

        if (!ui.pointerDown()) {
            gTooltipWidget.clear();
        } else if (pressed) {
            gTooltipAnchor = rect;
            gTooltipText = muiDecodeGameText(text(name));
            gTooltipVisible = true;
        }
    }

    void buildTooltip(MuiContext& ui)
    {
        if (!gTooltipVisible) {
            return;
        }

        const MuiTheme& theme = muiTheme();
        float size = ui.dp(14.0f);
        float padding = ui.dp(10.0f);
        float gap = ui.dp(8.0f);
        MuiRect safe = ui.safeRect();
        float width = std::min(muiTextWidth(gTooltipText, size) + padding * 2.0f, safe.w);
        float height = muiLineHeight(size) + padding;

        // Below buttons in the upper half, above in the lower one.
        float y = gTooltipAnchor.centerY() < safe.centerY()
            ? gTooltipAnchor.bottom() + gap
            : gTooltipAnchor.y - gap - height;
        float x = std::clamp(gTooltipAnchor.centerX() - width / 2.0f, safe.x, safe.right() - width);

        MuiRect bubble = { x, y, width, height };
        muiFillRoundRect(bubble, ui.dp(6.0f), theme.panel);
        muiStrokeRoundRect(bubble, ui.dp(6.0f), ui.dp(1.0f), theme.accent);
        muiDrawTextAligned(gTooltipText, bubble, size, theme.text, MuiAlign::Center, MuiAlign::Center);
    }

    // Icon button; wide buttons (end turn, end combat) also show the name.
    // Buttons on a framed group use the regular button fill.
    void buildButton(MuiContext& ui, HudElementId id, const MuiRect& rect, bool framed)
    {
        const MuiTheme& theme = muiTheme();
        const ElementInfo& info = kElementInfos[static_cast<int>(id)];
        ButtonLook look = buttonLook(id);
        std::string widget = elementWidgetId(id);
        // The view switch shows the view it goes to.
        MuiIcon icon = id == HudElementId::CombatView ? (settings.touch.combat_view == 2 ? MuiIcon::List : MuiIcon::Map) : info.icon;

        bool pressed;
        bool longPressed;
        bool tapped = ui.touchable(widget, rect, &pressed, &longPressed);
        updateTooltip(ui, widget, rect, pressed, longPressed, info.name);

        std::u32string inventoryCost;
        bool inventoryBlocked = false;
        bool inventoryHasCost = id == HudElementId::Inventory && muiInventoryCost(&inventoryCost, &inventoryBlocked);
        bool unavailable = (id == HudElementId::Pipboy && pipboyUnavailableReason() != PipboyUnavailable::None) || inventoryBlocked;

        (void)framed;
        // Metal buttons (mui_skin.h): amber icons, dimmed when not
        // available, an amber rim while on (sneak, highlight).
        // (A dim accent, not a fixed brown: that one is the Classic
        // theme's plate, where the icon was not to be seen at all.)
        MuiColor color = look == ButtonLook::Disabled ? theme.accent.withAlpha(90) : theme.accent;
        bool down = pressed && look != ButtonLook::Disabled;
        if (down) {
            color = theme.buttonText;
        }

        muiSkinButton(ui, rect, down, false);
        if (look == ButtonLook::Active) {
            muiFillRect(rect.inset(ui.dp(2.0f)), kActiveColor.withAlpha(110));
            muiSkinBevel(rect, std::max(ui.dp(2.0f), 1.0f), theme.accent, theme.accent, false);
        }

        float iconSize = std::min(rect.h * 0.5f, ui.dp(22.0f));
        float thickness = ui.dp(1.8f);
        if (rect.w > rect.h * 1.5f && !gButtonIconsOnly) {
            float iconX = rect.x + ui.dp(8.0f) + iconSize / 2.0f;
            muiDrawIcon(icon, iconX, rect.centerY(), iconSize * 0.8f, thickness, color);
            MuiRect labelRect = { iconX + iconSize / 2.0f + ui.dp(2.0f), rect.y, rect.right() - iconX - iconSize / 2.0f - ui.dp(4.0f), rect.h };
            drawLabel(ui, labelRect, muiDecodeGameText(text(info.name)), color, 13.0f);
        } else {
            muiDrawIcon(icon, rect.centerX(), rect.centerY(), iconSize, thickness, color);
        }

        if (unavailable) {
            muiDrawUnavailableOverlay(ui, rect, 6.0f);
        }

        // In combat: what opening the inventory costs (red: not enough).
        if (inventoryHasCost) {
            muiDrawCostBadge(ui, rect, inventoryCost, inventoryBlocked);
        }

        if (!tapped || !gEnabled || look == ButtonLook::Disabled) {
            return;
        }

        activateElement(id, rect);
    }

    // MARK: Status (AP and HP)

    // Lightning and AP number, AP bulbs, heart and HP number across the
    // row.
    void buildStatus(MuiContext& ui, const MuiRect& rect)
    {
        if (gDude == nullptr) {
            return;
        }

        const MuiTheme& theme = muiTheme();
        float numberSize = ui.dp(17.0f);
        float iconSize = ui.dp(15.0f);
        float gap = ui.dp(5.0f);
        float bulbGap = ui.dp(2.0f);

        int hp = critterGetHitPoints(gDude);
        int maxHp = critterGetStat(gDude, STAT_MAXIMUM_HIT_POINTS);
        MuiColor hpColor = kHpWhite;
        if (hp < static_cast<int>(maxHp * 0.25)) {
            hpColor = kHpRed;
        } else if (hp < static_cast<int>(maxHp * 0.5)) {
            hpColor = kHpYellow;
        }

        // AP are always shown like on the bar: empty out of combat, red on
        // other's turn, number only on dude's turn.
        bool showApNumber = isInCombat() && gActionPoints >= 0;
        int bulbCount = std::clamp(gMaxActionPoints, 1, 16);

        std::u32string hpText = muiDecodeUtf8(std::to_string(std::max(hp, 0)).c_str());
        float apNumberWidth = muiTextWidth(U"10", numberSize);
        float hpNumberWidth = muiTextWidth(U"000", numberSize);

        float x = rect.x + ui.dp(2.0f);
        muiDrawIcon(MuiIcon::ActionPoints, x + iconSize / 2.0f, rect.centerY(), iconSize, ui.dp(1.6f), theme.accent);
        x += iconSize + gap;

        if (showApNumber) {
            std::u32string apText = muiDecodeUtf8(std::to_string(gActionPoints).c_str());
            muiDrawTextAligned(apText, { x, rect.y, apNumberWidth, rect.h }, numberSize, kHpWhite, MuiAlign::End, MuiAlign::Center);
        }
        x += apNumberWidth + gap;

        // HP on the right, bulbs take the rest (up to 9 dp).
        float hpNumberX = rect.right() - ui.dp(2.0f) - hpNumberWidth;
        float heartX = hpNumberX - gap - iconSize;
        muiDrawIcon(MuiIcon::HitPoints, heartX + iconSize / 2.0f, rect.centerY(), iconSize * 0.9f, ui.dp(1.6f), theme.accent);
        muiDrawTextAligned(hpText, { hpNumberX, rect.y, hpNumberWidth, rect.h }, numberSize, hpColor, MuiAlign::End, MuiAlign::Center);

        float available = heartX - gap * 2.0f - x;
        float bulbSize = std::clamp((available + bulbGap) / bulbCount - bulbGap, ui.dp(3.0f), ui.dp(9.0f));
        float bulbY = rect.centerY() - bulbSize / 2.0f;
        for (int index = 0; index < bulbCount; index++) {
            MuiColor color = kBulbEmpty;
            if (gActionPoints == -1) {
                color = kBulbRed;
            } else if (index < gActionPoints) {
                color = kBulbGreen;
            } else if (index < gActionPoints + gBonusActionPoints) {
                color = kBulbYellow;
            }
            muiFillRoundRect({ x, bulbY, bulbSize, bulbSize }, ui.dp(2.0f), color);
            x += bulbSize + bulbGap;
        }
    }

    // MARK: Weapon

    // Item button: item art, action name (top right), AP cost (bottom left),
    // aimed mark (bottom right) like on the bar, ammo bar at the right edge.
    void buildWeapon(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();

        InterfaceItemButtonInfo info;
        if (!interfaceGetItemButtonInfo(&info)) {
            return;
        }

        bool pressed;
        bool tapped = ui.touchable(elementWidgetId(HudElementId::Weapon), rect, &pressed);
        bool active = pressed && !info.disabled;

        muiSkinButton(ui, rect, active, false);

        int quantity;
        int capacity;
        bool hasAmmo = !info.disabled && interfaceGetCurrentItemAmmo(&quantity, &capacity);
        float padding = ui.dp(6.0f);
        float barWidth = ui.dp(4.0f);
        MuiRect content = rect.inset(padding);
        if (hasAmmo) {
            content.w -= barWidth + padding;
        }

        Uint8 alpha = info.disabled ? 110 : 255;
        MuiColor color = theme.accent.withAlpha(alpha);

        if (info.itemFrmId.valid()) {
            int width;
            int height;
            SDL_Texture* texture = muiArtTexture(info.itemFrmId, 0, &width, &height);
            if (texture != nullptr) {
                muiDrawTexture(texture, muiFitRect(content, static_cast<float>(width), static_cast<float>(height)), { 255, 255, 255, alpha });
            }
        } else {
            muiDrawIcon(MuiIcon::Fist, content.centerX(), content.centerY(), content.h * 0.6f, ui.dp(2.0f), color);
        }

        float textSize = ui.dp(11.0f);
        if (info.textFrmId.valid()) {
            drawShadowedText(ui, actionName(info.textFrmId), content, textSize, color, MuiAlign::End, MuiAlign::Start);
        }

        if (info.actionPoints >= 0) {
            float iconSize = ui.dp(12.0f);
            float lineHeight = muiLineHeight(ui.dp(13.0f));
            muiDrawIcon(MuiIcon::ActionPoints, content.x + iconSize / 2.0f, content.bottom() - lineHeight / 2.0f, iconSize, ui.dp(1.4f), color);
            MuiRect costRect = { content.x + iconSize + ui.dp(3.0f), content.bottom() - lineHeight, content.w, lineHeight };
            drawShadowedText(ui, muiDecodeUtf8(std::to_string(info.actionPoints).c_str()), costRect, ui.dp(13.0f), kHpWhite.withAlpha(alpha), MuiAlign::Start, MuiAlign::Center);
        }

        if (info.aiming) {
            float aimSize = ui.dp(16.0f);
            muiDrawIcon(MuiIcon::Aim, content.right() - aimSize / 2.0f, content.bottom() - aimSize / 2.0f, aimSize, ui.dp(1.5f), color);
        }

        if (hasAmmo) {
            MuiRect bar = { rect.right() - padding - barWidth, rect.y + padding, barWidth, rect.h - padding * 2.0f };
            muiFillRoundRect(bar, ui.dp(2.0f), kBulbEmpty);
            float ratio = std::clamp(static_cast<float>(quantity) / capacity, 0.0f, 1.0f);
            if (ratio > 0.0f) {
                float filled = bar.h * ratio;
                muiFillRoundRect({ bar.x, bar.bottom() - filled, bar.w, filled }, ui.dp(2.0f), theme.accent);
            }
            muiStrokeRoundRect(bar, ui.dp(2.0f), ui.dp(1.0f), quantity == 0 ? kWarning : theme.buttonBorder);
        }

        if (tapped && gEnabled && !info.disabled) {
            sendCommand(kElementInfos[static_cast<int>(HudElementId::Weapon)].command);
        }
    }

    // Attack modes strip: mode names, aimed modes are a crosshair right after
    // their base mode, reload is an icon. Fixed width, scrolls sideways
    // with a position bar when it overflows.
    void buildModes(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();

        gModeChips.clear();

        InterfaceItemAction actions[INTERFACE_ITEM_ACTION_COUNT];
        int count = interfaceGetAvailableItemActions(actions, INTERFACE_ITEM_ACTION_COUNT);

        // Only one way to use the item - the weapon button says it all.
        if (count < 2) {
            return;
        }

        InterfaceItemAction current = interfaceGetCurrentItemAction();
        int quantity = 0;
        int capacity = 0;
        bool empty = interfaceGetCurrentItemAmmo(&quantity, &capacity) && quantity == 0;

        struct Chip {
            InterfaceItemAction action;
            MuiIcon icon;
            std::u32string label;
            float chipWidth;
        };

        // The Pip-Boy face is wide: smaller names and tighter chips keep all modes in view.
        float textSize = muiSkinPipboy() ? ui.dp(10.0f) : ui.dp(12.0f);
        float padding = muiSkinPipboy() ? ui.dp(6.0f) : ui.dp(10.0f);
        std::vector<Chip> chips;
        int selectedIndex = 0;
        for (int index = 0; index < count; index++) {
            bool aiming;
            InterfaceFrmId frmId = interfaceGetItemActionFrmId(actions[index], &aiming);

            Chip chip = { actions[index], MuiIcon::Count, std::u32string(), std::min(rect.h, ui.dp(34.0f)) };
            if (aiming) {
                chip.icon = MuiIcon::Aim;
            } else if (actions[index] == INTERFACE_ITEM_ACTION_RELOAD) {
                chip.icon = MuiIcon::Reload;
            } else {
                chip.label = actionName(frmId);
                chip.chipWidth = std::min(muiTextWidth(chip.label, textSize) + padding * 2.0f, rect.w);
            }

            if (actions[index] == current) {
                selectedIndex = index;
            }
            chips.push_back(chip);
        }

        float gap = ui.dp(6.0f);
        bool fitChips = ui.surface == MuiSurface::Bottom && settings.touch.dashboard_layout == 2 && count <= 4;
        if (fitChips) {
            float width = (rect.w - gap * (count - 1)) / count;
            for (Chip& chip : chips) {
                chip.chipWidth = width;
            }
        }
        float total = 0.0f;
        std::vector<float> starts;
        for (const Chip& chip : chips) {
            total += total > 0.0f ? gap : 0.0f;
            starts.push_back(total);
            total += chip.chipWidth;
        }

        // Chips over the top, the position bar's place under them always
        // (the group keeps its height whatever the weapon).
        float barHeight = ui.dp(3.0f);
        float barGap = ui.dp(8.0f);
        MuiRect strip = { rect.x, rect.y, rect.w, rect.h - barHeight - barGap };
        bool overflow = total > strip.w;

        // A finger moves the modes sideways; a mode chosen anew (the weapon
        // switched, a key) is brought into view once.
        float offset = ui.scrollHorizontal("hud.mode", strip, total);
        int shownKey = static_cast<int>(current) * 64 + count;
        if (shownKey != gModeShownKey) {
            gModeShownKey = shownKey;
            float maxOffset = std::max(total - strip.w, 0.0f);
            float start = starts[selectedIndex];
            float end = start + chips[selectedIndex].chipWidth;
            float wanted = offset;
            if (start < offset) {
                wanted = start;
            } else if (end > offset + strip.w) {
                wanted = end - strip.w;
            } else if (offset == 0.0f && overflow && selectedIndex == count - 1) {
                wanted = maxOffset;
            }
            if (wanted != offset) {
                offset = std::clamp(wanted, 0.0f, maxOffset);
                ui.setScroll("hud.mode", offset);
            }
        }

        // Right aligned when they fit (the group is attached to the right
        // edge).
        float left = overflow ? strip.x - offset : strip.right() - total;

        muiPushClip(strip);
        for (int index = 0; index < count; index++) {
            const Chip& chip = chips[index];
            MuiRect chipRect = { left + starts[index], strip.y, chip.chipWidth, strip.h };
            ModeChip modeChip = { chip.action, { 0, 0, 0, 0 } };
            bool visible = chipRect.right() > strip.x && chipRect.x < strip.right();
            if (visible) {
                // Only its visible part takes touches.
                float touchLeft = std::max(chipRect.x, strip.x);
                float touchRight = std::min(chipRect.right(), strip.right());
                MuiRect touchRect = { touchLeft, chipRect.y, touchRight - touchLeft, chipRect.h };
                modeChip.rect = touchRect;

                bool pressed;
                bool tapped = ui.touchable("hud.mode." + std::to_string(index), touchRect, &pressed);

                bool selected = chip.action == current;
                bool warning = chip.action == INTERFACE_ITEM_ACTION_RELOAD && empty;
                MuiColor fill = pressed ? theme.buttonPressed : (selected ? theme.buttonPrimary : theme.button);
                MuiColor border = selected || pressed ? theme.accent : (warning ? kWarning : theme.buttonBorder);
                MuiColor color = selected && !pressed ? theme.buttonPrimaryText : (warning ? kWarning : theme.accent);
                muiFillRoundRect(chipRect, ui.dp(6.0f), fill);
                muiStrokeRoundRect(chipRect, ui.dp(6.0f), ui.dp(warning ? 2.0f : 1.0f), border);

                if (chip.icon != MuiIcon::Count) {
                    muiDrawIcon(chip.icon, chipRect.centerX(), chipRect.centerY(), strip.h * 0.56f, ui.dp(1.6f), color);
                } else {
                    float size = fitChips ? muiFitTextSize(chip.label, chipRect.w - ui.dp(4.0f), textSize, ui.dp(10.0f)) : textSize;
                    muiDrawTextAligned(chip.label, chipRect, size, color, MuiAlign::Center, MuiAlign::Center);
                }

                if (tapped && gEnabled) {
                    sendCommand({ GameCommandType::Hud, kEventModeBase + index });
                }
            }
            gModeChips.push_back(modeChip);
        }

        // The edges with modes beyond them fade into the panel.
        if (overflow) {
            float fade = ui.dp(28.0f);
            MuiColor clear = kPanelColor.withAlpha(0);
            MuiColor solid = kPanelColor.withAlpha(235);
            if (offset > 0.5f) {
                muiFillHorizontalGradient({ strip.x, strip.y, fade, strip.h }, solid, clear);
            }
            if (offset < total - strip.w - 0.5f) {
                muiFillHorizontalGradient({ strip.right() - fade, strip.y, fade, strip.h }, clear, solid);
            }
        }
        muiPopClip();

        // Where the visible part is in the whole list (not touchable): the
        // track always, its thumb when the modes don't fit.
        MuiRect track = { strip.x, strip.bottom() + barGap, strip.w, barHeight };
        muiFillRoundRect(track, barHeight / 2.0f, theme.buttonBorder.withAlpha(70));
        if (overflow) {
            float thumbWidth = std::max(track.w * strip.w / total, ui.dp(16.0f));
            float maxOffset = total - strip.w;
            float thumbX = track.x + (track.w - thumbWidth) * std::clamp(offset / maxOffset, 0.0f, 1.0f);
            muiFillRoundRect({ thumbX, track.y, thumbWidth, track.h }, barHeight / 2.0f, theme.accent);
        }
    }

    // MARK: Indicators

    void buildIndicators(MuiContext& ui, const MuiRect& rect)
    {
        float size = ui.dp(12.0f);
        float padding = ui.dp(8.0f);
        float gap = ui.dp(6.0f);

        std::vector<std::u32string> texts;
        std::vector<float> widths;
        float total = 0.0f;
        for (const InterfaceIndicator& indicator : gIndicators) {
            texts.push_back(muiDecodeGameText(indicator.text));
            widths.push_back(muiTextWidth(texts.back(), size) + padding * 2.0f);
            total += widths.back() + (total > 0.0f ? gap : 0.0f);
        }

        float x = rect.x + std::max((rect.w - total) / 2.0f, 0.0f);
        unsigned char* palette = directDrawGetPalette();
        for (size_t index = 0; index < gIndicators.size(); index++) {
            if (x + widths[index] > rect.right()) {
                break;
            }

            // Indicator color is a palette index (green - good, red - bad,
            // custom for sfall tags).
            Color paletteColor = gIndicators[index].color;
            MuiColor color = {
                static_cast<Uint8>(palette[paletteColor * 3] << 2),
                static_cast<Uint8>(palette[paletteColor * 3 + 1] << 2),
                static_cast<Uint8>(palette[paletteColor * 3 + 2] << 2),
                255,
            };

            MuiRect chip = { x, rect.y, widths[index], rect.h };
            drawPanel(ui, chip, kPanelColor, color);
            muiDrawTextAligned(texts[index], chip, size, color, MuiAlign::Center, MuiAlign::Center);
            x += widths[index] + gap;
        }
    }

    // MARK: Messages

    std::vector<std::u32string> wrapMessages(const std::vector<std::string>& messages, float width, float size, bool bullets)
    {
        std::vector<std::u32string> lines;
        for (const std::string& message : messages) {
            std::u32string text = muiDecodeGameText(message.c_str());
            if (bullets) {
                text = U"• " + text;
            }
            std::vector<std::u32string> wrapped = muiWrapText(text, width, size);
            lines.insert(lines.end(), wrapped.begin(), wrapped.end());
        }
        return lines;
    }

    // New messages pop up next to the log button for a few seconds.
    // Message log panel: scrolls with the finger, newest at the bottom.
    void buildLog(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        float size = ui.dp(14.0f);
        float padding = ui.dp(10.0f);

        muiSkinWell(ui, rect);

        std::vector<std::string> messages(gMessages.begin(), gMessages.end());
        MuiRect content = rect.inset(padding);
        std::vector<std::u32string> lines = wrapMessages(messages, content.w, size, true);
        float lineHeight = muiLineHeight(size);
        float height = lines.size() * lineHeight;

        if (gLogScrollToEnd) {
            ui.setScroll("hud.log", std::max(height - content.h, 0.0f));
            gLogScrollToEnd = false;
        }

        float offset = ui.scroll("hud.log", content, height);

        muiPushClip(content);
        float y = content.y - offset + std::max(content.h - height, 0.0f);
        for (const std::u32string& line : lines) {
            if (y + lineHeight >= content.y && y <= content.bottom()) {
                muiDrawText(line, content.x, y, size, theme.text);
            }
            y += lineHeight;
        }
        muiPopClip();
    }

    // MARK: Highlight

    // Highlight button: outlines what can be picked up or searched, by the
    // options of sfall's highlighting mod (`[Highlighting]` of
    // mods\sfall-mods.ini, gl_highlighting.ssl, which works while its key is
    // held) with the same rules and colors, toggled instead of held. Own
    // options in the same section: IncludeNoHighlight=1 - also objects the
    // game keeps out of highlighting (the mod only lets containers through),
    // ExcludePids=a,b,... - protos never outlined.
    struct HighlightConfig {
        bool containers = false;
        bool corpses = false;
        bool critters = false;
        bool checkLineOfSight = false;
        bool includeNoHighlight = false;
        int itemColor = 16;
        int containerColor = 32;
        int containerEmptyColor = 4;
        int corpseColor = 32;
        int corpseEmptyColor = 4;
        int motionScanner = 0;
        std::vector<int> excludedPids;
    };

    constexpr HudText kTextNoMotionSensor = { 170, "You aren't carrying a motion sensor." };
    constexpr HudText kTextMotionSensorEmpty = { 171, "Your motion sensor is out of charge." };

    // Objects outlined by the highlight, with the outline they got. Keys are
    // only compared with live objects, never dereferenced.
    std::unordered_map<Object*, int> gHighlighted;

    int highlightOption(const char* key, int fallback)
    {
        std::string triplet = std::string("mods\\sfall-mods.ini|Highlighting|") + key;
        int value = fallback;
        sfall_ini_get_int(triplet.c_str(), &value);
        return value;
    }

    HighlightConfig readHighlightConfig()
    {
        HighlightConfig config;
        config.containers = highlightOption("Containers", 0) != 0;
        config.corpses = highlightOption("Corpses", 0) != 0;
        config.critters = highlightOption("Critters", 0) != 0;
        config.checkLineOfSight = highlightOption("CheckLOS", 0) != 0;
        config.includeNoHighlight = highlightOption("IncludeNoHighlight", 0) != 0;
        config.motionScanner = highlightOption("MotionScanner", 0);

        // Fallbacks as in the mod.
        config.itemColor = highlightOption("OutlineColor", 16);
        if (config.itemColor < 1) config.itemColor = 64;
        config.containerColor = highlightOption("OutlineColorContainers", 32);
        if (config.containerColor < 1) config.containerColor = 64;
        config.containerEmptyColor = highlightOption("OutlineColorContainersEmpty", 4);
        if (config.containerEmptyColor < 0) config.containerEmptyColor = 64;
        config.corpseColor = highlightOption("OutlineColorCorpses", 32);
        if (config.corpseColor < 1) config.corpseColor = 64;
        config.corpseEmptyColor = highlightOption("OutlineColorCorpsesEmpty", 4);
        if (config.corpseEmptyColor < 0) config.corpseEmptyColor = 64;

        char excluded[512] = "";
        sfall_ini_get_string("mods\\sfall-mods.ini|Highlighting|ExcludePids", excluded, sizeof(excluded));
        for (char* token = strtok(excluded, ", "); token != nullptr; token = strtok(nullptr, ", ")) {
            config.excludedPids.push_back(atoi(token));
        }
        return config;
    }

    // Nothing blocks the sight from dude to the object. The mod checks the
    // line of fire, where people and critter statues standing between hide
    // things at dude's feet; CheckLOS is "only in the player's
    // line-of-sight", so walls and opaque objects block, critters don't.
    bool dudeCanSee(Object* object)
    {
        Object* obstacle = nullptr;
        _make_straight_path_func(gDude, gDude->tile, object->tile, nullptr, &obstacle, 0, _obj_sight_blocking_at);
        return obstacle == nullptr || obstacle == object || obstacle->tile == object->tile;
    }

    bool dudeCanHear(Object* object)
    {
        int distance = critterGetStat(gDude, STAT_PERCEPTION) * 5;
        if ((object->flags & OBJECT_TRANS_GLASS) != 0) {
            distance /= 2;
        }
        return objectGetDistanceBetween(gDude, object) <= distance;
    }

    // Outline the highlight wants for the object, 0 - none.
    int highlightOutline(Object* object, const HighlightConfig& config)
    {
        if ((object->flags & OBJECT_HIDDEN) != 0) {
            return 0;
        }

        int pid = object->pid & 0xFFFFFF;
        if (std::find(config.excludedPids.begin(), config.excludedPids.end(), pid) != config.excludedPids.end()) {
            return 0;
        }

        ObjectType type = FrmId(object).objectType();
        if (type == OBJ_TYPE_ITEM) {
            bool container = itemGetType(object) == ITEM_TYPE_CONTAINER;
            if (container && !config.containers) {
                return 0;
            }
            if ((object->flags & OBJECT_NO_HIGHLIGHT) != 0 && !container && !config.includeNoHighlight) {
                return 0;
            }
            if (config.checkLineOfSight && !dudeCanSee(object)) {
                return 0;
            }
            if (container) {
                return object->data.inventory.length == 0 ? config.containerEmptyColor : config.containerColor;
            }
            return config.itemColor;
        }

        if (type != OBJ_TYPE_CRITTER || object == gDude) {
            return 0;
        }

        if (critterIsDead(object)) {
            if (!config.corpses || critterFlagCheck(object, CRITTER_NO_STEAL)) {
                return 0;
            }
            if (config.checkLineOfSight && !dudeCanSee(object)) {
                return 0;
            }
            return object->data.inventory.length == 0 ? config.corpseEmptyColor : config.corpseColor;
        }

        // Living critters as combat highlights them; in combat the game
        // outlines them itself.
        if (!config.critters || isInCombat()) {
            return 0;
        }
        if (object->data.critter.combat.team == gDude->data.critter.combat.team) {
            return OUTLINE_TYPE_FRIENDLY;
        }
        if (!dudeCanSee(object)) {
            return dudeCanHear(object) ? OUTLINE_TYPE_BLOCKED : 0;
        }
        return OUTLINE_TYPE_HOSTILE;
    }

    void setObjectOutline(Object* object, int outline)
    {
        // The rect of an outlined object covers its outline.
        Rect before;
        objectGetRect(object, &before);
        object->outline = static_cast<OutlineType>(outline);
        Rect after;
        objectGetRect(object, &after);
        rectUnion(&before, &after, &before);
        tileWindowRefreshRect(&before, object->elevation);
    }

    // Outlines what should be outlined on the current elevation now (objects
    // appear, disappear, come into sight) and takes the outline off what
    // shouldn't. Objects outlined by others (combat, the object dude acts on)
    // are left alone.
    void applyHighlight()
    {
        // Entries of other elevations stay, so switching off clears them too.
        HighlightConfig config = readHighlightConfig();
        for (Object* object = objectFindFirstAtElevation(gElevation); object != nullptr; object = objectFindNextAtElevation()) {
            auto it = gHighlighted.find(object);
            bool ours = it != gHighlighted.end() && object->outline == it->second;
            if (!ours) {
                if (it != gHighlighted.end()) {
                    gHighlighted.erase(it);
                }
                if (object->outline != OUTLINE_TYPE_NONE) {
                    continue;
                }
            }

            int outline = highlightOutline(object, config);
            if (outline != 0) {
                if (object->outline != outline) {
                    setObjectOutline(object, outline);
                }
                gHighlighted[object] = outline;
            } else if (ours) {
                setObjectOutline(object, OUTLINE_TYPE_NONE);
                gHighlighted.erase(object);
            }
        }
    }

    void clearHighlight()
    {
        for (int elevation = 0; elevation < ELEVATION_COUNT; elevation++) {
            for (Object* object = objectFindFirstAtElevation(elevation); object != nullptr; object = objectFindNextAtElevation()) {
                auto it = gHighlighted.find(object);
                if (it != gHighlighted.end() && object->outline == it->second) {
                    setObjectOutline(object, OUTLINE_TYPE_NONE);
                }
            }
        }
        gHighlighted.clear();
    }

    // The mod's MotionScanner option: 1 - a motion sensor must be carried,
    // 2 - and each switching on takes a charge.
    bool highlightMotionScannerAllows()
    {
        int mode = highlightOption("MotionScanner", 0);
        if (mode == 0) {
            return true;
        }

        Object* scanner = objectGetCarriedObjectByProtoId(gDude, ItemProtoTypeId::MotionSensor);
        if (scanner == nullptr) {
            displayMonitorAddMessage(const_cast<char*>(text(kTextNoMotionSensor)));
            return false;
        }

        if (mode >= 2) {
            if (miscItemGetCharges(scanner) <= 0) {
                displayMonitorAddMessage(const_cast<char*>(text(kTextMotionSensorEmpty)));
                return false;
            }
            miscItemConsumeCharge(scanner);
        }
        return true;
    }

    void setHighlight(bool active)
    {
        if (gHighlightActive == active) {
            return;
        }

        if (active && !highlightMotionScannerAllows()) {
            return;
        }

        gHighlightActive = active;
        gHighlightTime = getTicks();
        if (active) {
            applyHighlight();
        } else {
            clearHighlight();
        }
    }

    void ticker()
    {
        if (!gInitialized) {
            return;
        }

        // Items appear (dropped, map changed), keep them outlined.
        unsigned int now = getTicks();
        if (gHighlightActive && getTicksBetween(now, gHighlightTime) >= kHighlightRefreshMs) {
            gHighlightTime = now;
            if (gGameLoaded) {
                applyHighlight();
            }
        }
    }

    // On the map: closes the log, then opens the game's menu (Esc).
    void HudScreen::back()
    {
        if (gLogOpen) {
            gLogOpen = false;
            return;
        }

        // The touchpad page takes the back button itself.
        if (muiTouchpadIsOpen()) {
            return;
        }

        if (gEnabled) {
            gameCommandPost(GameCommandType::Menu);
        }
    }

    bool HudScreen::isActive()
    {
        if (!hudVisible()) {
            gCombatMapMarkers.clear();
            gCombatMapTap.clear();
            gElementRects.clear();
            gModeChips.clear();
            gPendingElement = -1;
            return false;
        }
        return true;
    }

    // What was chosen in the More list, [more] - its button.
    void runPendingElement(const MuiRect& more)
    {
        if (gPendingElement == -1) {
            return;
        }

        int pending = gPendingElement;
        gPendingElement = -1;
        if (pending == kMoreParty) {
            _gsound_med_butt_press(-1, 0);
            gPartyPanel = !gPartyPanel;
        } else if (gEnabled) {
            if (pending == static_cast<int>(HudElementId::Log)) {
                gPartyPanel = false;
            }
            activateElement(static_cast<HudElementId>(pending), more);
        }
    }

    // The combat views' map (`[touch] combat_view` 2): the live map held on
    // the fight, each enemy in sight a marker with the chance to hit it. A
    // tap on a marker is the attack (in aim mode: the body to pick a part
    // on); a tap on the map does nothing.
    void buildCombatMap(MuiContext& ui, const MuiCombatViewLayout& layout)
    {
        themedWell(ui, layout.area);
        const MuiRect& inner = layout.map;
        Map map = mapGetCurrentMap();
        if (!mapIsValid(map) || gDude == nullptr || gDude->tile == -1 || inner.w <= 0.0f || inner.h <= 0.0f) {
            gCombatMapMarkers.clear();
            gCombatMapTap.clear();
            return;
        }

        std::string key = "hud.combatmap." + std::to_string(map) + "." + std::to_string(gElevation);
        if (key != gCombatMapKey || gLiveMapTime == 0 || ui.now - gLiveMapTime >= kLiveMapRefreshMs) {
            automapGetLiveView(gElevation, &gLiveMapView);
            gLiveMapTime = ui.now != 0 ? ui.now : 1;
        }
        gCombatMap.setTiles(key, gLiveMapView.tiles, HEX_GRID_WIDTH, HEX_GRID_HEIGHT);
        if (key != gCombatMapKey) {
            gCombatMapKey = key;
            gCombatMapFramed = false;
            gCombatMapMarkers.clear();
            gCombatMapTap.clear();
        }
        if (gCombatMap.isEmpty()) {
            gCombatMapMarkers.clear();
            gCombatMapTap.clear();
            return;
        }
        gCombatMap.setFloors(gLiveMapView.floors, kAutomapFloorWidth, kAutomapFloorHeight);

        std::vector<MuiMapMarker> markers;
        std::vector<MuiMapLabel> labels;
        muiAutomapDetail(gLiveMapView, false, &markers, &labels);

        // The fight: dude and the enemies in sight, in the map's tiles (its
        // columns are mirrored).
        auto tileX = [](int tile) { return static_cast<float>(HEX_GRID_WIDTH - 1 - tile % HEX_GRID_WIDTH); };
        auto tileY = [](int tile) { return static_cast<float>(tile / HEX_GRID_WIDTH); };
        std::vector<MuiCombatTarget> targets = muiCombatTargets();
        float minX = tileX(gDude->tile);
        float maxX = minX;
        float minY = tileY(gDude->tile);
        float maxY = minY;
        for (const MuiCombatTarget& target : targets) {
            if (target.combatant.critter->tile == -1) {
                continue;
            }
            minX = std::min(minX, tileX(target.combatant.critter->tile));
            maxX = std::max(maxX, tileX(target.combatant.critter->tile));
            minY = std::min(minY, tileY(target.combatant.critter->tile));
            maxY = std::max(maxY, tileY(target.combatant.critter->tile));
        }

        // Zoomed to hold it when the fight starts, and out again only
        // when it grows past that (a pinch is the player's otherwise);
        // centred on it unless a finger moved the map a moment ago.
        MuiFightFrame frame = muiFightFrame(tileX(gDude->tile), tileY(gDude->tile), minX, maxX, minY, maxY, inner.w / ui.dp(1.0f), inner.h / ui.dp(1.0f));
        if (!gCombatMapFramed || frame.tileDp < gCombatMapZoom - 0.01f) {
            gCombatMapFramed = true;
            gCombatMapZoom = frame.tileDp;
            gCombatMap.zoomTo(frame.tileDp);
        }
        unsigned int touched = gCombatMap.lastTouchTime();
        if (!ui.pointerDown() && (touched == 0 || ui.now - touched >= kLiveMapHoldMs)) {
            gCombatMap.follow(frame.centerX + 0.5f, frame.centerY + 0.5f);
        }

        gCombatMap.controlStrip = layout.mapControls;
        gCombatMap.showControls = layout.mapControls.w > 0.0f;
        gCombatMap.inertTaps = true;
        gCombatMap.build(ui, "hud.combatmap", inner, markers, &labels);
        if (gCombatMap.tapStarted) {
            gCombatMapTap.clear();
            std::vector<MuiRect> rects;
            rects.reserve(gCombatMapMarkers.size());
            for (const CombatMapMarker& marker : gCombatMapMarkers) {
                rects.push_back(marker.rect);
            }
            for (int index : muiTargetsAt(rects, ui.pointerX(), ui.pointerY())) {
                gCombatMapTap.push_back(gCombatMapMarkers[index]);
            }
        }
        gCombatMapMarkers.clear();
        muiPushClip(inner);

        float dudeX;
        float dudeY;
        if (gCombatMap.tileToScreen(tileX(gDude->tile), tileY(gDude->tile), &dudeX, &dudeY)) {
            drawLiveMapDude(ui, dudeX, dudeY);
        }

        // The markers, where the map is now.
        std::vector<MuiRect> chips;
        for (const MuiCombatTarget& target : targets) {
            float x;
            float y;
            int tile = target.combatant.critter->tile;
            if (tile == -1 || !gCombatMap.tileToScreen(tileX(tile), tileY(tile), &x, &y)) {
                continue;
            }

            float reach = ui.dp(20.0f);
            float left = std::max(x - reach, inner.x);
            float top = std::max(y - reach, inner.y);
            MuiRect hitRect = { left, top, std::min(x + reach, inner.right()) - left, std::min(y + reach, inner.bottom()) - top };
            gCombatMapMarkers.push_back({ hitRect, target });
            ui.mark(muiCombatTargetWidgetId("combat.target", target.combatant), hitRect, target.active);

            float radius = ui.dp(9.0f);
            if (ui.pointerDown() && !ui.secondPointerDown()
                && std::any_of(gCombatMapTap.begin(), gCombatMapTap.end(), [&](const CombatMapMarker& marker) {
                       return marker.target.active && marker.target.combatant == target.combatant;
                   })) {
                muiFillCircle(x, y, radius, target.color.withAlpha(110));
            }
            muiStrokeCircle(x, y, radius, ui.dp(2.0f), target.color);
            muiFillCircle(x, y, ui.dp(2.5f), target.color);

            // The chance next to the marker: over it, else under, right or
            // left of it - the first place inside the map that is not on
            // another enemy's chance.
            std::u32string chance = muiDecodeUtf8((target.chance >= 0 ? std::to_string(target.chance) + "%" : std::string("--")).c_str());
            float size = ui.dp(12.0f);
            float chipHeight = ui.dp(18.0f);
            float chipWidth = muiTextWidth(chance, size) + ui.dp(10.0f);
            float away = radius + ui.dp(3.0f);
            const MuiRect places[] = {
                { x - chipWidth / 2.0f, y - away - chipHeight, chipWidth, chipHeight },
                { x - chipWidth / 2.0f, y + away, chipWidth, chipHeight },
                { x + away, y - chipHeight / 2.0f, chipWidth, chipHeight },
                { x - away - chipWidth, y - chipHeight / 2.0f, chipWidth, chipHeight },
            };
            MuiRect chip = places[0];
            for (const MuiRect& place : places) {
                bool free = place.x >= inner.x && place.right() <= inner.right() && place.y >= inner.y && place.bottom() <= inner.bottom();
                for (const MuiRect& other : chips) {
                    free = free && !muiRectsOverlap(place, other);
                }
                if (free) {
                    chip = place;
                    break;
                }
            }
            chips.push_back(chip);
            muiFillRoundRect(chip, ui.dp(4.0f), muiRgb(0x070A06, 225));
            muiStrokeRoundRect(chip, ui.dp(4.0f), ui.dp(1.0f), target.color);
            muiDrawTextAligned(chance, chip, size, target.color, MuiAlign::Center, MuiAlign::Center);
        }
        muiPopClip();

        // Not dude's turn: said on the map (nothing on it answers a tap).
        if (!gCombatButtonsEnabled) {
            std::u32string label = muiDecodeGameText(text(kTextEnemyTurn));
            float size = ui.dp(13.0f);
            MuiRect chip = { inner.x + ui.dp(6.0f), inner.y + ui.dp(6.0f), std::min(muiTextWidth(label, size) + ui.dp(16.0f), inner.w - ui.dp(12.0f)), ui.dp(24.0f) };
            muiFillRoundRect(chip, ui.dp(5.0f), muiRgb(0x070A06, 225));
            muiStrokeRoundRect(chip, ui.dp(5.0f), ui.dp(1.0f), kCombatRed);
            muiDrawTextAligned(muiShortenText(label, chip.w - ui.dp(8.0f), size), chip, size, kCombatRed, MuiAlign::Center, MuiAlign::Center);
        }
        if (!gCombatMap.tapped) {
            if (!ui.pointerDown()) {
                gCombatMapTap.clear();
            }
            return;
        }

        auto picked = std::move(gCombatMapTap);
        gCombatMapTap.clear();
        for (CombatMapMarker& marker : picked) {
            marker.target.active = marker.target.active && std::any_of(targets.begin(), targets.end(), [&](const MuiCombatTarget& target) {
                return target.combatant == marker.target.combatant && target.active;
            });
        }
        auto active = std::find_if(picked.begin(), picked.end(), [](const CombatMapMarker& marker) {
            return marker.target.active;
        });
        if (active == picked.end()) {
            return;
        }
        if (picked.size() == 1) {
            muiCombatTapTarget(active->target.combatant);
            return;
        }

        // Markers under one finger: the player says which.
        std::vector<MuiCombatant> candidates;
        std::vector<MuiActionItem> items;
        for (const CombatMapMarker& marker : picked) {
            const MuiCombatTarget& target = marker.target;
            candidates.push_back(target.combatant);
            MuiActionItem item = { MuiIcon::Target, target.name };
            item.detail = muiDecodeUtf8((target.chance >= 0 ? std::to_string(target.chance) + "%" : std::string("--")).c_str());
            item.enabled = target.active;
            items.push_back(std::move(item));
        }
        muiShowActionList(
            "hud.targets", items, active->rect, active->rect,
            [candidates = std::move(candidates)](int index) {
                if (index >= 0 && index < static_cast<int>(candidates.size())) {
                    muiCombatTapTarget(candidates[index]);
                }
            },
            []() { return hudVisible() && muiCombatView() == 2; });
    }

    // The combat views (`[touch] combat_view` 1 the list, 2 the map): the
    // action points, HP, the weapon and its modes; the enemies; one row of
    // buttons along the bottom edge.
    void buildCombatView(MuiContext& ui)
    {
        bool mapView = settings.touch.combat_view == 2;

        bool quickSlots = muiQuickUseEnabled();
        if (!quickSlots) {
            gQuickSlotsOpen = false;
        }

        std::vector<HudElementId> row = { HudElementId::SwapHands, HudElementId::Aim };
        if (quickSlots) {
            row.push_back(HudElementId::QuickSlots);
        }
        row.insert(row.end(), { HudElementId::Inventory, HudElementId::CombatView, HudElementId::More, HudElementId::EndTurn, HudElementId::EndCombat });

        // Keep the end actions in the main row when HUD scaling narrows it.
        int columns = muiCombatButtonColumns(ui.safeRect(), ui.dp(1.0f));
        gCombatOverflow.clear();
        for (HudElementId optional : { HudElementId::Inventory, HudElementId::QuickSlots, HudElementId::SwapHands }) {
            if (static_cast<int>(row.size()) <= columns) break;
            auto it = std::find(row.begin(), row.end(), optional);
            if (it != row.end()) {
                row.erase(it);
                gCombatOverflow.push_back(optional);
            }
        }
        MuiCombatViewLayout layout = muiCombatViewLayout(ui.safeRect(), ui.dp(1.0f), static_cast<int>(row.size()), 2, gQuickSlotsOpen ? muiQuickUseHeight(ui) : 0.0f, mapView);

        // SNEAK, POISONED...: under the weapon's name when there are any.
        MuiRect weapon = layout.weapon;
        if (!gIndicators.empty()) {
            weapon.h = layout.weapon.h * 0.5f;
            buildIndicators(ui, { layout.weapon.x, weapon.bottom(), layout.weapon.w, layout.weapon.h - weapon.h });
        }
        muiCombatHeaderBuild(ui, layout.points, layout.health, weapon);
        buildModes(ui, layout.modes);

        MuiRect more;
        gButtonIconsOnly = true;
        for (size_t index = 0; index < row.size(); index++) {
            HudElementId id = row[index];
            gElementRects[static_cast<int>(id)] = layout.buttons[index];
            if (id == HudElementId::More) {
                more = layout.buttons[index];
            }
            buildButton(ui, id, layout.buttons[index], false);
        }
        gButtonIconsOnly = false;

        // What opens next to a button that is in the More list here opens
        // next to More.
        for (HudElementId id : { HudElementId::Skills, HudElementId::Sneak, HudElementId::Highlight, HudElementId::PartyOrders, HudElementId::Character, HudElementId::Pipboy, HudElementId::Map, HudElementId::TacticalView, HudElementId::Log, HudElementId::Touchpad, HudElementId::QuickSave, HudElementId::QuickLoad, HudElementId::Menu }) {
            gElementRects[static_cast<int>(id)] = more;
        }

        for (HudElementId id : gCombatOverflow)
            gElementRects[static_cast<int>(id)] = more;
        runPendingElement(more);

        if (layout.quick.w > 0.0f) {
            muiQuickUseBuild(ui, layout.quick);
        }

        // The log has the area while it is open (what is under it would
        // have its touches). The called shot's body takes the map's place
        // while a part is picked.
        bool mapShown = mapView && !gLogOpen && muiCombatAimTarget().critter == nullptr;
        if (gLogOpen) {
            if (muiIsActionListOpen("hud.targets")) {
                muiCloseActionList();
            }
            themedWell(ui, layout.area);
            buildLog(ui, layout.area.inset(ui.dp(6.0f)));
        } else if (mapShown) {
            buildCombatMap(ui, layout);
        } else {
            if (muiIsActionListOpen("hud.targets")) {
                muiCloseActionList();
            }
            muiCombatListBuild(ui, layout.area);
        }

        if (!mapShown) {
            gCombatMapMarkers.clear();
            gCombatMapTap.clear();
        }

        // The newest message of the log on its own line (the open log has
        // them all).
        muiNotifyHudArea(layout.messages, gLogOpen || layout.messages.h == 0.0f, 1);

        buildTargetHint(ui);
        buildTooltip(ui);
    }

    // The Full map dashboard's attack modes: a button next to the weapon
    // that lists them (the weapon's button shows the one chosen).
    void buildModesButton(MuiContext& ui, const MuiRect& rect, const InterfaceItemAction* actions, int count)
    {
        const MuiTheme& theme = muiTheme();
        bool pressed;
        bool tapped = ui.touchable(elementWidgetId(HudElementId::Modes), rect, &pressed);
        muiSkinButton(ui, rect, pressed, false);
        muiDrawIcon(MuiIcon::Modes, rect.centerX(), rect.centerY(), std::min(rect.h * 0.5f, ui.dp(22.0f)), ui.dp(1.8f), pressed ? theme.buttonText : theme.accent);

        if (!tapped || !gEnabled) {
            return;
        }

        _gsound_med_butt_press(-1, 0);
        if (muiIsActionListOpen("hud.modes")) {
            muiCloseActionList();
            return;
        }

        gModesListed.assign(actions, actions + count);
        std::vector<MuiActionItem> items;
        for (int index = 0; index < count; index++) {
            bool aiming;
            InterfaceFrmId frmId = interfaceGetItemActionFrmId(actions[index], &aiming);
            MuiIcon icon = aiming ? MuiIcon::Aim : (actions[index] == INTERFACE_ITEM_ACTION_RELOAD ? MuiIcon::Reload : MuiIcon::Target);
            items.push_back({ icon, actionName(frmId) });
        }

        muiShowActionList(
            "hud.modes", items, rect, rect,
            [](int index) {
                sendCommand({ GameCommandType::Hud, kEventModeBase + index });
            },
            []() { return hudVisible(); });
    }

    // The Full map dashboard (`[touch] dashboard_layout` 3): the live map
    // over everything but one row of buttons along the bottom edge.
    void buildFullMap(MuiContext& ui)
    {
        MuiRect screen = ui.screenRect();

        InterfaceItemAction actions[INTERFACE_ITEM_ACTION_COUNT];
        int modeCount = interfaceGetAvailableItemActions(actions, INTERFACE_ITEM_ACTION_COUNT);
        // Only one way to use the item: the weapon button says it all.
        bool modes = modeCount >= 2;
        // Its list is of the modes it was opened with: another weapon
        // in hand closes it.
        if (muiIsActionListOpen("hud.modes") && (!modes || !std::equal(gModesListed.begin(), gModesListed.end(), actions, actions + modeCount))) {
            muiCloseActionList();
        }

        // The modes' events are indexes into these.
        gModeChips.clear();
        for (int index = 0; index < modeCount; index++) {
            gModeChips.push_back({ actions[index], { 0, 0, 0, 0 } });
        }

        bool quickSlots = muiQuickUseEnabled();
        if (!quickSlots) {
            gQuickSlotsOpen = false;
        }

        std::vector<HudElementId> row = { HudElementId::SwapHands, HudElementId::Weapon };
        if (modes) {
            row.push_back(HudElementId::Modes);
        }
        if (quickSlots) {
            row.push_back(HudElementId::QuickSlots);
        }
        row.insert(row.end(), { HudElementId::Inventory, HudElementId::Character, HudElementId::Pipboy, HudElementId::More });

        MuiFullMapLayout layout = muiFullMapLayout(ui.safeRect(), ui.dp(1.0f), static_cast<int>(row.size()), 1, 4, gQuickSlotsOpen ? muiQuickUseHeight(ui) : 0.0f, gCombatButtonsVisible);

        MuiRect more;
        for (size_t index = 0; index < row.size(); index++) {
            HudElementId id = row[index];
            const MuiRect& rect = layout.buttons[index];
            gElementRects[static_cast<int>(id)] = rect;
            switch (id) {
            case HudElementId::Weapon:
                muiPushClip(rect);
                buildWeapon(ui, rect);
                muiPopClip();
                break;
            case HudElementId::Modes:
                buildModesButton(ui, rect, actions, modeCount);
                break;
            case HudElementId::More:
                more = rect;
                buildButton(ui, id, rect, false);
                break;
            default:
                buildButton(ui, id, rect, false);
                break;
            }
        }

        // What opens next to a button that is in the More list here (the
        // skills) opens next to More.
        for (HudElementId id : { HudElementId::Skills, HudElementId::Sneak, HudElementId::Highlight, HudElementId::PartyOrders, HudElementId::Log, HudElementId::Touchpad, HudElementId::QuickSave, HudElementId::QuickLoad, HudElementId::Menu }) {
            gElementRects[static_cast<int>(id)] = more;
        }

        // Combat without the combat panel: its buttons in a column right of
        // the map.
        if (layout.combat.w > 0.0f) {
            std::vector<HudElementId> column;
            if (settings.enhancements.tactical_view) {
                column.push_back(HudElementId::TacticalView);
            }
            column.insert(column.end(), { HudElementId::EndTurn, HudElementId::EndCombat });
            float height = ui.dp(48.0f);
            float gap = ui.dp(6.0f);
            float y = layout.combat.centerY() - (column.size() * (height + gap) - gap) / 2.0f;
            for (HudElementId id : column) {
                MuiRect rect = { layout.combat.x, y, layout.combat.w, height };
                gElementRects[static_cast<int>(id)] = rect;
                buildButton(ui, id, rect, false);
                y += height + gap;
            }
        }

        runPendingElement(more);

        if (layout.quick.w > 0.0f) {
            muiQuickUseBuild(ui, layout.quick);
        }

        // The log and its notifications: over the map's foot, from the left.
        float inset = ui.dp(18.0f);
        float left = layout.map.x + inset;
        float right = std::min(layout.map.right() - inset, left + screen.w * 0.55f);
        float bottom = layout.map.bottom() - inset;
        float top = layout.map.y + ui.dp(64.0f);
        MuiRect log = { left, top, right - left, bottom - top };
        if (gLogOpen && !gPartyPanel) {
            // Scroll can take a drag from a child of hud.log. Capture taps on
            // the entire foreground panel, including its padding, before the map.
            ui.touchable("hud.log.surface", log);
        }
        buildLiveMap(ui, layout.map);
        if (gPartyPanel) {
            muiNotifyHudArea({}, true);
        } else if (gLogOpen) {
            buildLog(ui, log);
            muiNotifyHudArea({}, true);
        } else {
            float toastHeight = ui.dp(4.0f * 26.0f);
            muiNotifyHudArea({ left, bottom - toastHeight, std::min(right - left, screen.w * 0.45f), toastHeight }, false);
        }

        buildTargetHint(ui);
        buildTooltip(ui);
    }

    void HudScreen::build(MuiContext& ui)
    {
        const MuiTheme& theme = muiTheme();
        gElementRects.clear();
        gTooltipVisible = false;
        gOutputWidth = ui.screenRect().w;

        // Layout in output pixels, safe area from the mobile UI.
        MuiRect screen = ui.screenRect();
        MuiRect safe = ui.safeRect();
        HudMetrics metrics;
        metrics.screenWidth = static_cast<int>(screen.w);
        metrics.screenHeight = static_cast<int>(screen.h);
        metrics.pixelsPerDp = ui.pixelsPerDp;
        metrics.insetLeft = static_cast<int>(safe.x);
        metrics.insetTop = static_cast<int>(safe.y);
        metrics.insetRight = static_cast<int>(screen.w - safe.right());
        metrics.insetBottom = static_cast<int>(screen.h - safe.bottom());

        // Party orders only with the mod and someone to order, the tactical
        // view's button only with its setting; without a button the column
        // closes up.
        bool partyOrders = partyOrdersAvailable();
        bool tacticalView = settings.enhancements.tactical_view;
        // In combat the bottom screen is the combat panel's (it has its own
        // end buttons, weapon and modes): a layout around it.
        bool combatPanel = ui.surface == MuiSurface::Bottom && muiCombatPanelActive();
        HudLayout layout = ui.surface == MuiSurface::Bottom ? (combatPanel ? hudLayoutCombatPanel() : hudLayoutDashboard()) : hudLayoutLandscape();
        for (HudGroupSpec& group : layout.groups) {
            for (auto& line : group.lines) {
                line.erase(std::remove_if(line.begin(), line.end(), [&](const HudElementSpec& element) {
                    return (element.id == HudElementId::PartyOrders && !partyOrders)
                        || (element.id == HudElementId::TacticalView && !tacticalView);
                }),
                    line.end());
            }
        }
        // Only the orders list: the same popup serves skills too.
        if (!partyOrders && muiIsActionListOpen("hud.orders")) {
            muiCloseActionList();
        }

        // The Full map dashboard and the combat views lay themselves out.
        // Their lists, and a choice made in one, don't outlive them.
        int combatView = muiCombatView();
        if (combatView != gLastCombatView) {
            gLastCombatView = combatView;
            gCombatMapMarkers.clear();
            gCombatMapTap.clear();
            if (muiIsActionListOpen("hud.targets")) {
                muiCloseActionList();
            }
        }
        int own = combatPanel ? (combatView != 0 ? 2 : 0) : (fullMapDashboard(ui) ? 1 : 0);
        if (own != gOwnLayout) {
            gOwnLayout = own;
            gPendingElement = -1;
            gCombatMapFramed = false;
            if (muiIsActionListOpen("hud.more") || muiIsActionListOpen("hud.modes") || muiIsActionListOpen("hud.targets")) {
                muiCloseActionList();
            }
        }
        if (own == 1) {
            buildFullMap(ui);
            return;
        }
        if (own == 2) {
            buildCombatView(ui);
            return;
        }

        // Map first shares the bottom edge between tools and the weapon
        // panel. Fit the tools to the space left, including party orders.
        if (ui.surface == MuiSurface::Bottom && settings.touch.dashboard_layout == 1) {
            float weaponWidth = 0.0f;
            for (const HudPlacedGroup& group : hudLayoutPlace(layout, metrics)) {
                if (group.id == HudGroupId::Weapon) {
                    weaponWidth = static_cast<float>(group.rect.width);
                }
            }
            for (HudGroupSpec& group : layout.groups) {
                if (group.id == HudGroupId::Tools) {
                    auto& line = group.lines.front();
                    float available = safe.w - weaponWidth - ui.dp(layout.margin * 2.0f + layout.gap * line.size());
                    float width = std::max(available / (metrics.pixelsPerDp * line.size()), 0.0f);
                    for (HudElementSpec& element : line) {
                        element.width = std::min(element.width, width);
                    }
                }
            }
        }

        std::vector<HudPlacedGroup> groups = hudLayoutPlace(layout, metrics);

        MuiRect logButton;
        MuiRect weaponGroup;
        MuiRect systemGroup;
        MuiRect screensGroup;
        MuiRect toolsGroup;
        MuiRect combatGroup;
        for (const HudPlacedGroup& group : groups) {
            MuiRect groupRect = {
                static_cast<float>(group.rect.x),
                static_cast<float>(group.rect.y),
                static_cast<float>(group.rect.width),
                static_cast<float>(group.rect.height),
            };

            if (group.id == HudGroupId::Log) {
                logButton = groupRect;
            } else if (group.id == HudGroupId::Weapon) {
                weaponGroup = groupRect;
            } else if (group.id == HudGroupId::System) {
                systemGroup = groupRect;
            } else if (group.id == HudGroupId::Screens) {
                screensGroup = groupRect;
            } else if (group.id == HudGroupId::Tools) {
                toolsGroup = groupRect;
            } else if (group.id == HudGroupId::Combat && gCombatButtonsVisible) {
                combatGroup = groupRect;
            }

            if (group.id == HudGroupId::Combat && !gCombatButtonsVisible) {
                continue;
            }

            if (ui.surface == MuiSurface::Bottom && gPartyPanel && group.id != HudGroupId::Screens && group.id != HudGroupId::System) continue;

            // A metal plate under the group, as the game's interface bar.
            if (group.framed) {
                muiSkinPlate(ui, groupRect, false);
            }

            for (const HudPlacedElement& element : group.elements) {
                MuiRect rect = {
                    groupRect.x + element.rect.x,
                    groupRect.y + element.rect.y,
                    static_cast<float>(element.rect.width),
                    static_cast<float>(element.rect.height),
                };
                gElementRects[static_cast<int>(element.id)] = rect;
                if (element.id == HudElementId::Log) {
                    logButton = rect;
                }

                switch (element.id) {
                case HudElementId::Status:
                    buildStatus(ui, rect);
                    break;
                case HudElementId::Modes:
                    buildModes(ui, rect);
                    break;
                case HudElementId::Weapon:
                    buildWeapon(ui, rect);
                    break;
                case HudElementId::Indicators:
                    buildIndicators(ui, rect);
                    break;
                case HudElementId::PartyOrders:
                    buildButton(ui, element.id, rect, group.framed);
                    break;
                default:
                    buildButton(ui, element.id, rect, group.framed);
                    break;
                }
            }
        }

        float gap = ui.dp(6.0f);
        MuiRect panelRect;

        // Dual-screen devices: the live map fills the middle of the bottom
        // screen, between the groups around it.
        if (ui.surface == MuiSurface::Bottom) {
            float mapLeft = std::max(toolsGroup.right(), safe.x) + gap;
            float mapTop = std::max(screensGroup.bottom(), systemGroup.bottom()) + gap;
            float mapRight = (combatGroup.w > 0.0f ? combatGroup.x : safe.right()) - gap;
            float mapBottom = (weaponGroup.h > 0.0f ? weaponGroup.y : safe.bottom()) - gap;
            switch (settings.touch.dashboard_layout) {
            case 1:
                mapLeft = safe.x;
                mapBottom = std::min(toolsGroup.y, weaponGroup.y) - gap;
                break;
            case 2:
                mapRight = weaponGroup.x - gap;
                mapBottom = (combatGroup.h > 0.0f ? combatGroup.y : safe.bottom()) - gap;
                break;
            default:
                break;
            }
            if (gPartyPanel) {
                // The party panel (mapparty lane) takes the whole area.
                buildLiveMap(ui, { safe.x, mapTop, safe.right() - safe.x, safe.bottom() - mapTop });
                muiNotifyHudArea({}, true);
                return;
            }
            MuiRect middle = { mapLeft, mapTop, mapRight - mapLeft, mapBottom - mapTop };
            if (combatPanel) {
                // Right of the tools, under the top rows, to the bottom edge.
                float left = std::max(toolsGroup.right(), safe.x) + gap;
                float top = std::max(screensGroup.bottom(), systemGroup.bottom()) + gap;
                MuiRect panel = { left, top, safe.right() - left, safe.bottom() - top };
                MuiRect modes;
                panelRect = panel;
                muiCombatPanelBuild(ui, panel, &modes);
                buildModes(ui, modes);
            } else {
                // The quick-use hotbar: in the free room under the live map
                // when the weapon panel leaves it (the classic dashboard),
                // else a strip off the map's foot.
                if (muiQuickUseEnabled()) {
                    MuiRect freeRoom = { mapLeft, weaponGroup.y, weaponGroup.x - gap - mapLeft, weaponGroup.bottom() - weaponGroup.y };
                    float height = muiQuickUseHeight(ui);
                    if (settings.touch.dashboard_layout == 0 && weaponGroup.w > 0.0f && freeRoom.w > ui.dp(120.0f) && freeRoom.h > ui.dp(100.0f)) {
                        muiQuickUseBuild(ui, freeRoom);
                    } else if (middle.h > height + ui.dp(110.0f)) {
                        muiQuickUseBuild(ui, { middle.x, middle.bottom() - height, middle.w, height });
                        middle.h -= height + gap;
                    }
                }
                buildLiveMap(ui, middle);
            }
        }

        // Notifications of the log (mui_notify.h) and the log go right of the
        // log button, between left side and weapon groups.
        float left = logButton.right() + gap;
        float right = std::min(weaponGroup.x - gap, left + screen.w * 0.55f);
        float bottom = logButton.bottom();
        if (ui.surface == MuiSurface::Bottom && settings.touch.dashboard_layout == 1 && right - left < ui.dp(120.0f)) {
            left = safe.x;
            right = std::min(safe.right(), left + screen.w * 0.55f);
            bottom = std::min(toolsGroup.y, weaponGroup.y) - gap;
        }

        // In combat the notifications go over the foot of the combat panel's
        // list.
        if (combatPanel && panelRect.w > 0.0f) {
            left = panelRect.x + gap;
            right = panelRect.right() - gap;
            bottom = panelRect.bottom() - ui.dp(42.0f + 58.0f + 24.0f);
        }

        if (gLogOpen) {
            float top = systemGroup.bottom() + gap;
            buildLog(ui, { left, top, std::max(right - left, ui.dp(120.0f)), std::max(bottom - top, ui.dp(80.0f)) });
            muiNotifyHudArea({}, true);
        } else {
            float toastHeight = ui.dp(4.0f * 26.0f);
            muiNotifyHudArea({ left, bottom - toastHeight, std::min(right - left, screen.w * 0.45f), toastHeight }, false);
        }

        buildTargetHint(ui);
        buildTooltip(ui);
    }

    bool elementCenter(const MuiRect& rect, int* x, int* y)
    {
        if (rect.w <= 0.0f) {
            return false;
        }

        // Output pixels to screen (logical) pixels.
        float scale = screenGetWidth() / gOutputWidth;
        *x = static_cast<int>(rect.centerX() * scale);
        *y = static_cast<int>(rect.centerY() * scale);
        return true;
    }

} // namespace

#if !FALLOUT_TOUCH_ONLY
bool touchHudIsEnabled()
{
    return settings.touch.hud;
}
#endif

bool touchHudHighlightOwns(Object* object)
{
    auto it = gHighlighted.find(object);
    return it != gHighlighted.end() && object->outline == it->second;
}

bool touchHudIsHighlightActive()
{
    return gHighlightActive;
}

void touchHudInit()
{
    if (!touchHudIsEnabled() || gInitialized) {
        return;
    }

    if (messageListInit(&gMessageList)) {
        gMessageListLoaded = messageListLoadInLanguage(&gMessageList, "game\\ce.msg", gameCharsetUiLanguage());
    }

    loadPartyOrders();

    gInitialized = true;

    // Bottom of the mobile UI stack, other screens go above.
    muiPush(&gHudScreen);
    muiTouchpadInit();

    if (!gTickerAdded) {
        tickersAdd(ticker);
        gTickerAdded = true;
    }
}

void touchHudFree()
{
    if (!gInitialized) {
        return;
    }

    if (gTickerAdded) {
        tickersRemove(ticker);
        gTickerAdded = false;
    }

    muiTouchpadFree();
    muiRemove(&gHudScreen);

    if (gMessageListLoaded) {
        messageListFree(&gMessageList);
        gMessageListLoaded = false;
    }

    gMessages.clear();
    gLogOpen = false;
    gVisible = false;
    gInitialized = false;
}

void touchHudShow()
{
    gVisible = true;
}

void touchHudHide()
{
    gVisible = false;
}

void touchHudSetEnabled(bool enabled)
{
    gEnabled = enabled;
}

void touchHudSetActionPoints(int actionPoints, int bonusActionPoints, int maxActionPoints)
{
    gActionPoints = actionPoints;
    gBonusActionPoints = std::max(bonusActionPoints, 0);
    gMaxActionPoints = maxActionPoints;
}

void touchHudSetCombatButtons(bool visible, bool enabled)
{
    gCombatButtonsVisible = visible;
    gCombatButtonsEnabled = visible && enabled;
}

void touchHudAddMessage(const char* message)
{
    if (!touchHudIsEnabled() || message == nullptr) {
        return;
    }

    gMessages.push_back(message);
    while (gMessages.size() > kMessagesCapacity) {
        gMessages.pop_front();
    }

    if (gLogOpen) {
        gLogScrollToEnd = true;
    }
}

void touchHudClearMessages()
{
    gMessages.clear();
}

bool touchHudGetMapTileCenter(int tile, float* x, float* y)
{
    return gLiveMap.tileToScreen(HEX_GRID_WIDTH - 1 - tile % HEX_GRID_WIDTH, tile / HEX_GRID_WIDTH, x, y);
}

bool touchHudHandleEvent(int eventCode)
{
    if (!gInitialized) {
        return false;
    }

    if (eventCode >= kEventMapWalkBase && eventCode < kEventMapWalkBase + HEX_GRID_SIZE) {
        int tile = eventCode - kEventMapWalkBase;
        devAutotestNoteMapWalk();
        if (interfaceBarEnabled() && (!isInCombat() || _combat_whose_turn() == gDude) && gDude != nullptr && tile != gDude->tile && playerCanMoveToExactTile(tile)) {
            if (playerMoveTo(tile, false) == 0) mapHintsSetDestination(tile);
        }
        return true;
    }
    if (eventCode >= 500 && eventCode < 600) {
        auto members = get_all_party_members_objects(false);
        int index = eventCode - 500;
        if (index < static_cast<int>(members.size())) {
            if (!isInCombat()) muiGameDialogRequestParty(members[index]);
            playerPrimaryAction(members[index]);
        }
        return true;
    }
    switch (eventCode) {
    case kEventQuickLoad:
        // Game's quick load (F7), a tap is easier to hit by mistake than a
        // key, so ask first.
        if (interfaceBarEnabled()) {
            if (showDialogBox(text(kTextQuickLoadConfirm), nullptr, 0, 169, 117, COLOR_AMBER, nullptr, COLOR_AMBER, DIALOG_BOX_YES_NO) != 0) {
                gameCommandPost(GameCommandType::QuickLoad);
            }
        }
        return true;
    case kHudEventPadQuickUse:
        if (interfaceBarEnabled()) {
            muiPadQuickUseRun();
        }
        return true;
    case kEventHighlight:
        if (interfaceBarEnabled()) {
            setHighlight(!gHighlightActive);
        }
        return true;
    case kEventCancelTarget:
        gameMouseSetMode(GAME_MOUSE_MODE_MOVE);
        return true;
    case kEventTacticalView:
        tacticalViewToggle();
        return true;
    }

    if (eventCode >= kEventModeBase && eventCode < kEventModeBase + static_cast<int>(gModeChips.size())) {
        int index = eventCode - kEventModeBase;
        if (interfaceBarEnabled()) {
            interfaceSetCurrentItemAction(gModeChips[index].action);
        }
        return true;
    }

    return false;
}

void touchHudSetIndicators(const InterfaceIndicator* indicators, int count)
{
    gIndicators.assign(indicators, indicators + count);
}

bool touchHudGetElementRect(HudElementId id, MuiRect* rect)
{
    auto it = gElementRects.find(static_cast<int>(id));
    if (!gInitialized || it == gElementRects.end()) {
        return false;
    }

    *rect = it->second;
    return true;
}

bool touchHudGetElementScreenCenter(HudElementId id, int* x, int* y)
{
    auto it = gElementRects.find(static_cast<int>(id));
    if (!gInitialized || it == gElementRects.end()) {
        return false;
    }

    return elementCenter(it->second, x, y);
}

bool touchHudGetModeScreenCenter(int index, int* x, int* y)
{
    if (!gInitialized || index < 0 || index >= static_cast<int>(gModeChips.size())) {
        return false;
    }

    return elementCenter(gModeChips[index].rect, x, y);
}

} // namespace fallout
