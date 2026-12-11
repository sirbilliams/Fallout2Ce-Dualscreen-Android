#ifndef FALLOUT_SFALL_GLOBAL_SCRIPT_LIST_H_
#define FALLOUT_SFALL_GLOBAL_SCRIPT_LIST_H_

#include <functional>
#include <string>
#include <vector>

namespace fallout {

// The global scripts to run, as sfall 4.4.8 (RPU's) picks them for ddraw.ini
// [Scripts] GlobalScriptPaths: [masks] comma separated ("" - "scripts\gl*.int");
// [list] gives the file names a mask matches, [isGameScript] tells the
// game's own scripts (scripts.lst, left out in scripts\ itself). Names start
// with "gl"; the first path's script wins over one of the same name in a
// later path. Paths in lower case, sorted by script name.
std::vector<std::string> sfallGlobalScriptList(const std::string& masks,
    const std::function<std::vector<std::string>(const std::string& mask)>& list,
    const std::function<bool(const std::string& name)>& isGameScript);

} // namespace fallout

#endif /* FALLOUT_SFALL_GLOBAL_SCRIPT_LIST_H_ */
