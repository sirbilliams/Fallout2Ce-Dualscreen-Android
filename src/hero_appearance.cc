#include "hero_appearance.h"

#include <stdio.h>
#include <string.h>

#include "art.h"
#include "critter.h"
#include "debug.h"
#include "dfile.h"
#include "game_asset_path.h"
#include "geometry.h"
#include "hero_appearance_rules.h"
#include "interface.h"
#include "inventory.h"
#include "item.h"
#include "object.h"
#include "platform_compat.h"
#include "proto.h"
#include "settings.h"
#include "sfall_config.h"
#include "sfall_global_vars.h"
#include "stat.h"
#include "tile.h"

namespace fallout {

namespace {

    // sfall's global variables keeping the look in saves.
    constexpr const char* kRaceVar = "HAp_Race";
    constexpr const char* kStyleVar = "HApStyle";

    int gCritterCount = 0;
    int gRace = 0;
    int gStyle = 0;

    // The player's look, then its race's style 0: each a folder, an
    // archive, or both (sfall's heroPathPtr / racePathPtr).
    struct LookBases {
        XBase nodes[4] = {};
        char paths[4][64] = {};
        XBase* head = nullptr;
    };

    LookBases gBases;
    // A look read for its picture instead of the player's (heroAppearanceLoadPreview).
    LookBases* gPreviewBases = nullptr;

    void closeBases(LookBases& bases)
    {
        for (XBase& node : bases.nodes) {
            if (node.dbase != nullptr) {
                dbaseClose(node.dbase);
            }
            node = XBase();
        }
        bases.head = nullptr;
    }

    bool isFemale()
    {
        return gDude != nullptr && critterGetStat(gDude, STAT_GENDER) == GENDER_FEMALE;
    }

    // Appends a look's folder and archive to [bases]: whether either is
    // there.
    bool addLook(LookBases& bases, int& used, XBase**& tail, bool female, int race, int style)
    {
        bool found = false;
        std::string folder = heroAppearancePath(female, race, style, false);
        if (compat_is_dir(folder.c_str())) {
            XBase& node = bases.nodes[used];
            snprintf(bases.paths[used], sizeof(bases.paths[used]), "%s", folder.c_str());
            node.path = bases.paths[used];
            node.isDbase = false;
            *tail = &node;
            tail = &node.next;
            used++;
            found = true;
        }

        std::string archive = heroAppearancePath(female, race, style, true);
        if (compat_access(archive.c_str(), 0) == 0) {
            XBase& node = bases.nodes[used];
            snprintf(bases.paths[used], sizeof(bases.paths[used]), "%s", archive.c_str());
            node.path = bases.paths[used];
            if (compat_is_dir(archive.c_str())) {
                node.isDbase = false;
            } else {
                node.dbase = dbaseOpen(archive.c_str());
                node.isDbase = node.dbase != nullptr;
            }
            if (node.isDbase || compat_is_dir(archive.c_str())) {
                *tail = &node;
                tail = &node.next;
                used++;
                found = true;
            } else {
                node = XBase();
            }
        }
        return found;
    }

    // sfall's LoadHeroDat: false when the look has neither folder nor archive.
    bool openLook(LookBases& bases, bool female, int race, int style)
    {
        closeBases(bases);
        int used = 0;
        XBase** tail = &bases.head;
        if (!addLook(bases, used, tail, female, race, style)) {
            closeBases(bases);
            return false;
        }
        if (style != 0) {
            addLook(bases, used, tail, female, race, 0);
        }
        return true;
    }

    bool load(int race, int style)
    {
        artCacheFlush();
        return openLook(gBases, isFemale(), race, style);
    }

    void storeGlobals()
    {
        sfall_gl_vars_store(kRaceVar, gRace);
        sfall_gl_vars_store(kStyleVar, gStyle);
    }

    // The text of {[id]}{}{...} in a .msg file's contents.
    std::string messageText(const std::string& text, int id)
    {
        std::string key = "{" + std::to_string(id) + "}";
        size_t start = text.find(key);
        if (start == std::string::npos) {
            return "";
        }
        // Skip {id}{sound}{ to the text.
        size_t open = text.find('{', start + key.size());
        if (open == std::string::npos) {
            return "";
        }
        open = text.find('{', open + 1);
        if (open == std::string::npos) {
            return "";
        }
        size_t close = text.find('}', open + 1);
        if (close == std::string::npos) {
            return "";
        }
        return text.substr(open + 1, close - open - 1);
    }

    std::string readText(LookBases& bases, const char* name)
    {
        char path[COMPAT_MAX_PATH];
        snprintf(path, sizeof(path), "text\\%s\\game\\%s", settings.system.language.c_str(), name);
        XFile* stream = xfileOpenFromBases(bases.head, path, "rt");
        if (stream == nullptr) {
            snprintf(path, sizeof(path), "text\\english\\game\\%s", name);
            stream = xfileOpenFromBases(bases.head, path, "rt");
        }
        if (stream == nullptr) {
            return "";
        }
        std::string text;
        char buffer[512];
        size_t read;
        while ((read = xfileRead(buffer, 1, sizeof(buffer), stream)) > 0) {
            text.append(buffer, read);
        }
        xfileClose(stream);
        return text;
    }

