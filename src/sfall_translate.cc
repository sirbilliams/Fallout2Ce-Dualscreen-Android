#include "sfall_translate.h"

namespace fallout {

std::string sfallTranslationPath(const char* configured, const char* patchesPath, const char* language, bool (*exists)(const char* path))
{
    // sfall drops the setting's leading ".", "\" and "/" for the language's
    // copy.
    const char* name = configured;
    while (*name == '\\' || *name == '/' || *name == '.') {
        name++;
    }

    std::string languagePath = std::string(patchesPath) + "\\text\\" + language + "\\" + name;
    if (exists(languagePath.c_str())) {
        return languagePath;
    }
    return configured;
}

std::vector<std::string> sfallTranslateSplit(const std::string& text, char delimiter)
{
    std::vector<std::string> items;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find(delimiter, start);
        if (end == std::string::npos) {
            end = text.size();
        }

        std::string item = text.substr(start, end - start);
        size_t first = item.find_first_not_of(' ');
        if (first != std::string::npos) {
            item = item.substr(first, item.find_last_not_of(' ') - first + 1);
        }
        items.push_back(item);
        start = end + 1;
    }
    return items;
}

} // namespace fallout
