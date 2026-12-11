// sfall's own messages from its Translations.ini (sfall_translate.h): the
// game language's copy in the patches folder first, then TranslationsINI.

#include <stdio.h>
#include <stdlib.h>

#include <set>
#include <string>
#include <vector>

#include "sfall_translate.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

namespace {

std::set<std::string> gFiles;

bool exists(const char* path)
{
    return gFiles.count(path) != 0;
}

} // namespace

int main()
{
    // Nothing for the language: TranslationsINI as set.
    gFiles.clear();
    CHECK(sfallTranslationPath(".\\Translations.ini", "data", "english", exists) == ".\\Translations.ini");
    CHECK(sfallTranslationPath("sfall\\Translations.ini", "data", "german", exists) == "sfall\\Translations.ini");

    // The language's copy, the setting's leading ".\" and "/" dropped.
    gFiles = { "data\\text\\german\\Translations.ini" };
    CHECK(sfallTranslationPath(".\\Translations.ini", "data", "german", exists) == "data\\text\\german\\Translations.ini");
    gFiles = { "patches\\text\\french\\sfall\\tr.ini" };
    CHECK(sfallTranslationPath("./sfall\\tr.ini", "patches", "french", exists) == "patches\\text\\french\\sfall\\tr.ini");

    // A list: split at the delimiter, spaces around each item dropped.
    std::vector<std::string> list = sfallTranslateSplit("I'll take care of it.| Okay, I got it. ", '|');
    CHECK(list.size() == 2);
    CHECK(list[0] == "I'll take care of it.");
    CHECK(list[1] == "Okay, I got it.");
    CHECK(sfallTranslateSplit("One", '|').size() == 1);
    CHECK(sfallTranslateSplit("", '|').empty());

    printf("sfall_translate_test: ok\n");
    return EXIT_SUCCESS;
}
