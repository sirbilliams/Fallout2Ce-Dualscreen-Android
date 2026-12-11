#include "stick_steering.h"

#include <algorithm>
#include <cmath>

namespace fallout {

namespace {

    constexpr int kRotationCount = 6;

    // Matching src/tile.cc: 0=NE, 1=E, 2=SE, 3=SW, 4=W, 5=NW.
    constexpr float kStepX[kRotationCount] = { 16.0f, 32.0f, 16.0f, -16.0f, -32.0f, -16.0f };
    constexpr float kStepY[kRotationCount] = { -12.0f, 0.0f, 12.0f, 12.0f, 0.0f, -12.0f };
    constexpr float kStepLen[kRotationCount] = { 20.0f, 32.0f, 20.0f, 20.0f, 32.0f, 20.0f };

    // Minimum cosine alignment with stick heading to allow a step (allows
    // wall-sliding along 60-degree faces without bouncing backward).
    constexpr float kMinStepAlignment = 0.15f;

    // Heading shift (cosine threshold ~25 deg) that resets cross-track debt.
    constexpr float kHeadingResetCos = 0.906f;

    // Clamp cross-track accumulator so wall-sliding never builds stale lateral debt.
    constexpr float kMaxCrossTrack = 24.0f;

    float stepCrossTrack(int rotation, float dirX, float dirY)
    {
        // Perpendicular signed distance of this hex step from the heading ray.
        return kStepX[rotation] * (-dirY) + kStepY[rotation] * dirX;
    }

} // namespace

void stickHexStepPixels(int rotation, float* dx, float* dy)
{
    if (rotation < 0 || rotation >= kRotationCount) {
        *dx = 0.0f;
        *dy = 0.0f;
        return;
    }
    *dx = kStepX[rotation];
    *dy = kStepY[rotation];
}

StickInput stickSteeringEvaluate(float rawX, float rawY, bool forceWalk, StickSteeringState* state)
{
    StickInput result;
    float len = std::sqrt(rawX * rawX + rawY * rawY);
    if (len <= kStickDeadZone) {
        if (state != nullptr) {
            state->wasRunning = false;
            state->hasHeading = false;
            state->crossTrackError = 0.0f;
        }
        return result;
    }

    result.active = true;
    result.dirX = rawX / len;
    result.dirY = rawY / len;
    result.magnitude = std::clamp((len - kStickDeadZone) / (1.0f - kStickDeadZone), 0.0f, 1.0f);

    if (forceWalk) {
        result.run = false;
    } else if (state != nullptr && state->wasRunning) {
        result.run = result.magnitude > kStickRunExit;
    } else {
        result.run = result.magnitude >= kStickRunEnter;
    }

    if (state != nullptr) {
        state->wasRunning = result.run;
        if (state->hasHeading) {
            float dot = state->lastDirX * result.dirX + state->lastDirY * result.dirY;
            if (dot < kHeadingResetCos) {
                state->crossTrackError = 0.0f;
            }
        }
        state->hasHeading = true;
        state->lastDirX = result.dirX;
        state->lastDirY = result.dirY;
    }

    return result;
}

void stickSteeringRecordStep(int rotation, float dirX, float dirY, StickSteeringState* state)
{
    if (state == nullptr || rotation < 0 || rotation >= kRotationCount) {
        return;
    }
    state->crossTrackError = std::clamp(
        state->crossTrackError + stepCrossTrack(rotation, dirX, dirY),
        -kMaxCrossTrack,
        kMaxCrossTrack);
    state->lastRotation = rotation;
}

int stickSteeringPlanSteps(
    int startTile,
    float dirX,
    float dirY,
    int maxSteps,
    const StickSteeringState& state,
    const std::function<int(int, int)>& neighborTile,
    const std::function<bool(int)>& isWalkable,
    unsigned char* outRotations)
{
    if (startTile < 0 || maxSteps <= 0 || outRotations == nullptr) {
        return 0;
    }

    int stepsLimit = std::min(maxSteps, kStickMaxLookahead);
    int currentTile = startTile;
    int prevRotation = state.lastRotation;
    float crossTrack = state.crossTrackError;
    int count = 0;

    for (int step = 0; step < stepsLimit; step++) {
        int bestRotation = -1;
        int bestTile = -1;
        float bestScore = -1e9f;

        for (int rotation = 0; rotation < kRotationCount; rotation++) {
            int nextTile = neighborTile(currentTile, rotation);
            if (nextTile < 0 || nextTile == currentTile || !isWalkable(nextTile)) {
                continue;
            }

            float cosAlign = (kStepX[rotation] * dirX + kStepY[rotation] * dirY) / kStepLen[rotation];
            if (cosAlign < kMinStepAlignment) {
                continue;
            }

            float nextCross = crossTrack + stepCrossTrack(rotation, dirX, dirY);
            float score = cosAlign * 24.0f - std::fabs(nextCross) * 0.75f;

            // Gentle turn-stability bias only when the step stays close to the
            // heading ray (keeps straight hex-axis travel steady without
            // doubling up on pure N/S zig-zags).
            if (rotation == prevRotation && std::fabs(nextCross) < 8.0f) {
                score += 1.25f;
            }

            if (score > bestScore) {
                bestScore = score;
                bestRotation = rotation;
                bestTile = nextTile;
            }
        }

        if (bestRotation == -1) {
            break;
        }

        outRotations[count++] = static_cast<unsigned char>(bestRotation);
        crossTrack = std::clamp(
            crossTrack + stepCrossTrack(bestRotation, dirX, dirY),
            -kMaxCrossTrack,
            kMaxCrossTrack);
        prevRotation = bestRotation;
        currentTile = bestTile;
    }

    return count;
}

int stickSteeringDiscreteRotation(
    int fromTile,
    float dirX,
    float dirY,
    float* crossTrackError,
    const std::function<int(int, int)>& neighborTile)
{
    if (fromTile < 0) {
        return -1;
    }

    float err = crossTrackError != nullptr ? *crossTrackError : 0.0f;
    int bestRotation = -1;
    float bestScore = -1e9f;

    for (int rotation = 0; rotation < kRotationCount; rotation++) {
        int nextTile = neighborTile(fromTile, rotation);
        if (nextTile < 0 || nextTile == fromTile) {
            continue;
        }

        float cosAlign = (kStepX[rotation] * dirX + kStepY[rotation] * dirY) / kStepLen[rotation];
        if (cosAlign < kMinStepAlignment) {
            continue;
        }

        float nextErr = err + stepCrossTrack(rotation, dirX, dirY);
        float score = cosAlign * 24.0f - std::fabs(nextErr) * 0.75f;
        if (score > bestScore) {
            bestScore = score;
            bestRotation = rotation;
        }
    }

    if (bestRotation != -1 && crossTrackError != nullptr) {
        *crossTrackError = std::clamp(
            err + stepCrossTrack(bestRotation, dirX, dirY),
            -kMaxCrossTrack,
            kMaxCrossTrack);
    }

    return bestRotation;
}

bool stickSteeringMapHeading(float dirX, float dirY, int* octant, float* outX, float* outY)
{
    if (outX == nullptr || outY == nullptr) {
        return false;
    }

    // Invert the isometric hex projection into automap grid space (+x right, +y down).
    float mapX = dirX / 32.0f - dirY / 24.0f;
    float mapY = dirX / 64.0f + dirY / 16.0f;
    if (mapX * mapX + mapY * mapY < 1e-10f) {
        return false;
    }

    constexpr float kTwoPi = 6.283185307f;
    constexpr float kPi = 3.141592654f;
    constexpr float kOctant = kTwoPi / 8.0f;
    // Slightly wider cardinal sectors (28 deg vs 17 deg) so walking along
    // walls or hallways locks cleanly onto the 90-degree map axes.
    constexpr float kCardinalHalf = 28.0f * (kPi / 180.0f);
    constexpr float kDiagonalHalf = kOctant - kCardinalHalf;
    constexpr float kHysteresis = 7.0f * (kPi / 180.0f);

    float angle = std::atan2(mapY, mapX);
    if (angle < 0.0f) {
        angle += kTwoPi;
    }

    auto angleDiff = [&](float a, float b) {
        float d = std::fmod(a - b + kTwoPi + kPi, kTwoPi) - kPi;
        return std::fabs(d);
    };

    int chosen = octant != nullptr ? *octant : -1;
    if (chosen >= 0 && chosen < 8) {
        float half = (chosen & 1) == 0 ? kCardinalHalf : kDiagonalHalf;
        if (angleDiff(angle, chosen * kOctant) <= half + kHysteresis) {
            float snapped = chosen * kOctant;
            *outX = std::cos(snapped);
            *outY = std::sin(snapped);
            return true;
        }
    }

    int best = 0;
    for (int i = 0; i < 8; i++) {
        float half = (i & 1) == 0 ? kCardinalHalf : kDiagonalHalf;
        if (angleDiff(angle, i * kOctant) <= half + 1e-4f) {
            best = i;
            break;
        }
    }

    if (octant != nullptr) {
        *octant = best;
    }
    float snapped = best * kOctant;
    *outX = std::cos(snapped);
    *outY = std::sin(snapped);
    return true;
}

} // namespace fallout
