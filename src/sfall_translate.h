#ifndef FALLOUT_SFALL_TRANSLATE_H_
#define FALLOUT_SFALL_TRANSLATE_H_

#include <string>
#include <vector>

namespace fallout {

// SFALL: Translate.cpp - sfall's own messages from its translations file:
// [patchesPath]\text\[language]\<TranslationsINI> when it [exists], else
// TranslationsINI ([configured]) itself.
std::string sfallTranslationPath(const char* configured, const char* patchesPath, const char* language, bool (*exists)(const char* path));

// [text] split at [delimiter], spaces around each item dropped (sfall
// IniReader::GetList).
std::vector<std::string> sfallTranslateSplit(const std::string& text, char delimiter);

// [section] [key] of the translations file, [defaultValue] when it isn't
// there.
std::string sfallTranslate(const char* section, const char* key, const char* defaultValue);
std::vector<std::string> sfallTranslateList(const char* section, const char* key, const char* defaultValue, char delimiter);

} // namespace fallout

#endif /* FALLOUT_SFALL_TRANSLATE_H_ */
