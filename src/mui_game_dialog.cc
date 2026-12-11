#include "dev_autotest.h"
#include "mui.h"
#include "mui_icons.h"
#include "mui_layout.h"
#include "mui_screens.h"
#include "mui_skin.h"

#include <algorithm>
#include <string>
#include <vector>

#include "combat.h"
#include "game.h"
#include "game_commands.h"
#include "game_dialog.h"
#include "game_sound.h"
#include "input.h"
#include "inventory.h"
#include "item.h"
#include "kb.h"
#include "message.h"
#include "mui_notify.h"
#include "object.h"
#include "pipboy.h"
#include "settings.h"
#include "skill.h"

namespace fallout {

namespace {

    const MuiColor kBackground = muiRgb(0x070A06);
    const MuiColor kReactionGood = muiRgb(0x78B4FF);
    const MuiColor kReactionBad = muiRgb(0xFF6E5E);

    // Changed, not applied yet (sections, settings).
    const MuiColor kSectionMarkColor = muiRgb(0xFFB000);

    // Texts in `game\ce.msg`.
    constexpr int kTextPartyStats = 172;
    constexpr int kTextPartyWeapon = 180;
    constexpr int kTextPartyArmor = 181;
    constexpr int kTextPartyBestWeapon = 182;
    constexpr int kTextPartyBestArmor = 183;
    constexpr int kTextPartyDisposition = 184;
    constexpr int kTextPartyDispositions = 185;

    const char* const kPartyStatFallbacks[] = { "Hit points", "Skill", "Carrying", "Melee damage", "APs", "Level", "AC", "Addict" };
    const char* const kPartyDispositionFallbacks[kPartyControlDispositionCount] = { "Custom", "Coward", "Defensive", "Aggressive", "Berserk" };

    // Icons of the party member settings (burst, run away, weapon, distance,
    // attack who, chems).
    const MuiIcon kPartySettingIcons[kPartyControlSettingCount] = {
        MuiIcon::Burst,
        MuiIcon::Back,
        MuiIcon::FilterWeapons,
        MuiIcon::Spread,
        MuiIcon::Target,
        MuiIcon::FilterDrugs,
    };

    std::u32string partyText(int id, const char* fallback)
    {
        return muiDecodeGameText(muiText(id, fallback));
    }

    // Talk screen: speaker (talking head or map around the speaker, drawn by
    // the game) on the left with the reply below it, options on the right,
    // tabs at the right edge. Reply, options and review scroll in their own
    // areas. Party members also get the party member control panel (the
    // game's combat control and customization panels in one): their stats
    // under the head instead of the reply.
    bool consumePartyRequest();

    class TalkScreen : public MuiScreen {
    public:
        bool reviewOpen = false;
        bool reviewScrollToEnd = false;
        std::string lastReply;
        int lastOptionCount = -1;
        unsigned int headVersion = 0;
        std::vector<unsigned char> head;

        // Review requested by the barter screen's review tab.
        bool reviewPending = false;

        bool partyOpen = false;
        bool partyPending = false;

        // Bottom-screen side (split layout): its own reply tracking, the
        // time the current reply came up.
        std::string bottomLastReply;
        int bottomLastOptionCount = -1;
        unsigned int bottomReplyAt = 0;

        bool coversScreen() override { return true; }

        // Dialogue split over the two screens (`[touch] dialogue_layout`):
        // head and reply on top, options and tabs on the bottom. Only with
        // the bottom screen in use and a conversation that has options
        // (otherwise the top layout shows it).
        bool split() const
        {
            return muiBottomActive() && settings.touch.dialogue_layout != 0 && gameDialogIsTalking() && gameDialogGetOptionCount() > 0;
        }

        int moreOption = -1;
        void buildBottom(MuiContext& ui);

        // Closes the review or party panel (the game's talk has no back:
        // answers end it).
        void back() override
        {
            reviewOpen = false;
            partyOpen = false;
            moreOption = -1;
        }

        bool isActive() override
        {
            bool talking = gameDialogIsTalking();
            if (talking && consumePartyRequest()) partyPending = true;
            modal = talking;
            if (!talking) {
                reviewOpen = false;
                partyOpen = false;
            } else if (reviewPending) {
                reviewPending = false;
                reviewOpen = true;
                partyOpen = false;
                reviewScrollToEnd = true;
            } else if (partyPending) {
                partyPending = false;
                partyOpen = true;
                reviewOpen = false;
            }

            if (partyOpen && !gameDialogSpeakerIsPartyMember()) {
                partyOpen = false;
            }
            return talking;
        }

        // Talk and barter screens switch without the map showing between
        // them (while the game switches neither is up).
        bool holdsFrame() override
        {
            BarterView view;
            return !gameDialogIsTalking() && gameDialogIsInBarter() && !barterGetView(&view);
        }

        void build(MuiContext& ui) override;

    private:
        void buildHead(MuiContext& ui, const MuiRect& rect);
        void buildIconButtons(MuiContext& ui, const MuiRect& column);
        void buildReply(MuiContext& ui, const MuiRect& rect, float textSize = 0.0f);
        void buildSplitTop(MuiContext& ui, bool barter = false);

    public:
        void buildBarterTop(MuiContext& ui) { buildSplitTop(ui, true); }

    private:
        void buildOptionRows(MuiContext& ui, const MuiRect& rect, bool mirror);
        void buildOptions(MuiContext& ui, const MuiRect& rect);
        void buildReview(MuiContext& ui, const MuiRect& rect);
        void buildPartyStats(MuiContext& ui, const MuiRect& rect, const PartyControlView& view);
        void buildParty(MuiContext& ui, const MuiRect& rect, const PartyControlView& view);
        bool buildPartyEquipment(MuiContext& ui, const MuiRect& rect, const std::string& id, int label, Object* item, int button, bool enabled);
    };

    TalkScreen* gTalkScreen = nullptr;
    Object* gRequestedPartySpeaker = nullptr;
    Uint32 gPartyRequestTime = 0;

    bool consumePartyRequest()
    {
        if (gRequestedPartySpeaker == nullptr) return false;
        if (uiTicks() - gPartyRequestTime >= 30000) {
            gRequestedPartySpeaker = nullptr;
            return false;
        }
        if (gRequestedPartySpeaker != gGameDialogSpeaker || !gameDialogSpeakerIsPartyMember()) return false;
        gRequestedPartySpeaker = nullptr;
        return true;
    }

