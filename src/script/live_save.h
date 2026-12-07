#ifndef VANGERS_SCRIPT_LIVE_SAVE_H
#define VANGERS_SCRIPT_LIVE_SAVE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace vangers::script {

// Full-game save container for the live scripting blob:
//   "VLS1" u32 version u32 size state-bytes
// Version 1 carries script values/RNG/runtime; version 2 adds the shop
// snapshot. Both versions are accepted when loading.
constexpr std::uint32_t kLiveSaveVersion = 2;
constexpr std::size_t kMaxLiveSaveState = 8u * 1024u * 1024u;

bool EncodeLiveSaveBlob(
	std::string_view state,
	std::string *blob,
	std::string *error = nullptr
);

bool DecodeLiveSaveBlob(
	std::string_view blob,
	std::string *state,
	std::string *error = nullptr
);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_LIVE_SAVE_H
