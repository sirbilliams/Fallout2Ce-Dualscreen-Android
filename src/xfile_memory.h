#ifndef FALLOUT_XFILE_MEMORY_H_
#define FALLOUT_XFILE_MEMORY_H_

#include <stddef.h>

#include <memory>
#include <vector>

namespace fallout {

// A read-only file held in memory (sfall's virtual files), read the way
// stdio reads a file. The bytes are shared: later writes by scripts show
// through.
struct XMemoryFile {
    std::shared_ptr<std::vector<unsigned char>> data;
    long pos = 0;
    bool eof = false;
};

size_t xmemRead(XMemoryFile* file, void* ptr, size_t size, size_t count);
int xmemReadChar(XMemoryFile* file);
char* xmemReadString(XMemoryFile* file, char* string, int size);
int xmemSeek(XMemoryFile* file, long offset, int origin);
long xmemTell(XMemoryFile* file);
int xmemEof(XMemoryFile* file);
long xmemSize(XMemoryFile* file);

} // namespace fallout

#endif /* FALLOUT_XFILE_MEMORY_H_ */
