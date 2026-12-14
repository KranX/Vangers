#ifndef VANGERS_SCRIPT_MOD_TOOL_H
#define VANGERS_SCRIPT_MOD_TOOL_H

#include <ostream>
#include <string>
#include <vector>

namespace vangers::script {

// Implements `vangers mod ...`. `args` excludes the executable name and may
// optionally start with "mod". Returns 0 on success, 1 on a mod error and 2 on
// a usage error.
int RunModTool(
	const std::vector<std::string> &args,
	std::ostream &out,
	std::ostream &err
);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_TOOL_H
