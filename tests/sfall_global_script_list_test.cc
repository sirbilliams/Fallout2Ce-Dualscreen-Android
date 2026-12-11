// The global scripts sfall 4.4.8 runs for [Scripts] GlobalScriptPaths
// (sfall_global_script_list.h).

#include <stdio.h>
#include <stdlib.h>

#include <map>
#include <string>
#include <vector>

#include "sfall_global_script_list.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

std::map<std::string, std::vector<std::string>> gFiles;

std::vector<std::string> list(const std::string& mask)
{
    auto it = gFiles.find(mask);
    return it != gFiles.end() ? it->second : std::vector<std::string> {};
}

bool isGameScript(const std::string& name)
{
    return name == "glgame";
}

void defaultPath()
{
    gFiles = { { "scripts\\gl*.int", { "gl_b.int", "GL_A.INT", "glgame.int" } } };
    std::vector<std::string> paths = sfallGlobalScriptList("", list, isGameScript);
    // Sorted by name, lower case; the game's own scripts left out.
    CHECK(paths.size() == 2);
    CHECK(paths[0] == "scripts\\gl_a.int");
    CHECK(paths[1] == "scripts\\gl_b.int");
}

void severalPaths()
{
    gFiles = {
        { "scripts\\gl*.int", { "gl_b.int" } },
        { "scripts\\sfall\\gl*.int", { "gl_a.int", "gl_b.int", "glgame.int", "notgl.int", "gl_c.intx" } },
    };
    std::vector<std::string> paths = sfallGlobalScriptList("scripts\\gl*.int, Scripts\\Sfall\\gl*.int", list, isGameScript);
    // The first path's gl_b wins; a game script's name counts only in
    // scripts\ itself; names not starting with "gl" and odd extensions are
    // skipped.
    CHECK(paths.size() == 3);
    CHECK(paths[0] == "scripts\\sfall\\gl_a.int");
    CHECK(paths[1] == "scripts\\gl_b.int");
    CHECK(paths[2] == "scripts\\sfall\\glgame.int");
}

} // namespace

int main()
{
    defaultPath();
    severalPaths();
    printf("sfall_global_script_list_test: ok\n");
    return EXIT_SUCCESS;
}
