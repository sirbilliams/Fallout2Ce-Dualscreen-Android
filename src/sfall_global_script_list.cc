#include "sfall_global_script_list.h"

#include <ctype.h>

#include <map>

namespace fallout {

namespace {

    std::string lower(std::string text)
    {
        for (char& ch : text) {
            ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
        }
        return text;
    }

    std::string trim(const std::string& text)
    {
        size_t start = text.find_first_not_of(" \t");
        if (start == std::string::npos) {
            return "";
        }
        size_t end = text.find_last_not_of(" \t");
        return text.substr(start, end - start + 1);
    }

} // namespace

std::vector<std::string> sfallGlobalScriptList(const std::string& masks,
    const std::function<std::vector<std::string>(const std::string& mask)>& list,
    const std::function<bool(const std::string& name)>& isGameScript)
{
    std::vector<std::string> maskList;
    size_t start = 0;
    while (start <= masks.size()) {
        size_t comma = masks.find(',', start);
        std::string mask = trim(masks.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
        if (!mask.empty()) {
            maskList.push_back(lower(mask));
        }
        if (comma == std::string::npos) {
            break;
        }
        start = comma + 1;
    }
    if (maskList.empty()) {
        maskList.push_back("scripts\\gl*.int");
    }

    // By script name: sorted, the first path's wins.
    std::map<std::string, std::string> scripts;
    for (const std::string& mask : maskList) {
        size_t separator = mask.find_last_of("\\/");
        std::string basePath = separator != std::string::npos ? mask.substr(0, separator + 1) : "";
        for (std::string name : list(mask)) {
            name = lower(name);
            if (name.size() < 2 || name[0] != 'g' || name[1] != 'l') {
                continue;
            }
            size_t dot = name.find_last_of('.');
            if (dot == std::string::npos || name.size() - dot > 4) {
                continue;
            }
            std::string baseName = name.substr(0, dot);
            if (basePath == "scripts\\" && isGameScript(baseName)) {
                continue;
            }
            scripts.emplace(baseName, basePath + name);
        }
    }

    std::vector<std::string> paths;
    for (const auto& entry : scripts) {
        paths.push_back(entry.second);
    }
    return paths;
}

} // namespace fallout
