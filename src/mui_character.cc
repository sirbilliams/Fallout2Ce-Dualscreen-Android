#include "mui.h"
#include "mui_creation_layout.h"
#include "mui_gameskin.h"
#include "mui_icons.h"
#include "mui_notify.h"
#include "mui_screens.h"
#include "mui_skin.h"

#include <algorithm>
#include <string>
#include <vector>

#include "character_editor.h"
#include "color.h"
#include "critter.h"
#include "dbox.h"
#include "dev_autotest.h"
#include "fps_limiter.h"
#include "game.h"
#include "game_sound.h"
#include "input.h"
#include "kb.h"
#include "object.h"
#include "perk.h"
#include "settings.h"
#include "skill.h"
#include "stat.h"
#include "svga.h"
#include "trait.h"

namespace fallout {

namespace {

    const MuiColor kBackground = muiRgb(0x070A06);
    const MuiColor kListBackground = muiRgb(0x0C0F09);
    const MuiColor kSelected = muiRgb(0x24401E);
    const MuiColor kWarning = muiRgb(0xFF6E5E);
    const MuiColor kNotice = muiRgb(0xE0C95F);
    // Tagged skills on the sheet (sheet on top).
    const MuiColor kTagGold = muiRgb(0xFFD24A);
    const MuiColor kTaggedText = muiRgb(0xFFF0B0);

    // A five-pointed star centred on [x], [y]: filled, or its outline.
    void drawStar(float x, float y, float radius, MuiColor color, bool filled, float thickness)
    {
        constexpr float kPi = 3.14159265f;
        SDL_FPoint outer[5];
        SDL_FPoint inner[5];
        for (int index = 0; index < 5; index++) {
            float outerAngle = -kPi / 2.0f + index * 2.0f * kPi / 5.0f;
            float innerAngle = outerAngle + kPi / 5.0f;
            outer[index] = { x + radius * cosf(outerAngle), y + radius * sinf(outerAngle) };
            inner[index] = { x + radius * 0.42f * cosf(innerAngle), y + radius * 0.42f * sinf(innerAngle) };
        }
        if (filled) {
            muiFillConvex({ inner[0], inner[1], inner[2], inner[3], inner[4] }, color);
            for (int index = 0; index < 5; index++) {
                muiFillConvex({ outer[index], inner[index], inner[(index + 4) % 5] }, color);
            }
            return;
        }
        std::vector<SDL_FPoint> points;
        for (int index = 0; index < 5; index++) {
            points.push_back(outer[index]);
            points.push_back(inner[index]);
        }
        muiDrawPolyline(points, thickness, color, true);
    }

    // Texts in `game\ce.msg`.
    constexpr int kTextDone = 123;
    constexpr int kTextStats = 190;
    constexpr int kTextReset = 191;
    constexpr int kTextLater = 192;
    constexpr int kTextTake = 193;
    constexpr int kTextNewPerk = 194;
    constexpr int kTextNoConditions = 195;
    constexpr int kTextTag = 196;
    constexpr int kTextUntag = 197;
    constexpr int kTextTraits = 198;
    constexpr int kTextDerivedShort = 928;
    constexpr int kTextDerivedStats = 1216;

    // Texts in `game\editor.msg`.
    constexpr int kEditorName = 106;
    constexpr int kEditorMale = 107;
    constexpr int kEditorLevel = 113;
    constexpr int kEditorExperience = 114;
    constexpr int kEditorCharacterPoints = 120;
    constexpr int kEditorPerks = 124;
    constexpr int kEditorKarma = 125;
    constexpr int kEditorKills = 126;
    constexpr int kEditorSkillPoints = 130;
    constexpr int kEditorAtMaximum = 132;
    constexpr int kEditorAtMinimum = 134;
    constexpr int kEditorNoSkillPoints = 136;
    constexpr int kEditorTagsUsed = 140;
    constexpr int kEditorTagSkills = 144;
    constexpr int kEditorTraitsUsed = 148;
    constexpr int kEditorSkills = 150;
    constexpr int kEditorPickPerk = 152;
    constexpr int kEditorPickTrait = 153;
    constexpr int kEditorLoseTrait = 154;
    constexpr int kEditorPickTagSkill = 155;
    constexpr int kEditorNameUnchanged = 160;

    // Name length the game's window allows.
    constexpr size_t kNameMaxLength = 11;

    std::u32string gameText(const char* text)
    {
        return muiDecodeGameText(text);
    }

    std::u32string editorText(int id)
    {
        return muiDecodeGameText(characterEditorGetText(id));
    }

    std::u32string ceText(int id, const char* fallback)
    {
        return muiDecodeGameText(muiText(id, fallback));
    }

    std::u32string number(int value)
    {
        return muiDecodeUtf8(std::to_string(value).c_str());
    }

    // Two lines of the game's messages as one.
    std::string messagePair(int id)
    {
        return std::string(characterEditorGetText(id)) + " " + characterEditorGetText(id + 1);
    }

    enum class Tab {
        Stats,
        Skills,
        // Perks, karma, kills in game; traits in creation.
        Perks,
    };

    enum class Folder {
        Perks,
        Karma,
        Kills,
    };

    // What the card shows.
    enum class Item {
        None,
        PrimaryStat,
        DerivedStat,
        HitPoints,
        Condition,
        Level,
        SkillPoints,
        Skill,
        Trait,
        FolderEntry,
        Folder,
    };

    // Perk choice panel steps (see `CharacterEditorPerkStep`).
    enum class PerkStep {
        Closed,
        Perk,
        TagSkill,
        LoseTrait,
        NewTrait,
    };

    // Waits for the loop around the screen (dialog boxes can't run while the
    // screen is drawn).
    enum class Pending {
        None,
        Done,
    };

    // Character screen: stats, skills, perks (karma, kills) tabs, the card of
    // the chosen line at the right, tabs to the other game screens at the
    // edge. Level ups: skill points on the skills tab, owed perks in the perk
    // panel over it. Creation: SPECIAL points, tag skills, traits, name, age
    // and gender. Works over the character editor's state and rules
    // (character_editor.h).
    class CharacterScreen : public MuiScreen {
    public:
        MuiSurface surface() override { return muiPlacedSurface(this); }
        // The in-game editor and character creation have separate placements.
        bool gamePlacement(MuiGameScreen* which) override
        {
            *which = creating ? MuiGameScreen::CharacterCreation : MuiGameScreen::Character;
            return true;
        }
        int result = 0;
        Pending pending = Pending::None;

        CharacterScreen()
        {
            modal = true;
        }

        bool coversScreen() override { return true; }

        void reset();
        void build(MuiContext& ui) override;
        void back() override;
        void key(int keyCode) override;

        // Runs what `pending` asks for.
        void runPending();

        // How creation uses the screens this frame (mui_creation_layout.h).
        CreationLayout layout();
        // The other screen's part of a two-screen layout (CharacterCompanionScreen).
        void buildCompanion(MuiContext& ui);

    private:
        bool creating = false;
        Tab tab = Tab::Stats;
        Folder folder = Folder::Perks;

        Item item = Item::None;
        int itemIndex = 0;

        PerkStep perkStep = PerkStep::Closed;
        int perkChoice = 0;
        // Owed perks were offered when the screen opened.
        bool perksOffered = false;

        bool nameOpen = false;
        std::u32string name;

        unsigned int now = 0;
        std::string cardKey;
        std::string companionCardKey;
        bool childDialogOpen = false;
        std::string perkCardKey;

        void select(Item newItem, int index);
        void showMistake(const std::string& text);
        void finish(int rc);

        CharacterEditorCard currentCard();

        void buildHeader(MuiContext& ui, const MuiRect& rect);
        void buildTabs(MuiContext& ui, const MuiRect& column);
        void buildMain(MuiContext& ui, const MuiRect& rect);
        void buildStats(MuiContext& ui, const MuiRect& rect);
        void buildSkills(MuiContext& ui, const MuiRect& rect);
        void buildFolder(MuiContext& ui, const MuiRect& rect);
        void buildTraits(MuiContext& ui, const MuiRect& rect);
        void buildCard(MuiContext& ui, const MuiRect& rect, const CharacterEditorCard& card, const std::string& id, std::string* key);
        void buildPointsStrip(MuiContext& ui, const MuiRect& rect);
        void buildLayoutToggle(MuiContext& ui, const MuiRect& column);
        void buildTwoScreenOwner(MuiContext& ui, const MuiRect& content, const MuiRect& tabs, CreationLayout currentLayout, bool interactive);
        void buildSheet(MuiContext& ui, const MuiRect& rect);
        void buildPerkPanel(MuiContext& ui);
        void buildNameEditor(MuiContext& ui);

        bool row(MuiContext& ui, const std::string& id, const MuiRect& rect, bool selected, bool* pressed, float touchRight = 0.0f);
        bool smallButton(MuiContext& ui, const std::string& id, const MuiRect& rect, MuiIcon icon, bool enabled);
        bool textButton(MuiContext& ui, const std::string& id, const MuiRect& rect, const std::u32string& label, bool primary, bool enabled);
        float chip(MuiContext& ui, const std::string& id, float x, const MuiRect& bar, const std::u32string& text, MuiColor color, MuiIcon icon, bool hasIcon, bool* tapped, float minWidth = 0.0f);
        float chipWidth(MuiContext& ui, const std::u32string& text, bool hasIcon);

        void openPerkPanel();
        void choosePerk();
        void handlePerkStep(CharacterEditorPerkStep step);
        void closeName(bool apply);
    };

    CharacterScreen gCharacterScreen;

    // The other screen while making a character in a two-screen layout: the
    // picture card (editor on top) or the editing (sheet on top). Drawn by
    // the character screen, which holds everything.
    class CharacterCompanionScreen : public MuiScreen {
    public:
        CharacterScreen* owner = nullptr;

        MuiSurface surface() override { return owner->surface() == MuiSurface::Top ? MuiSurface::Bottom : MuiSurface::Top; }
        bool isActive() override { return owner != nullptr && owner->layout() != CreationLayout::Single; }
        // Editing here (sheet on top): it holds the screen like the owner.
        bool isModal() override { return owner != nullptr && owner->layout() == CreationLayout::SheetTop; }
        bool coversScreen() override { return true; }
        void build(MuiContext& ui) override { owner->buildCompanion(ui); }
        void back() override { owner->back(); }
    };

    CharacterCompanionScreen gCharacterCompanion;

    // Skill points to spend, or spent here to take back (otherwise the
    // skills' - and + and the points counter would only show mistakes).
    bool skillPointsInPlay()
    {
        if (pcGetStat(PC_STAT_UNSPENT_SKILL_POINTS) > 0) {
            return true;
        }

        for (int skill = 0; skill < SKILL_COUNT; skill++) {
            if (characterEditorCanLowerSkill(static_cast<Skill>(skill))) {
                return true;
            }
        }
        return false;
    }

    // Owed perks put off with "Later": the panel doesn't open by itself again
    // (switching screens with the tabs) until more are owed.
    int gPerksPutOff = 0;

    void CharacterScreen::reset()
    {
        finished = false;
        result = 0;
        pending = Pending::None;
        creating = characterEditorIsCreating();
        tab = Tab::Stats;
        folder = Folder::Perks;
        perkStep = PerkStep::Closed;
        perkChoice = 0;
        perksOffered = false;
        nameOpen = false;
        cardKey.clear();
        companionCardKey.clear();
        perkCardKey.clear();
        childDialogOpen = false;
        select(Item::PrimaryStat, STAT_STRENGTH);
    }