    void TalkScreen::build(MuiContext& ui)
    {
        if (split()) {
            buildSplitTop(ui);
            return;
        }

        // Opaque over the map.
        muiSkinBackdrop(ui, ui.screenRect());

        MuiRect content;
        MuiRect iconColumn;
        muiDialogLayout(ui, &content, &iconColumn, 2 + gameDialogSpeakerCanBarter() + gameDialogSpeakerIsPartyMember());
        float gap = ui.dp(10.0f);

        MuiRect left = { content.x, content.y, (iconColumn.right() - content.x) * 0.46f, content.h };
        MuiRect right = { left.right() + gap, content.y, content.right() - left.right() - gap, content.h };

        // New reply: show it from the top.
        const char* reply = gameDialogGetReplyText();
        int optionCount = gameDialogGetOptionCount();
        if (lastReply != reply || lastOptionCount != optionCount) {
            lastReply = reply;
            lastOptionCount = optionCount;
            ui.setScroll("talk.reply", 0.0f);
            ui.setScroll("talk.options", 0.0f);
        }

        // Speaker picture keeps the game's aspect (388 x 200) across the
        // left column, the reply takes the rest below it.
        float headHeight = std::min(left.w * 200.0f / 388.0f, left.h * 0.6f);
        buildHead(ui, { left.x, left.y, left.w, headHeight });
        MuiRect below = { left.x, left.y + headHeight + gap, left.w, left.h - headHeight - gap };

        PartyControlView partyView;
        if (partyOpen && gameDialogGetPartyControlView(&partyView)) {
            buildPartyStats(ui, below, partyView);
            buildParty(ui, right, partyView);
        } else {
            buildReply(ui, below);
            if (reviewOpen) {
                buildReview(ui, right);
            } else {
                buildOptions(ui, right);
            }
        }

        buildIconButtons(ui, iconColumn);
    }

    // Texts in `game\ce.msg` of the split layout.
    constexpr int kTextTalkBarter = 952;
    constexpr int kTextEndConversation = 953;

    // The option's text without the game's bullet or sfall's "1. ".
    std::u32string optionDisplayText(int index)
    {
        const char* text = gameDialogGetOptionText(index);
        if (static_cast<unsigned char>(text[0]) == 0x95 && text[1] == ' ') {
            text += 2;
        } else {
            const char* digits = text;
            while (*digits >= '0' && *digits <= '9') {
                digits++;
            }
            if (digits != text && digits[0] == '.' && digits[1] == ' ') {
                text = digits + 2;
            }
        }
        return muiDecodeGameText(text);
    }

    MuiColor dimmed(MuiColor color, bool mirror)
    {
        return mirror ? color.withAlpha(static_cast<Uint8>(color.a * 0.35f)) : color;
    }

    // Split layout, top screen: the head, the speaker and the reply large
    // under it; with the mirrored setting the options dimmed on the right.
    void TalkScreen::buildSplitTop(MuiContext& ui, bool barter)
    {
        muiSkinBackdrop(ui, ui.screenRect());

        const char* reply = gameDialogGetReplyText();
        int optionCount = gameDialogGetOptionCount();
        if (lastReply != reply || lastOptionCount != optionCount) {
            lastReply = reply;
            lastOptionCount = optionCount;
            ui.setScroll("talk.reply", 0.0f);
        }

        bool mirror = !barter && settings.touch.dialogue_layout == 2;
        float gap = ui.dp(14.0f);
        MuiRect main = ui.safeRect().inset(ui.dp(16.0f));
        MuiRect side = { 0.0f, 0.0f, 0.0f, 0.0f };
        if (mirror) {
            float sideWidth = main.w * 0.36f;
            side = { main.right() - sideWidth, main.y, sideWidth, main.h };
            main.w -= sideWidth + gap;
        }

        // The head keeps the game's aspect, the reply is as wide as it.
        float headHeight = std::min(main.w * 200.0f / 388.0f, main.h * 0.5f);
        float columnWidth = headHeight * 388.0f / 200.0f;
        MuiRect column = { main.x + (main.w - columnWidth) / 2.0f, main.y, columnWidth, main.h };
        buildHead(ui, { column.x, column.y, column.w, headHeight });
        MuiRect below = { column.x, column.y + headHeight + gap, column.w, column.h - headHeight - gap };

        PartyControlView partyView;
        if (!barter && partyOpen && gameDialogGetPartyControlView(&partyView)) {
            buildPartyStats(ui, below, partyView);
        } else {
            buildReply(ui, below, ui.dp(22.0f));
        }

        // Barter: the trader's caps at the reply's header.
        if (barter && gGameDialogSpeaker != nullptr && !gameDialogSpeakerIsPartyMember()) {
            const MuiTheme& theme = muiTheme();
            MuiRect header = below.inset(ui.dp(12.0f), ui.dp(10.0f));
            header.h = muiLineHeight(ui.dp(15.0f));
            muiDrawTextAligned(U"$" + muiDecodeUtf8(std::to_string(itemGetTotalCaps(gGameDialogSpeaker)).c_str()), header, ui.dp(15.0f), theme.accent, MuiAlign::End, MuiAlign::Start);
        }

        if (mirror) {
            buildOptionRows(ui, side, true);
        }
    }

