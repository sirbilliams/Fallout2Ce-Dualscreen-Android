#include "mui_layout.h"

#include <algorithm>

namespace fallout {

namespace {

    constexpr float kRailWidth = 52.0f;
    constexpr float kSlimRailWidth = 40.0f;
    constexpr float kTopBarHeight = 44.0f;
    constexpr float kBottomBarHeight = 46.0f;
    // Between the navigation and the content.
    constexpr float kNavMargin = 10.0f;
    // Between the square buttons of the rails and the top bar.
    constexpr float kSquareButtonGap = 8.0f;
    // Between the bottom bar's buttons, and the least it shrinks to.
    constexpr float kBarButtonGap = 6.0f;
    constexpr float kBarButtonMinGap = 4.0f;
    // The bottom bar is divided for Back and the four screens.
    constexpr int kBarButtons = 5;
    // The narrowest a bottom bar button gets before its gaps shrink.
    constexpr float kBarButtonMinWidth = 60.0f;

} // namespace

MuiAspect muiAspectFor(float width, float height)
{
    if (height <= 0.0f) {
        return MuiAspect::Wide;
    }

    float ratio = width / height;
    if (ratio >= 1.5f) {
        return MuiAspect::Wide;
    }
    return ratio >= 0.75f ? MuiAspect::Square : MuiAspect::Tall;
}

MuiNavPlacement muiNavPlacementFor(int setting, bool bottomSurface)
{
    if (!bottomSurface) {
        return MuiNavPlacement::Rail;
    }

    switch (setting) {
    case 1:
        return MuiNavPlacement::SlimRail;
    case 2:
        return MuiNavPlacement::TopBar;
    case 3:
        return MuiNavPlacement::BottomBar;
    default:
        return MuiNavPlacement::Rail;
    }
}

int muiButtonColumns(float width, float dp, float gap)
{
    return std::max(1, static_cast<int>((width + gap) / (36.0f * dp + gap)));
}

void muiNavLayout(const MuiRect& safe, float dp, MuiNavPlacement placement, MuiRect* content, MuiRect* nav, int buttonCount)
{
    float margin = kNavMargin * dp;

    switch (placement) {
    case MuiNavPlacement::TopBar: {
        float height = kTopBarHeight * dp;
        *nav = { safe.x, safe.y, safe.w, height };
        *content = { safe.x, nav->bottom() + margin, safe.w, safe.h - height - margin };
        break;
    }
    case MuiNavPlacement::BottomBar: {
        float gap = kBarButtonMinGap * dp;
        int columns = muiButtonColumns(safe.w, dp, gap);
        int rows = std::max(1, (buttonCount + columns - 1) / columns);
        float height = rows * kBottomBarHeight * dp + (rows - 1) * gap;
        *nav = { safe.x, safe.bottom() - height, safe.w, height };
        *content = { safe.x, safe.y, safe.w, safe.h - height - margin };
        break;
    }
    case MuiNavPlacement::Rail:
    case MuiNavPlacement::SlimRail: {
        float width = (placement == MuiNavPlacement::SlimRail ? kSlimRailWidth : kRailWidth) * dp;
        *nav = { safe.right() - width, safe.y, width, safe.h };
        *content = { safe.x, safe.y, nav->x - margin - safe.x, safe.h };
        break;
    }
    }
}

std::vector<MuiRect> muiNavButtons(const MuiRect& nav, float dp, MuiNavPlacement placement, int count)
{
    std::vector<MuiRect> buttons;
    if (count <= 0) {
        return buttons;
    }

    if (placement == MuiNavPlacement::BottomBar) {
        int slots = std::max(count, kBarButtons);
        int capacity = muiButtonColumns(nav.w, dp, kBarButtonMinGap * dp);
        if (capacity < slots) slots = std::min(capacity, count);
        float gap = kBarButtonGap * dp;
        float width = (nav.w - gap * (slots - 1)) / slots;
        if (width < kBarButtonMinWidth * dp) {
            // Too narrow for the full gaps: they give way first.
            gap = slots > 1 ? std::max((nav.w - kBarButtonMinWidth * dp * slots) / (slots - 1), kBarButtonMinGap * dp) : 0.0f;
            width = (nav.w - gap * (slots - 1)) / slots;
        }

        for (int index = 0; index < count; index++) {
            float height = kBottomBarHeight * dp;
            buttons.push_back({ nav.x + (width + gap) * (index % slots),
                nav.y + (height + kBarButtonMinGap * dp) * (index / slots), width, height });
        }
        return buttons;
    }

    bool horizontal = nav.w > nav.h;
    float size = horizontal ? nav.h : nav.w;
    float step = size + kSquareButtonGap * dp;
    for (int index = 0; index < count; index++) {
        if (horizontal) {
            buttons.push_back({ nav.x + step * index, nav.y, size, size });
        } else {
            buttons.push_back({ nav.x, nav.y + step * index, size, size });
        }
    }
    return buttons;
}

std::vector<float> muiDistribute(float available, float gap, const std::vector<MuiTrack>& tracks)
{
    std::vector<float> sizes;
    if (tracks.empty()) {
        return sizes;
    }

    float room = available - gap * (tracks.size() - 1);
    float minimums = 0.0f;
    float wanted = 0.0f;
    float grow = 0.0f;
    for (const MuiTrack& track : tracks) {
        minimums += track.min;
        wanted += std::max(track.preferred - track.min, 0.0f);
        grow += std::max(track.grow, 0.0f);
    }

    // How far every track gets from its minimum to its preferred size.
    float toPreferred = wanted > 0.0f ? std::clamp((room - minimums) / wanted, 0.0f, 1.0f) : (room >= minimums ? 1.0f : 0.0f);
    float left = std::max(room - minimums - wanted, 0.0f);

    for (const MuiTrack& track : tracks) {
        float size = track.min + std::max(track.preferred - track.min, 0.0f) * toPreferred;
        if (grow > 0.0f) {
            size += left * std::max(track.grow, 0.0f) / grow;
        }
        sizes.push_back(size);
    }
    return sizes;
}

} // namespace fallout