    void CharacterScreen::select(Item newItem, int index)
    {
        if (newItem != item || index != itemIndex) {
            // The game's card sound.
            if (item != Item::None) {
                soundPlayFile("isdxxxx1");
            }
            item = newItem;
            itemIndex = index;
        }
    }

    // The game's small mistakes (it shows dialog boxes for them) as a
    // notification, with its error sound.
    void CharacterScreen::showMistake(const std::string& text)
    {
        soundPlayFile("iisxxxx1");
        muiNotify(text.c_str(), MuiNoticeKind::Warning);
    }

    void CharacterScreen::finish(int rc)
    {
        result = rc;
        finished = true;
    }

    CharacterEditorCard CharacterScreen::currentCard()
    {
        switch (item) {
        case Item::PrimaryStat: {
            CharacterEditorCard card = characterEditorGetPrimaryStatCard(static_cast<Stat>(itemIndex));
            card.subtitle = std::to_string(characterEditorGetPrimaryStat(static_cast<Stat>(itemIndex))) + " - " + characterEditorGetPrimaryStatDescription(static_cast<Stat>(itemIndex));
            return card;
        }
        case Item::DerivedStat:
            return characterEditorGetDerivedStatCard(itemIndex);
        case Item::HitPoints:
            return characterEditorGetHitPointsCard();
        case Item::Condition:
            return characterEditorGetConditionCard(itemIndex);
        case Item::Level:
            return characterEditorGetLevelCard(itemIndex);
        case Item::SkillPoints:
            return characterEditorGetSkillPointsCard();
        case Item::Skill:
            return characterEditorGetSkillCard(static_cast<Skill>(itemIndex));
        case Item::Trait:
            return characterEditorGetTraitCard(static_cast<Trait>(itemIndex));
        case Item::FolderEntry: {
            std::vector<CharacterEditorFolderEntry> entries = characterEditorGetFolder(static_cast<CharacterEditorFolder>(folder));
            if (itemIndex >= 0 && itemIndex < static_cast<int>(entries.size()) && entries[itemIndex].hasCard) {
                return entries[itemIndex].card;
            }
            return characterEditorGetFolderCard(static_cast<CharacterEditorFolder>(folder));
        }
        case Item::Folder:
            if (creating) {
                return characterEditorGetTraitsCard();
            }
            return characterEditorGetFolderCard(static_cast<CharacterEditorFolder>(folder));
        case Item::None:
            break;
        }
        return CharacterEditorCard();
    }

    void CharacterScreen::build(MuiContext& ui)
    {
        now = ui.now;

        // Owed perks are offered first thing (the game's window does the
        // same), "later" leaves them for the perks tab.
        if (!perksOffered) {
            perksOffered = true;
            int owed = creating ? 0 : characterEditorGetPerkOwed();
            if (owed < gPerksPutOff) {
                gPerksPutOff = owed;
            }
            if (owed > gPerksPutOff && !characterEditorGetAvailablePerks().empty()) {
                openPerkPanel();
            }
        }

        muiSkinBackdrop(ui, ui.screenRect());

        // Under the perk panel and the name field nothing takes touches (they
        // are parts of this screen, the first widget under the finger would
        // get them).
        bool interactive = ui.isInteractive;
        ui.isInteractive = interactive && !childDialogOpen && perkStep == PerkStep::Closed && !nameOpen;

        MuiRect content;
        MuiRect tabs;
        muiDialogLayout(ui, &content, &tabs);

        float gap = ui.dp(8.0f);
        float headerHeight = ui.dp(32.0f);

        CreationLayout currentLayout = layout();
        if (currentLayout != CreationLayout::Single) {
            buildTwoScreenOwner(ui, content, tabs, currentLayout, interactive);
            return;
        }

        buildHeader(ui, { content.x, content.y, content.w, headerHeight });

        MuiRect body = { content.x, content.y + headerHeight + gap, content.w, content.h - headerHeight - gap };
        // Bottom screen: a narrower card leaves the stats their names.
        float cardMinimum = ui.dp(ui.surface == MuiSurface::Bottom ? 160.0f : 220.0f);
        float cardWidth = std::clamp(body.w * 0.35f, cardMinimum, ui.dp(300.0f));
        MuiRect main = { body.x, body.y, body.w - cardWidth - gap, body.h };
        MuiRect cardRect = { main.right() + gap, body.y, cardWidth, body.h };

        buildMain(ui, main);

        CharacterEditorCard card = currentCard();
        buildCard(ui, cardRect, card, "character.card", &cardKey);

        buildTabs(ui, tabs);

        ui.isInteractive = interactive;

        if (perkStep != PerkStep::Closed) {
            buildPerkPanel(ui);
        }

        if (nameOpen) {
            buildNameEditor(ui);
        }
    }

    void CharacterScreen::back()
    {
        if (nameOpen) {
            closeName(false);
            return;
        }

        if (perkStep != PerkStep::Closed) {
            if (perkStep == PerkStep::Perk) {
                gPerksPutOff = characterEditorGetPerkOwed();
                perkStep = PerkStep::Closed;
            } else {
                // Extra steps go back to the perks (the perk is taken back).
                characterEditorCancelPerk();
                perkStep = PerkStep::Perk;
                perkChoice = 0;
            }
            return;
        }

        // In game leaving keeps the changes (the game's Done), creation goes
        // back to the characters (Cancel).
        finish(creating ? 1 : 0);
    }

    void CharacterScreen::key(int keyCode)
    {
        if (!nameOpen) {
            return;
        }

        if (keyCode == KEY_BACKSPACE || keyCode == KEY_DELETE) {
            if (!name.empty()) {
                name.pop_back();
            }
        } else if (keyCode == KEY_RETURN) {
            closeName(true);
        }
    }

    void CharacterScreen::runPending()
    {
        Pending what = pending;
        pending = Pending::None;

        if (what == Pending::Done) {
            // Dialogs run a nested event loop. Both halves must stay read-only.
            auto dialog = [&](int message, int flags) {
                childDialogOpen = true;
                const char* body[] = { characterEditorGetText(message + 1) };
                int choice = showDialogBox(characterEditorGetText(message), body, 1, 192, 126, COLOR_AMBER, nullptr, COLOR_AMBER, flags);
                childDialogOpen = false;
                return choice;
            };
            int problem = characterEditorCheckReady();
            if (problem != 0) {
                soundPlayFile("iisxxxx1");
                dialog(problem, 0);
                return;
            }

            if (characterEditorNameIsDefault()) {
                soundPlayFile("iisxxxx1");
                if (dialog(kEditorNameUnchanged, DIALOG_BOX_YES_NO) == 0) {
                    return;
                }
                problem = characterEditorCheckReady();
                if (problem != 0) {
                    dialog(problem, 0);
                    return;
                }
            }

            soundPlayFile("ib1p1xx1");
            finish(0);
        }
    }

    // MARK: Parts

    // Row highlight over [rect]; touches on [rect] up to [touchRight] (the
    // row's buttons at the right take their own).
    bool CharacterScreen::row(MuiContext& ui, const std::string& id, const MuiRect& rect, bool selected, bool* pressed, float touchRight)
    {
        MuiRect touchRect = rect;
        if (touchRight > 0.0f) {
            touchRect.w = touchRight - rect.x;
        }
        bool tapped = ui.touchable(id, touchRect, pressed);
        if (*pressed || selected) {
            muiFillRoundRect(rect, ui.dp(5.0f), *pressed ? muiTheme().buttonPressed : kSelected);
        }
        return tapped;
    }

    bool CharacterScreen::smallButton(MuiContext& ui, const std::string& id, const MuiRect& rect, MuiIcon icon, bool enabled)
    {
        const MuiTheme& theme = muiTheme();
        bool pressed;
        bool tapped = ui.touchable(id, rect, &pressed);
        muiFillRoundRect(rect, ui.dp(6.0f), pressed ? theme.buttonPressed : theme.button);
        muiStrokeRoundRect(rect, ui.dp(6.0f), ui.dp(1.0f), pressed ? theme.accent : theme.buttonBorder);
        MuiColor color = enabled ? theme.accent : theme.accent.withAlpha(80);
        muiDrawIcon(icon, rect.centerX(), rect.centerY(), rect.h * 0.46f, ui.dp(2.0f), color);
        return tapped;
    }

    bool CharacterScreen::textButton(MuiContext& ui, const std::string& id, const MuiRect& rect, const std::u32string& label, bool primary, bool enabled)
    {
        const MuiTheme& theme = muiTheme();
        bool pressed;
        bool tapped = ui.touchable(id, rect, &pressed);
        MuiColor fill = pressed ? theme.buttonPressed : (primary ? theme.buttonPrimary : theme.button);
        MuiColor textColor = primary && !pressed ? theme.buttonPrimaryText : theme.buttonText;
        if (!enabled) {
            textColor = textColor.withAlpha(90);
        }
        muiFillRoundRect(rect, ui.dp(6.0f), fill);
        muiStrokeRoundRect(rect, ui.dp(6.0f), ui.dp(1.0f), pressed ? theme.accent : theme.buttonBorder);
        float size = muiFitTextSize(label, rect.w - ui.dp(12.0f), ui.dp(14.0f), ui.dp(10.0f));
        muiDrawTextAligned(label, rect, size, textColor, MuiAlign::Center, MuiAlign::Center);
        return tapped && enabled;
    }

    // Chip of the header at [x]; returns its width.
    // A chip's width for [text]: its text, padding and icon.
    float CharacterScreen::chipWidth(MuiContext& ui, const std::u32string& text, bool hasIcon)
    {
        float size = muiSkinPipboy() ? ui.dp(11.0f) : ui.dp(14.0f);
        return ui.dp(9.0f) * 2.0f + muiTextWidth(text, size) + (hasIcon ? ui.dp(15.0f) + ui.dp(5.0f) : 0.0f);
    }

    // [minWidth] - wider than its text (the name takes the bar's free room).
    float CharacterScreen::chip(MuiContext& ui, const std::string& id, float x, const MuiRect& bar, const std::u32string& text, MuiColor color, MuiIcon icon, bool hasIcon, bool* tapped, float minWidth)
    {
        const MuiTheme& theme = muiTheme();
        float size = muiSkinPipboy() ? ui.dp(11.0f) : ui.dp(14.0f);
        float padding = ui.dp(9.0f);
        float iconSize = ui.dp(15.0f);
        float width = std::max(chipWidth(ui, text, hasIcon), minWidth);
        MuiRect rect = { x, bar.y, width, bar.h };

        bool pressed = false;
        bool wasTapped = ui.touchable(id, rect, &pressed);
        if (tapped != nullptr) {
            *tapped = wasTapped;
        }

        muiFillRoundRect(rect, ui.dp(6.0f), pressed ? theme.buttonPressed : kListBackground);
        muiStrokeRoundRect(rect, ui.dp(6.0f), ui.dp(1.0f), pressed ? theme.accent : theme.panelBorder);

        float cursor = rect.x + padding;
        if (hasIcon) {
            muiDrawIcon(icon, cursor + iconSize / 2.0f, rect.centerY(), iconSize, ui.dp(1.6f), color);
            cursor += iconSize + ui.dp(5.0f);
        }
        muiDrawTextAligned(text, { cursor, rect.y, rect.right() - cursor, rect.h }, size, color, MuiAlign::Start, MuiAlign::Center);
        return width;
    }

