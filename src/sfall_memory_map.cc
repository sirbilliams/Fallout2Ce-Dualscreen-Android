#include "sfall_memory_map.h"

namespace fallout {

namespace {

    enum class Access {
        Read,
        Write,
        Call,
    };

    struct Entry {
        int address;
        SfallMemory what;
        Access access;
        // Bytes read or written; for a call, its argument count.
        int size;
    };

    // Fallout 2 1.02d addresses (CE's source comments name each one).
    constexpr Entry kEntries[] = {
        { 0x56D38C, SfallMemory::TargetHighlight, Access::Read, 1 },
        { 0x59E96C, SfallMemory::InventoryBagDepth, Access::Read, 4 },
        { 0x59E948, SfallMemory::TargetBagDepth, Access::Read, 4 },
        { 0x59E95C, SfallMemory::InventoryDudeFid, Access::Read, 4 },
        { 0x59E95C, SfallMemory::InventoryDudeFid, Access::Write, 4 },
        { 0x5190F8, SfallMemory::InventoryDudeRotation, Access::Read, 4 },
        { 0x5190F8, SfallMemory::InventoryDudeRotation, Access::Write, 4 },
        { 0x476394, SfallMemory::ContainerExit, Access::Call, 2 },
        { 0x470650, SfallMemory::DisplayBody, Access::Call, 2 },
    };

    // The access an opcode makes, and its size or argument count.
    bool describe(int opcode, Access* access, int* size)
    {
        switch (opcode) {
        case 0x8156: // read_byte
            *access = Access::Read;
            *size = 1;
            return true;
        case 0x8157: // read_short
            *access = Access::Read;
            *size = 2;
            return true;
        case 0x8158: // read_int
            *access = Access::Read;
            *size = 4;
            return true;
        case 0x81CF: // write_byte
            *access = Access::Write;
            *size = 1;
            return true;
        case 0x81D0: // write_short
            *access = Access::Write;
            *size = 2;
            return true;
        case 0x81D1: // write_int
            *access = Access::Write;
            *size = 4;
            return true;
        default:
            break;
        }

        // call_offset_v0..v4 (0x81D2..0x81D6), call_offset_r0..r4 (0x81D7..0x81DB).
        if (opcode >= 0x81D2 && opcode <= 0x81DB) {
            *access = Access::Call;
            *size = (opcode - 0x81D2) % 5;
            return true;
        }

        // read_string, write_string: no supported address.
        return false;
    }

} // namespace

SfallMemory sfallMemoryLookup(int opcode, int address)
{
    Access access;
    int size;
    if (!describe(opcode, &access, &size)) {
        return SfallMemory::None;
    }

    for (const Entry& entry : kEntries) {
        if (entry.address == address && entry.access == access && entry.size == size) {
            return entry.what;
        }
    }

    return SfallMemory::None;
}

bool sfallMemoryNeedsUnsafe(int opcode)
{
    Access access;
    int size;
    if (!describe(opcode, &access, &size)) {
        // write_string.
        return opcode == 0x821B;
    }

    return access != Access::Read;
}

} // namespace fallout
