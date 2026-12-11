#ifndef RANDOM_H
#define RANDOM_H

#include "db.h"

namespace fallout {

typedef enum Roll {
    ROLL_CRITICAL_FAILURE,
    ROLL_FAILURE,
    ROLL_SUCCESS,
    ROLL_CRITICAL_SUCCESS,
} Roll;

void randomInit();
void randomReset();
void randomExit();
int randomSave(File* stream);
int randomLoad(File* stream);
// SFALL: HOOK_ROLLCHECK's event types (arg0): which roll it is.
enum RollCheckEvent {
    ROLL_CHECK_EVENT_NONE = 0,
    // A single attack's hit, or a burst's.
    ROLL_CHECK_EVENT_ATTACK = 1,
    // Each bullet of a burst at the main target.
    ROLL_CHECK_EVENT_BURST_BULLET = 2,
    // A skill check (scripts' roll_vs_skill and skill_success too).
    ROLL_CHECK_EVENT_SKILL = 3,
    ROLL_CHECK_EVENT_REPAIR = 4,
    ROLL_CHECK_EVENT_DOCTOR = 5,
    ROLL_CHECK_EVENT_STEAL = 6,
    // The target catching a thief (a failure is the steal's success).
    ROLL_CHECK_EVENT_STEAL_CAUGHT = 7,
};

// [event]: the roll for HOOK_ROLLCHECK (none - no hook).
int randomRoll(int difficulty, int criticalSuccessModifier, int* howMuchPtr, RollCheckEvent event = ROLL_CHECK_EVENT_NONE);
int randomBetween(int min, int max);
void randomSeedPrerandom(int seed);

} // namespace fallout

#endif /* RANDOM_H */