    // Options as large rows: number badge, wrapped text, reaction tint. Not
    // touchable and dimmed when [mirror] (the top screen's copy).
    void TalkScreen::buildOptionRows(MuiContext& ui, const MuiRect& rect, bool mirror)
    {
        const MuiTheme& theme = muiTheme();

        bool large = settings.touch.dialogue_option_size == 1;
        float size = ui.dp(large ? 20.0f : 16.0f);
        float padding = ui.dp(10.0f);
        float gap = ui.dp(8.0f);
        float badge = ui.dp(36.0f);
        float minHeight = ui.dp(large ? 56.0f : 48.0f);
        float lineHeight = muiLineHeight(size);
        float thumbSpace = ui.dp(8.0f);
        float textWidth = rect.w - thumbSpace - badge - padding * 3.0f - ui.dp(4.0f);

        int count = gameDialogGetOptionCount();
        std::vector<std::vector<std::u32string>> texts;
        std::vector<float> heights;
        float total = 0.0f;
        for (int index = 0; index < count; index++) {
            texts.push_back(muiWrapText(optionDisplayText(index), textWidth, size));
            if (optionDisplayText(index).size() > 600 && texts.back().size() > 6) {
                texts.back().resize(6);
                texts.back().back() = U"… More";
            }
            heights.push_back(std::max(texts.back().size() * lineHeight + padding * 1.4f, minHeight));
            total += heights.back() + (index > 0 ? gap : 0.0f);
        }

        float offset = 0.0f;
        bool scrolling = false;
        if (!mirror) {
            offset = ui.scroll("talk.options", rect, total);
            ui.padPrefer("talk.options.0");
            scrolling = ui.isScrolling("talk.options");
        }
        // The finger that tapped the last option must not hit the next one.
        bool justShown = !mirror && ui.now - bottomReplyAt < 120;

        muiPushClip(rect);
        float y = rect.y - offset;
        for (int index = 0; index < count; index++) {
            MuiRect row = { rect.x, y, rect.w - thumbSpace, heights[index] };
            y += heights[index] + gap;
            if (row.bottom() < rect.y || row.y > rect.bottom()) {
                continue;
            }

            bool pressed = false;
            bool tapped = false;
            if (!mirror) {
                MuiRect touchRect = row;
                touchRect.y = std::max(row.y, rect.y);
                touchRect.h = std::min(row.bottom(), rect.bottom()) - touchRect.y;
                tapped = ui.touchable("talk.options." + std::to_string(index), touchRect, &pressed);
            }

            bool done = gameDialogOptionIsDone(index);
            int reaction = gameDialogGetOptionReaction(index);
            MuiColor tint = theme.accent;
            if (reaction == 0) {
                tint = kReactionGood;
            } else if (reaction == 2) {
                tint = settings.touch.colour_blind_safe ? muiRgb(0xFFB000) : kReactionBad;
            }

            float radius = ui.dp(6.0f);
            muiFillRoundRect(row, radius, dimmed(pressed ? theme.buttonPressed : (done ? theme.well : theme.button), mirror));
            muiStrokeRoundRect(row, radius, ui.dp(done ? 1.5f : 1.0f), dimmed(pressed || done ? theme.accent : theme.buttonBorder, mirror));
            if (reaction != -1) {
                muiFillRoundRect({ row.x, row.y + ui.dp(4.0f), ui.dp(4.0f), row.h - ui.dp(8.0f) }, ui.dp(2.0f), dimmed(tint, mirror));
            }

            MuiRect badgeRect = { row.x + padding, row.centerY() - badge / 2.0f, badge, badge };
            muiFillRoundRect(badgeRect, ui.dp(5.0f), dimmed(theme.well, mirror));
            muiStrokeRoundRect(badgeRect, ui.dp(5.0f), ui.dp(1.5f), dimmed(tint, mirror));
            std::u32string number = muiDecodeUtf8((std::to_string(index + 1) + (settings.touch.colour_blind_safe && reaction != -1 ? (reaction == 0 ? "+" : reaction == 2 ? "!"
                                                                                                                                                                          : "=")
                                                                                                                                   : ""))
                    .c_str());
            muiDrawTextAligned(number, badgeRect, muiFitTextSize(number, badge - ui.dp(6.0f), ui.dp(17.0f), ui.dp(10.0f)), dimmed(tint, mirror), MuiAlign::Center, MuiAlign::Center);

            float textX = badgeRect.right() + padding;
            float textY = row.y + (row.h - texts[index].size() * lineHeight) / 2.0f;
            MuiColor color = dimmed(done ? theme.accent : theme.text, mirror);
            for (const std::u32string& line : texts[index]) {
                muiDrawText(line, textX, textY, size, color);
                textY += lineHeight;
            }

            if (tapped && !scrolling && !justShown) {
                _gsound_red_butt_press(-1, 0);
                if (optionDisplayText(index).size() > 600) {
                    moreOption = index;
                    ui.setScroll("talk.more", 0.0f);
                } else {
                    gameDialogChooseOption(index);
                }
            }
        }
        muiPopClip();

        // Scroll thumb.
        if (!mirror && total > rect.h) {
            float trackX = rect.right() - ui.dp(4.0f);
            float thumbHeight = std::max(rect.h * rect.h / total, ui.dp(24.0f));
            float thumbY = rect.y + (rect.h - thumbHeight) * (offset / (total - rect.h));
            muiFillRoundRect({ trackX, thumbY, ui.dp(3.0f), thumbHeight }, ui.dp(1.5f), theme.textDim);
        }
    }

    // Split layout, bottom screen: name, options (or review / party panel),
    // Barter and End shortcuts, tabs.
    void TalkScreen::buildBottom(MuiContext& ui)
    {
        const MuiTheme& theme = muiTheme();
        muiSkinBackdrop(ui, ui.screenRect());

        MuiRect content;
        MuiRect tabs;
        muiDialogLayout(ui, &content, &tabs, 2 + gameDialogSpeakerCanBarter() + gameDialogSpeakerIsPartyMember());
        float gap = ui.dp(8.0f);

        const char* reply = gameDialogGetReplyText();
        int optionCount = gameDialogGetOptionCount();
        if (bottomLastReply != reply || bottomLastOptionCount != optionCount) {
            bottomLastReply = reply;
            bottomLastOptionCount = optionCount;
            bottomReplyAt = ui.now;
            moreOption = -1;
            ui.setScroll("talk.options", 0.0f);
        }

        if (moreOption >= 0 && moreOption < optionCount) {
            MuiRect card = content;
            ui.panel(card);
            MuiRect inner = card.inset(ui.dp(12.0f));
            MuiRect buttons = { inner.x, inner.bottom() - ui.dp(46.0f), inner.w, ui.dp(46.0f) };
            inner.h -= ui.dp(58.0f);
            auto lines = muiWrapText(optionDisplayText(moreOption), inner.w - ui.dp(6.0f), ui.dp(16.0f));
            float lineHeight = muiLineHeight(ui.dp(16.0f));
            float offset = ui.scroll("talk.more", inner, lines.size() * lineHeight);
            muiPushClip(inner);
            float y = inner.y - offset;
            for (const auto& line : lines) {
                muiDrawText(line, inner.x, y, ui.dp(16.0f), theme.text);
                y += lineHeight;
            }
            muiPopClip();
            float height = lines.size() * lineHeight;
            if (height > inner.h) {
                float thumbHeight = std::max(inner.h * inner.h / height, ui.dp(24.0f));
                float thumbY = inner.y + (inner.h - thumbHeight) * offset / (height - inner.h);
                muiFillRoundRect({ inner.right() - ui.dp(3.0f), thumbY, ui.dp(3.0f), thumbHeight }, ui.dp(1.5f), theme.accent);
            }
            if (ui.button("talk.more.back", { buttons.x, buttons.y, buttons.w * 0.48f, buttons.h }, U"Back")) {
                moreOption = -1;
            }
            if (ui.button("talk.more.choose", { buttons.centerX(), buttons.y, buttons.w * 0.48f, buttons.h }, U"Choose")) {
                gameDialogChooseOption(moreOption);
                moreOption = -1;
            }
            return;
        }
        buildIconButtons(ui, tabs);

        // Header: who speaks.
        MuiRect header = { content.x, content.y, content.w, ui.dp(36.0f) };
        if (gGameDialogSpeaker != nullptr) {
            std::u32string name = muiDecodeGameText(objectGetName(gGameDialogSpeaker));
            muiDrawTextAligned(name, header, muiFitTextSize(name, header.w, ui.dp(19.0f), ui.dp(12.0f)), theme.accent, MuiAlign::Start, MuiAlign::Center);
        }
        if (settings.touch.dialogue_tap_skip && ui.touchable("talk.header.skip", header)) {
            gameDialogSkipSpeech();
        }
        MuiRect body = { content.x, header.bottom() + gap, content.w, content.h - header.h - gap };

        PartyControlView partyView;
        if (partyOpen && gameDialogGetPartyControlView(&partyView)) {
            buildParty(ui, body, partyView);
            return;
        }
        if (reviewOpen) {
            buildReview(ui, body);
            return;
        }

        // Footer: Barter (traders), End (the game's [Done] option).
        int doneIndex = -1;
        for (int index = 0; index < optionCount; index++) {
            if (gameDialogOptionIsDone(index)) {
                doneIndex = index;
            }
        }
        bool canBarter = gameDialogSpeakerCanBarter();
        if (canBarter || doneIndex != -1) {
            float footerHeight = ui.dp(52.0f);
            MuiRect footer = { body.x, body.bottom() - footerHeight, body.w, footerHeight };
            body.h -= footerHeight + gap;
            float buttonWidth = std::min(ui.dp(200.0f), (footer.w - gap) / 2.0f);
            if (canBarter) {
                if (ui.button("talk.barter", { footer.x, footer.y, buttonWidth, footer.h }, muiDecodeGameText(muiText(kTextTalkBarter, "Barter")))) {
                    reviewOpen = false;
                    partyOpen = false;
                    gameDialogRequestBarter();
                }
            }
            if (doneIndex != -1) {
                if (ui.button("talk.end", { footer.right() - buttonWidth, footer.y, buttonWidth, footer.h }, muiDecodeGameText(muiText(kTextEndConversation, "End conversation")))) {
                    gameDialogChooseOption(doneIndex);
                }
            }
        }

        buildOptionRows(ui, body, false);
    }

