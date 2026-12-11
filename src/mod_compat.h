#ifndef FALLOUT_MOD_COMPAT_H_
#define FALLOUT_MOD_COMPAT_H_

#include <string>
#include <vector>

namespace fallout {

// The mod compatibility report: what the scan of the mounted scripts and
// settings (scan_unimplemented.h) found, grouped by the mod it is in, for
// the screen in the mod manager (mui_mod_compat.cc). Pure: no game state.

// What kind of thing the fork doesn't have.
enum class ModCompatKind {
    // A script calls an opcode the engine doesn't know.
    Opcode,
    // A script calls an sfall metarule the engine doesn't know.
    Metarule,
    // A script registers an sfall hook the engine never runs.
    Hook,
    // Known, but does nothing here.
    Stub,
    // A script reads or writes the original game's memory.
    MemoryOffset,
    // A setting of ddraw.ini that changes the game under sfall and not here.
    Setting,
    // The scan couldn't read something.
    ScanError,
};

struct ModCompatFinding {
    ModCompatKind kind;
    // The opcode, metarule, hook or setting.
    std::string what;
    // "<archive or folder> -> <path>" as the scan labels a script; empty
    // for what belongs to no file (settings, scan errors).
    std::string file;
};

// One archive or folder the game mounted.
struct ModCompatSource {
    // As mounted ("mods/rpu.dat").
    std::string path;
    // For the list ("rpu").
    std::string name;
    // What the scan found in it: one line per kind and thing, its files
    // counted ("set_foo  (3 scripts)").
    std::vector<std::string> lines;
    int issues = 0;
};

struct ModCompatReport {
    int checkedFiles = 0;
    // Things missing, each counted once however many scripts use it.
    int issues = 0;
    // Every mounted source, the ones with issues first (most first), the
    // rest in mount order.
    std::vector<ModCompatSource> sources;
    // What belongs to no source: settings and scan errors.
    std::vector<std::string> general;
};

// "mods/rpu.dat" -> "rpu", "data" -> "data", "C:\\x\\patch000.dat" -> "patch000".
std::string modCompatSourceName(const std::string& path);

// "Opcode", "Metarule", "Hook", "Does nothing", "Memory access", "Setting",
// "Scan error".
const char* modCompatKindName(ModCompatKind kind);

// [mounted] - every source in mount order (as the scan labels them). A
// finding in a source that is not among them still gets a row.
ModCompatReport modCompatBuild(int checkedFiles, const std::vector<ModCompatFinding>& findings, const std::vector<std::string>& mounted);

} // namespace fallout

#endif /* FALLOUT_MOD_COMPAT_H_ */
