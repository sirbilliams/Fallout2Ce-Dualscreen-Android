#ifndef FALLOUT_STICK_INTERACT_H_
#define FALLOUT_STICK_INTERACT_H_

#include <cstdint>
#include <vector>

namespace fallout {

// Pure nearby-interactable scoring and ranking for console-style A-to-interact
// focus when steering with the left stick. Engine-independent so it can be
// unit-tested standalone and shared with Fallout 1 CE.

constexpr int kStickInteractMaxHexes = 4;

enum class StickInteractKind {
    Talk,
    Loot,
    Item,
    SceneryUse,
};

struct StickInteractCandidate {
    std::uintptr_t id = 0;
    StickInteractKind kind = StickInteractKind::SceneryUse;
    int hexDistance = 0;
    // Vector in world pixels from player center to candidate center.
    float dx = 0.0f;
    float dy = 0.0f;
};

// Ranks [candidates] within [kStickInteractMaxHexes] from best to worst using
// proximity, alignment with [aimX]/[aimY] (unit vector; pass 0,0 if no aim
// bias), kind tie-breakers, and sticky hysteresis for [currentFocusedId].
// Returns indices into [candidates] in descending score order.
std::vector<size_t> stickInteractRank(
    const std::vector<StickInteractCandidate>& candidates,
    float aimX,
    float aimY,
    std::uintptr_t currentFocusedId);

// Cycles focus across a ranked list of candidate ids. Returns the next id
// (wrapping around), or 0 when [rankedIds] is empty.
std::uintptr_t stickInteractCycle(
    const std::vector<std::uintptr_t>& rankedIds,
    std::uintptr_t currentId,
    int delta);

} // namespace fallout

#endif /* FALLOUT_STICK_INTERACT_H_ */
