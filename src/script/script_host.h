#ifndef VANGERS_SCRIPT_SCRIPT_HOST_H
#define VANGERS_SCRIPT_SCRIPT_HOST_H

#include "script_engine.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

// Thin orchestration layer above ScriptEngine: resolves scripts inside a
// trusted root, keeps track of loaded files and drives the per-tick scheduler.
class ScriptHost {
  public:
	ScriptHost(ScriptEngine &engine, std::string scripts_root);

	bool Load(std::string_view relative_path, std::string *error = nullptr);
	bool ReloadAll(std::string *error = nullptr);
	bool Tick(std::uint64_t tick, std::string *error = nullptr);
	bool Emit(std::string_view event, std::uint64_t tick, std::string *error = nullptr);

	const std::string &Root() const noexcept;
	const std::vector<std::string> &Loaded() const noexcept;

  private:
	bool Resolve(std::string_view relative_path, std::string *resolved, std::string *error) const;

	ScriptEngine &engine_;
	std::string root_;
	std::vector<std::string> loaded_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_SCRIPT_HOST_H
