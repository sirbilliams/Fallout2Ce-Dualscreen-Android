// The mod compatibility report's grouping (mod_compat.h): findings by the
// mod they are in, each missing thing once, the mods with issues first.

#include <cstdio>
#include <cstdlib>

#include "mod_compat.h"

#define CHECK(condition)                                                      \
    do {                                                                      \
        if (!(condition)) {                                                   \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); \
            std::exit(1);                                                     \
        }                                                                     \
    } while (false)

using namespace fallout;

int main()
{
    CHECK(modCompatSourceName("mods/rpu.dat") == "rpu");
    CHECK(modCompatSourceName("C:\\Games\\F2\\patch000.dat") == "patch000");
    CHECK(modCompatSourceName("data") == "data");
    CHECK(modCompatSourceName("mods\\party_orders.DAT") == "party_orders");
    CHECK(modCompatSourceName("") == "?");

    const std::vector<std::string> mounted = { "master.dat", "mods/rpu.dat", "mods/fo2tweaks.dat", "data" };

    // Nothing found: every mounted source listed, none with issues.
    ModCompatReport clean = modCompatBuild(1750, {}, mounted);
    CHECK(clean.checkedFiles == 1750 && clean.issues == 0 && clean.general.empty());
    CHECK(clean.sources.size() == 4);
    CHECK(clean.sources[0].name == "master" && clean.sources[1].name == "rpu" && clean.sources[3].name == "data");
    for (const ModCompatSource& source : clean.sources) {
        CHECK(source.issues == 0 && source.lines.empty());
    }

    // One opcode in three scripts of one mod is one issue with its count;
    // the same opcode in another mod counts there too, but once overall.
    const std::vector<ModCompatFinding> findings = {
        { ModCompatKind::Opcode, "set_foo", "mods/fo2tweaks.dat -> scripts\\gl_a.int" },
        { ModCompatKind::Opcode, "set_foo", "mods/fo2tweaks.dat -> scripts\\gl_b.int" },
        { ModCompatKind::Opcode, "set_foo", "mods/fo2tweaks.dat -> scripts\\gl_c.int" },
        { ModCompatKind::Hook, "HOOK_TOHIT", "mods/fo2tweaks.dat -> scripts\\gl_a.int" },
        { ModCompatKind::Opcode, "set_foo", "mods/rpu.dat -> scripts\\x.int" },
        { ModCompatKind::Stub, "show_iface_tag", "mods/extra.dat -> scripts\\y.int" },
        { ModCompatKind::Setting, "Misc.SomeKey=1", "" },
        { ModCompatKind::ScanError, "can't read scripts\\z.int", "" },
    };
    ModCompatReport report = modCompatBuild(10, findings, mounted);
    // set_foo, HOOK_TOHIT, show_iface_tag, the setting, the error.
    CHECK(report.issues == 5);
    CHECK(report.general.size() == 2);
    CHECK(report.general[0] == "Setting: Misc.SomeKey=1" && report.general[1] == "Scan error: can't read scripts\\z.int");

    // The mods with issues first, most first; then the clean ones as mounted.
    CHECK(report.sources.size() == 5);
    CHECK(report.sources[0].name == "fo2tweaks" && report.sources[0].issues == 2);
    CHECK(report.sources[0].lines.size() == 2);
    CHECK(report.sources[0].lines[0] == "Opcode: set_foo  (3 scripts)");
    CHECK(report.sources[0].lines[1] == "Hook: HOOK_TOHIT  (1 script)");
    // A tie keeps the mount order; a source that isn't mounted comes after.
    CHECK(report.sources[1].name == "rpu" && report.sources[1].issues == 1);
    CHECK(report.sources[2].name == "extra" && report.sources[2].issues == 1);
    CHECK(report.sources[2].lines[0] == "Does nothing: show_iface_tag  (1 script)");
    CHECK(report.sources[3].name == "master" && report.sources[3].issues == 0);
    CHECK(report.sources[4].name == "data");

    // A script label without a source goes to the general list, not lost.
    ModCompatReport loose = modCompatBuild(1, { { ModCompatKind::Metarule, "foo_rule", "scripts\\q.int" } }, mounted);
    CHECK(loose.issues == 1 && loose.general.size() == 1 && loose.general[0] == "Metarule: foo_rule  (scripts\\q.int)");

    std::printf("mod_compat_test: ok\n");
    return 0;
}
