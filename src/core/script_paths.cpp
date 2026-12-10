#include "core/script_paths.h"

#include <cstdlib>
#include <filesystem>

namespace vangers::core {

std::string ResolveScriptsRoot(std::string_view marker) {
	const char *configured = std::getenv("VANGERS_LIVE_SCRIPT_ROOT");
	if (configured != nullptr && configured[0] != '\0') {
		return configured;
	}

	const std::filesystem::path marker_path(marker);
	std::error_code ec;
	const std::filesystem::path start = std::filesystem::current_path(ec);
	if (!ec) {
		// Walk up from the working directory. The checkout keeps Lua modules in
		// <root>/scripts while the game is normally launched from
		// <root>/vangers/bin or <root>/build/src; packaged builds keep
		// `scripts` next to the executable.
		for (std::filesystem::path directory = start;; directory = directory.parent_path()) {
			const std::filesystem::path candidate = directory / "scripts";
			if (std::filesystem::is_regular_file(candidate / marker_path, ec)) {
				return candidate.string();
			}
			if (directory.empty() || directory == directory.root_path()) {
				break;
			}
		}
	}
	const std::filesystem::path relative = std::filesystem::path("scripts") / marker_path;
	if (std::filesystem::is_regular_file(relative, ec)) {
		return "scripts";
	}
	return "scripts";
}

} // namespace vangers::core