    void CharacterScreen::buildHeader(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        float gap = ui.dp(6.0f);
        float x = rect.x;
        bool tapped;

        if (creating) {
            // Name (tap edits), age, gender, character points; done at the
            // right.
            std::u32string nameText = gameText(characterEditorNameIsDefault() ? characterEditorGetText(kEditorName) : critterGetName(gDude));

            // The name takes what the other parts of the bar leave.
            float steppers = rect.h * 2.0f + ui.dp(4.0f) * 2.0f;
            std::u32string ageText = gameText(statGetName(STAT_AGE)) + U" " + number(critterGetStat(gDude, STAT_AGE));
            float others = steppers + chipWidth(ui, ageText, false) + chipWidth(ui, editorText(kEditorMale + critterGetStat(gDude, STAT_GENDER)), false) + ui.dp(110.0f) + gap * 4.0f;
            if (layout() != CreationLayout::SheetTop) {
                others += chipWidth(ui, editorText(kEditorCharacterPoints) + U" " + number(characterEditorGetCharacterPoints()), false) + gap;
            }
            float nameWidth = std::max(rect.w - others, 0.0f);
            x += chip(ui, "character.name", x, rect, nameText, theme.accent, MuiIcon::Edit, true, &tapped, nameWidth) + gap;
            if (tapped) {
                _gsound_red_butt_press(-1, 0);
                nameOpen = true;
                name = characterEditorNameIsDefault() ? std::u32string() : gameText(critterGetName(gDude));
                ui.takeTextInput();
                beginTextInput();
            }

            // Age stepper.
            float stepper = rect.h;
            if (smallButton(ui, "character.age.minus", { x, rect.y, stepper, rect.h }, MuiIcon::Minus, true)) {
                if (!characterEditorAdjustAge(-1)) {
                    soundPlayFile("iisxxxx1");
                }
            }
            x += stepper + ui.dp(4.0f);
            std::u32string age = gameText(statGetName(STAT_AGE)) + U" " + number(critterGetStat(gDude, STAT_AGE));
            x += chip(ui, "character.age", x, rect, age, theme.text, MuiIcon::Edit, false, nullptr) + ui.dp(4.0f);
            if (smallButton(ui, "character.age.plus", { x, rect.y, stepper, rect.h }, MuiIcon::Plus, true)) {
                if (!characterEditorAdjustAge(1)) {
                    soundPlayFile("iisxxxx1");
                }
            }
            x += stepper + gap;

            // Gender toggles.
            int gender = critterGetStat(gDude, STAT_GENDER);
            x += chip(ui, "character.gender", x, rect, editorText(kEditorMale + gender), theme.text, MuiIcon::Edit, false, &tapped) + gap;
            if (tapped) {
                _gsound_red_butt_press(-1, 0);
                characterEditorSetGender(gender == 0 ? 1 : 0);
            }

            // Sheet on top: the points are on the sheet, the bar keeps its
            // room for the buttons.
            if (layout() != CreationLayout::SheetTop) {
                int points = characterEditorGetCharacterPoints();
                chip(ui, "character.points", x, rect, editorText(kEditorCharacterPoints) + U" " + number(points), points != 0 ? kNotice : theme.textDim, MuiIcon::Edit, false, &tapped);
                if (tapped) {
                    select(Item::Level, 0);
                }
            }

            float doneWidth = ui.dp(110.0f);
            MuiRect done = { rect.right() - doneWidth, rect.y, doneWidth, rect.h };
            if (textButton(ui, "character.done", done, ceText(kTextDone, "DONE"), true, true)) {
                pending = Pending::Done;
            }
            return;
        }

        x += chip(ui, "character.name", x, rect, gameText(critterGetName(gDude)), theme.accent, MuiIcon::Edit, false, nullptr) + gap;

        x += chip(ui, "character.level", x, rect, editorText(kEditorLevel) + U" " + number(pcGetStat(PC_STAT_LEVEL)), theme.text, MuiIcon::Edit, false, &tapped) + gap;
        if (tapped) {
            select(Item::Level, 0);
        }

        int hp;
        int maxHp;
        characterEditorGetHitPoints(&hp, &maxHp);
        x += chip(ui, "character.hp", x, rect, number(hp) + U"/" + number(maxHp), theme.text, MuiIcon::HitPoints, true, &tapped) + gap;
        if (tapped) {
            select(Item::HitPoints, 0);
        }

        std::u32string experience = editorText(kEditorExperience) + U" " + number(pcGetStat(PC_STAT_EXPERIENCE));
        int next = pcGetExperienceForNextLevel();
        if (next != -1) {
            experience += U" / " + number(next);
        }
        x += chip(ui, "character.experience", x, rect, experience, theme.text, MuiIcon::Edit, false, &tapped) + gap;
        if (tapped) {
            select(Item::Level, 1);
        }

        if (skillPointsInPlay()) {
            int skillPoints = pcGetStat(PC_STAT_UNSPENT_SKILL_POINTS);
            chip(ui, "character.skillpoints", x, rect, editorText(kEditorSkillPoints) + U" " + number(skillPoints), skillPoints != 0 ? kNotice : theme.textDim, MuiIcon::Edit, false, &tapped);
            if (tapped) {
                select(Item::SkillPoints, 0);
            }
        }

        // Puts back what was changed here (the game's Cancel).
        if (characterEditorHasChanges()) {
            float resetWidth = ui.dp(110.0f);
            MuiRect reset = { rect.right() - resetWidth, rect.y, resetWidth, rect.h };
            if (textButton(ui, "character.reset", reset, ceText(kTextReset, "Reset"), false, true)) {
                _gsound_red_butt_press(-1, 0);
                characterEditorRevert();
                perkStep = PerkStep::Closed;
            }
        }
    }

    // Tabs at the right edge: back and the other game screens (in game).
    void CharacterScreen::buildTabs(MuiContext& ui, const MuiRect& column)
    {
        MuiGameScreenTab tab = muiGameScreenTabs(ui, column, "character.nav", MuiGameScreenTab::Character, !creating);
        if (tab == MuiGameScreenTab::Back) {
            back();
        } else if (tab != MuiGameScreenTab::None) {
            // The game opens it once this screen is closed.
            if (muiSwitchGameScreen(ui, tab)) {
                finish(0);
            }
        }
    }

    CreationLayout CharacterScreen::layout()
    {
        return creationLayoutFor(creating, surface(), muiBottomActive(), settings.touch.creation_layout);
    }

    // The character screen's own frame in a two-screen layout: the editor
    // without its card (editor on top), or the sheet (sheet on top).
    void CharacterScreen::buildTwoScreenOwner(MuiContext& ui, const MuiRect& content, const MuiRect& tabs, CreationLayout currentLayout, bool interactive)
    {
        float gap = ui.dp(8.0f);
        float headerHeight = ui.dp(32.0f);

        if (currentLayout == CreationLayout::EditorTop) {
            buildHeader(ui, { content.x, content.y, content.w, headerHeight });
            buildMain(ui, { content.x, content.y + headerHeight + gap, content.w, content.h - headerHeight - gap });
            buildTabs(ui, tabs);
            buildLayoutToggle(ui, tabs);
        } else {
            // Only shows: the back button and the rest of the navigation are
            // on the editing screen, nothing here takes a touch.
            ui.isInteractive = false;
            buildSheet(ui, ui.safeRect().inset(ui.dp(8.0f)));
        }

        ui.isInteractive = interactive;

        // Pop-ups go with the editing.
        if (currentLayout == CreationLayout::EditorTop) {
            if (perkStep != PerkStep::Closed) {
                buildPerkPanel(ui);
            }
            if (nameOpen) {
                buildNameEditor(ui);
            }
        }
    }

    // Character points, tag skills and traits left, at a glance.
    void CharacterScreen::buildPointsStrip(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        ui.panel(rect);
        MuiRect inner = rect.inset(ui.dp(10.0f), 0.0f);

        int points = characterEditorGetCharacterPoints();
        int tags = characterEditorGetTagSkillsLeft();
        int traits = 2 - characterEditorGetTraitsLeft();
        std::u32string left = editorText(kEditorCharacterPoints) + U" " + number(points);
        std::u32string right = editorText(kEditorTagSkills) + U" " + number(tags) + U"   " + ceText(kTextTraits, "Traits") + U" " + number(traits) + U"/2";

        float size = muiFitTextSize(left, inner.w * 0.5f, ui.dp(16.0f), ui.dp(10.0f));
        muiDrawTextAligned(left, inner, size, points != 0 ? kNotice : theme.accent, MuiAlign::Start, MuiAlign::Center);
        float rightSize = muiFitTextSize(right, inner.w * 0.5f, ui.dp(14.0f), ui.dp(9.0f));
        muiDrawTextAligned(right, inner, rightSize, tags != 0 ? kNotice : theme.textDim, MuiAlign::End, MuiAlign::Center);
    }

    // Swaps the two layouts, at the same place in both: the foot of the
    // navigation column (the end of the bar when it runs across the top).
    // Its picture is the two screens, the one you edit on filled.
    void CharacterScreen::buildLayoutToggle(MuiContext& ui, const MuiRect& column)
    {
        const MuiTheme& theme = muiTheme();
        bool horizontal = column.w > column.h;
        float size = horizontal ? column.h : column.w;
        MuiRect rect = horizontal ? MuiRect { column.right() - size, column.y, size, size } : MuiRect { column.x, column.bottom() - size, size, size };

        bool pressed = false;
        bool tapped = ui.touchable("character.layout", rect, &pressed);
        muiFillRoundRect(rect, ui.dp(6.0f), pressed ? theme.buttonPressed : theme.button);
        muiStrokeRoundRect(rect, ui.dp(6.0f), ui.dp(1.0f), pressed ? theme.accent : theme.buttonBorder);

        bool sheet = layout() == CreationLayout::SheetTop;
        MuiRect icon = rect.inset(size * 0.2f);
        float gap = ui.dp(3.0f);
        float screenHeight = (icon.h - gap) / 2.0f;
        MuiRect top = { icon.x, icon.y, icon.w, screenHeight };
        MuiRect bottom = { icon.x + icon.w * 0.15f, top.bottom() + gap, icon.w * 0.7f, screenHeight };
        const MuiRect& editing = sheet ? bottom : top;
        const MuiRect& showing = sheet ? top : bottom;
        muiFillRoundRect(editing, ui.dp(2.0f), theme.accent);
        muiStrokeRoundRect(showing, ui.dp(2.0f), ui.dp(1.5f), theme.accent);

        if (tapped) {
            _gsound_red_butt_press(-1, 0);
            padFocusOtherSurface = false;
            gCharacterCompanion.padFocusOtherSurface = false;
            settings.touch.creation_layout = sheet ? 0 : 1;
            settingsSave();
        }
    }