    class BottomTalkScreen : public MuiScreen {
    public:
        BottomTalkScreen() { modal = true; }

        MuiSurface surface() override { return MuiSurface::Bottom; }
        bool coversScreen() override { return true; }
        bool isActive() override { return gTalkScreen != nullptr && gTalkScreen->split(); }
        void back() override
        {
            if (gTalkScreen != nullptr) {
                gTalkScreen->back();
            }
        }
        void build(MuiContext& ui) override
        {
            if (gTalkScreen != nullptr) {
                gTalkScreen->buildBottom(ui);
            }
        }
    };

    BottomTalkScreen* gBottomTalkScreen = nullptr;

    void TalkScreen::buildHead(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();

        // Talking head as the game draws it (animated, lips), or the map
        // around the speaker.
        const unsigned char* data;
        int width;
        int height;
        int pitch;
        if (!gameDialogGetHeadImage(&data, &width, &height, &pitch)) {
            return;
        }

        head.resize(static_cast<size_t>(width) * height);
        for (int row = 0; row < height; row++) {
            std::copy(data + row * pitch, data + row * pitch + width, head.begin() + row * width);
        }

        SDL_Texture* texture = muiIndexedTexture("talk.head", head.data(), width, height, ++headVersion);
        MuiRect headRect = muiFitRect(rect, static_cast<float>(width), static_cast<float>(height));
        muiFillRoundRect(headRect, ui.dp(6.0f), kBackground);
        muiDrawTexture(texture, headRect);
        muiStrokeRoundRect(headRect.inset(-ui.dp(1.0f)), ui.dp(6.0f), ui.dp(theme.borderWidth), theme.panelBorder);
    }

    // Tabs at the right edge: talk, barter (traders only), review, party
    // member control (party members only).
    void TalkScreen::buildIconButtons(MuiContext& ui, const MuiRect& column)
    {
        MuiDialogTab active = partyOpen ? MuiDialogTab::Party : (reviewOpen ? MuiDialogTab::Review : MuiDialogTab::Talk);
        int tab = muiDialogTabs(ui, column, active, gameDialogSpeakerCanBarter(), gameDialogSpeakerIsPartyMember());
        switch (tab) {
        case static_cast<int>(MuiDialogTab::Talk):
            reviewOpen = false;
            partyOpen = false;
            break;
        case static_cast<int>(MuiDialogTab::Barter):
            reviewOpen = false;
            partyOpen = false;
            gameDialogRequestBarter();
            break;
        case static_cast<int>(MuiDialogTab::Review):
            reviewOpen = true;
            partyOpen = false;
            reviewScrollToEnd = true;
            break;
        case static_cast<int>(MuiDialogTab::Party):
            partyOpen = true;
            reviewOpen = false;
            break;
        }
    }

    void TalkScreen::buildReply(MuiContext& ui, const MuiRect& rect, float textSize)
    {
        const MuiTheme& theme = muiTheme();
        ui.panel(rect);

        float size = textSize > 0.0f ? textSize : ui.dp(17.0f);
        MuiRect content = rect.inset(ui.dp(12.0f), ui.dp(10.0f));

        // Speaker name as the header.
        if (gGameDialogSpeaker != nullptr) {
            float nameSize = ui.dp(15.0f);
            float nameHeight = muiLineHeight(nameSize);
            muiDrawTextAligned(muiDecodeGameText(objectGetName(gGameDialogSpeaker)), { content.x, content.y, content.w, nameHeight }, nameSize, theme.accent, MuiAlign::Start, MuiAlign::Start);
            content.y += nameHeight + ui.dp(4.0f);
            content.h -= nameHeight + ui.dp(4.0f);
        }

        std::vector<std::u32string> lines = muiWrapText(muiDecodeGameText(gameDialogGetReplyText()), content.w, size);
        float lineHeight = muiLineHeight(size);
        float height = lines.size() * lineHeight;

        float offset = ui.scroll("talk.reply", content, height);

        // `[touch] dialogue_tap_skip`: a tap on the reply cuts the speech.
        if (settings.touch.dialogue_tap_skip && ui.touchable("talk.reply.skip", content) && !ui.isScrolling("talk.reply")) {
            gameDialogSkipSpeech();
        }

        muiPushClip(content);
        float y = content.y - offset;
        for (const std::u32string& line : lines) {
            if (y + lineHeight >= content.y && y <= content.bottom()) {
                muiDrawText(line, content.x, y, size, theme.text);
            }
            y += lineHeight;
        }
        muiPopClip();
    }

    void TalkScreen::buildOptions(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();

        float size = ui.dp(16.0f);
        float padding = ui.dp(10.0f);
        float gap = ui.dp(6.0f);
        float minHeight = ui.dp(46.0f);
        float lineHeight = muiLineHeight(size);

        int count = gameDialogGetOptionCount();
        std::vector<std::vector<std::u32string>> texts;
        std::vector<float> heights;
        float total = 0.0f;
        for (int index = 0; index < count; index++) {
            int reaction = gameDialogGetOptionReaction(index);
            std::u32string cue = settings.touch.colour_blind_safe && reaction != -1
                ? (reaction == 0 ? U"[+] " : reaction == 2 ? U"[!] "
                                                           : U"[=] ")
                : U"";
            texts.push_back(muiWrapText(cue + muiDecodeGameText(gameDialogGetOptionText(index)), rect.w - padding * 2.0f, size));
            heights.push_back(std::max(texts.back().size() * lineHeight + padding * 1.4f, minHeight));
            total += heights.back() + (index > 0 ? gap : 0.0f);
        }

        float offset = ui.scroll("talk.options", rect, total);
        ui.padPrefer("talk.options.0");
        bool scrolling = ui.isScrolling("talk.options");

        muiPushClip(rect);
        float y = rect.y - offset;
        for (int index = 0; index < count; index++) {
            MuiRect optionRect = { rect.x, y, rect.w, heights[index] };
            y += heights[index] + gap;

            if (optionRect.bottom() < rect.y || optionRect.y > rect.bottom()) {
                continue;
            }

            // Visible part only, so a half hidden option can't be tapped
            // outside the area.
            MuiRect touchRect = optionRect;
            touchRect.y = std::max(optionRect.y, rect.y);
            touchRect.h = std::min(optionRect.bottom(), rect.bottom()) - touchRect.y;

            bool pressed;
            bool tapped = ui.touchable("talk.options." + std::to_string(index), touchRect, &pressed);

            muiFillRoundRect(optionRect, ui.dp(6.0f), pressed ? theme.buttonPressed : theme.button);
            muiStrokeRoundRect(optionRect, ui.dp(6.0f), ui.dp(1.0f), pressed ? theme.accent : theme.buttonBorder);

            MuiColor color = theme.text;
            switch (gameDialogGetOptionReaction(index)) {
            case 0:
                color = kReactionGood;
                break;
            case 2:
                color = settings.touch.colour_blind_safe ? muiRgb(0xFFB000) : kReactionBad;
                break;
            default:
                break;
            }

            float textY = optionRect.y + (optionRect.h - texts[index].size() * lineHeight) / 2.0f;
            for (const std::u32string& line : texts[index]) {
                muiDrawText(line, optionRect.x + padding, textY, size, color);
                textY += lineHeight;
            }

            if (tapped && !scrolling) {
                _gsound_red_butt_press(-1, 0);
                gameDialogChooseOption(index);
            }
        }
        muiPopClip();
    }

