#ifndef CHECK_SCRIPTS_OPCODES_SCAN_H
#define CHECK_SCRIPTS_OPCODES_SCAN_H

#include "config.h"
#include "mod_compat.h"
#include <cctype>
#include <map>
#include <set>
#include <string>

extern bool gScanUnimplementedEnabled;
// Exit right after the scan: 0 - no gaps, 3 - gaps found (--scan-unimplemented-exit).
extern bool gScanUnimplementedExit;
// Scan this folder (loose scripts and every .dat in it) before the game starts, instead of what
// the game mounts (--scan-unimplemented-folder=<dir>).
extern std::string gScanUnimplementedFolder;
// --scan-unimplemented-folder= was given (an empty folder is an error, not mounted mode).
extern bool gScanUnimplementedFolderMode;

constexpr int kScanUnimplementedGapsExitCode = 3;
// The scan couldn't read something (a missing folder, a damaged script).
constexpr int kScanUnimplementedErrorsExitCode = 4;

// Where the report is written besides stdout (--scan-unimplemented-report=<path>,
// scan_unimplemented.txt in the game's folder by default).
extern std::string gScanUnimplementedReportPath;

// printf to stdout and to the report file while a scan runs.
void scanPrintf(const char* format, ...);
void scanReportOpen();
void scanReportClose();

void scanUnimplementdParseCommandLineArguments(int argc, char** argv);

inline char to_lower(char c)
{
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

struct CaseInsensitiveCompare {
    bool operator()(const std::string& a, const std::string& b) const
    {
        return std::lexicographical_compare(
            a.begin(), a.end(),
            b.begin(), b.end(),
            [](unsigned char c1, unsigned char c2) {
                return to_lower(c1) < to_lower(c2);
            });
    }
};

using ConfigMap = std::map<
    std::string,
    std::map<std::string, std::string, CaseInsensitiveCompare>,
    CaseInsensitiveCompare>;

// The scan of what the game mounted, after its data is set up (scriptsInit).
void checkScriptsOpcodes();

// The same scan for the mod manager's report (mui_mods.cc), whatever the
// scan's switches say: nothing is printed or written, the game goes on.
fallout::ModCompatReport scanCompatReportRun();

// Folder mode, from main before the game starts: returns the process exit code.
int scanUnimplementedFolderRun();

class ConfigChecker {
public:
    ConfigChecker(fallout::Config& configDefaults, std::string configFileName);
    ConfigChecker(ConfigMap configDefaults, std::string configFileName);

    void check(fallout::Config& readedConfig);

private:
    ConfigMap defaultsMap;
    std::string configFileName;
};

#endif /* CHECK_SCRIPTS_OPCODES_SCAN_H */