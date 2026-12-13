#ifndef VANGERS_SCRIPT_HEADLESS_SAVE_H
#define VANGERS_SCRIPT_HEADLESS_SAVE_H

#include <string>
#include <string_view>

namespace vangers::script {

class HeadlessWorld;
class ScriptEngine;

// Bundles the headless world (VANGERS_HEADLESS), the script registry (VSS1)
// and the modern/legacy RNG streams (VRS1) into one VHLS1 container. This is
// the replay/save helper for harnesses; the live game has its own VLS1 blob.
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
