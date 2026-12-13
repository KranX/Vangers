#include "multiplayer.h"
#include "network_game_config.h"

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

vangers::network::NetworkGameConfigSource Passembloss() {
	vangers::network::NetworkGameConfigSource data;
	data.initial_rnd = 12345;
	data.game_type = PASSEMBLOSS;
	data.initial_cash = 500;
	data.artefacts_using = 0;
	data.in_escave_time = 60;
	data.color = 2;
	data.mode_values[0] = 9; // checkpoints_number
	data.mode_values[1] = 2; // random_escave
	return data;
}

} // namespace

int main() {
	using namespace vangers::network;

	const NetworkGameConfigSource legacy = Passembloss();
	const NetworkGameConfig config = BuildNetworkGameConfig(legacy);
	Check(config.mode_name == "passembloss", "mode name");
	Check(config.rng_seed == 12345, "seed");
	Check(config.fields.size() == 6, "field count");
	Check(config.rules_hash == 3897653039371294987ull, "cross-language golden hash");

	const std::vector<std::uint8_t> bytes = SerializeNetworkGameConfig(config);
	Check(!bytes.empty(), "serialize");

	NetworkGameConfig parsed;
	std::string error;
	Check(ParseNetworkGameConfig(bytes.data(), bytes.size(), &parsed, &error), "parse");
	Check(SameNetworkGameConfig(parsed, config), "roundtrip equal");
	Check(parsed.rules_hash == config.rules_hash, "hash roundtrip");

	NetworkGameConfigSource changed = legacy;
	changed.mode_values[0] = 10;
	const NetworkGameConfig changed_config = BuildNetworkGameConfig(changed);
	Check(changed_config.rules_hash != config.rules_hash, "hash changes with parameter");

	std::vector<std::uint8_t> corrupt = bytes;
	corrupt[2 + 2 + config.mode_name.size() + 2 + 8] ^= 0x80;
	Check(
		!ParseNetworkGameConfig(corrupt.data(), corrupt.size(), &parsed, &error),
		"reject tampered rules hash"
	);

	return failures == 0 ? 0 : 1;
}
