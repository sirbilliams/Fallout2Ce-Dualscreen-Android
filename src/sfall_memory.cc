#include "sfall_memory.h"

#include "combat.h"
#include "inventory.h"
#include "sfall_config.h"
#include "sfall_memory_map.h"

namespace fallout {

// SFALL: AllowUnsafeScripting.
static bool sfallUnsafeScriptingAllowed()
{
    return sfallConfigInt("Debugging", "AllowUnsafeScripting", 0) != 0;
}

bool sfallMemoryRead(int opcode, int address, int* value)
{
    switch (sfallMemoryLookup(opcode, address)) {
    case SfallMemory::TargetHighlight:
        *value = combatGetTargetHighlight();
        return true;
    case SfallMemory::InventoryBagDepth:
        *value = inventoryBagDepth();
        return true;
    case SfallMemory::TargetBagDepth:
        *value = inventoryTargetBagDepth();
        return true;
    case SfallMemory::InventoryDudeFid:
        *value = inventoryGetBodyFid();
        return true;
    case SfallMemory::InventoryDudeRotation:
        *value = inventoryGetBodyRotation();
        return true;
    default:
        *value = 0;
        return false;
    }
}

bool sfallMemoryWrite(int opcode, int address, int value)
{
    const SfallMemory what = sfallMemoryLookup(opcode, address);
    if (what == SfallMemory::None) {
        return false;
    }

    if (!sfallUnsafeScriptingAllowed()) {
        return true;
    }

    switch (what) {
    case SfallMemory::InventoryDudeFid:
        inventorySetBodyFid(value);
        return true;
    case SfallMemory::InventoryDudeRotation:
        inventorySetBodyRotation(value);
        return true;
    default:
        return false;
    }
}

bool sfallMemoryCall(int opcode, int address, const int* args, int* result)
{
    *result = 0;

    const SfallMemory what = sfallMemoryLookup(opcode, address);
    if (what == SfallMemory::None) {
        return false;
    }

    if (!sfallUnsafeScriptingAllowed() || !inventoryTransactionActive()) {
        return true;
    }

    switch (what) {
    case SfallMemory::ContainerExit:
        inventoryContainerExit(args[0], args[1]);
        return true;
    case SfallMemory::DisplayBody:
        inventoryDisplayBody(args[0], args[1]);
        return true;
    default:
        return false;
    }
}

} // namespace fallout
