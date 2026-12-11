#ifndef FALLOUT_SFALL_STUBS_H_
#define FALLOUT_SFALL_STUBS_H_

namespace fallout {

// sfall opcodes and metarules that are registered but do nothing yet. The
// scanner (--scan-unimplemented) reports scripts using them as gaps.

// [opcode] - the full opcode, e.g. 0x8215.
void sfallMarkOpcodeStub(int opcode);
bool sfallOpcodeIsStub(int opcode);

// Metarule names compare case-insensitively.
void sfallMarkMetaruleStub(const char* name);
bool sfallMetaruleIsStub(const char* name);

} // namespace fallout

#endif /* FALLOUT_SFALL_STUBS_H_ */
