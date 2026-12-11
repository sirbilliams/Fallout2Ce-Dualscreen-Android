#include "stick_move.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "actions.h"
#include "animation.h"
#include "combat.h"
#include "critter.h"
#include "dev_autotest.h"
#include "game_mouse.h"
#include "item.h"
#include "map.h"
#include "map_hints.h"
#include "mui.h"
#include "mui_pad.h"
#include "object.h"
#include "party_member.h"
#include "player_commands.h"
#include "proto.h"
#include "proto_instance.h"
#include "settings.h"
#include "stick_interact.h"
#include "stick_steering.h"
#include "svga.h"
#include "tile.h"
#include "touch_controls.h"
#include "world_view.h"

namespace fallout {

namespace {

    // Right-stick free pan speed (screen widths per second at full tilt).
    constexpr float kRightPanScreensPerSecond = 0.9f;
    // Right-stick cursor speed when cursor mode is toggled on.
    constexpr float kCursorScreensPerSecond = 0.75f;
    // Camera follow damping rate (1/s) and comfort deadzone fraction.
    constexpr float kCameraFollowRate = 8.5f;
    constexpr float kCameraDeadZoneFraction = 0.06f;
    // Combat hex-cursor step repeat timings (ms).
    constexpr unsigned int kCombatStepFirstMs = 260;
    constexpr unsigned int kCombatStepRepeatMs = 110;
    constexpr float kCombatStepThreshold = 0.45f;

    StickSteeringState gSteeringState;
    int gLastElevation = -1;
    int gMapHeadingOctant = -1;

    bool gCursorMode = false;
    bool gCameraFollowPaused = false;

    // Exploration nearby interact focus.
    std::uintptr_t gFocusedId = 0;
    Object* gFocusedObject = nullptr;
    bool gManualFocusLock = false;
    int gManualFocusTile = -1;
    struct NearbyTarget {
        Object* object;
        StickInteractCandidate candidate;
    };
    std::vector<NearbyTarget> gNearbyTargets;
    std::vector<size_t> gNearbyOrder;

    // Combat hex-step cursor & enemy target state.
    bool gWasInCombat = false;
    bool gCombatStickHeld = false;
    unsigned int gCombatLastStepMs = 0;
    unsigned int gCombatStepDelayMs = 0;
    StickSteeringState gCombatSteering;

    std::vector<Object*> gCombatScanList;

    void collectCombatCritter(Object* critter)
    {
        gCombatScanList.push_back(critter);
    }

    bool objectExistsOnElevation(Object* target)
    {
        if (target == nullptr) {
            return false;
        }
        for (Object* obj = objectFindFirstAtElevation(gElevation); obj != nullptr; obj = objectFindNextAtElevation()) {
            if (obj == target) {
                return true;
            }
        }
        return false;
    }

    int neighborHex(int tile, int rotation)
    {
        if (!tileIsValid(tile) || rotation < 0 || rotation >= ROTATION_COUNT) {
            return -1;
        }
        int next = tileGetTileInDirection(tile, static_cast<Rotation>(rotation), 1);
        return next != tile && tileIsValid(next) ? next : -1;
    }

    Object* sightBlockerAt(Object* source, int tile, int elevation)
    {
        return tileIsValid(tile) ? _obj_sight_blocking_at(source, tile, elevation) : nullptr;
    }

    bool hasLineOfSight(Object* obj)
    {
        if (obj->tile == gDude->tile) {
            return true;
        }
        // Obstacle-only trace (a6 = 0) avoids the 200-node straight-path cap
        // while still testing opaque walls and closed doors via sightBlockerAt.
        Object* blocker = nullptr;
        _make_straight_path_func(gDude, gDude->tile, obj->tile, nullptr, &blocker, 0, sightBlockerAt);
        return blocker == nullptr || blocker == obj;
    }

    bool isTargetableCombatCritter(Object* critter)
    {
        if (critter == nullptr || critter == gDude
            || FrmId(critter).objectType() != OBJ_TYPE_CRITTER
            || critter->elevation != gDude->elevation
            || !tileIsValid(critter->tile)
            || (critter->flags & OBJECT_HIDDEN) != 0
            || objectIsPartyMember(critter)
            || critter->data.critter.combat.team == gDude->data.critter.combat.team
            || critterIsDead(critter)) {
            return false;
        }
        return hasLineOfSight(critter);
    }

