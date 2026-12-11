#include "xfile_memory.h"

#include <stdio.h>
#include <string.h>

namespace fallout {

namespace {

    long remaining(XMemoryFile* file)
    {
        long size = xmemSize(file);
        return file->pos < size ? size - file->pos : 0;
    }

} // namespace

size_t xmemRead(XMemoryFile* file, void* ptr, size_t size, size_t count)
{
    if (size == 0 || count == 0) {
        return 0;
    }
    size_t wanted = size * count;
    size_t available = static_cast<size_t>(remaining(file));
    size_t bytes = wanted < available ? wanted : available;
    if (bytes > 0) {
        memcpy(ptr, file->data->data() + file->pos, bytes);
        file->pos += static_cast<long>(bytes);
    }
    if (bytes < wanted) {
        file->eof = true;
    }
    return bytes / size;
}

int xmemReadChar(XMemoryFile* file)
{
    if (remaining(file) == 0) {
        file->eof = true;
        return EOF;
    }
    return (*file->data)[file->pos++];
}

char* xmemReadString(XMemoryFile* file, char* string, int size)
{
    if (size <= 0) {
        return nullptr;
    }
    int length = 0;
    while (length < size - 1) {
        int ch = xmemReadChar(file);
        if (ch == EOF) {
            break;
        }
        string[length++] = static_cast<char>(ch);
        if (ch == '\n') {
            break;
        }
    }
    if (length == 0) {
        return nullptr;
    }
    string[length] = '\0';
    return string;
}

int xmemSeek(XMemoryFile* file, long offset, int origin)
{
    long base;
    switch (origin) {
    case SEEK_SET:
        base = 0;
        break;
    case SEEK_CUR:
        base = file->pos;
        break;
    case SEEK_END:
        base = xmemSize(file);
        break;
    default:
        return -1;
    }
    long pos = base + offset;
    if (pos < 0) {
        return -1;
    }
    // Past the end is allowed, as in stdio; reads there find nothing.
    file->pos = pos;
    file->eof = false;
    return 0;
}

long xmemTell(XMemoryFile* file)
{
    return file->pos;
}

int xmemEof(XMemoryFile* file)
{
    return file->eof ? 1 : 0;
}

long xmemSize(XMemoryFile* file)
{
    return file->data != nullptr ? static_cast<long>(file->data->size()) : 0;
}

} // namespace fallout
