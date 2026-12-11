#include "mui_screen_layouts.h"

#include <algorithm>
#include <vector>

#include "mui_layout.h"

namespace fallout {

namespace {

    // Header rows (names, toggles) of a screen and the space between its parts.
    constexpr float kHeaderHeight = 32.0f;
    constexpr float kGap = 6.0f;
    // Between the header and the framed body.
    constexpr float kBodyGap = 8.0f;
    // A name's chip is not squeezed below this while its text is wider.
    constexpr float kChipMinWidth = 72.0f;
    // The automap's strip of controls above the map, inside the frame.
    constexpr float kPanelPadding = 4.0f;
    constexpr float kControlsHeight = 36.0f;
    // The Full map dashboard: the distance from the surface's edges, the
    // button row's height (and a button's width when there is room), what a
    // button and the weapon are never narrower than while the row can hold
    // them, the weapon's width with room, the combat buttons' column.
    constexpr float kFullMapMargin = 10.0f;
    constexpr float kFullMapRow = 48.0f;
    constexpr float kFullMapButtonMin = 36.0f;
    constexpr float kFullMapWeaponMin = 96.0f;
    constexpr float kFullMapWeapon = 150.0f;
    constexpr float kFullMapWeaponMax = 220.0f;
    constexpr float kFullMapCombat = 110.0f;
    // The combat views' header: the action points' line and the weapon's.
    constexpr float kCombatLine = 28.0f;
    constexpr float kCombatModes = 36.0f;
    // The line of the newest message under them.
    constexpr float kCombatMessages = 24.0f;
    constexpr float kCombatMapMinHeight = 56.0f;
    constexpr float kCombatMapControls = 30.0f;
    constexpr float kCombatQuickMinHeight = 36.0f;

} // namespace

bool muiRectsOverlap(const MuiRect& a, const MuiRect& b)
{
    if (a.w <= 0.0f || a.h <= 0.0f || b.w <= 0.0f || b.h <= 0.0f) {
        return false;
    }
    // Half a pixel of rounding is not an overlap.
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}

MuiAutomapLayout muiAutomapLayout(const MuiRect& content, float dp, float cityWidth, float nameWidth, float detailsWidth, float sensorWidth)
{
    MuiAutomapLayout layout;
    float rowHeight = kHeaderHeight * dp;
    float gap = kGap * dp;

    // The names that are there, each wanting its text and settling for a
    // readable part of it.
    float nameWidths[] = { cityWidth, nameWidth };
    std::vector<MuiTrack> names;
    float namesMin = 0.0f;
    for (float width : nameWidths) {
        if (width > 0.0f) {
            float min = std::min(width, kChipMinWidth * dp);
            namesMin += min + (names.empty() ? 0.0f : gap);
            names.push_back({ min, width, 0.0f });
        }
    }

    // The buttons keep their labels whole; narrower than both, they share
    // the row in proportion.
    float buttonsWidth = detailsWidth + gap + sensorWidth;
    if (buttonsWidth > content.w) {
        float scale = (content.w - gap) / (detailsWidth + sensorWidth);
        detailsWidth *= scale;
        sensorWidth *= scale;
        buttonsWidth = content.w;
    }

    bool oneRow = names.empty() || namesMin + gap + buttonsWidth <= content.w;
    float namesRoom = oneRow ? content.w - buttonsWidth - gap : content.w;
    float buttonsY = oneRow ? content.y : content.y + rowHeight + gap;

    std::vector<float> sizes = muiDistribute(namesRoom, gap, names);
    if (!oneRow && namesMin > content.w) {
        // Not even the readable parts fit a row of their own: equal shares.
        for (float& size : sizes) {
            size = (content.w - gap * (sizes.size() - 1)) / sizes.size();
        }
    }

    float x = content.x;
    size_t index = 0;
    MuiRect* nameRects[] = { &layout.city, &layout.name };
    for (int which = 0; which < 2; which++) {
        if (nameWidths[which] > 0.0f) {
            *nameRects[which] = { x, content.y, sizes[index++], rowHeight };
            x += nameRects[which]->w + gap;
        } else {
            *nameRects[which] = { x, content.y, 0.0f, rowHeight };
        }
    }

    layout.sensor = { content.right() - sensorWidth, buttonsY, sensorWidth, rowHeight };
    layout.details = { layout.sensor.x - gap - detailsWidth, buttonsY, detailsWidth, rowHeight };

    float bodyY = buttonsY + rowHeight + kBodyGap * dp;
    layout.panel = { content.x, bodyY, content.w, std::max(content.bottom() - bodyY, 0.0f) };

    MuiRect inner = layout.panel.inset(kPanelPadding * dp);
    float controlsHeight = std::min(kControlsHeight * dp, std::max(inner.h, 0.0f));
    layout.controls = { inner.x, inner.y, inner.w, controlsHeight };
    float mapY = layout.controls.bottom() + kPanelPadding * dp;
    layout.map = { inner.x, mapY, inner.w, std::max(inner.bottom() - mapY, 0.0f) };
    return layout;
}

MuiFigureLayout muiFigureLayout(const MuiRect& figure, float dp, bool squareIcon)
{
    MuiFigureLayout layout;
    MuiRect inner = figure.inset(6.0f * dp);

    float width;
    float height;
    if (squareIcon) {
        // Big enough to read as the game's button, small beside the figure.
        width = std::min(std::clamp(figure.h * 0.14f, 16.0f * dp, 30.0f * dp), inner.w);
        height = width;
    } else {
        width = figure.w * 0.55f;
        height = width * 0.3f;
    }

    layout.turn = { figure.centerX() - width / 2.0f, inner.bottom() - height, width, height };
    layout.art = { inner.x, inner.y, inner.w, std::max(layout.turn.y - 2.0f * dp - inner.y, 0.0f) };
    return layout;
}

MuiFullMapLayout muiFullMapLayout(const MuiRect& safe, float dp, int buttonCount, int weaponIndex, int trailingCount, float quickHeight, bool combatButtons)
{
    MuiFullMapLayout layout;
    float gap = kGap * dp;
    MuiRect inner = safe.inset(kFullMapMargin * dp);
    float rowHeight = std::min(kFullMapRow * dp, std::max(inner.h, 0.0f));
    layout.row = { inner.x, inner.bottom() - rowHeight, inner.w, rowHeight };

    // Squares that give up some width before the weapon gives up its art.
    std::vector<MuiTrack> tracks;
    float minimum = 0.0f;
    for (int index = 0; index < buttonCount; index++) {
        bool weapon = index == weaponIndex;
        MuiTrack track = { (weapon ? kFullMapWeaponMin : kFullMapButtonMin) * dp, (weapon ? kFullMapWeapon : kFullMapRow) * dp, weapon || weaponIndex < 0 ? 1.0f : 0.0f };
        minimum += track.min + (index > 0 ? gap : 0.0f);
        tracks.push_back(track);
    }

    float buttonGap = gap;
    std::vector<float> sizes;
    int columns = muiButtonColumns(inner.w, dp, 2.0f * dp);
    if (buttonCount > columns) {
        buttonGap = 2.0f * dp;
        int rows = (buttonCount + columns - 1) / columns;
        rowHeight = 36.0f * dp;
        layout.row.h = rows * rowHeight + (rows - 1) * buttonGap;
        layout.row.y = inner.bottom() - layout.row.h;
        for (int i = 0; i < buttonCount; ++i) {
            int row = i / columns;
            int count = std::min(columns, buttonCount - row * columns);
            float width = (inner.w - (count - 1) * buttonGap) / count;
            layout.buttons.push_back({ inner.x + (i % columns) * (width + buttonGap),
                layout.row.y + row * (rowHeight + buttonGap), width, rowHeight });
        }
    } else if (minimum > layout.row.w && buttonCount > 0) {
        // Too narrow even for that: the weapon is a button as the others.
        buttonGap = 2.0f * dp;
        sizes.assign(buttonCount, std::max((layout.row.w - buttonGap * (buttonCount - 1)) / buttonCount, 0.0f));
    } else {
        sizes = muiDistribute(layout.row.w, gap, tracks);
    }

    // A weapon wider than its art needs is room wasted: it goes before
    // the trailing buttons instead.
    float spare = 0.0f;
    if (weaponIndex >= 0 && weaponIndex < static_cast<int>(sizes.size()) && sizes[weaponIndex] > kFullMapWeaponMax * dp) {
        spare = sizes[weaponIndex] - kFullMapWeaponMax * dp;
        sizes[weaponIndex] = kFullMapWeaponMax * dp;
    }
    int trailingStart = buttonCount - std::clamp(trailingCount, 0, std::max(buttonCount, 0));

    float x = layout.row.x;
    for (int index = 0; index < static_cast<int>(sizes.size()); index++) {
        if (index == trailingStart) {
            x += spare;
        }
        layout.buttons.push_back({ x, layout.row.y, sizes[index], layout.row.h });
        x += sizes[index] + buttonGap;
    }

    float bottom = layout.row.y - gap;
    if (quickHeight > 0.0f) {
        layout.quick = { inner.x, bottom - quickHeight, inner.w, quickHeight };
        bottom = layout.quick.y - gap;
    }

    float mapHeight = std::max(bottom - inner.y, 0.0f);
    float mapWidth = inner.w;
    if (combatButtons) {
        float width = std::min(kFullMapCombat * dp, inner.w / 2.0f);
        layout.combat = { inner.right() - width, inner.y, width, mapHeight };
        mapWidth -= width + gap;
    }
    layout.map = { inner.x, inner.y, std::max(mapWidth, 0.0f), mapHeight };
    return layout;
}

int muiCombatButtonColumns(const MuiRect& safe, float dp)
{
    return muiButtonColumns(safe.inset(kFullMapMargin * dp).w, dp, 2.0f * dp);
}

MuiCombatViewLayout muiCombatViewLayout(const MuiRect& safe, float dp, int buttonCount, int wideCount, float quickHeight, bool mapView)
{
    MuiCombatViewLayout layout;
    float gap = kGap * dp;
    MuiRect inner = safe.inset(kFullMapMargin * dp);

    // Action points and HP.
    float healthWidth = std::clamp(inner.w * 0.28f, 90.0f * dp, 150.0f * dp);
    layout.points = { inner.x, inner.y, std::max(inner.w - healthWidth - gap, 0.0f), kCombatLine * dp };
    layout.health = { inner.right() - healthWidth, inner.y, healthWidth, kCombatLine * dp };

    // The weapon and its modes.
    float lineY = layout.points.bottom() + gap;
    float weaponWidth = std::min(inner.w * 0.38f, 190.0f * dp);
    layout.weapon = { inner.x, lineY, weaponWidth, kCombatModes * dp };
    layout.modes = { layout.weapon.right() + gap, lineY, std::max(inner.right() - layout.weapon.right() - gap, 0.0f), kCombatModes * dp };

    float rowHeight = kFullMapRow * dp;
    layout.row = { inner.x, inner.bottom() - rowHeight, inner.w, rowHeight };
    std::vector<MuiTrack> tracks;
    for (int index = 0; index < buttonCount; index++) {
        float weight = index >= buttonCount - wideCount ? 1.6f : 1.0f;
        tracks.push_back({ kFullMapButtonMin * dp * weight, kFullMapButtonMin * dp * weight, weight });
    }
    float buttonGap = gap;
    float minimum = 0.0f;
    for (const MuiTrack& track : tracks) {
        minimum += track.min;
    }
    if (buttonCount > 1 && minimum + gap * (buttonCount - 1) > layout.row.w) {
        buttonGap = 2.0f * dp;
    }
    if (minimum + buttonGap * (buttonCount - 1) > inner.w) {
        // Once the wider end actions no longer fit, use the same 36 dp
        // floor and wrapping rules as the dashboard.
        MuiFullMapLayout compact = muiFullMapLayout(safe, dp, buttonCount, -1, 0, 0, false);
        layout.buttons = std::move(compact.buttons);
        layout.row = compact.row;
    } else {
        std::vector<float> sizes = muiDistribute(layout.row.w, buttonGap, tracks);
        float x = layout.row.x;
        for (float size : sizes) {
            layout.buttons.push_back({ x, layout.row.y, size, layout.row.h });
            x += size + buttonGap;
        }
    }

    float bottom = layout.row.y - gap;
    float areaY = layout.modes.bottom() + gap;
    float messagesHeight = kCombatMessages * dp;
    float mapMin = kCombatMapMinHeight * dp;
    if (mapView && bottom - areaY - messagesHeight - gap - (quickHeight > 0.0f ? quickHeight + gap : 0.0f) < mapMin) {
        messagesHeight = 0.0f;
        quickHeight = std::min(quickHeight, bottom - areaY - mapMin - gap);
        if (quickHeight < kCombatQuickMinHeight * dp) {
            quickHeight = 0.0f;
        }
    }

    if (messagesHeight > 0.0f) {
        layout.messages = { inner.x, areaY, inner.w, messagesHeight };
        areaY = layout.messages.bottom() + gap;
    }
    if (quickHeight > 0.0f) {
        layout.quick = { inner.x, bottom - quickHeight, inner.w, quickHeight };
        bottom = layout.quick.y - gap;
    }
    layout.area = { inner.x, areaY, inner.w, std::max(bottom - areaY, 0.0f) };
    if (mapView) {
        float padding = std::clamp((layout.area.h - mapMin) / 2.0f, 0.0f, kPanelPadding * dp);
        layout.map = layout.area.inset(padding);
        float strip = kCombatMapControls * dp;
        float stripGap = kPanelPadding * dp;
        if (layout.map.h - strip - stripGap >= kCombatMapMinHeight * dp) {
            layout.mapControls = { layout.map.x, layout.map.y, layout.map.w, strip };
            layout.map.y += strip + stripGap;
            layout.map.h -= strip + stripGap;
        }
    }
    return layout;
}

float muiCombatRowHeight(float listHeight, float dp, int count)
{
    int rows = std::clamp(count, 1, 6);
    float rowGap = 5.0f * dp;
    return std::clamp((listHeight - rowGap * (rows - 1)) / rows, 32.0f * dp, 62.0f * dp);
}

MuiFightFrame muiFightFrame(float dudeX, float dudeY, float minX, float maxX, float minY, float maxY, float widthDp, float heightDp)
{
    // Tiles around the box: room for the markers' chances.
    const float margin = 8.0f;
    float fit = std::min(widthDp / (maxX - minX + margin), heightDp / (maxY - minY + margin));
    MuiFightFrame frame;
    frame.tileDp = std::clamp(fit, 3.0f, 9.0f);
    if (fit < 3.0f) {
        frame.centerX = dudeX;
        frame.centerY = dudeY;
    } else {
        frame.centerX = (minX + maxX) / 2.0f;
        frame.centerY = (minY + maxY) / 2.0f;
    }
    return frame;
}

std::vector<int> muiTargetsAt(const std::vector<MuiRect>& targets, float x, float y)
{
    std::vector<int> result;
    for (int other = 0; other < static_cast<int>(targets.size()); other++) {
        if (targets[other].contains(x, y)) {
            result.push_back(other);
        }
    }
    return result;
}

} // namespace fallout
