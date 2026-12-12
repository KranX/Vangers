#ifndef VANGERS_CORE_TEXT_BRIDGE_H
#define VANGERS_CORE_TEXT_BRIDGE_H

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace vangers::core {

// Optional live text source for legacy data files. `load` receives the legacy
// relative path (for example `data/room.text`) and returns the raw byte blob
// when a Lua catalog has it; std::nullopt keeps the file-box fallback.
struct TextBridge {
	std::function<std::optional<std::string>(std::string_view)> load;
};

void SetTextBridge(const TextBridge *bridge);
const TextBridge *CurrentTextBridge();

} // namespace vangers::core

#endif // VANGERS_CORE_TEXT_BRIDGE_H
