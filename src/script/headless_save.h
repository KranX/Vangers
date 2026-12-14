#ifndef VANGERS_SCRIPT_HEADLESS_SAVE_H
#define VANGERS_SCRIPT_HEADLESS_SAVE_H

#include <string>
#include <string_view>

namespace vangers::script {

class HeadlessWorld;
class ScriptEngine;

// Bundles the headless world (VANGERS_HEADLESS 1..5), the script registry
// (VSS1), the modern/legacy RNG streams (VRS1), and optional runtime/replay
// metadata (VTS1/VRM1) into a VHLS container. Writes version 2; loads legacy
// version 1 bundles (including those without the optional sections). This is
// the replay/save helper for harnesses; the live game has its own VLS1 blob
// (v1 without shop/lua sections, v2 with them).
bool SaveHeadlessState(
	HeadlessWorld &world,
	ScriptEngine &engine,
	std::string *data,
	std::string *error = nullptr
);
bool LoadHeadlessState(
	HeadlessWorld &world,
	ScriptEngine &engine,
	std::string_view data,
	std::string *error = nullptr
);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_HEADLESS_SAVE_H
