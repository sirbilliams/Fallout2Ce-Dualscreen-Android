#ifndef FALLOUT_SFALL_VFS_H_
#define FALLOUT_SFALL_VFS_H_

#include <stddef.h>

#include <memory>
#include <vector>

namespace fallout {

// sfall's virtual files (the fs_* opcodes): files in memory, made or copied
// by scripts, that the game reads instead of the real ones when
// `ddraw.ini [Misc] UseFileSystemOverride` is on (sfall_filesystem.h).
// A file is its bytes, a name and a read/write position; ids are slots, a
// deleted one is taken by the next file. Shorts and ints are big-endian, as
// in the game's files.

constexpr int kSfallVfsMaxSize = 0xA00000;
constexpr size_t kSfallVfsMaxPayload = 64 * 1024 * 1024;
constexpr size_t kSfallVfsMaxRecords = 8192;
constexpr size_t kSfallVfsMaxSidecarSize = kSfallVfsMaxPayload + kSfallVfsMaxRecords * 400 + 9;

// A new file of [size] zero bytes: its id, -1 when too large.
int sfallVfsCreate(const char* name, int size);
// A file holding [data] (fs_copy): the id of the one named [name] when there
// is one already.
int sfallVfsAdd(const char* name, const unsigned char* data, int size, const char* source = nullptr);
const char* sfallVfsSource(int id);
// Old saves contained only file bytes. A script replaying fs_copy can supply
// the missing source without changing the bytes or the current position.
bool sfallVfsRestoreSource(int id, const char* source);
// Names use normalized paths relative to the game data; -1 when missing.
int sfallVfsFind(const char* name);
bool sfallVfsDelete(int id);
void sfallVfsReset();
// No files at all.
bool sfallVfsEmpty();

int sfallVfsSize(int id);
int sfallVfsPos(int id);
// Positions past the end are ignored.
void sfallVfsSeek(int id, int pos);
// A new size (the start kept, position back to 0), or -1: kept in saves.
void sfallVfsResize(int id, int size);

// Writes and reads at the position; nothing past the end (reads give 0).
void sfallVfsWriteByte(int id, int value);
void sfallVfsWriteShort(int id, int value);
void sfallVfsWriteInt(int id, int value);
// [terminator] - the text's 0 too (fs_write_string; fs_write_bstring without).
void sfallVfsWriteString(int id, const char* text, bool terminator);
int sfallVfsReadByte(int id);
int sfallVfsReadShort(int id);
int sfallVfsReadInt(int id);

// The bytes of the file named [name] for the game to read (later writes by
// scripts show through); nullptr when there is none.
std::shared_ptr<std::vector<unsigned char>> sfallVfsData(const char* name);

// The files kept in saves, as sfall's sfallfs.sav: count, then per file its
// length, name (128 bytes), position and bytes (little-endian numbers).
// A versioned trailer holds CE's alias sources after the last native file.
std::vector<unsigned char> sfallVfsSerialize();
// Adds the files of [data] (from sfallfs.sav); false, adding none, when it is
// damaged.
bool sfallVfsDeserialize(const unsigned char* data, size_t size);

} // namespace fallout

#endif /* FALLOUT_SFALL_VFS_H_ */