    bool isActivelyHostile(Object* critter)
    {
        Object* target = critter->data.critter.combat.whoHitMe;
        if (target != nullptr && (target == gDude || objectIsPartyMember(target) || target->data.critter.combat.team == gDude->data.critter.combat.team)) {
            return true;
        }
        if (gDude->data.critter.combat.whoHitMe == critter) {
            return true;
        }
        for (Object* other : gCombatScanList) {
            if (other != nullptr && (other == gDude || objectIsPartyMember(other) || other->data.critter.combat.team == gDude->data.critter.combat.team)
                && other->data.critter.combat.whoHitMe == critter) {
                return true;
            }
        }
        return false;
    }

    std::vector<Object*> visibleCombatEnemies()
    {
        gCombatScanList.clear();
        combatForEachCritter(collectCombatCritter);
        std::vector<Object*> hostile;
        std::vector<Object*> fallback;
        for (Object* critter : gCombatScanList) {
            if (!isTargetableCombatCritter(critter)) {
                continue;
            }
            if (isActivelyHostile(critter)) {
                hostile.push_back(critter);
            } else {
                fallback.push_back(critter);
            }
        }
        gCombatScanList.clear();
        std::vector<Object*>& enemies = hostile.empty() ? fallback : hostile;
        std::sort(enemies.begin(), enemies.end(), [](Object* a, Object* b) {
            int da = objectGetDistanceBetween(gDude, a);
            int db = objectGetDistanceBetween(gDude, b);
            if (da != db) {
                return da < db;
            }
            return a->id < b->id;
        });
        return enemies;
    }

    Object* hostileEnemyAtTile(int tile)
    {
        for (Object* obj = objectFindFirstAtLocation(gDude->elevation, tile); obj != nullptr; obj = objectFindNextAtLocation()) {
            if (isTargetableCombatCritter(obj)) {
                return obj;
            }
        }
        return nullptr;
    }

    bool classifyInteractable(Object* obj, StickInteractKind* outKind)
    {
        if (obj == nullptr || obj == gDude || (obj->flags & OBJECT_HIDDEN) != 0) {
            return false;
        }

        ObjectType type = FrmId(obj).objectType();
        switch (type) {
        case OBJ_TYPE_CRITTER:
            if (_obj_action_can_talk_to(obj)) {
                *outKind = StickInteractKind::Talk;
                return true;
            }
            if (critterIsDead(obj) || (obj->data.critter.combat.results & DAM_KNOCKED_OUT) != 0) {
                *outKind = StickInteractKind::Loot;
                return true;
            }
            return false;
        case OBJ_TYPE_ITEM:
            *outKind = StickInteractKind::Item;
            return true;
        case OBJ_TYPE_SCENERY:
            if (_obj_action_can_use(obj)) {
                *outKind = StickInteractKind::SceneryUse;
                return true;
            }
            return false;
        default:
            return false;
        }
    }

    std::u32string buildFocusLabel(Object* obj, StickInteractKind kind, int index, int total)
    {
        if (obj == nullptr) {
            return {};
        }

        const char* verb = "Use";
        switch (kind) {
        case StickInteractKind::Talk:
            verb = "Talk";
            break;
        case StickInteractKind::Loot:
            verb = "Loot";
            break;
        case StickInteractKind::Item:
            verb = itemGetType(obj) == ITEM_TYPE_CONTAINER ? "Open" : "Pick up";
            break;
        case StickInteractKind::SceneryUse: {
            Proto* proto = nullptr;
            if (protoGetProto(ProtoId(obj->pid), &proto) == 0 && proto != nullptr && proto->scenery.type == SCENERY_TYPE_DOOR) {
                verb = (obj->data.scenery.door.openFlags & DOOR_FLAG_OPEN) != 0 ? "Close" : "Open";
            } else {
                verb = "Use";
            }
            break;
        }
        }

        const char* rawName = objectGetName(obj);
        std::u32string label = muiDecodeUtf8("[A] ") + muiDecodeUtf8(verb);
        if (rawName != nullptr && rawName[0] != '\0') {
            label += muiDecodeUtf8(": ") + muiDecodeGameText(rawName);
        }
        if (total > 1) {
            std::string suffix = " (" + std::to_string(index + 1) + "/" + std::to_string(total) + ")";
            label += muiDecodeUtf8(suffix.c_str());
        }
        return label;
    }

