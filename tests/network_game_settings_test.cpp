#include "multiplayer.h"
#include "network_game_settings.h"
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

vangers::network::NetworkGameSettingsSource Passembloss() {
	vangers::network::NetworkGameSettingsSource data;
	data.game_type = PASSEMBLOSS;
	data.initial_cash = 500;
	data.artefacts_using = 0;
	data.in_escave_time = 60;
	data.color = 2;
	data.mode_values[0] = 9; // checkpoints_number
	data.mode_values[1] = 2; // random_escave
	return data;
}

vangers::network::NetworkGameSettingValue IntSetting(
	const char *name,
	std::int64_t value
) {
	vangers::network::NetworkGameSettingValue setting;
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
	mode.kind = "lua";
	mode.default_access = GameModeAccess::Host;
	mode.object_slots = {
		{"control_point", "example:control_point_marker"},
		{"result", "example:control_point_result"},
	};
	mode.access_rules = {
		{"control_point", GameModeAccess::Host, GameModeAccess::Host,
		 GameModeAccess::Host},
		{"result", GameModeAccess::Host, GameModeAccess::Everyone,
		 GameModeAccess::Host},
	};

	GameModeSetting hold;
	hold.name = "hold_ms";
	hold.type = GameModeSettingType::Int;
	hold.min_value = 1000;
	hold.max_value = 600000;
	hold.int_value = 30000;
	mode.settings.push_back(hold);

	GameModeSetting label;
	label.name = "label";
	label.type = GameModeSettingType::Text;
	label.max_text_bytes = 32;
	label.text_value = "center";
	mode.settings.push_back(label);

	GameModeSetting enabled;
	enabled.name = "enabled";
	enabled.type = GameModeSettingType::Bool;
	enabled.int_value = 1;
	mode.settings.push_back(enabled);
	return mode;
}

