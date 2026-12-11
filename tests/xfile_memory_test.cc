// The game reading a file held in memory (xfile_memory.h): stdio semantics.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xfile_memory.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

XMemoryFile fileOf(const char* text)
{
    XMemoryFile file;
    file.data = std::make_shared<std::vector<unsigned char>>(text, text + strlen(text));
    return file;
}

void readsElements()
{
    XMemoryFile file = fileOf("abcdefg");
    char buffer[8] = { 0 };
    CHECK(xmemRead(&file, buffer, 2, 2) == 2);
    CHECK(memcmp(buffer, "abcd", 4) == 0);
    CHECK(xmemTell(&file) == 4);
    CHECK(!xmemEof(&file));
    // 3 bytes left: one whole element of 2, the odd byte is consumed.
    CHECK(xmemRead(&file, buffer, 2, 2) == 1);
    CHECK(xmemTell(&file) == 7);
    CHECK(xmemEof(&file));
    CHECK(xmemSize(&file) == 7);
}

void seeks()
{
    XMemoryFile file = fileOf("0123456789");
    CHECK(xmemSeek(&file, 3, SEEK_SET) == 0);
    CHECK(xmemReadChar(&file) == '3');
    CHECK(xmemSeek(&file, 2, SEEK_CUR) == 0);
    CHECK(xmemReadChar(&file) == '6');
    CHECK(xmemSeek(&file, -1, SEEK_END) == 0);
    CHECK(xmemReadChar(&file) == '9');
    CHECK(xmemReadChar(&file) == EOF);
    CHECK(xmemEof(&file));
    CHECK(xmemSeek(&file, 0, SEEK_SET) == 0);
    CHECK(!xmemEof(&file)); // a seek clears end of file
    CHECK(xmemSeek(&file, -1, SEEK_SET) != 0);
    CHECK(xmemTell(&file) == 0);
}

void readsLines()
{
    XMemoryFile file = fileOf("one\ntwo");
    char line[16];
    CHECK(xmemReadString(&file, line, sizeof(line)) == line);
    CHECK(strcmp(line, "one\n") == 0);
    CHECK(xmemReadString(&file, line, 3) == line); // size counts the 0
    CHECK(strcmp(line, "tw") == 0);
    CHECK(xmemReadString(&file, line, sizeof(line)) == line);
    CHECK(strcmp(line, "o") == 0);
    CHECK(xmemReadString(&file, line, sizeof(line)) == nullptr);
}

void seesLaterWrites()
{
    // A script writing the file after the game opened it: the game sees it.
    XMemoryFile file = fileOf("ab");
    (*file.data)[1] = 'z';
    CHECK(xmemSeek(&file, 1, SEEK_SET) == 0);
    CHECK(xmemReadChar(&file) == 'z');
}

} // namespace

int main()
{
    readsElements();
    seeks();
    readsLines();
    seesLaterWrites();
    printf("xfile_memory_test: ok\n");
    return EXIT_SUCCESS;
}
