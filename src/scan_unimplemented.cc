#include "scan_unimplemented.h"

#include "config.h"
#include "dfile.h"
#include "dictionary.h"
#include "interpreter.h"
#include "platform_compat.h"
#include "scan_unimplemented_configs.h"
#include "scan_unimplemented_opcodes.h"
#include "scan_unimplemented_sfall.h"
#include "scan_unimplemented_utils.h"
#include "sfall_metarules.h"
#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/stat.h>

bool gScanUnimplementedEnabled = false;
bool gScanUnimplementedExit = false;
std::string gScanUnimplementedFolder;
bool gScanUnimplementedFolderMode = false;
std::string gScanUnimplementedReportPath = "scan_unimplemented.txt";

static FILE* gScanReportFile = nullptr;

void scanPrintf(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);

    if (gScanReportFile != nullptr) {
        va_start(args, format);
        vfprintf(gScanReportFile, format, args);
        va_end(args);
    }
}

void scanReportOpen()
{
    if (gScanReportFile == nullptr && !gScanUnimplementedReportPath.empty()) {
        gScanReportFile = fopen(gScanUnimplementedReportPath.c_str(), "wt");
        if (gScanReportFile == nullptr) {
            printf("WARNING: can't write the scan report to %s\n", gScanUnimplementedReportPath.c_str());
        }
    }
}

void scanReportClose()
{
    if (gScanReportFile != nullptr) {
        fclose(gScanReportFile);
        gScanReportFile = nullptr;
    }
}

void scanUnimplementdParseCommandLineArguments(int argc, char** argv)
{
    for (int i = 1; i < argc; i++) {
        constexpr char kFolderFlag[] = "--scan-unimplemented-folder=";
        constexpr char kReportFlag[] = "--scan-unimplemented-report=";
        if (strcmp(argv[i], "--scan-unimplemented") == 0) {
            gScanUnimplementedEnabled = true;
        } else if (strcmp(argv[i], "--scan-unimplemented-exit") == 0) {
            gScanUnimplementedEnabled = true;
            gScanUnimplementedExit = true;
        } else if (strncmp(argv[i], kFolderFlag, strlen(kFolderFlag)) == 0) {
            gScanUnimplementedEnabled = true;
            gScanUnimplementedFolderMode = true;
            gScanUnimplementedFolder = argv[i] + strlen(kFolderFlag);
        } else if (strncmp(argv[i], kReportFlag, strlen(kReportFlag)) == 0) {
            gScanUnimplementedEnabled = true;
            gScanUnimplementedReportPath = argv[i] + strlen(kReportFlag);
        }
    }

    if (gScanUnimplementedEnabled) {
        printf("== Scanning of unimplemented is enabled == \n");
    }
}
int scanUnimplementedFolderRun()
{
    // The opcode handlers the scan checks against, without starting the game.
    fallout::interpreterRegisterOpcodeHandlers();

    scanUnimplementedReset();
    scanReportOpen();
    std::string ddrawPath = gScanUnimplementedFolder + "/" + SFALL_CONFIG_FILE_NAME;
    fallout::ScopedConfig ddraw { ddrawPath.c_str(), false };
    if (ddraw) {
        scan_load_scripting_settings(*ddraw.get());
    }

    struct stat folderStat;
    if (gScanUnimplementedFolder.empty() || stat(gScanUnimplementedFolder.c_str(), &folderStat) != 0 || (folderStat.st_mode & S_IFDIR) == 0) {
        scan_error("No folder to scan: '" + gScanUnimplementedFolder + "'");
    } else {
        scan_in_folder(gScanUnimplementedFolder);
    }

    if (ddraw) {
        scan_settings(*ddraw.get(), SFALL_CONFIG_FILE_NAME);
    }

    int gaps = scanUnimplementedReport();
    scanReportClose();
    return scanUnimplementedExitCode(gaps);
}

fallout::ModCompatReport scanCompatReportRun()
{
    using fallout::ModCompatFinding;
    using fallout::ModCompatKind;

    scanUnimplementedReset();
    scan_mounted();

    std::vector<ModCompatFinding> findings;
    for (const auto& [opcode, files] : unknown_opcodes) {
        for (const auto& file : files) {
            findings.push_back({ ModCompatKind::Opcode, get_opcode_name(opcode), file });
        }
    }
    for (const auto& [name, files] : sus_strings) {
        for (const auto& file : files) {
            findings.push_back({ ModCompatKind::Metarule, name, file });
        }
    }
    for (const auto& [hookId, files] : unknown_hooks) {
        for (const auto& file : files) {
            findings.push_back({ ModCompatKind::Hook, get_hook_name(hookId), file });
        }
    }
    for (const auto& file : dynamic_hooks) {
        findings.push_back({ ModCompatKind::Hook, "(id set at run time)", file });
    }
    for (const auto& file : standalone_hooks) {
        findings.push_back({ ModCompatKind::Hook, "(standalone script unsupported)", file });
    }
    for (const auto& [opcode, files] : stub_opcodes) {
        for (const auto& file : files) {
            findings.push_back({ ModCompatKind::Stub, get_opcode_name(opcode), file });
        }
    }
    for (const auto& [name, files] : stub_metarules) {
        for (const auto& file : files) {
            findings.push_back({ ModCompatKind::Stub, name, file });
        }
    }
    for (const auto& [opcode, offsets] : offset_requests) {
        for (const auto& [offset, files] : offsets) {
            for (const auto& file : files) {
                findings.push_back({ ModCompatKind::MemoryOffset, get_opcode_name(opcode) + " " + offset, file });
            }
        }
    }
    for (const auto& [setting, why] : setting_gaps) {
        findings.push_back({ ModCompatKind::Setting, setting + " (" + why + ")", "" });
    }
    for (const auto& message : scan_errors) {
        findings.push_back({ ModCompatKind::ScanError, message, "" });
    }

    // Every archive and folder the game reads from, as the scripts' labels
    // name them.
    std::vector<std::string> mounted;
    for (const fallout::XBase* xbase = fallout::xbaseGetFirst(); xbase != nullptr; xbase = xbase->next) {
        if (xbase->path != nullptr) {
            mounted.push_back(xbase->path);
        }
    }

    return fallout::modCompatBuild(checked_files, findings, mounted);
}