    void CharacterScreen::buildCompanion(MuiContext& ui)
    {
        now = ui.now;
        ui.isInteractive = ui.isInteractive && !childDialogOpen;
        muiSkinBackdrop(ui, ui.screenRect());

        CreationLayout currentLayout = layout();
        MuiRect content = ui.safeRect().inset(ui.dp(8.0f));
        float gap = ui.dp(8.0f);

        if (currentLayout == CreationLayout::EditorTop) {
            // Only shows: the card of what was touched last on the editor.
            // The navigation column's place keeps the layout swap where the
            // other layout has it.
            MuiRect column;
            muiDialogLayout(ui, &content, &column);
            ui.isInteractive = ui.isInteractive && !nameOpen && perkStep == PerkStep::Closed;
            buildLayoutToggle(ui, column);

            float stripHeight = ui.dp(40.0f);
            buildPointsStrip(ui, { content.x, content.y, content.w, stripHeight });
            MuiRect cardRect = { content.x, content.y + stripHeight + gap, content.w, content.h - stripHeight - gap };
            buildCard(ui, cardRect, currentCard(), "character.companion.card", &companionCardKey);
            return;
        }

        // Sheet on top: everything that changes the character is here, the
        // back button too.
        bool interactive = ui.isInteractive;
        ui.isInteractive = interactive && perkStep == PerkStep::Closed && !nameOpen;

        MuiRect tabs;
        muiDialogLayout(ui, &content, &tabs);
        buildTabs(ui, tabs);
        buildLayoutToggle(ui, tabs);

        float headerHeight = ui.dp(32.0f);
        buildHeader(ui, { content.x, content.y, content.w, headerHeight });

        MuiRect body = { content.x, content.y + headerHeight + gap, content.w, content.h - headerHeight - gap };
        // The nearly square screen: the lists get the whole width (names
        // and steppers side by side), the card goes under them.
        float cardHeight = std::clamp(body.h * 0.34f, ui.dp(110.0f), ui.dp(220.0f));
        MuiRect main = { body.x, body.y, body.w, body.h - cardHeight - gap };
        MuiRect cardRect = { body.x, main.bottom() + gap, body.w, cardHeight };
        buildMain(ui, main);
        buildCard(ui, cardRect, currentCard(), "character.companion.card", &companionCardKey);

        ui.isInteractive = interactive;

        if (perkStep != PerkStep::Closed) {
            buildPerkPanel(ui);
        }
        if (nameOpen) {
            buildNameEditor(ui);
        }
    }

    void CharacterScreen::buildMain(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        ui.panel(rect);

        MuiRect inner = rect.inset(ui.dp(6.0f));
        float tabHeight = ui.dp(34.0f);
        float gap = ui.dp(4.0f);

        struct TabInfo {
            Tab tab;
            const char* id;
            std::u32string label;
        };

        std::u32string skillsLabel = editorText(kEditorSkills);
        if (creating && characterEditorGetTagSkillsLeft() > 0) {
            skillsLabel += U" " + number(characterEditorGetTagSkillsLeft());
        }

        std::u32string perksLabel = creating
            ? ceText(kTextTraits, "Traits") + U" " + number(2 - characterEditorGetTraitsLeft()) + U"/2"
            : editorText(kEditorPerks);
        // Owed perk: dot on the perks tab.
        bool perkOwed = !creating && characterEditorGetPerkOwed() != 0;

        const TabInfo tabs[] = {
            { Tab::Stats, "character.tab.stats", ceText(kTextStats, "Stats") },
            { Tab::Skills, "character.tab.skills", skillsLabel },
            { Tab::Perks, "character.tab.perks", perksLabel },
        };

        float tabWidth = (inner.w - gap * 2.0f) / 3.0f;
        for (int index = 0; index < 3; index++) {
            const TabInfo& info = tabs[index];
            MuiRect tabRect = { inner.x + index * (tabWidth + gap), inner.y, tabWidth, tabHeight };
            bool active = info.tab == tab;
            bool pressed;
            bool tapped = ui.touchable(info.id, tabRect, &pressed);
            muiFillRoundRect(tabRect, ui.dp(6.0f), pressed ? theme.buttonPressed : (active ? theme.buttonPrimary : theme.button));
            muiStrokeRoundRect(tabRect, ui.dp(6.0f), ui.dp(1.0f), active || pressed ? theme.accent : theme.buttonBorder);
            float size = muiFitTextSize(info.label, tabRect.w - ui.dp(10.0f), ui.dp(14.0f), ui.dp(10.0f));
            muiDrawTextAligned(info.label, tabRect, size, active && !pressed ? theme.buttonPrimaryText : theme.buttonText, MuiAlign::Center, MuiAlign::Center);
            if (info.tab == Tab::Perks && perkOwed) {
                muiFillCircle(tabRect.right() - ui.dp(9.0f), tabRect.y + ui.dp(9.0f), ui.dp(4.0f), kNotice);
            }

            if (tapped && !active) {
                _gsound_red_butt_press(-1, 0);
                tab = info.tab;
                switch (tab) {
                case Tab::Stats:
                    select(Item::PrimaryStat, STAT_STRENGTH);
                    break;
                case Tab::Skills:
                    // Points to spend (tag skills): their card, else the first skill.
                    if (creating || skillPointsInPlay()) {
                        select(Item::SkillPoints, 0);
                    } else {
                        select(Item::Skill, SKILL_SMALL_GUNS);
                    }
                    break;
                case Tab::Perks:
                    select(Item::Folder, 0);
                    break;
                }
            }
        }

        MuiRect area = { inner.x, inner.y + tabHeight + ui.dp(6.0f), inner.w, inner.bottom() - inner.y - tabHeight - ui.dp(6.0f) };
        switch (tab) {
        case Tab::Stats:
            buildStats(ui, area);
            break;
        case Tab::Skills:
            buildSkills(ui, area);
            break;
        case Tab::Perks:
            if (creating) {
                buildTraits(ui, area);
            } else {
                // Own frame: its sides and bottom are the panel's.
                MuiRect frame = { rect.x, area.y, rect.w, rect.bottom() - area.y };
                muiStrokeRoundRect(frame, ui.dp(theme.radius), ui.dp(theme.borderWidth), theme.panelBorder);
                buildFolder(ui, frame.inset(ui.dp(6.0f)));
            }
            break;
        }
    }

    // The whole character, read-only (sheet on top): S.P.E.C.I.A.L., traits
    // and derived stats at the left, all skills in two columns at the right;
    // each line with its picture from the game's skilldex, tagged skills with
    // a gold star. The line being edited on the other screen is lit.
    void CharacterScreen::buildSheet(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        float gap = ui.dp(8.0f);
        float padding = ui.dp(6.0f);

        // Who, and what is left to spend.
        float lineHeight = ui.dp(26.0f);
        MuiRect line = { rect.x, rect.y, rect.w, lineHeight };
        std::u32string who = gameText(characterEditorNameIsDefault() ? characterEditorGetText(kEditorName) : critterGetName(gDude))
            + U" \u00b7 " + editorText(kEditorMale + critterGetStat(gDude, STAT_GENDER))
            + U" \u00b7 " + gameText(statGetName(STAT_AGE)) + U" " + number(critterGetStat(gDude, STAT_AGE));
        muiDrawTextAligned(who, line, muiFitTextSize(who, line.w * 0.5f, ui.dp(16.0f), ui.dp(10.0f)), theme.accent, MuiAlign::Start, MuiAlign::Center);

        int points = characterEditorGetCharacterPoints();
        int tagsLeft = characterEditorGetTagSkillsLeft();
        int traits = 2 - characterEditorGetTraitsLeft();
        std::u32string spend = editorText(kEditorCharacterPoints) + U" " + number(points) + U"   " + ceText(kTextTraits, "Traits") + U" " + number(traits) + U"/2";
        float spendSize = muiFitTextSize(spend, line.w * 0.4f, ui.dp(14.0f), ui.dp(9.0f));
        float starRadius = lineHeight * 0.32f;
        float starsWidth = 3 * starRadius * 2.4f;
        muiDrawTextAligned(spend, { line.x, line.y, line.w - starsWidth - gap, line.h }, spendSize, points != 0 ? kNotice : theme.text, MuiAlign::End, MuiAlign::Center);
        // Tag skills: one star each, gold once used.
        for (int index = 0; index < 3; index++) {
            float x = line.right() - starsWidth + starRadius * 1.2f + index * starRadius * 2.4f;
            bool used = index < 3 - tagsLeft;
            drawStar(x, line.y + line.h / 2.0f, starRadius, used ? kTagGold : theme.textDim, used, ui.dp(1.0f));
        }

        MuiRect body = { rect.x, line.bottom() + ui.dp(4.0f), rect.w, rect.bottom() - line.bottom() - ui.dp(4.0f) };
        MuiRect left = { body.x, body.y, body.w * 0.36f, body.h };
        MuiRect right = { left.right() + gap, body.y, body.right() - left.right() - gap, body.h };
        ui.panel(left);
        ui.panel(right);

        // A picture, a name and a value on one line; [lit] - edited now.
        auto sheetLine = [&](const MuiRect& lineRect, const CharacterEditorCard& card, const std::u32string& name, const std::u32string& value, MuiColor nameColor, MuiColor valueColor, bool lit, int tag) {
            if (lit) {
                muiFillRoundRect(lineRect, ui.dp(3.0f), theme.accent.withAlpha(40));
            }
            float x = lineRect.x + padding;
            float height = lineRect.h - ui.dp(2.0f);
            if (tag != 0) {
                float radius = height * 0.3f;
                drawStar(x + radius, lineRect.y + lineRect.h / 2.0f, radius, tag > 0 ? kTagGold : theme.textDim, tag > 0, ui.dp(1.0f));
                x += radius * 2.0f + ui.dp(3.0f);
            }
            int width;
            int pictureHeight;
            SDL_Texture* picture = card.frmId.fid() != -1 ? muiLineArtTexture(card.frmId, &width, &pictureHeight) : nullptr;
            float pictureWidth = height * 140.0f / 117.0f;
            if (picture != nullptr) {
                // A margin around the picture, and never past its own line:
                // some skilldex pictures reach their frame's edges.
                float pictureScale = 0.8f;
                MuiRect box = { x + pictureWidth * (1.0f - pictureScale) / 2.0f, lineRect.y + (lineRect.h - height * pictureScale) / 2.0f, pictureWidth * pictureScale, height * pictureScale };
                muiPushClip({ x, lineRect.y, pictureWidth, lineRect.h });
                muiDrawTexture(picture, muiFitRect(box, static_cast<float>(width), static_cast<float>(pictureHeight)), theme.accent);
                muiPopClip();
            }
            x += pictureWidth + ui.dp(5.0f);
            float valueWidth = value.empty() ? 0.0f : muiTextWidth(value, height * 0.62f) + padding;
            MuiRect nameRect = { x, lineRect.y, std::max(lineRect.right() - x - valueWidth - padding, 0.0f), lineRect.h };
            float size = muiFitTextSize(name, nameRect.w, height * 0.62f, ui.dp(8.0f));
            muiPushClip(nameRect);
            muiDrawTextAligned(name, nameRect, size, nameColor, MuiAlign::Start, MuiAlign::Center);
            muiPopClip();
            if (!value.empty()) {
                muiDrawTextAligned(value, { lineRect.x, lineRect.y, lineRect.w - padding, lineRect.h }, height * 0.62f, valueColor, MuiAlign::End, MuiAlign::Center);
            }
        };
        auto heading = [&](const MuiRect& headingRect, const std::u32string& text) {
            muiDrawTextAligned(text, { headingRect.x + padding, headingRect.y, headingRect.w - padding * 2.0f, headingRect.h }, headingRect.h * 0.6f, theme.textDim, MuiAlign::Start, MuiAlign::Center);
        };

        // Left: S.P.E.C.I.A.L., the traits taken, derived stats.
        std::vector<int> takenTraits;
        for (int trait = 0; trait < TRAIT_COUNT; trait++) {
            if (characterEditorIsTraitSelected(static_cast<Trait>(trait))) {
                takenTraits.push_back(trait);
            }
        }
        MuiRect leftInner = left.inset(ui.dp(4.0f));
        int leftLines = 3 + PRIMARY_STAT_COUNT + std::max(static_cast<int>(takenTraits.size()), 1) + kCharacterEditorDerivedStatCount;
        float leftHeight = std::min(leftInner.h / leftLines, ui.dp(34.0f));
        float y = leftInner.y;
        heading({ leftInner.x, y, leftInner.w, leftHeight }, U"S.P.E.C.I.A.L.");
        y += leftHeight;
        for (int stat = 0; stat < PRIMARY_STAT_COUNT; stat++) {
            Stat primary = static_cast<Stat>(stat);
            std::u32string value = number(characterEditorGetPrimaryStat(primary)) + U" " + gameText(characterEditorGetPrimaryStatDescription(primary));
            sheetLine({ leftInner.x, y, leftInner.w, leftHeight }, characterEditorGetPrimaryStatCard(primary), gameText(statGetName(primary)), value, theme.text, theme.accent, item == Item::PrimaryStat && itemIndex == stat, 0);
            y += leftHeight;
        }
        heading({ leftInner.x, y, leftInner.w, leftHeight }, ceText(kTextTraits, "Traits"));
        y += leftHeight;
        if (takenTraits.empty()) {
            muiDrawTextAligned(U"-", { leftInner.x + padding, y, leftInner.w, leftHeight }, leftHeight * 0.6f, theme.textDim, MuiAlign::Start, MuiAlign::Center);
            y += leftHeight;
        }
        for (int trait : takenTraits) {
            sheetLine({ leftInner.x, y, leftInner.w, leftHeight }, characterEditorGetTraitCard(static_cast<Trait>(trait)), gameText(traitGetName(static_cast<Trait>(trait))), U"", theme.text, theme.accent, item == Item::Trait && itemIndex == trait, 0);
            y += leftHeight;
        }
        heading({ leftInner.x, y, leftInner.w, leftHeight }, ceText(kTextDerivedStats, "Derived stats"));
        y += leftHeight;
        for (int index = 0; index < kCharacterEditorDerivedStatCount; index++) {
            bool warning;
            std::u32string value = gameText(characterEditorFormatDerivedStat(index, &warning).c_str());
            sheetLine({ leftInner.x, y, leftInner.w, leftHeight }, characterEditorGetDerivedStatCard(index), gameText(characterEditorGetDerivedStatName(index)), value, theme.text, warning ? kWarning : theme.accent, item == Item::DerivedStat && itemIndex == index, 0);
            y += leftHeight;
        }

        // Right: all skills, two columns, tagged ones gold.
        MuiRect rightInner = right.inset(ui.dp(4.0f));
        int perColumn = (SKILL_COUNT + 1) / 2;
        float skillHeight = std::min(rightInner.h / (perColumn + 1), ui.dp(40.0f));
        heading({ rightInner.x, rightInner.y, rightInner.w, skillHeight }, editorText(kEditorSkills));
        float columnWidth = (rightInner.w - gap) / 2.0f;
        for (int skill = 0; skill < SKILL_COUNT; skill++) {
            int column = skill / perColumn;
            int lineIndex = skill % perColumn;
            MuiRect lineRect = { rightInner.x + column * (columnWidth + gap), rightInner.y + skillHeight * (lineIndex + 1), columnWidth, skillHeight };
            Skill which = static_cast<Skill>(skill);
            bool tagged = characterEditorIsSkillTagged(which);
            sheetLine(lineRect, characterEditorGetSkillCard(which), gameText(skillGetName(which)), number(skillGetValue(gDude, which)) + U"%", tagged ? kTaggedText : theme.text, tagged ? kTagGold : theme.accent, item == Item::Skill && itemIndex == skill, tagged ? 1 : -1);
        }
    }

