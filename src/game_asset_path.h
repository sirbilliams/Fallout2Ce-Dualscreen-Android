#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace fallout {

inline std::string normalizeGameAssetPath(std::string_view path)
{
    constexpr size_t kMaxPathLength = 259;
    if (path.empty() || path.size() > kMaxPathLength || path.front() == '/' || path.front() == '\\'
        || path.find(':') != std::string_view::npos || path.find('\0') != std::string_view::npos) {
        return {};
    }

    std::string normalized;
    while (!path.empty()) {
        size_t end = path.find_first_of("/\\");
        auto part = path.substr(0, end);
        if (part == ".." || (!part.empty() && part != "." && (part.back() == '.' || part.back() == ' '))) {
            return {};
        }
        if (!part.empty() && part != ".") {
            if (!normalized.empty()) {
                normalized += '\\';
            }
            for (char ch : part) {
                if (static_cast<unsigned char>(ch) < 32) {
                    return {};
                }
                normalized += ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
            }
#ifdef _WIN32
            std::string_view component(normalized.c_str() + normalized.size() - part.size(), part.size());
            auto base = component.substr(0, component.find('.'));
            if (base == "con" || base == "nul" || base == "aux" || base == "prn"
                || (base.size() == 4 && (base.substr(0, 3) == "com" || base.substr(0, 3) == "lpt")
                    && base[3] >= '1' && base[3] <= '9')) {
                return {};
            }
#endif
        }
        if (end == std::string_view::npos) {
            break;
        }
        path.remove_prefix(end + 1);
    }
    return normalized;
}

} // namespace fallout