    // "Style (Long Haired Dude)" - "Long Haired Dude".
    std::string innerName(const std::string& name)
    {
        size_t open = name.find('(');
        size_t close = name.rfind(')');
        if (open != std::string::npos && close != std::string::npos && close > open) {
            return name.substr(open + 1, close - open - 1);
        }
        return name;
    }

} // namespace

bool heroAppearanceEnabled()
{
    return sfallConfigInt(SFALL_CONFIG_MISC_KEY, "EnableHeroAppearanceMod", 0) > 0;
}

void heroAppearanceSetCritterCount(int count)
{
    gCritterCount = count;
}

int heroAppearanceCritterCount()
{
    return gCritterCount;
}

int heroAppearanceFidUp(int fid)
{
    return heroFidUp(fid, gCritterCount);
}

int heroAppearanceFidDown(int fid)
{
    return heroFidDown(fid, gCritterCount);
}

XFile* heroAppearanceOpen(const char* path, const char* mode)
{
    const LookBases& bases = gPreviewBases != nullptr ? *gPreviewBases : gBases;
    if (bases.head == nullptr || path == nullptr) {
        return nullptr;
    }
    std::string assetPath = normalizeGameAssetPath(path);
    if (assetPath.compare(0, 4, "art\\") != 0) {
        return nullptr;
    }
    return xfileOpenFromBases(bases.head, assetPath.c_str(), mode);
}

Art* heroAppearanceLoadPreview(int race, int style)
{
    if (gCritterCount == 0) {
        return nullptr;
    }

    // The critter the player's base art is a copy of (tribal or jumpsuit).
    int baseFid = heroFidDown(CritterFrmId(_art_vault_guy_num).fid(), gCritterCount);
    char name[ART_NAME_SIZE];
    if (artCopyFileName(FrmId(baseFid), name) == -1) {
        return nullptr;
    }

    char heroPath[COMPAT_MAX_PATH];
    snprintf(heroPath, sizeof(heroPath), "art\\critters\\_%saa.frm", name);
    char critterPath[COMPAT_MAX_PATH];
    snprintf(critterPath, sizeof(critterPath), "art\\critters\\%saa.frm", name);

    LookBases bases;
    openLook(bases, isFemale(), race, style);
    gPreviewBases = &bases;
    Art* art = artLoad(heroPath);
    // As the player's art: a look without that file is the critter's.
    if (art == nullptr) {
        art = artLoad(critterPath);
    }
    gPreviewBases = nullptr;
    closeBases(bases);
    return art;
}

int heroAppearanceRace()
{
    return gRace;
}

int heroAppearanceStyle()
{
    return gStyle;
}

void heroAppearanceSetStyle(int style)
{
    if (gCritterCount == 0 || style == gStyle) {
        return;
    }
    if (!load(gRace, style)) {
        if (gRace == 0 && style == 0) {
            gStyle = 0;
        } else {
            load(gRace, gStyle);
        }
    } else {
        gStyle = style;
    }
    storeGlobals();
    heroAppearanceRefreshDude();
}

void heroAppearanceSetRace(int race)
{
    if (gCritterCount == 0 || race == gRace) {
        return;
    }
    if (!load(race, 0)) {
        if (race == 0) {
            gRace = 0;
            gStyle = 0;
        } else {
            load(gRace, gStyle);
        }
    } else {
        gRace = race;
        gStyle = 0;
    }
    storeGlobals();
    heroAppearanceRefreshDude();
}

std::vector<std::pair<int, int>> heroAppearanceLooks()
{
    return heroAppearanceLooks(isFemale(), [](const std::string& path) {
        return compat_access(path.c_str(), 0) == 0;
    });
}

void heroAppearanceDescribe(int race, int style, std::string& name, std::string& description)
{
    name.clear();
    description.clear();

    LookBases bases;
    if (!openLook(bases, isFemale(), race, style)) {
        return;
    }
    // A race's own look is named by the race, a style by itself.
    const char* file = race != 0 && style == 0 ? "apprace.msg" : "appstyle.msg";
    std::string text = readText(bases, file);
    name = innerName(messageText(text, 100));
    description = messageText(text, 101);
    closeBases(bases);
}

void heroAppearanceClear()
{
    gPreviewBases = nullptr;
    if (gBases.head != nullptr) {
        artCacheFlush();
        closeBases(gBases);
    }
    gRace = 0;
    gStyle = 0;
}

void heroAppearanceReset()
{
    if (gCritterCount == 0) {
        return;
    }
    gRace = 0;
    gStyle = 0;
    load(0, 0);
    heroAppearanceRefreshDude();
}

void heroAppearanceOnGameStarted(bool newGame)
{
    if (gCritterCount == 0) {
        return;
    }

    if (newGame) {
        // The look chosen in character creation.
        if (gRace != 0 || gStyle != 0) {
            storeGlobals();
        }
    } else {
        int race = 0;
        int style = 0;
        sfall_gl_vars_fetch(kRaceVar, race);
        sfall_gl_vars_fetch(kStyleVar, style);
        gRace = race;
        gStyle = style;
    }

    if (!load(gRace, gStyle)) {
        debugPrint("HeroAppearance: look race %d style %d not found\n", gRace, gStyle);
    }
    heroAppearanceRefreshDude();
}

void heroAppearanceRefreshDude()
{
    if (gDude == nullptr) {
        return;
    }

    Rect rect;
    objectGetRect(gDude, &rect);

    const FrmId dudeFrmId = FrmId(gDude);
    AnimationType anim = dudeFrmId.animationType();
    Rotation rotation = dudeFrmId.rotation();

    _proto_dude_update_gender();

    const FrmId frmId = inventoryComputeCritterFrmId(gDude,
        gDude->pid,
        critterGetItem2(gDude),
        critterGetItem1(gDude),
        critterGetArmor(gDude),
        interfaceGetCurrentHand(),
        anim,
        rotation);

    // The refreshed rect can be smaller than the old one: both are redrawn.
    Rect newRect;
    objectSetFrmId(gDude, frmId, nullptr);
    objectGetRect(gDude, &newRect);
    rectUnion(&rect, &newRect, &rect);
    tileWindowRefreshRect(&rect, gDude->elevation);
}

} // namespace fallout