    // Everything said in this conversation, like the game's review window.
    void TalkScreen::buildReview(MuiContext& ui, const MuiRect& rect)
    {
        const MuiTheme& theme = muiTheme();
        ui.panel(rect);

        float size = ui.dp(16.0f);
        float lineHeight = muiLineHeight(size);
        float paragraphGap = ui.dp(8.0f);
        MuiRect content = rect.inset(ui.dp(12.0f), ui.dp(10.0f));

        struct Line {
            std::u32string text;
            MuiColor color;
            float gapBefore;
        };

        std::u32string speaker = gGameDialogSpeaker != nullptr ? muiDecodeGameText(objectGetName(gGameDialogSpeaker)) : U"";
        std::u32string dude = muiDecodeGameText(objectGetName(gDude));

        std::vector<Line> lines;
        int count = gameDialogGetReviewCount();
        for (int index = 0; index < count; index++) {
            const char* reply;
            const char* option;
            gameDialogGetReviewEntry(index, &reply, &option);

            bool first = true;
            for (const std::u32string& text : muiWrapText(speaker + U": " + muiDecodeGameText(reply), content.w, size)) {
                lines.push_back({ text, theme.text, first && !lines.empty() ? paragraphGap : 0.0f });
                first = false;
            }

            if (option != nullptr) {
                first = true;
                for (const std::u32string& text : muiWrapText(dude + U": " + muiDecodeGameText(option), content.w, size)) {
                    lines.push_back({ text, theme.accent, first ? paragraphGap / 2.0f : 0.0f });
                    first = false;
                }
            }
        }

        float height = 0.0f;
        for (const Line& line : lines) {
            height += line.gapBefore + lineHeight;
        }

        if (reviewScrollToEnd) {
            ui.setScroll("talk.review", std::max(height - content.h, 0.0f));
            reviewScrollToEnd = false;
        }

        float offset = ui.scroll("talk.review", content, height);

        muiPushClip(content);
        float y = content.y - offset;
        for (const Line& line : lines) {
            y += line.gapBefore;
            if (y + lineHeight >= content.y && y <= content.bottom()) {
                muiDrawText(line.text, content.x, y, size, line.color);
            }
            y += lineHeight;
        }
        muiPopClip();
    }

    // Stats of the combat control panel under the head.
    void TalkScreen::buildPartyStats(MuiContext& ui, const MuiRect& rect, const PartyControlView& view)
    {
        const MuiTheme& theme = muiTheme();
        ui.panel(rect);

        float size = ui.dp(15.0f);
        float lineHeight = muiLineHeight(size) + ui.dp(4.0f);
        MuiRect content = rect.inset(ui.dp(12.0f), ui.dp(10.0f));

        float nameSize = ui.dp(15.0f);
        float nameHeight = muiLineHeight(nameSize);
        muiDrawTextAligned(muiDecodeGameText(objectGetName(gGameDialogSpeaker)), { content.x, content.y, content.w, nameHeight }, nameSize, theme.accent, MuiAlign::Start, MuiAlign::Start);
        content.y += nameHeight + ui.dp(6.0f);
        content.h -= nameHeight + ui.dp(6.0f);

        struct Stat {
            int label;
            std::string value;
            bool warning;
        };

        std::vector<Stat> stats = {
            { 0, std::to_string(view.hitPoints) + "/" + std::to_string(view.maximumHitPoints), false },
            { 1, skillGetName(view.bestSkill), false },
            { 2, std::to_string(view.weight) + "/" + std::to_string(view.carryWeight), view.encumbered },
            { 3, std::to_string(view.meleeDamage), false },
            { 4, std::to_string(view.actionPoints) + "/" + std::to_string(view.maximumActionPoints), false },
        };
        if (view.extraInfo) {
            stats.push_back({ 5, std::to_string(view.level), false });
            stats.push_back({ 6, std::to_string(view.armorClass), false });
            if (view.addicted) {
                stats.push_back({ 7, std::string(), true });
            }
        }

        float contentHeight = stats.size() * lineHeight;
        float offset = ui.scroll("talk.party.stats", content, contentHeight);

        muiPushClip(content);
        float y = content.y - offset;
        for (const Stat& stat : stats) {
            MuiRect row = { content.x, y, content.w, lineHeight };
            MuiColor valueColor = stat.warning ? theme.warning : theme.accent;
            if (stat.value.empty()) {
                muiDrawTextAligned(partyText(kTextPartyStats + stat.label, kPartyStatFallbacks[stat.label]), row, size, valueColor, MuiAlign::Start, MuiAlign::Center);
            } else {
                muiDrawTextAligned(partyText(kTextPartyStats + stat.label, kPartyStatFallbacks[stat.label]), row, size, theme.textDim, MuiAlign::Start, MuiAlign::Center);
                muiDrawTextAligned(muiDecodeGameText(stat.value.c_str()), row, size, valueColor, MuiAlign::End, MuiAlign::Center);
            }
            y += lineHeight;
        }
        muiPopClip();
    }