const vangers::network::NetworkGameSettingValue *FindSetting(
	const vangers::network::NetworkGameSettings &config,
	const char *name
) {
	for (const vangers::network::NetworkGameSettingValue &setting :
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

	const NetworkGameSettingsHashes hashes{0x1122334455667788ull, 0x8877665544332211ull};
	const NetworkGameSettingsSource legacy = Passembloss();
	const NetworkGameSettings config = BuildNetworkGameSettings(legacy, hashes);
	Check(config.mode_name == "passembloss", "legacy mode name");
	Check(config.mode_version == 1, "legacy mode version");
	Check(config.settings_schema.size() == 6, "legacy settings schema count");
	Check(config.settings_values.size() == 6, "legacy settings value count");
	Check(config.slots.empty(), "legacy has no slots");
	Check(config.access.empty(), "legacy has no access rules");
	Check(config.mod_schema_hash == hashes.mod_schema_hash, "legacy schema hash");
	Check(config.behavior_hash == hashes.behavior_hash, "legacy behavior hash");
	Check(config.rules_hash != 0, "legacy rules hash");
	const NetworkGameSettingValue *cash = FindSetting(config, "initial_cash");
	Check(cash != nullptr && cash->int_value == 500, "legacy initial cash");

	const std::vector<std::uint8_t> bytes = SerializeNetworkGameSettings(config);
	Check(!bytes.empty(), "serialize");
	Check(
		bytes.size() >= 2 && bytes[0] == 4 && bytes[1] == 0,
		"serialized version 4"
	);

	NetworkGameSettings parsed;
	std::string error;
	Check(ParseNetworkGameSettings(bytes.data(), bytes.size(), &parsed, &error), "parse", error);
	Check(SameNetworkGameSettings(parsed, config), "roundtrip equal");
	Check(parsed.rules_hash == config.rules_hash, "hash roundtrip");

	NetworkGameSettingsSource changed = legacy;
	changed.mode_values[0] = 10;
	const NetworkGameSettings changed_config = BuildNetworkGameSettings(changed);
	Check(changed_config.rules_hash != config.rules_hash, "hash changes with parameter");

	std::vector<std::uint8_t> truncated = bytes;
	truncated.resize(truncated.size() - 1);
	Check(
		!ParseNetworkGameSettings(truncated.data(), truncated.size(), &parsed, &error),
		"truncated payload rejected"
	);

	std::vector<std::uint8_t> future = bytes;
	future[0] = 3;
	Check(
		!ParseNetworkGameSettings(future.data(), future.size(), &parsed, &error),
		"legacy wire version rejected"
	);

	// A schema 2 mode carries canonical slots, access, settings and both
	// aggregate hashes. The removed reserved fields must not reappear.
	const vangers::script::GameModeDefinition mode = ControlPointMode();
	std::vector<NetworkGameSettingValue> overrides;
	overrides.push_back(IntSetting("hold_ms", 45000));
	const NetworkGameSettings mod_config = BuildNetworkGameSettings(mode, overrides, hashes, &error);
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
	const NetworkGameSettingValue *hold = FindSetting(mod_config, "hold_ms");
	Check(
		hold != nullptr && hold->int_value == 45000,
		"mod setting override"
	);
	const NetworkGameSettingValue *label = FindSetting(mod_config, "label");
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
			[](const NetworkGameSettingSchema &setting) {
				return setting.name == "authority" || setting.name == "mode_schema_hash" ||
					   setting.name.rfind("authority.", 0) == 0;
			}
		) == mod_config.settings_schema.end(),
		"reserved fields are gone"
	);

	const std::vector<std::uint8_t> mod_bytes = SerializeNetworkGameSettings(mod_config);
	NetworkGameSettings mod_parsed;
	Check(
		ParseNetworkGameSettings(mod_bytes.data(), mod_bytes.size(), &mod_parsed, &error),
		"mod parse",
		error
	);
	Check(SameNetworkGameSettings(mod_parsed, mod_config), "mod roundtrip equal");

	NetworkGameSettings hash_mismatch = mod_parsed;
	hash_mismatch.mod_schema_hash ^= 1;
	Check(!SameNetworkGameSettings(hash_mismatch, mod_config), "schema hash mismatch differs");
	NetworkGameSettings behavior_mismatch = mod_parsed;
	behavior_mismatch.behavior_hash ^= 1;
	Check(!SameNetworkGameSettings(behavior_mismatch, mod_config), "behavior hash mismatch differs");

	overrides.clear();
	overrides.push_back(IntSetting("hold_ms", 999));
	error.clear();
	Check(
		BuildNetworkGameSettings(mode, overrides, hashes, &error).mode_name.empty(),
		"out of range override rejected"
	);
	Check(!error.empty(), "out of range override error", error);

	NetworkGameSettingValue unknown = IntSetting("unknown", 1);
	error.clear();
	Check(
		BuildNetworkGameSettings(mode, {unknown}, hashes, &error).mode_name.empty(),
		"unknown override rejected"
	);
	Check(!error.empty(), "unknown override error", error);

	vangers::script::GameModeDefinition bad_access = mode;
	bad_access.access_rules[0].slot = "missing";
	error.clear();
	Check(
		BuildNetworkGameSettings(bad_access, {}, hashes, &error).mode_name.empty(),
		"unknown access slot rejected"
	);

	NetworkGameSettings missing_value = mod_config;
	missing_value.settings_values.pop_back();
	Check(SerializeNetworkGameSettings(missing_value).empty(), "missing value not serializable");

	Check(
		NetworkGameSettingsAllows(
			mod_config,
			"example:control_point_marker",
			NetworkGameOperation::Create,
			true,
			true
		),
		"host may create a host slot object"
	);
	Check(
		!NetworkGameSettingsAllows(
			mod_config,
			"example:object/control_point_marker",
			NetworkGameOperation::Create,
			false,
			true
		),
		"non-host cannot create a host slot object"
	);
	Check(
		!NetworkGameSettingsAllows(
			mod_config,
			"example:object/control_point_marker",
			NetworkGameOperation::Update,
			false,
			true
		),
		"non-host cannot update a host slot object"
	);
	Check(
		NetworkGameSettingsAllows(
			mod_config,
			"example:control_point_result",
			NetworkGameOperation::Update,
			false,
			false
		),
		"everyone may update the result slot"
	);
	Check(
		!NetworkGameSettingsAllows(
			mod_config,
			"example:control_point_result",
			NetworkGameOperation::Delete,
			false,
			true
		),
		"non-host cannot delete the result slot"
	);
	Check(
		!NetworkGameSettingsAllows(
			mod_config,
			"turret:turret",
			NetworkGameOperation::Create,
			false,
			true
		),
		"side mod uses the mode default access"
	);

	vangers::script::GameModeDefinition owner_mode = mode;
	owner_mode.default_access = vangers::script::GameModeAccess::Owner;
	owner_mode.access_rules.clear();
	owner_mode.object_slots.clear();
	const NetworkGameSettings owner_config =
		BuildNetworkGameSettings(owner_mode, {}, hashes, &error);
	Check(!owner_config.mode_name.empty(), "owner config built", error);
	Check(
		NetworkGameSettingsAllows(
			owner_config,
			"turret:turret",
			NetworkGameOperation::Create,
			false,
			false
		),
		"owner access allows create"
	);
	Check(
		NetworkGameSettingsAllows(
			owner_config,
			"turret:turret",
			NetworkGameOperation::Update,
			false,
			true
		),
		"owner access allows owner update"
	);
	Check(
		!NetworkGameSettingsAllows(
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
		NetworkGameSettings changed_slot = mod_config;
		changed_slot.slots[0].object_name = "example:other_marker";
		const std::string detail =
			DescribeNetworkGameSettingsDifference(mod_config, changed_slot);
		Check(
			detail.find("slot `control_point`") != std::string::npos &&
				detail.find("example:control_point_marker") != std::string::npos,
			"config diff names slot and object",
			detail
		);
	}
	{
		NetworkGameSettings changed_setting = mod_config;
		for (NetworkGameSettingValue &value : changed_setting.settings_values) {
			if (value.name == "hold_ms") {
				value.int_value = 5000;
			}
		}
		FinalizeNetworkGameSettings(&changed_setting);
		const std::string detail =
			DescribeNetworkGameSettingsDifference(mod_config, changed_setting);
		Check(
			detail.find("setting `hold_ms`") != std::string::npos,
			"config diff names setting",
			detail
		);
	}
	{
		NetworkGameSettings changed_hash = mod_config;
		changed_hash.behavior_hash ^= 1;
		FinalizeNetworkGameSettings(&changed_hash);
		const std::string detail =
			DescribeNetworkGameSettingsDifference(mod_config, changed_hash);
		Check(
			detail.find("behavior_hash") != std::string::npos,
			"config diff names behavior hash",
			detail
		);
		Check(
			DescribeNetworkGameSettingsDifference(mod_config, mod_config).empty(),
			"equal configs have no diff"
		);
	}
	return failures == 0 ? 0 : 1;
}
