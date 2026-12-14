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
	using vangers::network::NetworkModDependency;
	using vangers::network::NetworkModEntry;
	vangers::network::NetworkModManifest manifest;
	manifest.game_id = 42;
	NetworkModEntry snake;
	snake.name = "example:snake";
	snake.version = "1.0.0";
	snake.package_hash = 0x1111;
	snake.flags = 1;
	snake.requires = {"world.read", "content"};
	snake.dependencies = {NetworkModDependency{"shared", ">=", "1.2.0"}};
	NetworkModEntry base;
	base.name = "base";
	base.version = "6";
	base.package_hash = 0x2222;
	manifest.entries = {snake, base};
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
	Check(parsed.entries[1].requires.size() == 2, "requires count roundtrip");
	Check(parsed.entries[1].requires[0] == "content", "requires sorted");
	Check(parsed.entries[1].requires[1] == "world.read", "requires second item");
	Check(parsed.entries[1].dependencies.size() == 1, "dependency count roundtrip");
	Check(
		parsed.entries[1].dependencies[0].name == "shared" &&
			parsed.entries[1].dependencies[0].op == ">=" &&
			parsed.entries[1].dependencies[0].version == "1.2.0",
		"dependency fields roundtrip"
	);
	Check(SameNetworkModContent(parsed, manifest), "same content");

	NetworkModManifest reversed = manifest;
	std::reverse(reversed.entries.begin(), reversed.entries.end());
	FinalizeNetworkModManifest(&reversed);
	Check(reversed.hash == manifest.hash, "hash is order independent");

	NetworkModManifest changed_requires = manifest;
	changed_requires.entries[1].requires.push_back("multiplayer_mode");
	FinalizeNetworkModManifest(&changed_requires);
	Check(changed_requires.hash != manifest.hash, "requires change manifest hash");

	NetworkModManifest changed_dependency = manifest;
	changed_dependency.entries[1].dependencies[0].version = "2.0.0";
	FinalizeNetworkModManifest(&changed_dependency);
	Check(changed_dependency.hash != manifest.hash, "dependency change manifest hash");

	NetworkModManifest changed_package = manifest;
	changed_package.entries[1].package_hash = 0x3333;
	FinalizeNetworkModManifest(&changed_package);
	Check(changed_package.hash != manifest.hash, "package hash change manifest hash");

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

	std::vector<std::uint8_t> legacy_version = bytes;
	legacy_version[0] = 1;
	Check(
		!ParseNetworkModManifest(legacy_version.data(), legacy_version.size(), &parsed, &error),
		"reject legacy manifest version"
	);

	return failures == 0 ? 0 : 1;
}
