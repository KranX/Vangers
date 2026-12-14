#include "multiplayer.h"
#include "network_game_config.h"
#include "script/game_mode.h"

#include <algorithm>
#include <iostream>

namespace {

int failures = 0;

void Check(bool condition, const char *name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

vangers::network::NetworkGameConfigSource Passembloss() {
	vangers::network::NetworkGameConfigSource data;
	data.game_type = PASSEMBLOSS;
	data.initial_cash = 500;
	data.artefacts_using = 0;
	data.in_escave_time = 60;
	data.color = 2;
	data.mode_values[0] = 9; // checkpoints_number
	data.mode_values[1] = 2; // random_escave
	return data;
}

vangers::network::NetworkGameConfigSettingValue IntSetting(
	const char *name,
	std::int64_t value
) {
	vangers::network::NetworkGameConfigSettingValue setting;
	setting.name = name;
	setting.type = 1;
	setting.int_value = value;
	return setting;
}

vangers::script::GameModeDefinition ControlPointMode() {
	using namespace vangers::script;
	GameModeDefinition mode;
	mode.name = "example:control_point";
	mode.version = 3;
	mode.kind = "scripted";
	mode.authority = GameModeAuthority::Host;
	mode.object_slots = {
		{"control_point", "example:control_point_marker"},
		{"result", "example:control_point_result"},
	};
	mode.access_rules = {
		{"control_point", GameModeAuthority::Host, GameModeAuthority::Host,
		 GameModeAuthority::Host},
		{"result", GameModeAuthority::Host, GameModeAuthority::Shared,
		 GameModeAuthority::Host},
	};

	GameModeField hold;
	hold.name = "hold_ms";
	hold.type = GameModeFieldType::Int;
	hold.min_value = 1000;
	hold.max_value = 600000;
	hold.int_value = 30000;
	mode.fields.push_back(hold);

	GameModeField label;
	label.name = "label";
	label.type = GameModeFieldType::Text;
	label.max_text_bytes = 32;
	label.text_value = "center";
	mode.fields.push_back(label);

	GameModeField enabled;
	enabled.name = "enabled";
	enabled.type = GameModeFieldType::Bool;
	enabled.int_value = 1;
	mode.fields.push_back(enabled);
	return mode;
}

const vangers::network::NetworkGameConfigSettingValue *FindSetting(
	const vangers::network::NetworkGameConfig &config,
	const char *name
) {
	for (const vangers::network::NetworkGameConfigSettingValue &setting :
		 config.settings_values) {
		if (setting.name == name) {
			return &setting;
		}
	}
	return nullptr;
}

} // namespace

int main() {
	using namespace vangers::network;

	const NetworkGameConfigHashes hashes{0x1122334455667788ull, 0x8877665544332211ull};
	const NetworkGameConfigSource legacy = Passembloss();
	const NetworkGameConfig config = BuildNetworkGameConfig(legacy, hashes);
	Check(config.mode_name == "passembloss", "legacy mode name");
	Check(config.mode_version == 1, "legacy mode version");
	Check(config.settings_schema.size() == 6, "legacy settings schema count");
	Check(config.settings_values.size() == 6, "legacy settings value count");
	Check(config.slots.empty(), "legacy has no slots");
	Check(config.access.empty(), "legacy has no access rules");
	Check(config.mod_schema_hash == hashes.mod_schema_hash, "legacy schema hash");
	Check(config.behavior_hash == hashes.behavior_hash, "legacy behavior hash");
	Check(config.rules_hash != 0, "legacy rules hash");
	const NetworkGameConfigSettingValue *cash = FindSetting(config, "initial_cash");
	Check(cash != nullptr && cash->int_value == 500, "legacy initial cash");

	const std::vector<std::uint8_t> bytes = SerializeNetworkGameConfig(config);
	Check(!bytes.empty(), "serialize");
	Check(
		bytes.size() >= 2 && bytes[0] == 4 && bytes[1] == 0,
		"serialized version 4"
	);

	NetworkGameConfig parsed;
	std::string error;
	Check(ParseNetworkGameConfig(bytes.data(), bytes.size(), &parsed, &error), "parse", error);
	Check(SameNetworkGameConfig(parsed, config), "roundtrip equal");
	Check(parsed.rules_hash == config.rules_hash, "hash roundtrip");

	NetworkGameConfigSource changed = legacy;
	changed.mode_values[0] = 10;
	const NetworkGameConfig changed_config = BuildNetworkGameConfig(changed);
	Check(changed_config.rules_hash != config.rules_hash, "hash changes with parameter");

	std::vector<std::uint8_t> truncated = bytes;
	truncated.resize(truncated.size() - 1);
	Check(
		!ParseNetworkGameConfig(truncated.data(), truncated.size(), &parsed, &error),
		"truncated payload rejected"
	);

	std::vector<std::uint8_t> future = bytes;
	future[0] = 3;
	Check(
		!ParseNetworkGameConfig(future.data(), future.size(), &parsed, &error),
		"legacy wire version rejected"
	);

	// A schema 2 mode carries canonical slots, access, settings and both
	// aggregate hashes. The removed reserved fields must not reappear.
	const vangers::script::GameModeDefinition mode = ControlPointMode();
	std::vector<NetworkGameConfigSettingValue> overrides;
	overrides.push_back(IntSetting("hold_ms", 45000));
	const NetworkGameConfig mod_config = BuildNetworkGameConfig(mode, overrides, hashes, &error);
	Check(!mod_config.mode_name.empty(), "mod config built", error);
	Check(mod_config.mode_name == "example:control_point", "mod mode name");
	Check(mod_config.mode_version == 3, "mod mode version");
	Check(mod_config.slots.size() == 2, "mod slot count");
	Check(
		mod_config.slots.size() == 2 && mod_config.slots[0].slot == "control_point" &&
			mod_config.slots[1].slot == "result",
		"mod slots sorted"
	);
	Check(mod_config.access.size() == 2, "mod access count");
	Check(
		mod_config.access.size() == 2 &&
			mod_config.access[0].slot == "control_point" &&
			mod_config.access[0].create == NetworkGameAccess::Host &&
			mod_config.access[0].update == NetworkGameAccess::Host &&
			mod_config.access[0].remove == NetworkGameAccess::Host,
		"control point access"
	);
	Check(
		mod_config.access.size() == 2 &&
			mod_config.access[1].slot == "result" &&
			mod_config.access[1].update == NetworkGameAccess::Everyone,
		"result update access"
	);
	Check(
		mod_config.default_access == NetworkGameAccess::Host,
		"default access"
	);
	Check(mod_config.settings_schema.size() == 3, "mod settings schema count");
	Check(mod_config.settings_values.size() == 3, "mod settings value count");
	Check(
		mod_config.settings_values[0].name == "enabled" &&
			mod_config.settings_values[0].int_value == 1,
		"bool setting default"
	);
	const NetworkGameConfigSettingValue *hold = FindSetting(mod_config, "hold_ms");
	Check(
		hold != nullptr && hold->int_value == 45000,
		"mod setting override"
	);
	const NetworkGameConfigSettingValue *label = FindSetting(mod_config, "label");
	Check(
		label != nullptr && label->type == 3 && label->text_value == "center",
		"text setting default"
	);
	Check(mod_config.mod_schema_hash == hashes.mod_schema_hash, "mod schema hash");
	Check(mod_config.behavior_hash == hashes.behavior_hash, "mod behavior hash");
	Check(
		std::find_if(
			mod_config.settings_schema.begin(),
			mod_config.settings_schema.end(),
			[](const NetworkGameConfigSettingSchema &setting) {
				return setting.name == "authority" || setting.name == "mode_schema_hash" ||
					   setting.name.rfind("authority.", 0) == 0;
			}
		) == mod_config.settings_schema.end(),
		"reserved fields are gone"
	);

	const std::vector<std::uint8_t> mod_bytes = SerializeNetworkGameConfig(mod_config);
	NetworkGameConfig mod_parsed;
	Check(
		ParseNetworkGameConfig(mod_bytes.data(), mod_bytes.size(), &mod_parsed, &error),
		"mod parse",
		error
	);
	Check(SameNetworkGameConfig(mod_parsed, mod_config), "mod roundtrip equal");

	NetworkGameConfig hash_mismatch = mod_parsed;
	hash_mismatch.mod_schema_hash ^= 1;
	Check(!SameNetworkGameConfig(hash_mismatch, mod_config), "schema hash mismatch differs");
	NetworkGameConfig behavior_mismatch = mod_parsed;
	behavior_mismatch.behavior_hash ^= 1;
	Check(!SameNetworkGameConfig(behavior_mismatch, mod_config), "behavior hash mismatch differs");

	overrides.clear();
	overrides.push_back(IntSetting("hold_ms", 999));
	error.clear();
	Check(
		BuildNetworkGameConfig(mode, overrides, hashes, &error).mode_name.empty(),
		"out of range override rejected"
	);
	Check(!error.empty(), "out of range override error", error);

	NetworkGameConfigSettingValue unknown = IntSetting("unknown", 1);
	error.clear();
	Check(
		BuildNetworkGameConfig(mode, {unknown}, hashes, &error).mode_name.empty(),
		"unknown override rejected"
	);
	Check(!error.empty(), "unknown override error", error);

	vangers::script::GameModeDefinition bad_access = mode;
	bad_access.access_rules[0].slot = "missing";
	error.clear();
	Check(
		BuildNetworkGameConfig(bad_access, {}, hashes, &error).mode_name.empty(),
		"unknown access slot rejected"
	);

	NetworkGameConfig missing_value = mod_config;
	missing_value.settings_values.pop_back();
	Check(SerializeNetworkGameConfig(missing_value).empty(), "missing value not serializable");

	Check(
		NetworkGameConfigAllows(
			mod_config,
			"example:control_point_marker",
			NetworkGameOperation::Create,
			true,
			true
		),
		"host may create a host slot object"
	);
	Check(
		!NetworkGameConfigAllows(
			mod_config,
			"example:object/control_point_marker",
			NetworkGameOperation::Create,
			false,
			true
		),
		"non-host cannot create a host slot object"
	);
	Check(
		!NetworkGameConfigAllows(
			mod_config,
			"example:object/control_point_marker",
			NetworkGameOperation::Update,
			false,
			true
		),
		"non-host cannot update a host slot object"
	);
	Check(
		NetworkGameConfigAllows(
			mod_config,
			"example:control_point_result",
			NetworkGameOperation::Update,
			false,
			false
		),
		"everyone may update the result slot"
	);
	Check(
		!NetworkGameConfigAllows(
			mod_config,
			"example:control_point_result",
			NetworkGameOperation::Delete,
			false,
			true
		),
		"non-host cannot delete the result slot"
	);
	Check(
		!NetworkGameConfigAllows(
			mod_config,
			"turret:turret",
			NetworkGameOperation::Create,
			false,
			true
		),
		"side mod uses the mode default access"
	);

	vangers::script::GameModeDefinition owner_mode = mode;
	owner_mode.authority = vangers::script::GameModeAuthority::Self;
	owner_mode.access_rules.clear();
	owner_mode.object_slots.clear();
	const NetworkGameConfig owner_config =
		BuildNetworkGameConfig(owner_mode, {}, hashes, &error);
	Check(!owner_config.mode_name.empty(), "owner config built", error);
	Check(
		NetworkGameConfigAllows(
			owner_config,
			"turret:turret",
			NetworkGameOperation::Create,
			false,
			false
		),
		"owner access allows create"
	);
	Check(
		NetworkGameConfigAllows(
			owner_config,
			"turret:turret",
			NetworkGameOperation::Update,
			false,
			true
		),
		"owner access allows owner update"
	);
	Check(
		!NetworkGameConfigAllows(
			owner_config,
			"turret:turret",
			NetworkGameOperation::Update,
			false,
			false
		),
		"owner access denies non-owner update"
	);

	Check(
		config.rules_hash == 5646197383085127034ull,
		"legacy golden config hash"
	);
	Check(
		mod_config.rules_hash == 7551871703231486499ull,
		"mod golden config hash"
	);

	// Diagnostic mismatch text names the slot, object, setting or hash.
	{
		NetworkGameConfig changed_slot = mod_config;
		changed_slot.slots[0].object_name = "example:other_marker";
		const std::string detail =
			DescribeNetworkGameConfigDifference(mod_config, changed_slot);
		Check(
			detail.find("slot `control_point`") != std::string::npos &&
				detail.find("example:control_point_marker") != std::string::npos,
			"config diff names slot and object",
			detail
		);
	}
	{
		NetworkGameConfig changed_setting = mod_config;
		for (NetworkGameConfigSettingValue &value : changed_setting.settings_values) {
			if (value.name == "hold_ms") {
				value.int_value = 5000;
			}
		}
		FinalizeNetworkGameConfig(&changed_setting);
		const std::string detail =
			DescribeNetworkGameConfigDifference(mod_config, changed_setting);
		Check(
			detail.find("setting `hold_ms`") != std::string::npos,
			"config diff names setting",
			detail
		);
	}
	{
		NetworkGameConfig changed_hash = mod_config;
		changed_hash.behavior_hash ^= 1;
		FinalizeNetworkGameConfig(&changed_hash);
		const std::string detail =
			DescribeNetworkGameConfigDifference(mod_config, changed_hash);
		Check(
			detail.find("behavior_hash") != std::string::npos,
			"config diff names behavior hash",
			detail
		);
		Check(
			DescribeNetworkGameConfigDifference(mod_config, mod_config).empty(),
			"equal configs have no diff"
		);
	}
	return failures == 0 ? 0 : 1;
}