    void clearNearbyFocus()
    {
        gFocusedId = 0;
        gFocusedObject = nullptr;
        gManualFocusLock = false;
        gManualFocusTile = -1;
        gNearbyTargets.clear();
        gNearbyOrder.clear();
        mapHintsSetStickFocus(nullptr, {});
    }

    void setNearbyFocus(size_t index)
    {
        const NearbyTarget& target = gNearbyTargets[gNearbyOrder[index]];
        gFocusedId = target.candidate.id;
        gFocusedObject = target.object;
        if (settings.touch.stick_interact_prompts) {
            mapHintsSetStickFocus(target.object,
                buildFocusLabel(target.object, target.candidate.kind, static_cast<int>(index), static_cast<int>(gNearbyOrder.size())));
        } else {
            mapHintsSetStickFocus(nullptr, {});
        }
    }

    void updateNearbyInteractables()
    {
        if (gCursorMode || isInCombat() || !tileIsValid(gDude->tile)) {
            clearNearbyFocus();
            return;
        }

        int dudeX, dudeY;
        tileToScreenXY(gDude->tile, &dudeX, &dudeY);
        dudeX += gDude->x;
        dudeY += gDude->y;

        // Visit only the interaction radius, in increasing hex distance.
        // Sight callbacks don't change the engine's object-location iterator.
        struct NearbyTile {
            int tile;
            int distance;
        };
        std::vector<NearbyTile> tiles { { gDude->tile, 0 } };
        gNearbyTargets.clear();
        std::vector<StickInteractCandidate> candidates;
        for (size_t i = 0; i < tiles.size(); i++) {
            const NearbyTile here = tiles[i];
            for (Object* obj = objectFindFirstAtLocation(gDude->elevation, here.tile);
                obj != nullptr; obj = objectFindNextAtLocation()) {
                StickInteractKind kind;
                if (!classifyInteractable(obj, &kind) || !hasLineOfSight(obj)) {
                    continue;
                }
                int x, y;
                tileToScreenXY(here.tile, &x, &y);
                StickInteractCandidate candidate {
                    static_cast<std::uintptr_t>(obj->id), kind, here.distance,
                    static_cast<float>(x + obj->x - dudeX), static_cast<float>(y + obj->y - dudeY)
                };
                candidates.push_back(candidate);
                gNearbyTargets.push_back({ obj, candidate });
            }
            if (here.distance >= kStickInteractMaxHexes) {
                continue;
            }
            for (int rotation = 0; rotation < ROTATION_COUNT; rotation++) {
                int tile = neighborHex(here.tile, rotation);
                if (tile >= 0 && std::none_of(tiles.begin(), tiles.end(), [tile](const NearbyTile& entry) { return entry.tile == tile; })) {
                    tiles.push_back({ tile, here.distance + 1 });
                }
            }
        }

        float aimX, aimY;
        if (gSteeringState.hasHeading) {
            aimX = gSteeringState.lastDirX;
            aimY = gSteeringState.lastDirY;
        } else {
            stickHexStepPixels(static_cast<int>(gDude->rotation), &aimX, &aimY);
        }
        // Hysteresis chooses the automatic focus. Keep the cycle order free
        // of its bonus so selecting an entry doesn't reorder the next cycle.
        gNearbyOrder = stickInteractRank(candidates, aimX, aimY, 0);
        if (gNearbyOrder.empty()) {
            clearNearbyFocus();
            return;
        }

        auto current = std::find_if(gNearbyOrder.begin(), gNearbyOrder.end(), [](size_t index) {
            return gNearbyTargets[index].candidate.id == gFocusedId;
        });
        if (gManualFocusLock && gManualFocusTile == gDude->tile && current != gNearbyOrder.end()) {
            setNearbyFocus(static_cast<size_t>(current - gNearbyOrder.begin()));
            return;
        }

        gManualFocusLock = false;
        gManualFocusTile = -1;
        size_t preferred = gNearbyOrder.front();
        if (current != gNearbyOrder.end() && *current != preferred) {
            preferred = stickInteractRank(candidates, aimX, aimY, gFocusedId).front();
        }
        auto chosen = std::find(gNearbyOrder.begin(), gNearbyOrder.end(), preferred);
        setNearbyFocus(static_cast<size_t>(chosen - gNearbyOrder.begin()));
    }

