#include "script_host.h"

#include <algorithm>
#include <utility>

namespace vangers::script {

ScriptHost::ScriptHost(ScriptEngine &engine, std::string scripts_root)
	: engine_(engine), root_(std::move(scripts_root)) {
	std::replace(root_.begin(), root_.end(), '\\', '/');
	while (root_.size() > 1 && root_.back() == '/') {
		root_.pop_back();
	}
}

bool ScriptHost::Load(std::string_view relative_path, std::string *error) {
	std::string resolved;
	if (!Resolve(relative_path, &resolved, error)) {
		return false;
	}

	if (!engine_.LoadFile(resolved, error)) {
		return false;
	}

	if (std::find(loaded_.begin(), loaded_.end(), resolved) == loaded_.end()) {
		loaded_.push_back(resolved);
	}
	return true;
}

bool ScriptHost::ReloadAll(std::string *error) {
	// Reloading re-executes module chunks. Old callbacks/timers must not
	// survive, otherwise a hot reload would duplicate event handlers.
	engine_.ClearEventSubscriptions();
	engine_.ClearTimers();

	for (const std::string &path : loaded_) {
		if (!engine_.LoadFile(path, error)) {
			return false;
		}
	}
	return true;
}

bool ScriptHost::Tick(std::uint64_t tick, std::string *error) {
	if (!engine_.UpdateTimers(tick, error)) {
		return false;
	}
	return engine_.Emit("world.tick", tick, error);
}

bool ScriptHost::Emit(std::string_view event, std::uint64_t tick, std::string *error) {
	return engine_.Emit(event, tick, error);
}

const std::string &ScriptHost::Root() const noexcept {
	return root_;
}

const std::vector<std::string> &ScriptHost::Loaded() const noexcept {
	return loaded_;
}

bool ScriptHost::Resolve(
	std::string_view relative_path,
	std::string *resolved,
	std::string *error
) const {
	std::string relative(relative_path);
	std::replace(relative.begin(), relative.end(), '\\', '/');

	if (relative.empty()) {
		if (error != nullptr) {
			*error = "script path is empty";
		}
		return false;
	}
	if (relative.front() == '/' || (relative.size() >= 2 && relative[1] == ':')) {
		if (error != nullptr) {
			*error = "script path must be relative to the script root";
		}
		return false;
	}

	std::size_t start = 0;
	while (start <= relative.size()) {
		const std::size_t end = relative.find('/', start);
		const std::size_t length = end == std::string::npos ? relative.size() - start : end - start;
		const std::string_view part(relative.data() + start, length);
		if (part == "..") {
			if (error != nullptr) {
				*error = "script path must not escape the script root";
			}
			return false;
		}
		if (end == std::string::npos) {
			break;
		}
		start = end + 1;
	}

	if (root_.empty()) {
		*resolved = relative;
	} else {
		*resolved = root_ + "/" + relative;
	}
	return true;
}

} // namespace vangers::script
