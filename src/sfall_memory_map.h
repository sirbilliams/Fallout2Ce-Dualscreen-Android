#ifndef FALLOUT_SFALL_MEMORY_MAP_H_
#define FALLOUT_SFALL_MEMORY_MAP_H_

namespace fallout {

// sfall's raw memory opcodes (read_*, write_*, call_offset_*) take Fallout 2
// 1.02d addresses. CE has no such address space, so only the addresses mods
// are known to use are supported, each mapped to the engine state or
// function it names there. The scanner also checks AllowUnsafeScripting
// for mapped writes and calls.
enum class SfallMemory {
    None,
    // 0x56D38C combat_highlight (byte): the combat target highlight.
    TargetHighlight,
    // 0x59E96C curr_stack (int): how many bags deep the player's side is.
    InventoryBagDepth,
    // 0x59E948 target_curr_stack (int): the same for the other side.
    TargetBagDepth,
    // 0x59E95C i_fid (int): the art of the inventory's player portrait.
    InventoryDudeFid,
    // 0x5190F8 curr_rot (int): that portrait's rotation.
    InventoryDudeRotation,
    // 0x476394 container_exit(keyCode, inventoryWindowType).
    ContainerExit,
    // 0x470650 display_body(fid, inventoryWindowType).
    DisplayBody,
};

// What [address] is for [opcode] (0x8156 read_byte ... 0x81DB
// call_offset_r4, 0x821B write_string): None unless that access, with that
// size or argument count, is supported there.
SfallMemory sfallMemoryLookup(int opcode, int address);

// Whether sfall runs [opcode] only with AllowUnsafeScripting on: writes and
// calls do, reads don't.
bool sfallMemoryNeedsUnsafe(int opcode);

} // namespace fallout

#endif /* FALLOUT_SFALL_MEMORY_MAP_H_ */