    Object* revalidateNearbyFocus()
    {
        std::uintptr_t selected = gFocusedId;
        updateNearbyInteractables();
        return selected != 0 && selected == gFocusedId ? gFocusedObject : nullptr;
    }

    float cameraFollowFraction(float seconds)
    {
        return 1.0f - std::exp(-kCameraFollowRate * seconds);
    }

    void panTowardWorldPoint(int worldX, int worldY, float fraction, float deadZoneFraction)
    {
        if (!worldViewIsEnabled() || fraction <= 0.0f) {
            return;
        }

        int viewCenterX = 0;
        int viewCenterY = 0;
        worldViewGetViewCenter(&viewCenterX, &viewCenterY);

        int visW = 0;
        int visH = 0;
        worldViewGetVisibleSize(&visW, &visH);

        float dx = static_cast<float>(worldX - viewCenterX);
        float dy = static_cast<float>(worldY - viewCenterY);
        float deadX = visW * deadZoneFraction;
        float deadY = visH * deadZoneFraction;

        float excessX = 0.0f;
        if (dx > deadX) {
            excessX = dx - deadX;
        } else if (dx < -deadX) {
            excessX = dx + deadX;
        }

        float excessY = 0.0f;
        if (dy > deadY) {
            excessY = dy - deadY;
        } else if (dy < -deadY) {
            excessY = dy + deadY;
        }

        if (excessX == 0.0f && excessY == 0.0f) {
            return;
        }

        float zoom = worldViewGetZoom();
        // Positive worldViewPanBy moves content right (view moves left), so negate.
        worldViewPanBy(-excessX * fraction * zoom, -excessY * fraction * zoom);
    }

    void panRightStick(float rightX, float rightY, float seconds)
    {
        if (rightX == 0.0f && rightY == 0.0f) {
            return;
        }

        if (gCursorMode) {
            float cursorX = 0.5f;
            float cursorY = 0.5f;
            muiPadCursorGet(&cursorX, &cursorY);
            muiPadSetCursor(true, cursorX, cursorY);

            float cursorSpeed = kCursorScreensPerSecond * seconds * settings.touch.cursor_speed / 100.0f;
            float moveX = rightX * std::fabs(rightX) * cursorSpeed;
            float moveY = rightY * std::fabs(rightY) * cursorSpeed * screenGetWidth() / std::max(screenGetHeight(), 1);
            muiPadCursorMove(moveX, moveY);
            muiPadCursorGet(&cursorX, &cursorY);

            constexpr float kEdge = 0.04f;
            float edgeSpeed = screenGetWidth() * kRightPanScreensPerSecond * 0.6f * seconds;
            float panX = 0.0f;
            float panY = 0.0f;
            if (cursorX < kEdge && rightX < 0.0f) {
                panX = -rightX * edgeSpeed;
            } else if (cursorX > 1.0f - kEdge && rightX > 0.0f) {
                panX = -rightX * edgeSpeed;
            }
            if (cursorY < kEdge && rightY < 0.0f) {
                panY = -rightY * edgeSpeed;
            } else if (cursorY > 1.0f - kEdge && rightY > 0.0f) {
                panY = -rightY * edgeSpeed;
            }
            if (panX != 0.0f || panY != 0.0f) {
                gCameraFollowPaused = true;
                worldViewPanBy(panX, panY);
            }
            return;
        }

        // Free camera pan pauses follow until the player steers or recenters.
        gCameraFollowPaused = true;
        float speed = screenGetWidth() * kRightPanScreensPerSecond * seconds;
        worldViewPanBy(-rightX * speed, -rightY * speed);
    }

    int combatCursorTile()
    {
        Object* target = mapHintsGetAttackTarget();
        if (target != nullptr) {
            if (objectExistsOnElevation(target) && isTargetableCombatCritter(target)) {
                return target->tile;
            }
            touchControlsClearCombatSelection();
        }
        int tile = mapHintsGetMoveTile();
        return tileIsValid(tile) ? tile : -1;
    }

