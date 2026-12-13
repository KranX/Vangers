#ifndef VANGERS_NETWORK_MOD_MANIFEST_H
#define VANGERS_NETWORK_MOD_MANIFEST_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace vangers::network {

// Canonical mod-set manifest exchanged with the Rust server. The server does
// not load mod content; it stores this declaration, freezes it into a new game
// and compares every later client against it. `content_hash` covers the mod
// files themselves, so a changed script or content pack cannot pass the
// declaration check.
inline constexpr std::uint16_t kModManifestVersion = 1;
inline constexpr std::size_t kMaxModManifestEntries = 64;
inline constexpr std::size_t kMaxModNameBytes = 96;
inline constexpr std::size_t kMaxModVersionBytes = 32;

inline constexpr std::uint8_t kModManifestStatusAccepted = 1;
inline constexpr std::uint8_t kModManifestStatusRejected = 2;
inline constexpr std::uint8_t kModManifestReasonNone = 0;
inline constexpr std::uint8_t kModManifestReasonUnknownGame = 1;
inline constexpr std::uint8_t kModManifestReasonMismatch = 2;
inline constexpr std::uint8_t kModManifestReasonInGame = 3;
inline constexpr std::uint8_t kModManifestReasonMalformed = 4;

struct NetworkModEntry {
	std::string name;
	std::string version;
	std::uint64_t content_hash = 0;
	std::uint8_t flags = 0;
};

struct NetworkModManifest {
	std::uint32_t game_id = 0;
	std::uint64_t hash = 0;
	std::vector<NetworkModEntry> entries;
};

struct NetworkModManifestAck {
	std::uint8_t status = 0;
	std::uint32_t game_id = 0;
	std::uint64_t expected_hash = 0;
	std::uint8_t reason = 0;
};

// Sorts entries by name/version and recomputes the aggregate FNV-1a hash.
void FinalizeNetworkModManifest(NetworkModManifest *manifest);
std::uint64_t ComputeNetworkModHash(std::vector<NetworkModEntry> entries);

std::vector<std::uint8_t> SerializeNetworkModManifest(const NetworkModManifest &manifest);
bool ParseNetworkModManifest(
	const std::uint8_t *data,
	std::size_t size,
	NetworkModManifest *manifest,
	std::string *error = nullptr
);
bool ParseNetworkModManifestAck(
	const std::uint8_t *data,
	std::size_t size,
	NetworkModManifestAck *ack,
	std::string *error = nullptr
);

bool SameNetworkModContent(const NetworkModManifest &a, const NetworkModManifest &b);

} // namespace vangers::network

#endif // VANGERS_NETWORK_MOD_MANIFEST_H