    // Weapon or armor with its "use best" button; returns true if the button
    // was tapped.
    bool TalkScreen::buildPartyEquipment(MuiContext& ui, const MuiRect& rect, const std::string& id, int label, Object* item, int button, bool enabled)
    {
        const MuiTheme& theme = muiTheme();
        float gap = ui.dp(6.0f);

        std::u32string buttonText = partyText(button, button == kTextPartyBestWeapon ? "Use best weapon" : "Use best armor");
        float buttonTextSize = ui.dp(13.0f);
        // Both buttons as wide as the longer text, so the slots line up.
        float textWidth = std::max(muiTextWidth(partyText(kTextPartyBestWeapon, "Use best weapon"), buttonTextSize),
            muiTextWidth(partyText(kTextPartyBestArmor, "Use best armor"), buttonTextSize));
        float buttonWidth = std::min(textWidth + ui.dp(20.0f), rect.w * 0.45f);
        MuiRect slot = { rect.x, rect.y, rect.w - buttonWidth - gap, rect.h };
        MuiRect buttonRect = { slot.right() + gap, rect.y, buttonWidth, rect.h };

        muiFillRoundRect(slot, ui.dp(6.0f), theme.button);
        muiStrokeRoundRect(slot, ui.dp(6.0f), ui.dp(1.0f), theme.buttonBorder);

        // Item picture.
        MuiRect art = { slot.x + ui.dp(4.0f), slot.y + ui.dp(4.0f), slot.h - ui.dp(8.0f), slot.h - ui.dp(8.0f) };
        if (item != nullptr) {
            int width;
            int height;
            SDL_Texture* texture = muiArtTexture(itemGetInventoryFrmId(item), 0, &width, &height);
            if (texture != nullptr) {
                muiDrawTexture(texture, muiFitRect(art, static_cast<float>(width), static_cast<float>(height)));
            }
        }

        MuiRect text = { art.right() + ui.dp(6.0f), slot.y + ui.dp(4.0f), slot.right() - art.right() - ui.dp(10.0f), slot.h - ui.dp(8.0f) };
        float labelSize = ui.dp(11.0f);
        muiDrawTextAligned(partyText(label, label == kTextPartyWeapon ? "Weapon" : "Armor"), { text.x, text.y, text.w, text.h / 2.0f }, labelSize, theme.textDim, MuiAlign::Start, MuiAlign::Center);
        std::u32string name = item != nullptr ? muiDecodeGameText(itemGetName(item)) : std::u32string(U"—");
        float nameSize = muiFitTextSize(name, text.w, ui.dp(14.0f), ui.dp(10.0f));
        muiPushClip(text);
        muiDrawTextAligned(name, { text.x, text.y + text.h / 2.0f, text.w, text.h / 2.0f }, nameSize, theme.text, MuiAlign::Start, MuiAlign::Center);
        muiPopClip();

        bool pressed;
        bool tapped = ui.touchable(id, buttonRect, &pressed) && enabled;
        pressed = pressed && enabled;
        muiFillRoundRect(buttonRect, ui.dp(6.0f), pressed ? theme.buttonPressed : theme.button);
        muiStrokeRoundRect(buttonRect, ui.dp(6.0f), ui.dp(1.0f), pressed ? theme.accent : theme.buttonBorder);
        float size = muiFitTextSize(buttonText, buttonRect.w - ui.dp(12.0f), buttonTextSize, ui.dp(9.0f));
        muiDrawTextAligned(buttonText, buttonRect, size, enabled ? (pressed ? theme.buttonText : theme.accent) : theme.textDim, MuiAlign::Center, MuiAlign::Center);
        return tapped;
    }