    void applyCombatCursorTile(int tile)
    {
        Object* enemy = hostileEnemyAtTile(tile);
        if (enemy != nullptr) {
            touchControlsSetCombatAttackTarget(enemy);
        } else if (tile != gDude->tile) {
            touchControlsSetCombatMoveTile(tile);
        } else {
            touchControlsClearCombatSelection();
        }
    }

    void tickCombat(float leftX, float leftY, float seconds)
    {
        if (gCursorMode || _combat_whose_turn() != gDude) {
            return;
        }

        int cursorTile = combatCursorTile();
        auto heading = stickSteeringEvaluate(leftX, leftY, true, &gCombatSteering);
        if (std::hypot(leftX, leftY) < kCombatStepThreshold) {
            gCombatStickHeld = false;
            gCombatSteering.reset();
        } else {
            const unsigned int now = uiTicks();
            if (!gCombatStickHeld || now - gCombatLastStepMs >= gCombatStepDelayMs) {
                gCombatStepDelayMs = gCombatStickHeld ? kCombatStepRepeatMs : kCombatStepFirstMs;
                gCombatStickHeld = true;
                gCombatLastStepMs = now;
                int from = tileIsValid(cursorTile) ? cursorTile : gDude->tile;
                int rotation = stickSteeringDiscreteRotation(from, heading.dirX, heading.dirY,
                    &gCombatSteering.crossTrackError, neighborHex);
                if (rotation != -1) {
                    gCameraFollowPaused = false;
                    applyCombatCursorTile(neighborHex(from, rotation));
                    cursorTile = combatCursorTile();
                }
            }
        }

        if (settings.touch.stick_camera_follow && !gCameraFollowPaused && tileIsValid(cursorTile)) {
            int wx, wy;
            if (tileToScreenXY(cursorTile, &wx, &wy) == 0) {
                panTowardWorldPoint(wx + 16, wy + 8, cameraFollowFraction(seconds), 0.18f);
            }
        }
    }

} // namespace

bool stickMoveIsEnabled()
{
    return settings.touch.left_stick_mode == 1;
}

bool stickMoveCursorModeActive()
{
    return stickMoveIsEnabled() && gCursorMode;
}

void stickMoveToggleCursorMode()
{
    if (!stickMoveIsEnabled() || !gameMouseIsMapInputEnabled()) {
        return;
    }

    gCursorMode = !gCursorMode;
    clearNearbyFocus();
    gCombatStickHeld = false;
    gCombatSteering.reset();
    touchControlsClearCombatSelection();
    float x, y;
    muiPadCursorGet(&x, &y);
    muiPadSetCursor(gCursorMode, x, y);
    muiPadTouch();
}

void stickMoveRecenterCamera()
{
    if (!stickMoveIsEnabled() || gDude == nullptr || !gameMouseIsMapInputEnabled()) {
        return;
    }
    gCameraFollowPaused = false;
    const int cursorTile = isInCombat() && !gCursorMode ? combatCursorTile() : -1;
    int worldX, worldY;
    if (tileToScreenXY(tileIsValid(cursorTile) ? cursorTile : gDude->tile, &worldX, &worldY) == 0) {
        // Use the same map bounds and sub-tile movement as stick panning.
        panTowardWorldPoint(worldX + 16, worldY + 8, 1.0f, 0.0f);
    }
}

void stickMoveSuspend()
{
    animationCancelDudeSteering();
    gSteeringState.reset();
    gMapHeadingOctant = -1;
    gCombatStickHeld = false;
    gCombatSteering.reset();
    clearNearbyFocus();
}

void stickMoveReset()
{
    stickMoveSuspend();
    touchControlsRadialMenuCancel();
    touchControlsClearCombatSelection();
    gWasInCombat = false;
    gLastElevation = -1;
    gCameraFollowPaused = false;
    gCursorMode = false;
    float x, y;
    muiPadCursorGet(&x, &y);
    muiPadSetCursor(false, x, y);
}

void stickMoveOnHexStep(int rotation)
{
    // Record each committed hex, including when the animator catches up
    // across multiple hexes before the next sample of the left stick.
    if (gSteeringState.hasHeading) {
        stickSteeringRecordStep(rotation, gSteeringState.lastDirX, gSteeringState.lastDirY, &gSteeringState);
    }
}

void stickMoveTick(float leftX, float leftY, float rightX, float rightY, float seconds)
{
    if (!stickMoveIsEnabled() || gDude == nullptr || !tileIsValid(gDude->tile) || !gameMouseIsMapInputEnabled()) {
        stickMoveSuspend();
        return;
    }

    if (touchControlsIsRadialMenuOpen()) {
        stickMoveSuspend();
        touchControlsRadialMenuHighlightByStick(leftX, leftY);
        return;
    }

    // Elevation changes and combat transitions invalidate cursor and path
    // state, even if the input loop didn't observe a disabled map frame.
    bool inCombat = isInCombat();
    if (gLastElevation != gDude->elevation || gWasInCombat != inCombat) {
        stickMoveSuspend();
        touchControlsClearCombatSelection();
        gLastElevation = gDude->elevation;
        gWasInCombat = inCombat;
        gCameraFollowPaused = false;
    }

    if (inCombat) {
        tickCombat(leftX, leftY, (rightX == 0.0f && rightY == 0.0f) ? seconds : 0.0f);
        panRightStick(rightX, rightY, seconds);
        return;
    }

    StickInput input = stickSteeringEvaluate(leftX, leftY, false, &gSteeringState);
    if (input.active) {
        gCameraFollowPaused = false;
        int anchorTile = gDude->tile;
        int currentRotation = -1;
        bool inFlight = animationDudeSteeringStep(&anchorTile, &currentRotation);
        StickSteeringState planningState = gSteeringState;
        if (inFlight) {
            // The path starts after this committed hex. Include its lateral
            // offset so replanning each frame keeps the intended ray.
            stickSteeringRecordStep(currentRotation, input.dirX, input.dirY, &planningState);
        }

        unsigned char planned[kStickMaxLookahead];
        int count = stickSteeringPlanSteps(
            anchorTile, input.dirX, input.dirY, kStickMaxLookahead - 1,
            planningState, neighborHex, animationDudeCanStep, planned);
        if (count == 0 || !animationSteerDude(planned, count, input.run)) {
            animationStopDudeAtNextHex();
        }
    } else {
        animationStopDudeAtNextHex();
    }

    if (rightX == 0.0f && rightY == 0.0f && settings.touch.stick_camera_follow && !gCameraFollowPaused && !gCursorMode) {
        int dudeWorldX, dudeWorldY;
        if (tileToScreenXY(gDude->tile, &dudeWorldX, &dudeWorldY) == 0) {
            panTowardWorldPoint(dudeWorldX + 16 + gDude->x, dudeWorldY + 8 + gDude->y, cameraFollowFraction(seconds), kCameraDeadZoneFraction);
        }
    }
    panRightStick(rightX, rightY, seconds);
    updateNearbyInteractables();
}

bool stickMoveHandlePrimary()
{
    if (!stickMoveIsEnabled()) {
        return false;
    }
    if (touchControlsIsRadialMenuOpen()) {
        touchControlsRadialMenuConfirm();
        return true;
    }
    if (gCursorMode) {
        return false;
    }
    if (gDude == nullptr || !gameMouseIsMapInputEnabled()) {
        return true;
    }

    if (touchControlsIsTargetModeArmed()) {
        Object* target = nullptr;
        if (isInCombat()) {
            combatCursorTile();
            target = mapHintsGetAttackTarget();
        } else {
            target = revalidateNearbyFocus();
            animationCancelDudeSteering();
        }
        touchControlsApplyArmedTarget(target);
        return true;
    }

    if (isInCombat()) {
        if (_combat_whose_turn() != gDude) {
            return true;
        }
        int tile = combatCursorTile();
        if (Object* target = mapHintsGetAttackTarget(); target != nullptr) {
            // Keep the selection if the engine rejects the shot (range, AP,
            // line of fire, or a canceled called-shot dialog).
            playerAttack(target);
        } else if (tileIsValid(tile) && tile != gDude->tile) {
            int cost = playerGetMoveCost(tile);
            if (cost >= 0 && cost <= gDude->data.critter.combat.ap && playerMoveTo(tile, false) == 0) {
                touchControlsClearCombatSelection();
            }
        }
        return true;
    }

    if (Object* target = revalidateNearbyFocus(); target != nullptr) {
        animationCancelDudeSteering();
        mapHintsSetInteraction(target);
        playerPrimaryAction(target);
    }
    return true;
}

bool stickMoveHandleContext()
{
    if (!stickMoveIsEnabled()) {
        return false;
    }
    if (touchControlsIsRadialMenuOpen()) {
        touchControlsRadialMenuConfirm();
        return true;
    }
    if (gCursorMode) {
        return false;
    }
    if (gDude == nullptr || !gameMouseIsMapInputEnabled()) {
        return true;
    }

    if (isInCombat()) {
        combatCursorTile();
        if (_combat_whose_turn() == gDude) {
            touchControlsOpenRadialMenuForObject(mapHintsGetAttackTarget());
        }
    } else if (Object* target = revalidateNearbyFocus(); target != nullptr) {
        animationCancelDudeSteering();
        touchControlsOpenRadialMenuForObject(target);
    }
    return true;
}

bool stickMoveHandleBack()
{
    if (!stickMoveIsEnabled()) {
        return false;
    }
    if (touchControlsIsRadialMenuOpen()) {
        touchControlsRadialMenuCancel();
        return true;
    }
    if (gCursorMode) {
        stickMoveToggleCursorMode();
        return true;
    }
    if (touchControlsIsTargetModeArmed()) {
        touchControlsCancelArmedTarget();
        return true;
    }
    if (isInCombat() && (mapHintsGetMoveTile() != -1 || mapHintsGetAttackTarget() != nullptr)) {
        touchControlsClearCombatSelection();
        return true;
    }
    return false;
}

bool stickMoveHandleCycle(int delta)
{
    if (!stickMoveIsEnabled()) {
        return false;
    }
    if (touchControlsIsRadialMenuOpen()) {
        touchControlsRadialMenuStep(delta);
        return true;
    }
    if (gCursorMode || gDude == nullptr || !gameMouseIsMapInputEnabled()) {
        return false;
    }

    if (isInCombat()) {
        if (_combat_whose_turn() != gDude) {
            return false;
        }
        auto enemies = visibleCombatEnemies();
        if (enemies.empty()) {
            return false;
        }
        std::vector<std::uintptr_t> ids;
        ids.reserve(enemies.size());
        for (Object* enemy : enemies) {
            ids.push_back(reinterpret_cast<std::uintptr_t>(enemy));
        }
        auto current = reinterpret_cast<std::uintptr_t>(mapHintsGetAttackTarget());
        auto next = stickInteractCycle(ids, current, delta);
        touchControlsSetCombatAttackTarget(reinterpret_cast<Object*>(next));
        gCameraFollowPaused = false;
        return true;
    }

    updateNearbyInteractables();
    if (gNearbyOrder.size() <= 1) {
        return false;
    }
    std::vector<std::uintptr_t> ids;
    ids.reserve(gNearbyOrder.size());
    for (size_t index : gNearbyOrder) {
        ids.push_back(gNearbyTargets[index].candidate.id);
    }

    auto next = stickInteractCycle(ids, gFocusedId, delta);
    auto it = std::find(ids.begin(), ids.end(), next);
    gManualFocusLock = true;
    gManualFocusTile = gDude->tile;
    setNearbyFocus(static_cast<size_t>(it - ids.begin()));
    return true;
}

bool stickMoveHandleRadialDpad(int delta)
{
    if (!stickMoveIsEnabled() || !touchControlsIsRadialMenuOpen()) {
        return false;
    }
    touchControlsRadialMenuStep(delta);
    return true;
}

bool stickMoveMapHeading(float* outX, float* outY)
{
    if (!stickMoveIsEnabled() || isInCombat() || !gSteeringState.hasHeading) {
        gMapHeadingOctant = -1;
        return false;
    }
    int anchorTile = -1;
    int currentRotation = -1;
    if (!animationDudeSteeringStep(&anchorTile, &currentRotation)) {
        gMapHeadingOctant = -1;
        return false;
    }

    return stickSteeringMapHeading(
        gSteeringState.lastDirX,
        gSteeringState.lastDirY,
        &gMapHeadingOctant,
        outX,
        outY);
}

int stickMoveCombatCursorTile()
{
    return isInCombat() && gDude != nullptr ? combatCursorTile() : -1;
}

Object* stickMoveFocusedInteractable()
{
    return gFocusedObject;
}

} // namespace fallout
