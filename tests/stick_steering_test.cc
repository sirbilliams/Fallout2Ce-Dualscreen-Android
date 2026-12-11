#include "stick_steering.h"

// Keep assertions active in Release and RelWithDebInfo.
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_set>

using namespace fallout;

namespace {

// Synthetic 200x200 Fallout hex grid helper (matches tile.cc row/col parity).
constexpr int kGridW = 200;
constexpr int kGridH = 200;

int makeTile(int col, int row)
{
    if (col < 0 || col >= kGridW || row < 0 || row >= kGridH) {
        return -1;
    }
    return row * kGridW + col;
}

int neighborHex(int tile, int rotation)
{
    if (tile < 0) {
        return -1;
    }
    int col = tile % kGridW;
    int row = tile / kGridW;
    bool odd = (col & 1) != 0;
    // Matches Fallout 2 hex neighbor offsets (0=NE, 1=E, 2=SE, 3=SW, 4=W, 5=NW).
    // Screen x increases left-to-right; note in Fallout col increases leftward,
    // here we use standard axial-like coords matching stickHexStepPixels:
    // +x = E, -x = W, +y = S, -y = N.
    int dc = 0;
    int dr = 0;
    switch (rotation) {
    case 0: // NE (+16, -12)
        dc = odd ? 1 : 0;
        dr = -1;
        break;
    case 1: // E (+32, 0)
        dc = 1;
        dr = 0;
        break;
    case 2: // SE (+16, +12)
        dc = odd ? 1 : 0;
        dr = 1;
        break;
    case 3: // SW (-16, +12)
        dc = odd ? 0 : -1;
        dr = 1;
        break;
    case 4: // W (-32, 0)
        dc = -1;
        dr = 0;
        break;
    case 5: // NW (-16, -12)
        dc = odd ? 0 : -1;
        dr = -1;
        break;
    default:
        return -1;
    }
    return makeTile(col + dc, row + dr);
}

void testDeadzoneAndRunHysteresis()
{
    StickSteeringState state;

    // Inside deadzone.
    StickInput in = stickSteeringEvaluate(0.15f, 0.15f, false, &state);
    assert(!in.active);
    assert(!in.run);

    // Light tilt -> walk.
    in = stickSteeringEvaluate(0.45f, 0.0f, false, &state);
    assert(in.active);
    assert(!in.run);
    assert(in.dirX > 0.99f && std::fabs(in.dirY) < 0.01f);

    // Full tilt -> run.
    in = stickSteeringEvaluate(0.95f, 0.0f, false, &state);
    assert(in.active);
    assert(in.run);

    // Slightly back off inside hysteresis band (magnitude ~0.62) -> stays running.
    in = stickSteeringEvaluate(0.70f, 0.0f, false, &state);
    assert(in.active);
    assert(in.run);

    // Drop below exit threshold -> walks again.
    in = stickSteeringEvaluate(0.55f, 0.0f, false, &state);
    assert(in.active);
    assert(!in.run);

    // Force walk overrides full tilt (e.g. sneaking).
    in = stickSteeringEvaluate(1.0f, 0.0f, true, &state);
    assert(in.active);
    assert(!in.run);
}

void testPureNorthAlternatesWithoutDrift()
{
    StickSteeringState state;
    int tile = makeTile(100, 100);
    auto open = [](int) { return true; };

    float totalX = 0.0f;
    float totalY = 0.0f;

    for (int step = 0; step < 12; step++) {
        StickInput in = stickSteeringEvaluate(0.0f, -1.0f, false, &state);
        assert(in.active);
        unsigned char rots[kStickMaxLookahead] = {};
        int count = stickSteeringPlanSteps(tile, in.dirX, in.dirY, 3, state, neighborHex, open, rots);
        assert(count == 3);
        // Must only use NE (0) and NW (5).
        assert(rots[0] == 0 || rots[0] == 5);
        // Consecutive planned steps must alternate NE/NW.
        assert(rots[0] != rots[1]);
        assert(rots[1] != rots[2]);

        float dx = 0.0f;
        float dy = 0.0f;
        stickHexStepPixels(rots[0], &dx, &dy);
        totalX += dx;
        totalY += dy;
        tile = neighborHex(tile, rots[0]);
        stickSteeringRecordStep(rots[0], in.dirX, in.dirY, &state);
    }

    // 12 steps straight up: net horizontal drift must be 0, vertical = -144 px.
    assert(std::fabs(totalX) < 1.0f);
    assert(std::fabs(totalY + 144.0f) < 1.0f);
}

void testPureSouthAlternatesWithoutDrift()
{
    StickSteeringState state;
    int tile = makeTile(100, 100);
    auto open = [](int) { return true; };

    float totalX = 0.0f;
    float totalY = 0.0f;

    for (int step = 0; step < 10; step++) {
        StickInput in = stickSteeringEvaluate(0.0f, 1.0f, false, &state);
        unsigned char rots[kStickMaxLookahead] = {};
        int count = stickSteeringPlanSteps(tile, in.dirX, in.dirY, 2, state, neighborHex, open, rots);
        assert(count == 2);
        assert(rots[0] == 2 || rots[0] == 3);
        assert(rots[0] != rots[1]);

        float dx = 0.0f;
        float dy = 0.0f;
        stickHexStepPixels(rots[0], &dx, &dy);
        totalX += dx;
        totalY += dy;
        tile = neighborHex(tile, rots[0]);
        stickSteeringRecordStep(rots[0], in.dirX, in.dirY, &state);
    }

    assert(std::fabs(totalX) < 1.0f);
    assert(std::fabs(totalY - 120.0f) < 1.0f);
}

void testWallSlidingAndDoorwayFunnel()
{
    StickSteeringState state;
    int start = makeTile(100, 100);

    // Block NE (0) and NW (5); pushing NE should slide East (1), not bounce SW/W.
    std::unordered_set<int> blocked;
    blocked.insert(neighborHex(start, 0));
    blocked.insert(neighborHex(start, 5));
    auto isWalkable = [&](int t) { return blocked.count(t) == 0; };

    StickInput in = stickSteeringEvaluate(0.8f, -0.6f, false, &state);
    unsigned char rots[kStickMaxLookahead] = {};
    int count = stickSteeringPlanSteps(start, in.dirX, in.dirY, 2, state, neighborHex, isWalkable, rots);
    assert(count >= 1);
    assert(rots[0] == 1); // Slides East along wall.

    // Block all forward hexes (NE, E, SE) while pushing straight East: must stop (no backward bounce).
    blocked.clear();
    blocked.insert(neighborHex(start, 0));
    blocked.insert(neighborHex(start, 1));
    blocked.insert(neighborHex(start, 2));
    state.reset();
    in = stickSteeringEvaluate(1.0f, 0.0f, false, &state);
    count = stickSteeringPlanSteps(start, in.dirX, in.dirY, 2, state, neighborHex, isWalkable, rots);
    assert(count == 0);

    // Doorway funnel: wall blocks NW, open doorway at NE; pushing straight up enters NE.
    blocked.clear();
    blocked.insert(neighborHex(start, 5));
    state.reset();
    in = stickSteeringEvaluate(0.0f, -1.0f, false, &state);
    count = stickSteeringPlanSteps(start, in.dirX, in.dirY, 1, state, neighborHex, isWalkable, rots);
    assert(count == 1);
    assert(rots[0] == 0);
}

void testDiscreteCombatStep()
{
    int tile = makeTile(100, 100);
    float err = 0.0f;

    int r1 = stickSteeringDiscreteRotation(tile, 0.0f, -1.0f, &err, neighborHex);
    assert(r1 == 0 || r1 == 5);
    tile = neighborHex(tile, r1);
    int r2 = stickSteeringDiscreteRotation(tile, 0.0f, -1.0f, &err, neighborHex);
    assert(r2 == 0 || r2 == 5);
    assert(r2 != r1);
}

// The engine's tileGetTileInDirection returns the starting tile at map edges.
void testNoOpHexAtMapEdge()
{
    const auto edge = [](int tile, int) { return tile; };
    const auto open = [](int) { return true; };
    StickSteeringState state;
    unsigned char rotations[kStickMaxLookahead] = {};
    int count = stickSteeringPlanSteps(0, 1.0f, 0.0f, 3, state, edge, open, rotations);
    int discrete = stickSteeringDiscreteRotation(0, 1.0f, 0.0f, nullptr, edge);
    if (count != 0 || discrete != -1) {
        std::fprintf(stderr, "edge: planned %d steps, discrete rotation %d\n", count, discrete);
        std::exit(1);
    }
}

void testMapHeadingSnapping()
{
    int octant = -1;
    float hx = 0.0f;
    float hy = 0.0f;

    // NW/SE isometric hallway maps to pure North / South on the automap.
    assert(stickSteeringMapHeading(-0.8f, -0.6f, &octant, &hx, &hy));
    assert(std::fabs(hx) < 1e-4f && std::fabs(hy + 1.0f) < 1e-4f);

    octant = -1;
    assert(stickSteeringMapHeading(0.8f, 0.6f, &octant, &hx, &hy));
    assert(std::fabs(hx) < 1e-4f && std::fabs(hy - 1.0f) < 1e-4f);

    // Horizontal automap hallway (screen NE/E average) locks to pure East.
    octant = -1;
    assert(stickSteeringMapHeading(0.97f, -0.24f, &octant, &hx, &hy));
    assert(std::fabs(hx - 1.0f) < 1e-4f && std::fabs(hy) < 1e-4f);

    // Straight up on screen moves diagonally NE across the automap.
    octant = -1;
    assert(stickSteeringMapHeading(0.0f, -1.0f, &octant, &hx, &hy));
    assert(hx > 0.6f && hy < -0.6f);

    // Hysteresis holds the locked axis across the 28-deg boundary (map angle ~32.8 deg).
    octant = -1;
    assert(stickSteeringMapHeading(0.99f, 0.05f, &octant, &hx, &hy));
    assert(octant == 1); // SE diagonal when unlocked
    octant = 0; // East
    assert(stickSteeringMapHeading(0.99f, 0.05f, &octant, &hx, &hy));
    assert(octant == 0); // Held on East by hysteresis
}

} // namespace

int main()
{
    testDeadzoneAndRunHysteresis();
    testPureNorthAlternatesWithoutDrift();
    testPureSouthAlternatesWithoutDrift();
    testWallSlidingAndDoorwayFunnel();
    testDiscreteCombatStep();
    testNoOpHexAtMapEdge();
    testMapHeadingSnapping();
    std::printf("stick_steering_test: ok\n");
    return 0;
}
