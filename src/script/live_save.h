#ifndef VANGERS_SCRIPT_LIVE_SAVE_H
#define VANGERS_SCRIPT_LIVE_SAVE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

// Full-game save container for the live scripting blob:
//   "VLS1" u32 version u32 size state-bytes
// Version 1 carries script values/RNG/runtime; version 2 adds the shop
// snapshot. Both versions are accepted when loading.
constexpr std::uint32_t kLiveSaveVersion = 2;
constexpr std::size_t kMaxLiveSaveState = 8u * 1024u * 1024u;

// Fixed footer appended after the live blob for type-aware saves. It lets the
// full-game loader reject a save with a different type catalog or pack set
// before the legacy world/vanger tables are mutated.
constexpr std::size_t kLiveSaveFooterSize = 32;
constexpr std::uint32_t kLiveSaveFooterVersion = 1;

struct LiveSaveFooter {
	std::uint64_t sim_hash = 0;
	std::uint64_t content_hash = 0;
	std::uint32_t pack_count = 0;
	std::uint32_t pack_hash = 0;
};

// Stable hash of the sorted loaded pack names, used in the footer and in the
// type-aware script-state header checks.
std::uint32_t PackListHash(const std::vector<std::string> &packs);

bool AppendLiveSaveFooter(
	const LiveSaveFooter &footer,
	std::string *data,
	std::string *error = nullptr
);

// Reads a footer from the end of `data`. `present` is false for legacy saves
// without a footer; malformed footers are an error.
bool ReadLiveSaveFooter(
	std::string_view data,
	LiveSaveFooter *footer,
	bool *present,
	std::string *error = nullptr
);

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
