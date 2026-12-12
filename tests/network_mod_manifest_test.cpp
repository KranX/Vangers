#include "network_mod_manifest.h"

#include <algorithm>
#include <iostream>

namespace {

int failures = 0;

void Check(bool condition, const char *name) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name << '\n';
}

vangers::network::NetworkModManifest Sample() {
	using vangers::network::NetworkModEntry;
	vangers::network::NetworkModManifest manifest;
	manifest.game_id = 42;
	manifest.entries = {
		NetworkModEntry{"example:snake", "1", 0x1111, 1},
		NetworkModEntry{"base", "6", 0x2222, 0},
	};
	vangers::network::FinalizeNetworkModManifest(&manifest);
	return manifest;
}

} // namespace

int main() {
	using namespace vangers::network;

	const NetworkModManifest manifest = Sample();
	const std::vector<std::uint8_t> bytes = SerializeNetworkModManifest(manifest);
	Check(!bytes.empty(), "serialize non-empty manifest");

	NetworkModManifest parsed;
	std::string error;
	Check(ParseNetworkModManifest(bytes.data(), bytes.size(), &parsed, &error), "parse roundtrip");
	Check(parsed.game_id == manifest.game_id, "game id roundtrip");
	Check(parsed.hash == manifest.hash, "hash roundtrip");
	Check(parsed.entries.size() == 2, "entry count roundtrip");
	Check(parsed.entries[0].name == "base", "entries sorted by name");
	Check(SameNetworkModContent(parsed, manifest), "same content");

	NetworkModManifest reversed = manifest;
	std::reverse(reversed.entries.begin(), reversed.entries.end());
	FinalizeNetworkModManifest(&reversed);
	Check(reversed.hash == manifest.hash, "hash is order independent");

	NetworkModManifestAck ack;
	const std::uint8_t ack_bytes[14] = {
		kModManifestStatusRejected,
		7,
		0,
		0,
		0,
		0x34,
		0x12,
		0,
		0,
		0,
		0,
		0,
		0,
		kModManifestReasonMismatch,
	};
	Check(ParseNetworkModManifestAck(ack_bytes, sizeof(ack_bytes), &ack, &error), "parse ack");
	Check(ack.status == kModManifestStatusRejected, "ack status");
	Check(ack.game_id == 7, "ack game id");
	Check(ack.expected_hash == 0x1234, "ack expected hash");
	Check(ack.reason == kModManifestReasonMismatch, "ack reason");

	std::vector<std::uint8_t> corrupt = bytes;
	corrupt[8] ^= 0x80;
	Check(
		!ParseNetworkModManifest(corrupt.data(), corrupt.size(), &parsed, &error),
		"reject hash mismatch"
	);

	std::vector<std::uint8_t> trailing = bytes;
	trailing.push_back(0);
	Check(
		!ParseNetworkModManifest(trailing.data(), trailing.size(), &parsed, &error),
		"reject trailing bytes"
	);

	return failures == 0 ? 0 : 1;
}
