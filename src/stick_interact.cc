#include "stick_interact.h"

#include <algorithm>
#include <cmath>

namespace fallout {

namespace {

    float kindBonus(StickInteractKind kind, int hexDistance)
    {
        switch (kind) {
        case StickInteractKind::Item:
            // Standing right next to loose loot: prioritize picking it up.
            return hexDistance <= 1 ? 5.0f : 1.0f;
        case StickInteractKind::SceneryUse:
            return 4.0f;
        case StickInteractKind::Talk:
            return 3.5f;
        case StickInteractKind::Loot:
            return 2.5f;
        }
        return 0.0f;
    }

} // namespace

std::vector<size_t> stickInteractRank(
    const std::vector<StickInteractCandidate>& candidates,
    float aimX,
    float aimY,
    std::uintptr_t currentFocusedId)
{
    struct Scored {
        size_t index;
        float score;
    };

    float aimLen = std::sqrt(aimX * aimX + aimY * aimY);
    bool hasAim = aimLen > 0.01f;
    float ux = hasAim ? aimX / aimLen : 0.0f;
    float uy = hasAim ? aimY / aimLen : 0.0f;

    std::vector<Scored> scored;
    scored.reserve(candidates.size());

    for (size_t index = 0; index < candidates.size(); index++) {
        const StickInteractCandidate& c = candidates[index];
        if (c.hexDistance < 0 || c.hexDistance > kStickInteractMaxHexes) {
            continue;
        }

        float distPx = std::sqrt(c.dx * c.dx + c.dy * c.dy);
        float score = -static_cast<float>(c.hexDistance) * 18.0f - distPx * 0.05f;
        score += kindBonus(c.kind, c.hexDistance);

        if (hasAim && distPx > 1.0f) {
            float dot = (c.dx * ux + c.dy * uy) / distPx;
            score += dot * 16.0f;
        }

        if (currentFocusedId != 0 && c.id == currentFocusedId) {
            score += 8.0f;
        }

        scored.push_back({ index, score });
    }

    std::sort(scored.begin(), scored.end(), [&](const Scored& a, const Scored& b) {
        if (a.score != b.score) {
            return a.score > b.score;
        }
        return candidates[a.index].id < candidates[b.index].id;
    });

    std::vector<size_t> result;
    result.reserve(scored.size());
    for (const Scored& entry : scored) {
        result.push_back(entry.index);
    }
    return result;
}

std::uintptr_t stickInteractCycle(
    const std::vector<std::uintptr_t>& rankedIds,
    std::uintptr_t currentId,
    int delta)
{
    if (rankedIds.empty()) {
        return 0;
    }

    int count = static_cast<int>(rankedIds.size());
    int currentIndex = -1;
    for (int index = 0; index < count; index++) {
        if (rankedIds[index] == currentId) {
            currentIndex = index;
            break;
        }
    }

    if (currentIndex < 0) {
        return rankedIds.front();
    }

    int nextIndex = (currentIndex + delta) % count;
    if (nextIndex < 0) {
        nextIndex += count;
    }
    return rankedIds[nextIndex];
}

} // namespace fallout