    // SPECIAL with conditions under it, derived stats next to them.
    void CharacterScreen::buildStats(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        float gap = ui.dp(8.0f);
        MuiRect left = { rect.x, rect.y, (rect.w - gap) * (muiSkinPipboy() ? 0.5f : 0.54f), rect.h };
        MuiRect right = { left.right() + gap, rect.y, rect.right() - left.right() - gap, rect.h };

        float rowHeight = std::clamp(rect.h / kCharacterEditorDerivedStatCount, ui.dp(21.0f), ui.dp(30.0f));
        float size = ui.dp(14.0f);
        float padding = ui.dp(6.0f);

        // Creation: SPECIAL rows share the column alone (bigger steppers).
        float statHeight = creating ? std::min(left.h / PRIMARY_STAT_COUNT, ui.dp(40.0f)) : rowHeight;

        // Bottom screen: one size for every name of a column (the longest
        // one's fit, 11 dp at least), values in a column of their own.
        bool bottom = ui.surface == MuiSurface::Bottom;
        // The Pip-Boy face is wide: it goes smaller before a name is cut.
        float minimumSize = muiSkinPipboy() ? ui.dp(8.0f) : ui.dp(11.0f);
        float primaryValueSize = muiSkinPipboy() ? ui.dp(11.0f) : size;
        float primaryValueWidth = muiTextWidth(number(10), primaryValueSize);
        float primaryLabelSize = size;
        if (bottom) {
            float width = std::max(left.w - primaryValueWidth - padding * 4.0f, 0.0f);
            for (int stat = 0; stat < PRIMARY_STAT_COUNT; stat++) {
                primaryLabelSize = std::min(primaryLabelSize, muiFitTextSize(gameText(statGetName(static_cast<Stat>(stat))), width, size, minimumSize));
            }
        }

        for (int stat = 0; stat < PRIMARY_STAT_COUNT; stat++) {
            MuiRect rowRect = { left.x, left.y + stat * statHeight, left.w, statHeight };
            std::string id = "character.special." + std::to_string(stat);
            float stepperWidth = (statHeight - ui.dp(4.0f)) * 2.0f + ui.dp(30.0f);
            bool pressed;
            if (row(ui, id, rowRect, item == Item::PrimaryStat && itemIndex == stat, &pressed, creating ? rowRect.right() - stepperWidth : 0.0f)) {
                select(Item::PrimaryStat, stat);
            }

            std::u32string label = gameText(statGetName(static_cast<Stat>(stat)));
            int value = characterEditorGetPrimaryStat(static_cast<Stat>(stat));

            if (creating) {
                // - value +
                float button = statHeight - ui.dp(4.0f);
                MuiRect plus = { rowRect.right() - button, rowRect.y + ui.dp(2.0f), button, button };
                MuiRect valueRect = { plus.x - ui.dp(30.0f), rowRect.y, ui.dp(30.0f), rowRect.h };
                MuiRect minus = { valueRect.x - button, plus.y, button, button };

                float labelSize = muiFitTextSize(label, minus.x - rowRect.x - padding * 2.0f, size, ui.dp(10.0f));
                muiDrawTextAligned(label, { rowRect.x + padding, rowRect.y, minus.x - rowRect.x, rowRect.h }, labelSize, theme.text, MuiAlign::Start, MuiAlign::Center);
                muiDrawTextAligned(number(value), valueRect, size, value > 10 ? kWarning : theme.accent, MuiAlign::Center, MuiAlign::Center);

                if (smallButton(ui, id + ".minus", minus, MuiIcon::Minus, value > 1)) {
                    select(Item::PrimaryStat, stat);
                    if (characterEditorAdjustPrimaryStat(static_cast<Stat>(stat), -1)) {
                        _gsound_red_butt_press(-1, 0);
                    } else {
                        soundPlayFile("iisxxxx1");
                    }
                }
                if (smallButton(ui, id + ".plus", plus, MuiIcon::Plus, characterEditorGetCharacterPoints() > 0 && value < 10)) {
                    select(Item::PrimaryStat, stat);
                    if (characterEditorAdjustPrimaryStat(static_cast<Stat>(stat), 1)) {
                        _gsound_red_butt_press(-1, 0);
                    } else {
                        soundPlayFile("iisxxxx1");
                    }
                }
                continue;
            }

            // Bottom screen: keep the name and value within their row.
            if (ui.surface == MuiSurface::Bottom) {
                MuiRect valueRect = { rowRect.right() - padding - primaryValueWidth, rowRect.y, primaryValueWidth, rowRect.h };
                MuiRect labelRect = { rowRect.x + padding, rowRect.y, std::max(valueRect.x - rowRect.x - padding * 3.0f, 0.0f), rowRect.h };
                muiPushClip(labelRect);
                muiDrawTextAligned(label, labelRect, primaryLabelSize, theme.text, MuiAlign::Start, MuiAlign::Center);
                muiPopClip();
                muiDrawTextAligned(number(value), valueRect, primaryValueSize, theme.accent, MuiAlign::End, MuiAlign::Center);
                continue;
            }

            // Name, value, its description.
            std::u32string description = gameText(characterEditorGetPrimaryStatDescription(static_cast<Stat>(stat)));
            float descriptionSize = ui.dp(11.5f);
            float descriptionWidth = muiTextWidth(description, descriptionSize);
            MuiRect descriptionRect = { rowRect.right() - padding - descriptionWidth, rowRect.y, descriptionWidth, rowRect.h };
            MuiRect valueRect = { descriptionRect.x - ui.dp(28.0f), rowRect.y, ui.dp(22.0f), rowRect.h };

            float labelSize = muiFitTextSize(label, valueRect.x - rowRect.x - padding * 2.0f, size, ui.dp(10.0f));
            muiDrawTextAligned(label, { rowRect.x + padding, rowRect.y, valueRect.x - rowRect.x, rowRect.h }, labelSize, theme.text, MuiAlign::Start, MuiAlign::Center);
            muiDrawTextAligned(number(value), valueRect, size, theme.accent, MuiAlign::End, MuiAlign::Center);
            muiDrawTextAligned(description, descriptionRect, descriptionSize, theme.textDim, MuiAlign::End, MuiAlign::Center);
        }

        // Conditions: only those the character has (in game).
        if (!creating) {
            float chipSize = ui.dp(12.0f);
            float chipHeight = ui.dp(24.0f);
            float x = left.x + ui.dp(4.0f);
            float y = left.y + PRIMARY_STAT_COUNT * rowHeight + ui.dp(8.0f);
            bool any = false;
            for (int condition = 0; condition < kCharacterEditorConditionCount; condition++) {
                if (!characterEditorConditionIsActive(condition)) {
                    continue;
                }

                any = true;
                std::u32string text = gameText(characterEditorGetConditionName(condition));
                float width = muiTextWidth(text, chipSize) + ui.dp(14.0f);
                if (x + width > left.right() && x > left.x + ui.dp(4.0f)) {
                    x = left.x + ui.dp(4.0f);
                    y += chipHeight + ui.dp(4.0f);
                }

                MuiRect chipRect = { x, y, std::min(width, left.w - ui.dp(8.0f)), chipHeight };
                bool selected = item == Item::Condition && itemIndex == condition;
                bool pressed;
                if (ui.touchable("character.condition." + std::to_string(condition), chipRect, &pressed)) {
                    select(Item::Condition, condition);
                }
                muiFillRoundRect(chipRect, ui.dp(5.0f), pressed || selected ? kSelected : kListBackground);
                muiStrokeRoundRect(chipRect, ui.dp(5.0f), ui.dp(1.0f), kWarning);
                muiDrawTextAligned(text, chipRect, chipSize, kWarning, MuiAlign::Center, MuiAlign::Center);
                x += chipRect.w + ui.dp(4.0f);
            }

            if (!any) {
                std::u32string text = ceText(kTextNoConditions, "No conditions");
                MuiRect textRect = { left.x + padding, y, left.w - padding, chipHeight };
                muiDrawTextAligned(text, textRect, chipSize, theme.textDim, MuiAlign::Start, MuiAlign::Center);
            }
        }

        // Bottom screen: the derived stats' names as the primary ones, a name
        // that doesn't fit at 11 dp in its short form.
        static const char* const kDerivedShortLabels[kCharacterEditorDerivedStatCount] = {
            "AC", "AP", "Carry Wt", "Melee Dmg", "Dmg Res", "Poison", "Rad Res", "Sequence", "Heal Rate", "Crit"
        };
        std::u32string derivedLabels[kCharacterEditorDerivedStatCount];
        std::u32string derivedValues[kCharacterEditorDerivedStatCount];
        bool derivedWarnings[kCharacterEditorDerivedStatCount];
        float derivedValueWidth = 0.0f;
        float derivedValueSize = muiSkinPipboy() ? ui.dp(11.0f) : size;
        for (int index = 0; index < kCharacterEditorDerivedStatCount; index++) {
            derivedValues[index] = gameText(characterEditorFormatDerivedStat(index, &derivedWarnings[index]).c_str());
            derivedValueWidth = std::max(derivedValueWidth, muiTextWidth(derivedValues[index], derivedValueSize));
        }
        float derivedLabelWidth = std::max(right.w - derivedValueWidth - padding * 3.0f, 0.0f);
        float derivedLabelSize = size;
        // Short names when the full ones do not fit (the wide Pip-Boy face).
        float derivedMinimum = minimumSize;
        for (int index = 0; index < kCharacterEditorDerivedStatCount; index++) {
            derivedLabels[index] = gameText(characterEditorGetDerivedStatName(index));
            if (bottom) {
                if (muiTextWidth(derivedLabels[index], derivedMinimum) > derivedLabelWidth) {
                    derivedLabels[index] = ceText(kTextDerivedShort + index, kDerivedShortLabels[index]);
                }
                derivedLabelSize = std::min(derivedLabelSize, muiFitTextSize(derivedLabels[index], derivedLabelWidth, size, derivedMinimum));
            }
        }

        for (int index = 0; index < kCharacterEditorDerivedStatCount; index++) {
            MuiRect rowRect = { right.x, right.y + index * rowHeight, right.w, rowHeight };
            bool pressed;
            if (row(ui, "character.derived." + std::to_string(index), rowRect, item == Item::DerivedStat && itemIndex == index, &pressed)) {
                select(Item::DerivedStat, index);
            }

            bool warning = derivedWarnings[index];
            const std::u32string& value = derivedValues[index];
            std::u32string label = derivedLabels[index];
            if (bottom) {
                MuiRect labelRect = { rowRect.x + padding, rowRect.y, derivedLabelWidth, rowRect.h };
                muiPushClip(labelRect);
                muiDrawTextAligned(label, labelRect, derivedLabelSize, theme.text, MuiAlign::Start, MuiAlign::Center);
                muiPopClip();
                muiDrawTextAligned(value, { rowRect.x, rowRect.y, rowRect.w - padding, rowRect.h }, derivedValueSize, warning ? kWarning : theme.accent, MuiAlign::End, MuiAlign::Center);
                continue;
            }

            float valueWidth = muiTextWidth(value, size);
            float labelWidth = std::max(rowRect.w - valueWidth - padding * 3.0f, 0.0f);
            float labelSize = muiFitTextSize(label, labelWidth, size, ui.dp(10.0f));
            muiDrawTextAligned(label, { rowRect.x + padding, rowRect.y, labelWidth, rowRect.h }, labelSize, theme.text, MuiAlign::Start, MuiAlign::Center);
            muiDrawTextAligned(value, { rowRect.x, rowRect.y, rowRect.w - padding, rowRect.h }, size, warning ? kWarning : theme.accent, MuiAlign::End, MuiAlign::Center);
        }
    }

