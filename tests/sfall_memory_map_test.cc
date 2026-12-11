// The Fallout 2 1.02d addresses sfall's raw memory opcodes are supported at
// (sfall_memory_map.h).

#include <stdio.h>
#include <stdlib.h>

#include "sfall_memory_map.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

const int kReadByte = 0x8156;
const int kReadShort = 0x8157;
const int kReadInt = 0x8158;
const int kWriteByte = 0x81CF;
const int kWriteInt = 0x81D1;
const int kCallV1 = 0x81D3;
const int kCallV2 = 0x81D4;
const int kCallR2 = 0x81D9;

} // namespace

int main()
{
    // gl_partycontrol: the combat target highlight, a byte.
    CHECK(sfallMemoryLookup(kReadByte, 0x56D38C) == SfallMemory::TargetHighlight);
    CHECK(sfallMemoryLookup(kReadInt, 0x56D38C) == SfallMemory::None);

    // InventoryFilter: how deep into bags each side of the inventory is.
    CHECK(sfallMemoryLookup(kReadInt, 0x59E96C) == SfallMemory::InventoryBagDepth);
    CHECK(sfallMemoryLookup(kReadInt, 0x59E948) == SfallMemory::TargetBagDepth);
    CHECK(sfallMemoryLookup(kReadShort, 0x59E96C) == SfallMemory::None);
    CHECK(sfallMemoryLookup(kWriteInt, 0x59E96C) == SfallMemory::None);

    // The player portrait's art and rotation: written, and read back.
    CHECK(sfallMemoryLookup(kWriteInt, 0x59E95C) == SfallMemory::InventoryDudeFid);
    CHECK(sfallMemoryLookup(kReadInt, 0x59E95C) == SfallMemory::InventoryDudeFid);
    CHECK(sfallMemoryLookup(kWriteInt, 0x5190F8) == SfallMemory::InventoryDudeRotation);
    CHECK(sfallMemoryLookup(kWriteByte, 0x5190F8) == SfallMemory::None);

    // Engine functions, called with their own argument count only.
    CHECK(sfallMemoryLookup(kCallV2, 0x476394) == SfallMemory::ContainerExit);
    CHECK(sfallMemoryLookup(kCallV2, 0x470650) == SfallMemory::DisplayBody);
    CHECK(sfallMemoryLookup(kCallR2, 0x470650) == SfallMemory::DisplayBody);
    CHECK(sfallMemoryLookup(kCallV1, 0x470650) == SfallMemory::None);

    // Anything else: not supported.
    CHECK(sfallMemoryLookup(kReadInt, 0x12345678) == SfallMemory::None);
    CHECK(sfallMemoryLookup(0x8000, 0x59E96C) == SfallMemory::None);

    // Writes and calls need AllowUnsafeScripting, as in sfall; reads don't.
    CHECK(!sfallMemoryNeedsUnsafe(kReadInt));
    CHECK(sfallMemoryNeedsUnsafe(kWriteInt));
    CHECK(sfallMemoryNeedsUnsafe(kCallV2));

    printf("sfall_memory_map_test: ok\n");
    return EXIT_SUCCESS;
}