    // Equipment, dispositions and the six settings (their values are the
    // chosen disposition's; changing one switches to the custom one, as in
    // the game).
    void TalkScreen::buildParty(MuiContext& ui, const MuiRect& rect, const PartyControlView& view)
    {
        const MuiTheme& theme = muiTheme();
        float gap = ui.dp(6.0f);
        float equipmentHeight = ui.dp(52.0f);
        float titleHeight = ui.dp(24.0f);
        float dispositionHeight = ui.dp(40.0f);
        float settingHeight = ui.dp(42.0f);

        float total = equipmentHeight * 2.0f + gap * 2.0f + titleHeight + dispositionHeight + gap + kPartyControlSettingCount * settingHeight;
        float offset = ui.scroll("talk.party", rect, total);
        bool scrolling = ui.isScrolling("talk.party");

        muiPushClip(rect);
        float y = rect.y - offset;

        if (buildPartyEquipment(ui, { rect.x, y, rect.w, equipmentHeight }, "talk.party.weapon", kTextPartyWeapon, view.weapon, kTextPartyBestWeapon, true) && !scrolling) {
            _gsound_red_butt_press(-1, 0);
            gameDialogQueuePartyControlAction(PartyControlAction::UseBestWeapon);
        }
        y += equipmentHeight + gap;

        if (buildPartyEquipment(ui, { rect.x, y, rect.w, equipmentHeight }, "talk.party.armor", kTextPartyArmor, view.armor, kTextPartyBestArmor, view.canEquipArmor) && !scrolling) {
            _gsound_red_butt_press(-1, 0);
            gameDialogQueuePartyControlAction(PartyControlAction::UseBestArmor);
        }
        y += equipmentHeight + gap;

        muiDrawTextAligned(partyText(kTextPartyDisposition, "Disposition"), { rect.x, y, rect.w, titleHeight }, ui.dp(13.0f), theme.accent, MuiAlign::Start, MuiAlign::Center);
        y += titleHeight;

        // Dispositions in one row.
        float cellGap = ui.dp(4.0f);
        float cellWidth = (rect.w - cellGap * (kPartyControlDispositionCount - 1)) / kPartyControlDispositionCount;
        for (int disposition = 0; disposition < kPartyControlDispositionCount; disposition++) {
            MuiRect cell = { rect.x + disposition * (cellWidth + cellGap), y, cellWidth, dispositionHeight };
            bool supported = view.dispositionSupported[disposition];
            bool active = view.disposition == disposition;

            bool pressed;
            bool tapped = ui.touchable("talk.party.disposition." + std::to_string(disposition), cell, &pressed) && supported;
            pressed = pressed && supported;

            MuiColor fill = pressed ? theme.buttonPressed : (active ? theme.buttonPrimary : theme.button);
            muiFillRoundRect(cell, ui.dp(6.0f), fill);
            muiStrokeRoundRect(cell, ui.dp(6.0f), ui.dp(1.0f), active || pressed ? theme.accent : theme.buttonBorder);

            std::u32string label = partyText(kTextPartyDispositions + disposition, kPartyDispositionFallbacks[disposition]);
            float size = muiFitTextSize(label, cell.w - ui.dp(6.0f), ui.dp(13.0f), ui.dp(8.0f));
            MuiColor color = !supported ? theme.textDim : (active && !pressed ? theme.buttonPrimaryText : theme.accent);
            muiDrawTextAligned(label, cell, size, color, MuiAlign::Center, MuiAlign::Center);

            if (tapped && !active && !scrolling) {
                _gsound_red_butt_press(-1, 0);
                gameDialogQueuePartyControlAction(PartyControlAction::SetDisposition, disposition);
            }
        }
        y += dispositionHeight + gap;

        // Settings: tap opens the values (ones the party member can't use are
        // dimmed).
        float size = ui.dp(14.0f);
        for (int setting = 0; setting < kPartyControlSettingCount; setting++) {
            MuiRect row = { rect.x, y, rect.w, settingHeight };
            y += settingHeight;

            bool pressed;
            bool tapped = ui.touchable("talk.party.setting." + std::to_string(setting), row, &pressed);
            if (pressed) {
                muiFillRoundRect(row, ui.dp(6.0f), theme.buttonPressed);
            }
            if (setting > 0) {
                muiFillRect({ row.x + ui.dp(8.0f), row.y, row.w - ui.dp(16.0f), ui.dp(1.0f) }, theme.panelBorder);
            }

            float iconSize = ui.dp(18.0f);
            muiDrawIcon(kPartySettingIcons[setting], row.x + ui.dp(8.0f) + iconSize / 2.0f, row.centerY(), iconSize, ui.dp(1.6f), theme.accent);

            MuiRect text = { row.x + ui.dp(16.0f) + iconSize, row.y, row.w - ui.dp(24.0f) - iconSize, row.h };
            std::u32string name = muiDecodeGameText(gameDialogPartyControlSettingName(setting));
            std::u32string value = muiDecodeGameText(view.settings[setting] != -1
                    ? gameDialogPartyControlValueName(setting, view.settings[setting])
                    : gameDialogPartyControlNotApplicable());
            float nameWidth = std::min(muiTextWidth(name, size), text.w * 0.45f);
            muiDrawTextAligned(name, { text.x, text.y, nameWidth, text.h }, size, theme.text, MuiAlign::Start, MuiAlign::Center);
            MuiRect valueRect = { text.x + nameWidth + ui.dp(8.0f), text.y, text.w - nameWidth - ui.dp(8.0f), text.h };
            float valueSize = muiFitTextSize(value, valueRect.w, size, ui.dp(10.0f));
            muiDrawTextAligned(value, valueRect, valueSize, theme.accent, MuiAlign::End, MuiAlign::Center);

            if (tapped && !scrolling) {
                _gsound_red_butt_press(-1, 0);

                std::vector<MuiActionItem> items;
                int count = gameDialogPartyControlValueCount(setting);
                for (int value = 0; value < count; value++) {
                    MuiActionItem item;
                    item.icon = kPartySettingIcons[setting];
                    item.label = muiDecodeGameText(gameDialogPartyControlValueName(setting, value));
                    item.detail = value == view.settings[setting] ? U"\u2022" : U"";
                    item.enabled = gameDialogPartyControlValueSupported(setting, value);
                    items.push_back(item);
                }

                muiShowActionList(
                    "talk.party.values", items, row, row,
                    [setting](int value) {
                        gameDialogQueuePartyControlAction(PartyControlAction::SetSetting, setting, value);
                    },
                    []() { return gTalkScreen != nullptr && gTalkScreen->partyOpen && gameDialogIsTalking(); });
            }
        }

        muiPopClip();
    }

} // namespace

void muiDialogLayout(MuiContext& ui, MuiRect* content, MuiRect* tabs, int buttonCount)
{
    MuiRect safe = ui.safeRect().inset(ui.dp(10.0f));
    muiNavLayout(safe, ui.dp(1.0f), muiNavPlacementFor(settings.touch.screen_nav, ui.surface == MuiSurface::Bottom), content, tabs, buttonCount);
}

// The rectangles of [count] tab buttons in [column], which a screen got
// from `muiDialogLayout` or made itself (then the bar's row doesn't fit it
// and the buttons are the rail's squares).
static std::vector<MuiRect> tabButtonRects(MuiContext& ui, const MuiRect& column, int count)
{
    MuiNavPlacement placement = muiNavPlacementFor(settings.touch.screen_nav, ui.surface == MuiSurface::Bottom);
    if (placement == MuiNavPlacement::BottomBar && column.w != ui.safeRect().inset(ui.dp(10.0f)).w) {
        placement = MuiNavPlacement::Rail;
    }
    return muiNavButtons(column, ui.dp(1.0f), placement, count);
}

std::u32string muiShortenText(const std::u32string& text, float width, float size)
{
    if (muiTextWidth(text, size) <= width) {
        return text;
    }

    std::u32string shortened = text;
    while (!shortened.empty()) {
        shortened.pop_back();
        std::u32string candidate = shortened + U"...";
        if (muiTextWidth(candidate, size) <= width) {
            return candidate;
        }
    }
    return shortened;
}

int muiDialogTabs(MuiContext& ui, const MuiRect& column, MuiDialogTab active, bool barterAvailable, bool partyAvailable)
{
    int result = -1;

    struct Tab {
        MuiDialogTab tab;
        const char* id;
        MuiIcon icon;
    };

    const Tab tabs[] = {
        { MuiDialogTab::Talk, "dialog.tab.talk", MuiIcon::Talk },
        { MuiDialogTab::Barter, "dialog.tab.barter", MuiIcon::Barter },
        { MuiDialogTab::Review, "dialog.tab.review", MuiIcon::Review },
        { MuiDialogTab::Party, "dialog.tab.party", MuiIcon::PartyOrders },
    };

    auto shown = [&](const Tab& tab) {
        return !((tab.tab == MuiDialogTab::Barter && !barterAvailable) || (tab.tab == MuiDialogTab::Party && !partyAvailable));
    };
    int count = 0;
    for (const Tab& tab : tabs) {
        count += shown(tab) ? 1 : 0;
    }
    std::vector<MuiRect> rects = tabButtonRects(ui, column, count);
    int index = 0;

    for (const Tab& tab : tabs) {
        if (!shown(tab)) {
            continue;
        }

        if (muiTabButton(ui, tab.id, rects[index++], tab.icon, tab.tab == active)) {
            result = static_cast<int>(tab.tab);
        }
    }

    return result;
}

int muiSectionList(MuiContext& ui, const std::string& idPrefix, const MuiRect& column, const std::vector<std::u32string>& labels, int selected, const std::vector<bool>& marked)
{
    const MuiTheme& theme = muiTheme();
    ui.panel(column);

    MuiRect inner = column.inset(ui.dp(6.0f));
    float gap = ui.dp(4.0f);
    float height = std::min(ui.dp(46.0f), (inner.h - gap * (labels.size() - 1)) / std::max<size_t>(labels.size(), 1));
    float radius = ui.dp(theme.radius);

    int result = selected;
    for (size_t index = 0; index < labels.size(); index++) {
        MuiRect rect = { inner.x, inner.y + (height + gap) * index, inner.w, height };
        bool on = static_cast<int>(index) == selected;
        bool pressed;
        if (ui.touchable(idPrefix + "." + std::to_string(index), rect, &pressed) && !on) {
            _gsound_red_butt_press(-1, 0);
            result = static_cast<int>(index);
        }

        if (on || pressed) {
            muiFillRoundRect(rect, radius, on ? theme.buttonPrimary : theme.buttonPressed);
        }

        float padding = ui.dp(12.0f);
        float textX = rect.x + padding;
        if (index < marked.size() && marked[index]) {
            float dot = ui.dp(4.0f);
            muiFillCircle(textX + dot, rect.centerY(), dot, on ? theme.buttonPrimaryText : kSectionMarkColor);
            textX += dot * 2.0f + ui.dp(8.0f);
        }

        MuiRect textRect = { textX, rect.y, rect.right() - textX - padding, rect.h };
        float size = muiFitTextSize(labels[index], textRect.w, ui.dp(15.0f), ui.dp(11.0f));
        muiDrawTextAligned(labels[index], textRect, size, on ? theme.buttonPrimaryText : theme.text, MuiAlign::Start, MuiAlign::Center);
    }

    return result;
}

MuiGameScreenTab muiGameScreenTabs(MuiContext& ui, const MuiRect& column, const std::string& idPrefix, MuiGameScreenTab active, bool screens)
{
    struct Tab {
        MuiGameScreenTab tab;
        const char* id;
        MuiIcon icon;
    };

    const Tab tabs[] = {
        { MuiGameScreenTab::Back, "back", MuiIcon::Back },
        { MuiGameScreenTab::Inventory, "inventory", MuiIcon::Inventory },
        { MuiGameScreenTab::Character, "character", MuiIcon::Character },
        { MuiGameScreenTab::Pipboy, "pipboy", MuiIcon::Pipboy },
        { MuiGameScreenTab::Map, "map", MuiIcon::Map },
    };

    std::vector<MuiRect> rects = tabButtonRects(ui, column, screens ? static_cast<int>(sizeof(tabs) / sizeof(tabs[0])) : 1);
    int index = 0;
    MuiGameScreenTab result = MuiGameScreenTab::None;

    for (const Tab& tab : tabs) {
        if (tab.tab != MuiGameScreenTab::Back && !screens) {
            break;
        }

        const MuiRect& rect = rects[index++];

        // Game screens play the game's sound when they open.
        if (muiTabButton(ui, idPrefix + "." + tab.id, rect, tab.icon, tab.tab == active, tab.tab == MuiGameScreenTab::Back)) {
            result = tab.tab;
        }

        // In combat: what opening the inventory costs; no Pip-Boy in combat
        // or before the vault suit. The overlay is visual only; blocked taps
        // still show the game's message.
        if (tab.tab == MuiGameScreenTab::Inventory && tab.tab != active) {
            std::u32string cost;
            bool blocked = false;
            if (muiInventoryCost(&cost, &blocked)) {
                if (blocked) {
                    muiDrawUnavailableOverlay(ui, rect, muiTheme().radius);
                }
                muiDrawCostBadge(ui, rect, cost, blocked);
            }
        } else if (tab.tab == MuiGameScreenTab::Pipboy && tab.tab != active && pipboyUnavailableReason() != PipboyUnavailable::None) {
            muiDrawUnavailableOverlay(ui, rect, muiTheme().radius);
        }
    }

    return result;
}

bool muiSwitchGameScreen(MuiContext& ui, MuiGameScreenTab tab)
{
    GameCommandType command;

    switch (tab) {
    case MuiGameScreenTab::Inventory: {
        int actionPoints;
        switch (inventoryCheckOpen(gDude, &actionPoints)) {
        case InventoryOpenCheck::NotYourTurn:
            return false;
        case InventoryOpenCheck::NoActionPoints:
            inventoryReportNoActionPoints();
            return false;
        case InventoryOpenCheck::Ok:
            break;
        }
        command = GameCommandType::Inventory;
        break;
    }
    case MuiGameScreenTab::Character:
        command = GameCommandType::Character;
        break;
    case MuiGameScreenTab::Pipboy: {
        // The screen stays, the game's message says why.
        PipboyUnavailable reason = pipboyUnavailableReason();
        if (reason != PipboyUnavailable::None) {
            if (reason == PipboyUnavailable::InCombat) {
                soundPlayFile("iisxxxx1");
            }
            muiNotify(pipboyUnavailableText(reason), MuiNoticeKind::Warning);
            return false;
        }
        command = GameCommandType::Pipboy;
        break;
    }
    case MuiGameScreenTab::Map:
        command = GameCommandType::Automap;
        break;
    default:
        return false;
    }

    gameCommandPost(command);
    muiHoldFrameForSwitch(ui.current);
    return true;
}

bool muiInventoryCost(std::u32string* text, bool* blocked)
{
    int actionPoints;
    InventoryOpenCheck check = inventoryCheckOpen(gDude, &actionPoints);
    if (check == InventoryOpenCheck::NotYourTurn || actionPoints <= 0) {
        return false;
    }

    std::string value = std::to_string(actionPoints);
    *text = std::u32string(value.begin(), value.end());
    *blocked = check == InventoryOpenCheck::NoActionPoints;
    return true;
}

void muiDrawCostBadge(MuiContext& ui, const MuiRect& button, const std::u32string& text, bool warning)
{
    const MuiTheme& theme = muiTheme();
    float size = ui.dp(11.0f);
    float height = ui.dp(17.0f);
    float width = std::max(height, muiTextWidth(text, size) + ui.dp(8.0f));
    MuiRect badge = { button.right() - width + ui.dp(3.0f), button.y - ui.dp(3.0f), width, height };
    MuiColor color = warning ? theme.warning : theme.accent;
    muiFillRoundRect(badge, height / 2.0f, muiRgb(0x0C0F09));
    muiStrokeRoundRect(badge, height / 2.0f, ui.dp(1.2f), color);
    muiDrawTextAligned(text, badge, size, color, MuiAlign::Center, MuiAlign::Center);
}

void muiDrawUnavailableOverlay(MuiContext& ui, const MuiRect& button, float radiusDp)
{
    muiFillRoundRect(button, ui.dp(radiusDp), muiRgb(0x000000, 140));
}

bool muiTabButton(MuiContext& ui, const std::string& id, const MuiRect& rect, MuiIcon icon, bool active, bool sound)
{
    const MuiTheme& theme = muiTheme();

    bool pressed;
    bool tapped = ui.touchable(id, rect, &pressed);
    MuiColor fill = pressed ? theme.buttonPressed : (active ? theme.buttonPrimary : theme.button);
    MuiColor iconColor = active && !pressed ? theme.buttonPrimaryText : theme.accent;
    muiFillRoundRect(rect, ui.dp(theme.radius), fill);
    muiStrokeRoundRect(rect, ui.dp(theme.radius), ui.dp(theme.borderWidth), pressed || active ? theme.accent : theme.buttonBorder);
    muiDrawIcon(icon, rect.centerX(), rect.centerY(), std::min(rect.w, rect.h) * 0.46f, ui.dp(2.2f), iconColor);

    if (tapped && !active) {
        if (sound) {
            _gsound_red_butt_press(-1, 0);
        }
        return true;
    }
    return false;
}

void muiGameDialogOpenReview()
{
    if (gTalkScreen != nullptr) {
        gTalkScreen->reviewPending = true;
    }
}

void muiGameDialogRequestParty(Object* companion)
{
    gRequestedPartySpeaker = companion;
    gPartyRequestTime = uiTicks();
}

void muiGameDialogOpenParty()
{
    if (gTalkScreen != nullptr) {
        gTalkScreen->partyPending = true;
    }
}

void muiGameDialogBuildBarterTop(MuiContext& ui)
{
    if (gTalkScreen != nullptr) {
        gTalkScreen->buildBarterTop(ui);
    }
}

void muiGameDialogInit()
{
    if (!muiIsEnabled() || gTalkScreen != nullptr) {
        return;
    }

    gTalkScreen = new TalkScreen();
    muiPush(gTalkScreen);
    gBottomTalkScreen = new BottomTalkScreen();
    muiPush(gBottomTalkScreen);
}

void muiGameDialogExit()
{
    if (gTalkScreen == nullptr) {
        return;
    }

    muiRemove(gBottomTalkScreen);
    delete gBottomTalkScreen;
    gBottomTalkScreen = nullptr;
    muiRemove(gTalkScreen);
    delete gTalkScreen;
    gTalkScreen = nullptr;
}

bool muiGameDialogBack()
{
    if (gTalkScreen == nullptr || (!gTalkScreen->reviewOpen && !gTalkScreen->partyOpen)) {
        return false;
    }

    gTalkScreen->reviewOpen = false;
    gTalkScreen->partyOpen = false;
    return true;
}

} // namespace fallout