    // Skills: tagged marked, - and + for skill points (tag in creation).
    void CharacterScreen::buildSkills(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        float rowHeight = ui.dp(42.0f);
        float size = ui.dp(15.0f);
        float padding = ui.dp(6.0f);
        float button = ui.dp(36.0f);

        float offset = ui.scroll("character.skills", rect, SKILL_COUNT * rowHeight);
        bool scrolling = ui.isScrolling("character.skills");
        bool steppers = !creating && skillPointsInPlay();

        muiPushClip(rect);
        for (int skill = 0; skill < SKILL_COUNT; skill++) {
            MuiRect rowRect = { rect.x, rect.y - offset + skill * rowHeight, rect.w, rowHeight };
            if (rowRect.bottom() < rect.y || rowRect.y > rect.bottom()) {
                continue;
            }

            std::string id = "character.skills." + std::to_string(skill);
            // Buttons: - and + (tag in creation) at the right.
            float buttonsLeft = rowRect.right();
            if (creating) {
                buttonsLeft = rowRect.right() - padding - ui.dp(92.0f);
            } else if (steppers) {
                buttonsLeft = rowRect.right() - padding - button * 2.0f - ui.dp(62.0f) - ui.dp(4.0f);
            }
            bool pressed;
            if (row(ui, id, rowRect, item == Item::Skill && itemIndex == skill, &pressed, buttonsLeft - ui.dp(4.0f)) && !scrolling) {
                select(Item::Skill, skill);
            }

            bool tagged = characterEditorIsSkillTagged(static_cast<Skill>(skill));
            float dot = ui.dp(5.0f);
            float dotX = rowRect.x + padding + dot;
            if (tagged) {
                muiFillCircle(dotX, rowRect.centerY(), dot, theme.accent);
            } else {
                muiStrokeCircle(dotX, rowRect.centerY(), dot, ui.dp(1.2f), theme.textDim);
            }

            float right = rowRect.right() - padding;
            MuiRect valueRect;
            if (creating) {
                float tagWidth = ui.dp(92.0f);
                MuiRect tagRect = { right - tagWidth, rowRect.y + (rowHeight - button) / 2.0f, tagWidth, button };
                valueRect = { tagRect.x - ui.dp(56.0f), rowRect.y, ui.dp(50.0f), rowRect.h };
                std::u32string label = tagged ? ceText(kTextUntag, "Untag") : ceText(kTextTag, "Tag");
                if (textButton(ui, id + ".tag", tagRect, label, false, true) && !scrolling) {
                    select(Item::Skill, skill);
                    if (characterEditorToggleTagSkill(static_cast<Skill>(skill))) {
                        _gsound_red_butt_press(-1, 0);
                    } else {
                        showMistake(messagePair(kEditorTagsUsed));
                    }
                }
            } else if (!steppers) {
                valueRect = { right - ui.dp(52.0f), rowRect.y, ui.dp(52.0f), rowRect.h };
            } else {
                MuiRect plus = { right - button, rowRect.y + (rowHeight - button) / 2.0f, button, button };
                valueRect = { plus.x - ui.dp(58.0f), rowRect.y, ui.dp(52.0f), rowRect.h };
                MuiRect minus = { valueRect.x - button - ui.dp(4.0f), plus.y, button, button };

                if (smallButton(ui, id + ".minus", minus, MuiIcon::Minus, characterEditorCanLowerSkill(static_cast<Skill>(skill))) && !scrolling) {
                    select(Item::Skill, skill);
                    if (characterEditorAdjustSkill(static_cast<Skill>(skill), -1) == CharacterEditorSkillChange::Changed) {
                        _gsound_red_butt_press(-1, 0);
                    } else {
                        showMistake(characterEditorGetText(kEditorAtMinimum));
                    }
                }

                if (smallButton(ui, id + ".plus", plus, MuiIcon::Plus, pcGetStat(PC_STAT_UNSPENT_SKILL_POINTS) > 0) && !scrolling) {
                    select(Item::Skill, skill);
                    switch (characterEditorAdjustSkill(static_cast<Skill>(skill), 1)) {
                    case CharacterEditorSkillChange::Changed:
                        _gsound_red_butt_press(-1, 0);
                        break;
                    case CharacterEditorSkillChange::NoPoints:
                        showMistake(characterEditorGetText(kEditorNoSkillPoints));
                        break;
                    default:
                        showMistake(characterEditorGetText(kEditorAtMaximum));
                        break;
                    }
                }
            }

            std::u32string label = gameText(skillGetName(static_cast<Skill>(skill)));
            float labelX = dotX + dot + ui.dp(10.0f);
            float labelWidth = valueRect.x - labelX - (steppers ? button + ui.dp(8.0f) : 0.0f);
            float labelSize = muiFitTextSize(label, labelWidth, size, ui.dp(10.0f));
            muiDrawTextAligned(label, { labelX, rowRect.y, labelWidth, rowRect.h }, labelSize, tagged ? theme.accent : theme.text, MuiAlign::Start, MuiAlign::Center);
            muiDrawTextAligned(number(skillGetValue(gDude, static_cast<Skill>(skill))) + U"%", valueRect, size, theme.accent, MuiAlign::End, MuiAlign::Center);
        }
        muiPopClip();
    }

