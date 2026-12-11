#ifndef FALLOUT_SFALL_MEMORY_H_
#define FALLOUT_SFALL_MEMORY_H_

namespace fallout {

// sfall's raw memory opcodes at the Fallout 2 1.02d addresses
// sfall_memory_map.h supports, on the engine state each one names. Each
// returns false when the address isn't supported for [opcode]. As sfall,
// writes and calls do nothing unless AllowUnsafeScripting is on.

// read_byte, read_short, read_int.
bool sfallMemoryRead(int opcode, int address, int* value);

// write_byte, write_short, write_int.
bool sfallMemoryWrite(int opcode, int address, int value);

// call_offset_v0..r4: [args] as many as the opcode takes; [result] 0 for
// the supported functions, which return nothing.
bool sfallMemoryCall(int opcode, int address, const int* args, int* result);

} // namespace fallout

#endif /* FALLOUT_SFALL_MEMORY_H_ */
