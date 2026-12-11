#ifndef SFALL_FILESYSTEM_H
#define SFALL_FILESYSTEM_H

#include <stddef.h>

#include <memory>
#include <vector>

namespace fallout {

// sfall's virtual files as the game sees them (the store is sfall_vfs.h).

// ddraw.ini [Misc] UseFileSystemOverride: the game reads virtual files
// instead of the real ones.
bool sfallFileSystemOverride();

int sfallFileSystemCreate(const char* path, int size);
// A virtual copy of [source] (any file the game can open) named [path].
int sfallFileSystemCopy(const char* path, const char* source);
int sfallFileSystemFind(const char* path);
void sfallFileSystemDelete(int id);
void sfallFileSystemReset();

// Without the override: the file a copy's name stands for (the port's
// earlier fs_copy behaviour).
bool sfallFileSystemResolveAlias(const char* path, char* resolvedPath, size_t resolvedPathSize);
// With the override: the bytes of the virtual file named [path], nullptr
// when there is none.
std::shared_ptr<std::vector<unsigned char>> sfallFileSystemOpen(const char* path);

// sfallfs.sav in a save slot: the files scripts keep in saves (fs_resize -1).
bool sfallFileSystemSave(const char* path);
// Adds the slot's files (none when there is no sfallfs.sav). Right after the
// game's reset, before the save's own data, as sfall loads it.
void sfallFileSystemLoad(const char* path);

} // namespace fallout

#endif // SFALL_FILESYSTEM_H