    // Perks, karma, kills (tabs of their own), owed perk notice.
    void CharacterScreen::buildFolder(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        float tabHeight = ui.dp(32.0f);
        float gap = ui.dp(4.0f);

        const struct {
            Folder folder;
            const char* id;
            int label;
        } tabs[] = {
            { Folder::Perks, "character.folder.perks", kEditorPerks },
            { Folder::Karma, "character.folder.karma", kEditorKarma },
            { Folder::Kills, "character.folder.kills", kEditorKills },
        };

        float tabWidth = (rect.w - gap * 2.0f) / 3.0f;
        for (int index = 0; index < 3; index++) {
            MuiRect tabRect = { rect.x + index * (tabWidth + gap), rect.y, tabWidth, tabHeight };
            bool active = tabs[index].folder == folder;
            bool pressed;
            bool tapped = ui.touchable(tabs[index].id, tabRect, &pressed);
            muiFillRoundRect(tabRect, ui.dp(6.0f), pressed ? theme.buttonPressed : (active ? kSelected : theme.button));
            muiStrokeRoundRect(tabRect, ui.dp(6.0f), ui.dp(1.0f), active || pressed ? theme.accent : theme.buttonBorder);
            std::u32string label = editorText(tabs[index].label);
            float size = muiFitTextSize(label, tabRect.w - ui.dp(8.0f), ui.dp(13.0f), ui.dp(10.0f));
            muiDrawTextAligned(label, tabRect, size, active ? theme.accent : theme.buttonText, MuiAlign::Center, MuiAlign::Center);
            if (tapped && !active) {
                _gsound_red_butt_press(-1, 0);
                folder = tabs[index].folder;
                select(Item::Folder, 0);
                ui.setScroll("character.folder", 0.0f);
            }
        }

        MuiRect list = { rect.x, rect.y + tabHeight + ui.dp(6.0f), rect.w, rect.bottom() - rect.y - tabHeight - ui.dp(6.0f) };

        // Owed perk: notice opening the perk panel.
        bool owed = folder == Folder::Perks && characterEditorGetPerkOwed() != 0 && !characterEditorGetAvailablePerks().empty();
        if (owed) {
            MuiRect notice = { list.x, list.y, list.w, ui.dp(36.0f) };
            bool pressed;
            if (ui.touchable("character.perks.owed", notice, &pressed)) {
                _gsound_red_butt_press(-1, 0);
                openPerkPanel();
            }
            muiFillRoundRect(notice, ui.dp(6.0f), pressed ? theme.buttonPressed : kListBackground);
            muiStrokeRoundRect(notice, ui.dp(6.0f), ui.dp(1.2f), kNotice);
            std::u32string text = ceText(kTextNewPerk, "New perk available");
            float size = muiFitTextSize(text, notice.w - ui.dp(16.0f), ui.dp(14.0f), ui.dp(10.0f));
            muiDrawTextAligned(text, notice.inset(ui.dp(8.0f), 0.0f), size, kNotice, MuiAlign::Start, MuiAlign::Center);
            list.y += notice.h + ui.dp(6.0f);
            list.h -= notice.h + ui.dp(6.0f);
        }

        std::vector<CharacterEditorFolderEntry> entries = characterEditorGetFolder(static_cast<CharacterEditorFolder>(folder));

        float rowHeight = ui.dp(34.0f);
        float headingHeight = ui.dp(28.0f);
        float height = 0.0f;
        for (const CharacterEditorFolderEntry& entry : entries) {
            height += entry.heading ? headingHeight : rowHeight;
        }

        float offset = ui.scroll("character.folder", list, height);
        bool scrolling = ui.isScrolling("character.folder");
        float size = ui.dp(14.0f);
        float padding = ui.dp(8.0f);

        muiPushClip(list);
        float y = list.y - offset;
        for (int index = 0; index < static_cast<int>(entries.size()); index++) {
            const CharacterEditorFolderEntry& entry = entries[index];
            float entryHeight = entry.heading ? headingHeight : rowHeight;
            MuiRect rowRect = { list.x, y, list.w, entryHeight };
            y += entryHeight;
            if (rowRect.bottom() < list.y || rowRect.y > list.bottom()) {
                continue;
            }

            std::u32string text = gameText(entry.text.c_str());
            if (entry.heading) {
                bool pressed = false;
                if (entry.hasCard && row(ui, "character.folder." + std::to_string(index), rowRect, item == Item::FolderEntry && itemIndex == index, &pressed) && !scrolling) {
                    select(Item::FolderEntry, index);
                }
                muiDrawTextAligned(text, { rowRect.x + padding, rowRect.y, rowRect.w, rowRect.h }, ui.dp(12.0f), theme.textDim, MuiAlign::Start, MuiAlign::Center);
                continue;
            }

            bool pressed;
            if (row(ui, "character.folder." + std::to_string(index), rowRect, item == Item::FolderEntry && itemIndex == index, &pressed) && !scrolling) {
                select(Item::FolderEntry, index);
            }

            // Rank of perks with several, kills count.
            std::u32string detail;
            if (entry.count != -1) {
                detail = number(entry.count);
            } else if (entry.maxRank > 1) {
                detail = number(entry.rank) + U"/" + number(entry.maxRank);
            }

            float detailWidth = detail.empty() ? 0.0f : muiTextWidth(detail, size) + padding;
            float textSize = muiFitTextSize(text, rowRect.w - padding * 2.0f - detailWidth, size, ui.dp(10.0f));
            muiDrawTextAligned(text, { rowRect.x + padding, rowRect.y, rowRect.w, rowRect.h }, textSize, theme.text, MuiAlign::Start, MuiAlign::Center);
            if (!detail.empty()) {
                muiDrawTextAligned(detail, { rowRect.x, rowRect.y, rowRect.w - padding, rowRect.h }, size, theme.accent, MuiAlign::End, MuiAlign::Center);
            }
        }
        muiPopClip();
    }

    // Creation: traits to take (up to two).
    void CharacterScreen::buildTraits(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        float rowHeight = ui.dp(42.0f);
        float size = ui.dp(15.0f);
        float padding = ui.dp(6.0f);
        float button = ui.dp(36.0f);

        float offset = ui.scroll("character.traits", rect, TRAIT_COUNT * rowHeight);
        bool scrolling = ui.isScrolling("character.traits");

        muiPushClip(rect);
        for (int trait = 0; trait < TRAIT_COUNT; trait++) {
            MuiRect rowRect = { rect.x, rect.y - offset + trait * rowHeight, rect.w, rowHeight };
            if (rowRect.bottom() < rect.y || rowRect.y > rect.bottom()) {
                continue;
            }

            std::string id = "character.traits." + std::to_string(trait);
            bool pressed;
            if (row(ui, id, rowRect, item == Item::Trait && itemIndex == trait, &pressed, rowRect.right() - padding - ui.dp(96.0f)) && !scrolling) {
                select(Item::Trait, trait);
            }

            bool selected = characterEditorIsTraitSelected(static_cast<Trait>(trait));
            float dot = ui.dp(5.0f);
            float dotX = rowRect.x + padding + dot;
            if (selected) {
                muiFillCircle(dotX, rowRect.centerY(), dot, theme.accent);
            } else {
                muiStrokeCircle(dotX, rowRect.centerY(), dot, ui.dp(1.2f), theme.textDim);
            }

            float buttonWidth = ui.dp(92.0f);
            MuiRect buttonRect = { rowRect.right() - padding - buttonWidth, rowRect.y + (rowHeight - button) / 2.0f, buttonWidth, button };
            std::u32string label = selected ? ceText(kTextUntag, "Untag") : ceText(kTextTake, "Take");
            if (textButton(ui, id + ".toggle", buttonRect, label, false, true) && !scrolling) {
                select(Item::Trait, trait);
                if (characterEditorToggleTrait(static_cast<Trait>(trait))) {
                    _gsound_red_butt_press(-1, 0);
                } else {
                    showMistake(messagePair(kEditorTraitsUsed));
                }
            }

            std::u32string text = gameText(traitGetName(static_cast<Trait>(trait)));
            float labelX = dotX + dot + ui.dp(10.0f);
            float labelWidth = buttonRect.x - labelX - padding;
            muiDrawTextAligned(text, { labelX, rowRect.y, labelWidth, rowRect.h }, muiFitTextSize(text, labelWidth, size, ui.dp(10.0f)), selected ? theme.accent : theme.text, MuiAlign::Start, MuiAlign::Center);
        }
        muiPopClip();
    }

    // Card: the game's picture drawn in the interface's color, title,
    // subtitle, description (scrolls when long).
    void CharacterScreen::buildCard(MuiContext& ui, const MuiRect& rect, const CharacterEditorCard& card, const std::string& id, std::string* key)
    {
        const MuiTheme& theme = muiTheme();
        ui.panel(rect);

        MuiRect content = rect.inset(ui.dp(12.0f), ui.dp(10.0f));

        std::string newKey = std::to_string(card.frmId.fid()) + card.title;
        if (newKey != *key) {
            *key = newKey;
            ui.setScroll(id, 0.0f);
        }

        float y = content.y;
        int width;
        int height;
        SDL_Texture* picture = card.frmId.fid() != -1 ? muiLineArtTexture(card.frmId, &width, &height) : nullptr;
        // A wide, short card (under the lists on the bottom screen): the
        // picture at the left at the card's full height, the text beside it.
        bool sideBySide = content.w > content.h * 1.8f;
        if (picture != nullptr && sideBySide) {
            float pictureWidth = std::min(content.h * width / height, content.w * 0.32f);
            muiDrawTexture(picture, muiFitRect({ content.x, content.y, pictureWidth, content.h }, static_cast<float>(width), static_cast<float>(height)), theme.accent);
            float shift = pictureWidth + ui.dp(12.0f);
            content.x += shift;
            content.w -= shift;
        } else if (picture != nullptr) {
            float pictureHeight = std::min(content.w * height / width, content.h * 0.42f);
            MuiRect pictureRect = muiFitRect({ content.x, y, content.w, pictureHeight }, static_cast<float>(width), static_cast<float>(height));
            muiDrawTexture(picture, pictureRect, theme.accent);
            y += pictureHeight + ui.dp(8.0f);
        }

        float titleSize = ui.dp(17.0f);
        std::u32string title = gameText(card.title.c_str());
        titleSize = muiFitTextSize(title, content.w, titleSize, ui.dp(12.0f));
        muiDrawTextAligned(title, { content.x, y, content.w, muiLineHeight(titleSize) }, titleSize, theme.accent, MuiAlign::Start, MuiAlign::Start);
        y += muiLineHeight(titleSize) + ui.dp(3.0f);

        muiDrawLine(content.x, y, content.right(), y, ui.dp(1.0f), theme.panelBorder);
        y += ui.dp(6.0f);

        MuiRect textRect = { content.x, y, content.w, std::max(content.bottom() - y, 0.0f) };
        float gapAfterSubtitle = !card.subtitle.empty() ? ui.dp(6.0f) : 0.0f;
        float textSize = ui.dp(13.5f);
        float minimumText = muiSkinPipboy() ? ui.dp(8.0f) : ui.dp(10.5f);
        float lineHeight;
        std::vector<std::u32string> lines;
        size_t subtitleLines;
        // The top navigation leaves a shorter card on the Thor. Fit the
        // wrapped text to its remaining height, keeping a readable minimum;
        // longer mod descriptions still use the existing drag scroll.
        for (;;) {
            lines = card.subtitle.empty() ? std::vector<std::u32string>() : muiWrapText(gameText(card.subtitle.c_str()), content.w, textSize);
            subtitleLines = lines.size();
            for (const std::u32string& line : muiWrapText(gameText(card.description.c_str()), content.w, textSize)) {
                lines.push_back(line);
            }
            lineHeight = muiLineHeight(textSize);
            if (lines.size() * lineHeight + gapAfterSubtitle <= textRect.h || textSize <= minimumText) break;
            textSize = std::max(textSize - ui.dp(0.5f), minimumText);
        }
        float offset = ui.scroll(id, textRect, lines.size() * lineHeight + gapAfterSubtitle);

        muiPushClip(textRect);
        float lineY = textRect.y - offset;
        for (size_t index = 0; index < lines.size(); index++) {
            if (index == subtitleLines) {
                lineY += gapAfterSubtitle;
            }
            if (lineY + lineHeight >= textRect.y && lineY <= textRect.bottom()) {
                muiDrawText(lines[index], textRect.x, lineY, textSize, index < subtitleLines ? theme.textDim : theme.text);
            }
            lineY += lineHeight;
        }
        muiPopClip();
    }

    // MARK: Perk panel

    void CharacterScreen::openPerkPanel()
    {
        perkStep = PerkStep::Perk;
        perkChoice = 0;
        perkCardKey.clear();
    }

    void CharacterScreen::handlePerkStep(CharacterEditorPerkStep step)
    {
        perkChoice = 0;
        perkCardKey.clear();

        switch (step) {
        case CharacterEditorPerkStep::TagSkill:
            perkStep = PerkStep::TagSkill;
            break;
        case CharacterEditorPerkStep::LoseTrait:
            perkStep = PerkStep::LoseTrait;
            break;
        case CharacterEditorPerkStep::NewTrait:
            perkStep = PerkStep::NewTrait;
            break;
        case CharacterEditorPerkStep::Done:
            soundPlayFile("ib1p1xx1");
            // More owed perks: choose the next one.
            if (characterEditorGetPerkOwed() != 0 && !characterEditorGetAvailablePerks().empty()) {
                perkStep = PerkStep::Perk;
            } else {
                perkStep = PerkStep::Closed;
                tab = Tab::Perks;
                folder = Folder::Perks;
                select(Item::Folder, 0);
            }
            break;
        case CharacterEditorPerkStep::Failed:
            soundPlayFile("iisxxxx1");
            perkStep = PerkStep::Closed;
            break;
        }
    }

