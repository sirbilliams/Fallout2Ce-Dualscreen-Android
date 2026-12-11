// sfall's translations file, read as the game's settings say
// (sfall_translate.h).

#include "sfall_translate.h"

#include "config.h"
#include "platform_compat.h"
#include "settings.h"
#include "sfall_config.h"

namespace fallout {

namespace {

    Config gTranslations;
    bool gTranslationsRead = false;

    bool fileExists(const char* path)
    {
        return compat_file_exists(path);
    }

    Config* translations()
    {
        if (!gTranslationsRead) {
            gTranslationsRead = true;
            configInit(&gTranslations);

            char* configured = nullptr;
            if (!gSfallConfigInitialized || !configGetString(&gSfallConfig, SFALL_CONFIG_MAIN_KEY, "TranslationsINI", &configured) || configured == nullptr || configured[0] == '\0') {
                configured = const_cast<char*>(".\\Translations.ini");
            }

            std::string path = sfallTranslationPath(configured, settings.system.master_patches_path.c_str(), settings.system.language.c_str(), fileExists);
            configRead(&gTranslations, path.c_str(), false);
        }
        return &gTranslations;
    }

} // namespace

std::string sfallTranslate(const char* section, const char* key, const char* defaultValue)
{
    char* value = nullptr;
    if (configGetString(translations(), section, key, &value) && value != nullptr) {
        return value;
    }
    return defaultValue;
}

std::vector<std::string> sfallTranslateList(const char* section, const char* key, const char* defaultValue, char delimiter)
{
    return sfallTranslateSplit(sfallTranslate(section, key, defaultValue), delimiter);
}

} // namespace fallout
