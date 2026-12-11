#include "stick_interact.h"

// Keep assertions active in Release and RelWithDebInfo.
#undef NDEBUG
#include <cassert>
#include <cstdio>

using namespace fallout;

namespace {

void testProximityAndFacingPreference()
{
    std::vector<StickInteractCandidate> list = {
        { 101, StickInteractKind::Talk, 2, -64.0f, 0.0f }, // behind (west)
        { 102, StickInteractKind::Talk, 2, 64.0f, 0.0f }, // in front (east)
        { 103, StickInteractKind::Item, 5, 160.0f, 0.0f }, // out of range (>4)
    };

    auto ranked = stickInteractRank(list, 1.0f, 0.0f, 0);
    assert(ranked.size() == 2);
    assert(list[ranked[0]].id == 102);
    assert(list[ranked[1]].id == 101);
}

void testStickyHysteresisAndCycling()
{
    std::vector<StickInteractCandidate> list = {
        { 201, StickInteractKind::SceneryUse, 2, 48.0f, -12.0f },
        { 202, StickInteractKind::SceneryUse, 2, 48.0f, 12.0f },
    };

    // With 202 already focused and aim straight east, 202 stays first due to hysteresis.
    auto ranked = stickInteractRank(list, 1.0f, 0.0f, 202);
    assert(ranked.size() == 2);
    assert(list[ranked[0]].id == 202);

    std::vector<std::uintptr_t> ids = { 202, 201 };
    assert(stickInteractCycle(ids, 202, 1) == 201);
    assert(stickInteractCycle(ids, 201, 1) == 202);
    assert(stickInteractCycle(ids, 202, -1) == 201);
    assert(stickInteractCycle(ids, 999, 1) == 202);
    assert(stickInteractCycle({}, 202, 1) == 0);
}

void testAdjacentItemPriority()
{
    std::vector<StickInteractCandidate> list = {
        { 301, StickInteractKind::Talk, 3, 96.0f, 0.0f },
        { 302, StickInteractKind::Item, 1, 32.0f, 0.0f },
    };

    auto ranked = stickInteractRank(list, 1.0f, 0.0f, 0);
    assert(ranked.size() == 2);
    assert(list[ranked[0]].id == 302);
}

} // namespace

int main()
{
    testProximityAndFacingPreference();
    testStickyHysteresisAndCycling();
    testAdjacentItemPriority();
    std::printf("stick_interact_test: ok\n");
    return 0;
}