    void CharacterScreen::choosePerk()
    {
        switch (perkStep) {
        case PerkStep::Perk: {
            std::vector<Perk> perks = characterEditorGetAvailablePerks();
            if (perkChoice < static_cast<int>(perks.size())) {
                handlePerkStep(characterEditorChoosePerk(perks[perkChoice]));
            }
            break;
        }
        case PerkStep::TagSkill: {
            std::vector<Skill> skills = characterEditorGetNewTagSkillOptions();
            if (perkChoice < static_cast<int>(skills.size())) {
                handlePerkStep(characterEditorChooseTagSkill(skills[perkChoice]));
            }
            break;
        }
        case PerkStep::LoseTrait: {
            std::vector<Trait> traits = characterEditorGetLoseTraitOptions();
            if (perkChoice < static_cast<int>(traits.size())) {
                handlePerkStep(characterEditorChooseLoseTrait(traits[perkChoice]));
            }
            break;
        }
        case PerkStep::NewTrait: {
            std::vector<Trait> traits = characterEditorGetNewTraitOptions();
            if (perkChoice < static_cast<int>(traits.size())) {
                handlePerkStep(characterEditorChooseNewTrait(traits[perkChoice]));
            }
            break;
        }
        case PerkStep::Closed:
            break;
        }
    }

    // Owed perk choice over the screen: list and card, like the game's perk
    // window (Tag! and Mutate! ask for more in it).
    void CharacterScreen::buildPerkPanel(MuiContext& ui)
    {
        const MuiTheme& theme = muiTheme();
        ui.dim();

        MuiRect safe = ui.safeRect().inset(ui.dp(10.0f));
        float width = std::min(safe.w * 0.9f, ui.dp(760.0f));
        float height = std::min(safe.h * 0.9f, ui.dp(330.0f));
        MuiRect panel = { safe.centerX() - width / 2.0f, safe.centerY() - height / 2.0f, width, height };
        muiSkinWell(ui, panel);
        muiStrokeRoundRect(panel, ui.dp(theme.radius), ui.dp(theme.borderWidth), theme.accent);
        ui.region(panel);

        MuiRect inner = panel.inset(ui.dp(10.0f));
        float gap = ui.dp(10.0f);
        float cardWidth = std::clamp(inner.w * 0.38f, ui.dp(220.0f), ui.dp(300.0f));
        MuiRect left = { inner.x, inner.y, inner.w - cardWidth - gap, inner.h };
        MuiRect cardRect = { left.right() + gap, inner.y, cardWidth, inner.h };

        // Options of this step with their cards.
        int title = kEditorPickPerk;
        std::vector<std::u32string> names;
        std::vector<std::u32string> details;
        std::vector<CharacterEditorCard> cards;
        switch (perkStep) {
        case PerkStep::Perk:
            for (Perk perk : characterEditorGetAvailablePerks()) {
                names.push_back(gameText(perkGetName(perk)));
                int rank = perkGetRank(gDude, perk);
                int maxRank = perkGetMaxRank(perk);
                details.push_back(maxRank > 1 ? number(rank) + U"/" + number(maxRank) : U"");
                cards.push_back(characterEditorGetPerkCard(perk));
            }
            break;
        case PerkStep::TagSkill:
            title = kEditorPickTagSkill;
            for (Skill skill : characterEditorGetNewTagSkillOptions()) {
                names.push_back(gameText(skillGetName(skill)));
                details.push_back(number(skillGetValue(gDude, skill)) + U"%");
                cards.push_back(characterEditorGetSkillCard(skill));
            }
            break;
        case PerkStep::LoseTrait:
            title = kEditorLoseTrait;
            for (Trait trait : characterEditorGetLoseTraitOptions()) {
                names.push_back(gameText(traitGetName(trait)));
                details.push_back(U"");
                cards.push_back(characterEditorGetTraitCard(trait));
            }
            break;
        case PerkStep::NewTrait:
            title = kEditorPickTrait;
            for (Trait trait : characterEditorGetNewTraitOptions()) {
                names.push_back(gameText(traitGetName(trait)));
                details.push_back(U"");
                cards.push_back(characterEditorGetTraitCard(trait));
            }
            break;
        case PerkStep::Closed:
            return;
        }

        if (names.empty()) {
            perkStep = PerkStep::Closed;
            return;
        }
        perkChoice = std::min(perkChoice, static_cast<int>(names.size()) - 1);

        float titleSize = ui.dp(15.0f);
        float titleHeight = muiLineHeight(titleSize) + ui.dp(6.0f);
        muiDrawTextAligned(editorText(title), { left.x + ui.dp(4.0f), left.y, left.w, titleHeight }, titleSize, theme.accent, MuiAlign::Start, MuiAlign::Center);

        float buttonHeight = ui.dp(40.0f);
        MuiRect list = { left.x, left.y + titleHeight + ui.dp(4.0f), left.w, left.h - titleHeight - buttonHeight - ui.dp(14.0f) };
        float rowHeight = ui.dp(40.0f);
        float size = ui.dp(15.0f);
        float padding = ui.dp(8.0f);

        float offset = ui.scroll("character.perkpanel.list", list, names.size() * rowHeight);
        bool scrolling = ui.isScrolling("character.perkpanel.list");

        muiPushClip(list);
        for (int index = 0; index < static_cast<int>(names.size()); index++) {
            MuiRect rowRect = { list.x, list.y - offset + index * rowHeight, list.w, rowHeight };
            if (rowRect.bottom() < list.y || rowRect.y > list.bottom()) {
                continue;
            }

            bool pressed;
            if (row(ui, "character.perkpanel.list." + std::to_string(index), rowRect, index == perkChoice, &pressed) && !scrolling) {
                if (index != perkChoice) {
                    soundPlayFile("isdxxxx1");
                }
                perkChoice = index;
            }

            float detailWidth = details[index].empty() ? 0.0f : muiTextWidth(details[index], size) + padding;
            float textSize = muiFitTextSize(names[index], rowRect.w - padding * 2.0f - detailWidth, size, ui.dp(10.0f));
            muiDrawTextAligned(names[index], { rowRect.x + padding, rowRect.y, rowRect.w, rowRect.h }, textSize, index == perkChoice ? theme.accent : theme.text, MuiAlign::Start, MuiAlign::Center);
            if (!details[index].empty()) {
                muiDrawTextAligned(details[index], { rowRect.x, rowRect.y, rowRect.w - padding, rowRect.h }, size, theme.textDim, MuiAlign::End, MuiAlign::Center);
            }
        }
        muiPopClip();

        // Later (perks) or back to the perks (extra steps), take.
        float buttonWidth = (left.w - gap) / 2.0f;
        MuiRect secondary = { left.x, left.bottom() - buttonHeight, buttonWidth, buttonHeight };
        MuiRect primary = { secondary.right() + gap, secondary.y, buttonWidth, buttonHeight };
        if (perkStep == PerkStep::Perk) {
            if (textButton(ui, "character.perkpanel.later", secondary, ceText(kTextLater, "Later"), false, true)) {
                _gsound_red_butt_press(-1, 0);
                back();
            }
        } else if (smallButton(ui, "character.perkpanel.back", secondary, MuiIcon::Back, true)) {
            _gsound_red_butt_press(-1, 0);
            back();
        }

        if (textButton(ui, "character.perkpanel.take", primary, ceText(kTextTake, "Take"), true, true)) {
            choosePerk();
        }

        if (perkStep != PerkStep::Closed && perkChoice < static_cast<int>(cards.size())) {
            buildCard(ui, cardRect, cards[perkChoice], "character.perkpanel.card", &perkCardKey);
        }
    }

    // MARK: Name

    void CharacterScreen::closeName(bool apply)
    {
        if (apply) {
            std::string encoded = muiEncodeGameText(name);
            // Leading and trailing spaces aren't part of a name.
            size_t start = encoded.find_first_not_of(' ');
            size_t end = encoded.find_last_not_of(' ');
            if (start != std::string::npos) {
                characterEditorSetName(encoded.substr(start, end - start + 1).c_str());
            }
            soundPlayFile("ib1p1xx1");
        }

        nameOpen = false;
        endTextInput();
    }

    // Name field at the top (the keyboard takes the bottom).
    void CharacterScreen::buildNameEditor(MuiContext& ui)
    {
        const MuiTheme& theme = muiTheme();
        ui.dim();

        for (char32_t codepoint : ui.takeTextInput()) {
            // One line of the game's charset.
            if (codepoint < 0x20 || muiEncodeGameText(std::u32string(1, codepoint)).empty()) {
                continue;
            }
            if (muiEncodeGameText(name).size() < kNameMaxLength) {
                name.push_back(codepoint);
            }
        }

        MuiRect safe = ui.safeRect().inset(ui.dp(10.0f));
        float width = std::min(safe.w * 0.7f, ui.dp(520.0f));
        MuiRect panel = { safe.centerX() - width / 2.0f, safe.y, width, ui.dp(112.0f) };
        muiSkinWell(ui, panel);
        muiStrokeRoundRect(panel, ui.dp(theme.radius), ui.dp(theme.borderWidth), theme.accent);
        ui.region(panel);

        MuiRect inner = panel.inset(ui.dp(12.0f), ui.dp(10.0f));
        float titleSize = ui.dp(14.0f);
        muiDrawTextAligned(editorText(kEditorName), { inner.x, inner.y, inner.w, muiLineHeight(titleSize) }, titleSize, theme.textDim, MuiAlign::Start, MuiAlign::Start);

        float fieldHeight = ui.dp(44.0f);
        float buttonWidth = ui.dp(120.0f);
        MuiRect field = { inner.x, inner.bottom() - fieldHeight, inner.w - buttonWidth - ui.dp(10.0f), fieldHeight };
        MuiRect done = { field.right() + ui.dp(10.0f), field.y, buttonWidth, fieldHeight };

        muiFillRoundRect(field, ui.dp(6.0f), kBackground);
        muiStrokeRoundRect(field, ui.dp(6.0f), ui.dp(1.2f), theme.buttonBorder);

        float size = ui.dp(18.0f);
        float textWidth = muiTextWidth(name, size);
        MuiRect textRect = field.inset(ui.dp(10.0f), 0.0f);
        muiDrawTextAligned(name, textRect, size, theme.accent, MuiAlign::Start, MuiAlign::Center);

        // Blinking cursor.
        if ((now / 500) % 2 == 0) {
            float cursorX = textRect.x + textWidth + ui.dp(2.0f);
            float lineHeight = muiLineHeight(size);
            muiFillRect({ cursorX, field.centerY() - lineHeight / 2.0f, ui.dp(2.0f), lineHeight }, theme.accent);
        }

        // Tap on the field brings the keyboard back.
        if (ui.touchable("character.name.field", field)) {
            beginTextInput();
        }

        if (textButton(ui, "character.name.done", done, ceText(kTextDone, "DONE"), true, true)) {
            closeName(true);
        }
    }

} // namespace

int muiCharacterScreenRun()
{
    CharacterScreen& screen = gCharacterScreen;
    screen.reset();
    muiPush(&screen);
    gCharacterCompanion.owner = &screen;
    muiPush(&gCharacterCompanion);

    while (!screen.finished) {
        sharedFpsLimiter.mark();

        int keyCode = inputGetInput();
        if (keyCode == KEY_ESCAPE) {
            screen.back();
        } else if (keyCode != -1) {
            screen.key(keyCode);
        }

        // The game's quit request closes the editor like its cancel.
        if (_game_user_wants_to_quit != GAME_QUIT_REQUEST_NONE) {
            screen.result = 1;
            screen.finished = true;
        }

        screen.runPending();

        devAutotestTick();

        renderPresent();
        sharedFpsLimiter.throttle();
    }

    muiRemove(&gCharacterCompanion);
    muiRemove(&screen);
    endTextInput();

    return screen.result;
}

} // namespace fallout
