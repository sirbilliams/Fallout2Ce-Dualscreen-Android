#include "mod_compat.h"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace fallout {

namespace {

    // Between the source and the path in a script's label.
    const std::string kArrow = " -> ";

    // One thing missing, by kind and name.
    using Thing = std::pair<ModCompatKind, std::string>;

    std::string thingLabel(const Thing& thing)
    {
        return std::string(modCompatKindName(thing.first)) + ": " + thing.second;
    }

} // namespace

std::string modCompatSourceName(const std::string& path)
{
    size_t start = path.find_last_of("/\\");
    std::string name = start == std::string::npos ? path : path.substr(start + 1);
    size_t dot = name.find_last_of('.');
    if (dot != std::string::npos && dot != 0) {
        name = name.substr(0, dot);
    }
    return name.empty() ? "?" : name;
}

const char* modCompatKindName(ModCompatKind kind)
{
    switch (kind) {
    case ModCompatKind::Opcode:
        return "Opcode";
    case ModCompatKind::Metarule:
        return "Metarule";
    case ModCompatKind::Hook:
        return "Hook";
    case ModCompatKind::Stub:
        return "Does nothing";
    case ModCompatKind::MemoryOffset:
        return "Memory access";
    case ModCompatKind::Setting:
        return "Setting";
    case ModCompatKind::ScanError:
        return "Scan error";
    }
    return "?";
}

ModCompatReport modCompatBuild(int checkedFiles, const std::vector<ModCompatFinding>& findings, const std::vector<std::string>& mounted)
{
    ModCompatReport report;
    report.checkedFiles = checkedFiles;

    // By source: the things in the order they were first found, and the
    // scripts each is in.
    std::vector<std::string> order = mounted;
    std::map<std::string, std::vector<Thing>> things;
    std::map<std::string, std::map<Thing, std::set<std::string>>> files;
    std::set<Thing> counted;

    for (const ModCompatFinding& finding : findings) {
        Thing thing = { finding.kind, finding.what };
        counted.insert(thing);

        size_t arrow = finding.file.find(kArrow);
        if (arrow == std::string::npos) {
            // Of no source: a setting, a scan error, or a script whose
            // label doesn't say where it is from.
            std::string line = thingLabel(thing);
            if (!finding.file.empty()) {
                line += "  (" + finding.file + ")";
            }
            if (std::find(report.general.begin(), report.general.end(), line) == report.general.end()) {
                report.general.push_back(line);
            }
            continue;
        }

        std::string source = finding.file.substr(0, arrow);
        if (std::find(order.begin(), order.end(), source) == order.end()) {
            order.push_back(source);
        }
        auto& sourceFiles = files[source];
        if (sourceFiles.find(thing) == sourceFiles.end()) {
            things[source].push_back(thing);
        }
        sourceFiles[thing].insert(finding.file.substr(arrow + kArrow.size()));
    }
    report.issues = static_cast<int>(counted.size());

    for (const std::string& path : order) {
        ModCompatSource source;
        source.path = path;
        source.name = modCompatSourceName(path);
        for (const Thing& thing : things[path]) {
            size_t count = files[path][thing].size();
            source.lines.push_back(thingLabel(thing) + "  (" + std::to_string(count) + (count == 1 ? " script)" : " scripts)"));
        }
        source.issues = static_cast<int>(source.lines.size());
        report.sources.push_back(std::move(source));
    }

    // The ones with issues first, most first; the order they were in
    // otherwise.
    std::stable_sort(report.sources.begin(), report.sources.end(), [](const ModCompatSource& a, const ModCompatSource& b) {
        return a.issues > b.issues;
    });
    return report;
}

} // namespace fallout
