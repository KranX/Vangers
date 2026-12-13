#ifndef VANGERS_CORE_SCRIPT_PATHS_H
#define VANGERS_CORE_SCRIPT_PATHS_H

#include <string>
#include <string_view>

namespace vangers::core {

// Resolves the scripts directory that contains `marker` (for example
// "live/init.lua" or "ui/layouts/main_menu.lua"). The environment override is
// shared by the live session and the source-first UI fallback.
std::string ResolveScriptsRoot(std::string_view marker);

} // namespace vangers::core

#endif // VANGERS_CORE_SCRIPT_PATHS_H
