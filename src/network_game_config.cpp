#include "network_game_config.h"

#include "multiplayer.h"
#include "script/game_mode.h"

#include <algorithm>
#include <iomanip>
#include <set>
#include <sstream>
#include <unordered_map>

namespace vangers::network {

namespace {

constexpr std::uint64_t kFnvOffset = 0xcbf29ce484222325ull;
constexpr std::uint64_t kFnvPrime = 0x100000001b3ull;

std::string FormatHashForDiagnostic(std::uint64_t hash) {
	std::ostringstream output;
	output << std::hex << std::setw(16) << std::setfill('0') << hash;
	return output.str();
}

void HashBytes(std::uint64_t *hash, const std::uint8_t *data, std::size_t size) {
	for (std::size_t i = 0; i < size; ++i) {
		*hash ^= static_cast<std::uint64_t>(data[i]);
		*hash *= kFnvPrime;
	}
}

void HashU8(std::uint64_t *hash, std::uint8_t value) {
	HashBytes(hash, &value, 1);
}

void HashU16(std::uint64_t *hash, std::uint16_t value) {
	const std::uint8_t bytes[2] = {
		static_cast<std::uint8_t>(value & 0xff),
		static_cast<std::uint8_t>((value >> 8) & 0xff),
	};
	HashBytes(hash, bytes, sizeof(bytes));
}

void HashU64(std::uint64_t *hash, std::uint64_t value) {
	std::uint8_t bytes[8];
	for (int i = 0; i < 8; ++i) {
		bytes[i] = static_cast<std::uint8_t>((value >> (i * 8)) & 0xff);
	}
	HashBytes(hash, bytes, sizeof(bytes));
}

void HashI64(std::uint64_t *hash, std::int64_t value) {
	HashU64(hash, static_cast<std::uint64_t>(value));
}

void HashString(std::uint64_t *hash, const std::string &value) {
	HashU16(hash, static_cast<std::uint16_t>(value.size()));
	HashBytes(hash, reinterpret_cast<const std::uint8_t *>(value.data()), value.size());
}

void AppendU8(std::vector<std::uint8_t> *out, std::uint8_t value) {
	out->push_back(value);
}

void AppendU16(std::vector<std::uint8_t> *out, std::uint16_t value) {
	out->push_back(static_cast<std::uint8_t>(value & 0xff));
	out->push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
}

void AppendU64(std::vector<std::uint8_t> *out, std::uint64_t value) {
	for (int i = 0; i < 8; ++i) {
		out->push_back(static_cast<std::uint8_t>((value >> (i * 8)) & 0xff));
	}
}

void AppendI64(std::vector<std::uint8_t> *out, std::int64_t value) {
	AppendU64(out, static_cast<std::uint64_t>(value));
}

void AppendString(std::vector<std::uint8_t> *out, const std::string &value) {
	AppendU16(out, static_cast<std::uint16_t>(value.size()));
	out->insert(out->end(), value.begin(), value.end());
}

struct Cursor {
	const std::uint8_t *data = nullptr;
	std::size_t size = 0;
	std::size_t offset = 0;

	bool ReadU8(std::uint8_t *value) {
		if (offset + 1 > size) {
			return false;
		}
		*value = data[offset++];
		return true;
	}

	bool ReadU16(std::uint16_t *value) {
		if (offset + 2 > size) {
			return false;
		}
		*value = static_cast<std::uint16_t>(data[offset]) |
				 (static_cast<std::uint16_t>(data[offset + 1]) << 8);
		offset += 2;
		return true;
	}

	bool ReadU64(std::uint64_t *value) {
		if (offset + 8 > size) {
			return false;
		}
		*value = 0;
		for (int i = 0; i < 8; ++i) {
			*value |= static_cast<std::uint64_t>(data[offset + i]) << (i * 8);
		}
		offset += 8;
		return true;
	}

	bool ReadI64(std::int64_t *value) {
		std::uint64_t raw = 0;
		if (!ReadU64(&raw)) {
			return false;
		}
		*value = static_cast<std::int64_t>(raw);
		return true;
	}

	bool ReadString(std::size_t max, std::string *value) {
		std::uint16_t length = 0;
		if (!ReadU16(&length) || length > max || offset + length > size) {
			return false;
		}
		value->assign(reinterpret_cast<const char *>(data + offset), length);
		offset += length;
		return true;
	}
};

bool IsValueType(std::uint8_t type) {
	return type == 1 || type == 2 || type == 3;
}

bool IsAccess(NetworkGameAccess access) {
	return access == NetworkGameAccess::Owner || access == NetworkGameAccess::Host ||
		   access == NetworkGameAccess::Everyone;
}

bool IsSafeText(std::string_view text, std::size_t max) {
	return text.size() <= max && text.find('\0') == std::string_view::npos;
}

NetworkGameAccess ToAccess(script::GameModeAuthority authority) {
	switch (authority) {
	case script::GameModeAuthority::Self:
		return NetworkGameAccess::Owner;
	case script::GameModeAuthority::Host:
		return NetworkGameAccess::Host;
	case script::GameModeAuthority::Shared:
		return NetworkGameAccess::Everyone;
	}
	return NetworkGameAccess::Owner;
}

void NormalizeValue(NetworkGameConfigSettingValue *value) {
	if (value->type == 2) {
		value->int_value = value->int_value != 0 ? 1 : 0;
		value->text_value.clear();
	} else if (value->type == 3) {
		value->int_value = 0;
	} else {
		value->text_value.clear();
	}
}

bool Fail(const std::string &message, std::string *error) {
	if (error != nullptr) {
		*error = message;
	}
	return false;
}

void AddLegacySetting(
	NetworkGameConfig *config,
	const std::string &name,
	std::int64_t value
) {
	NetworkGameConfigSettingSchema schema;
	schema.name = name;
	schema.type = 1;
	config->settings_schema.push_back(std::move(schema));

	NetworkGameConfigSettingValue setting;
	setting.name = name;
	setting.type = 1;
	setting.int_value = value;
	config->settings_values.push_back(std::move(setting));
}

void AddModeFields(const NetworkGameConfigSource &source, NetworkGameConfig *config) {
	switch (source.game_type) {
	case 0: // VAN_WAR
		AddLegacySetting(config, "nascency", source.mode_values[0]);
		AddLegacySetting(config, "team_mode", source.mode_values[1]);
		AddLegacySetting(config, "world_access", source.mode_values[2]);
		AddLegacySetting(config, "max_kills", source.mode_values[3]);
		AddLegacySetting(config, "max_time", source.mode_values[4]);
		break;
	case 1: // MECHOSOMA
		AddLegacySetting(config, "world", source.mode_values[0]);
		AddLegacySetting(config, "product_quantity1", source.mode_values[1]);
		AddLegacySetting(config, "product_quantity2", source.mode_values[2]);
		AddLegacySetting(config, "one_at_a_time", source.mode_values[3]);
		AddLegacySetting(config, "team_mode", source.mode_values[4]);
		break;
	case 2: // PASSEMBLOSS
		AddLegacySetting(config, "checkpoints_number", source.mode_values[0]);
		AddLegacySetting(config, "random_escave", source.mode_values[1]);
		break;
	case 5: // MUSTODONT
		AddLegacySetting(config, "unique_mechos_name", source.mode_values[0]);
		AddLegacySetting(config, "team_mode", source.mode_values[1]);
		break;
	default: // HUNTAGE, unconfigured and unknown modes
		break;
	}
}

const char *ModeName(int game_type) {	switch (game_type) {
	case VAN_WAR:
		return "van_war";
	case MECHOSOMA:
		return "mechosoma";
	case PASSEMBLOSS:
		return "passembloss";
	case HUNTAGE:
		return "huntage";
	case MUSTODONT:
		return "mustodont";
	default:
		return "unconfigured";
	}
}

std::string CanonicalObjectName(std::string_view name) {
	const std::size_t colon = name.find(':');
	if (colon == std::string_view::npos ||
		name.find('/', colon + 1) != std::string_view::npos) {
		return std::string(name);
	}
	std::string canonical(name.substr(0, colon + 1));
	canonical += "object/";
	canonical += name.substr(colon + 1);
	return canonical;
}

} // namespace

const char *NetworkGameAccessName(NetworkGameAccess access) {
	switch (access) {
	case NetworkGameAccess::Owner:
		return "owner";
	case NetworkGameAccess::Host:
		return "host";
	case NetworkGameAccess::Everyone:
		return "everyone";
	}
	return "owner";
}

bool ParseNetworkGameAccess(std::string_view text, NetworkGameAccess *access) {
	if (access == nullptr) {
		return false;
	}
	if (text == "owner") {
		*access = NetworkGameAccess::Owner;
		return true;
	}
	if (text == "host") {
		*access = NetworkGameAccess::Host;
		return true;
	}
	if (text == "everyone") {
		*access = NetworkGameAccess::Everyone;
		return true;
	}
	return false;
}

void FinalizeNetworkGameConfig(NetworkGameConfig *config) {
	if (config == nullptr) {
		return;
	}
	std::sort(
		config->slots.begin(),
		config->slots.end(),
		[](const NetworkGameConfigSlot &a, const NetworkGameConfigSlot &b) {
			return a.slot < b.slot;
		}
	);
	std::sort(
		config->access.begin(),
		config->access.end(),
		[](const NetworkGameConfigAccess &a, const NetworkGameConfigAccess &b) {
			return a.slot < b.slot;
		}
	);
	std::sort(
		config->settings_schema.begin(),
		config->settings_schema.end(),
		[](const NetworkGameConfigSettingSchema &a, const NetworkGameConfigSettingSchema &b) {
			return a.name < b.name;
		}
	);
	std::sort(
		config->settings_values.begin(),
		config->settings_values.end(),
		[](const NetworkGameConfigSettingValue &a, const NetworkGameConfigSettingValue &b) {
			return a.name < b.name;
		}
	);
	config->rules_hash = ComputeNetworkGameConfigHash(*config);
}

std::uint64_t ComputeNetworkGameConfigHash(const NetworkGameConfig &config) {
	std::uint64_t hash = kFnvOffset;
	HashString(&hash, config.mode_name);
	HashU16(&hash, config.mode_version);
	HashU16(&hash, static_cast<std::uint16_t>(config.slots.size()));
	for (const NetworkGameConfigSlot &slot : config.slots) {
		HashString(&hash, slot.slot);
		HashString(&hash, slot.object_name);
	}
	HashU16(&hash, static_cast<std::uint16_t>(config.access.size()));
	for (const NetworkGameConfigAccess &access : config.access) {
		HashString(&hash, access.slot);
		HashU8(&hash, static_cast<std::uint8_t>(access.create));
		HashU8(&hash, static_cast<std::uint8_t>(access.update));
		HashU8(&hash, static_cast<std::uint8_t>(access.remove));
	}
	HashU8(&hash, static_cast<std::uint8_t>(config.default_access));
	HashU16(&hash, static_cast<std::uint16_t>(config.settings_schema.size()));
	for (const NetworkGameConfigSettingSchema &setting : config.settings_schema) {
		HashString(&hash, setting.name);
		HashU8(&hash, setting.type);
		HashI64(&hash, setting.min_value);
		HashI64(&hash, setting.max_value);
		HashU16(&hash, setting.max_text_bytes);
	}
	HashU16(&hash, static_cast<std::uint16_t>(config.settings_values.size()));
	for (const NetworkGameConfigSettingValue &value : config.settings_values) {
		HashString(&hash, value.name);
		HashU8(&hash, value.type);
		HashI64(&hash, value.int_value);
		HashString(&hash, value.text_value);
	}
	HashU64(&hash, config.mod_schema_hash);
	HashU64(&hash, config.behavior_hash);
	return hash;
}

bool ValidateNetworkGameConfig(const NetworkGameConfig &config, std::string *error) {
	if (config.mode_name.empty() || !IsSafeText(config.mode_name, kMaxGameConfigNameBytes)) {
		return Fail("game config mode name is empty or too long", error);
	}
	if (config.slots.size() > kMaxGameConfigSlots) {
		return Fail("game config has too many slots", error);
	}
	if (config.access.size() > kMaxGameConfigSlots) {
		return Fail("game config has too many access rules", error);
	}
	if (config.settings_schema.size() > kMaxGameConfigSettings ||
		config.settings_values.size() > kMaxGameConfigSettings) {
		return Fail("game config has too many settings", error);
	}
	if (!IsAccess(config.default_access)) {
		return Fail("game config default access is invalid", error);
	}

	std::set<std::string> slot_names;
	for (const NetworkGameConfigSlot &slot : config.slots) {
		if (slot.slot.empty() || !IsSafeText(slot.slot, kMaxGameConfigNameBytes)) {
			return Fail("game config slot name is empty or too long", error);
		}
		if (!IsSafeText(slot.object_name, kMaxGameConfigObjectNameBytes) ||
			slot.object_name.empty()) {
			return Fail("game config slot object name is empty or too long", error);
		}
		if (!slot_names.insert(slot.slot).second) {
			return Fail("game config has duplicate slot '" + slot.slot + "'", error);
		}
	}

	std::set<std::string> access_slots;
	for (const NetworkGameConfigAccess &access : config.access) {
		if (access_slots.find(access.slot) != access_slots.end()) {
			return Fail("game config has duplicate access rule '" + access.slot + "'", error);
		}
		if (slot_names.find(access.slot) == slot_names.end()) {
			return Fail("game config access rule references an unknown slot", error);
		}
		if (!IsAccess(access.create) || !IsAccess(access.update) ||
			!IsAccess(access.remove)) {
			return Fail("game config access rule value is invalid", error);
		}
		access_slots.insert(access.slot);
	}

	std::unordered_map<std::string, const NetworkGameConfigSettingSchema *> schema;
	for (const NetworkGameConfigSettingSchema &setting : config.settings_schema) {
		if (setting.name.empty() || !IsSafeText(setting.name, kMaxGameConfigNameBytes)) {
			return Fail("game config setting name is empty or too long", error);
		}
		if (!IsValueType(setting.type)) {
			return Fail("game config setting type is invalid", error);
		}
		if (setting.max_text_bytes == 0 || setting.max_text_bytes > kMaxGameConfigTextBytes) {
			return Fail("game config setting max text is out of range", error);
		}
		if (setting.type == 1 && setting.min_value > setting.max_value) {
			return Fail("game config setting range is inverted", error);
		}
		if (!schema.emplace(setting.name, &setting).second) {
			return Fail("game config has duplicate setting '" + setting.name + "'", error);
		}
	}

	std::set<std::string> value_names;
	for (const NetworkGameConfigSettingValue &value : config.settings_values) {
		const auto found = schema.find(value.name);
		if (found == schema.end()) {
			return Fail("game config value references an unknown setting '" + value.name + "'", error);
		}
		if (!value_names.insert(value.name).second) {
			return Fail("game config has duplicate value '" + value.name + "'", error);
		}
		const NetworkGameConfigSettingSchema &declared = *found->second;
		if (value.type != declared.type) {
			return Fail("game config value type differs from setting '" + value.name + "'", error);
		}
		if (declared.type == 2 && value.int_value != 0 && value.int_value != 1) {
			return Fail("game config bool value is not 0 or 1", error);
		}
		// Legacy content modes leave min=max=0 and do not declare a range.
		const bool has_range = declared.min_value != 0 || declared.max_value != 0;
		if (declared.type == 1 && has_range &&
			(value.int_value < declared.min_value || value.int_value > declared.max_value)) {
			return Fail("game config value is outside setting '" + value.name + "'", error);
		}
		if (declared.type == 3 &&
			!IsSafeText(value.text_value, declared.max_text_bytes)) {
			return Fail("game config text value exceeds setting '" + value.name + "'", error);
		}
	}
	if (value_names.size() != schema.size()) {
		return Fail("game config does not declare a value for every setting", error);
	}
	return true;
}

bool SameNetworkGameConfig(const NetworkGameConfig &a, const NetworkGameConfig &b) {
	if (a.mode_name != b.mode_name || a.mode_version != b.mode_version ||
		a.default_access != b.default_access ||
		a.mod_schema_hash != b.mod_schema_hash || a.behavior_hash != b.behavior_hash ||
		a.rules_hash != b.rules_hash || a.slots.size() != b.slots.size() ||
		a.access.size() != b.access.size() ||
		a.settings_schema.size() != b.settings_schema.size() ||
		a.settings_values.size() != b.settings_values.size()) {
		return false;
	}
	return std::equal(
			   a.slots.begin(),
			   a.slots.end(),
			   b.slots.begin(),
			   [](const NetworkGameConfigSlot &left, const NetworkGameConfigSlot &right) {
				   return left.slot == right.slot && left.object_name == right.object_name;
			   }
		   ) &&
		   std::equal(
			   a.access.begin(),
			   a.access.end(),
			   b.access.begin(),
			   [](const NetworkGameConfigAccess &left, const NetworkGameConfigAccess &right) {
				   return left.slot == right.slot && left.create == right.create &&
						  left.update == right.update && left.remove == right.remove;
			   }
		   ) &&
		   std::equal(
			   a.settings_schema.begin(),
			   a.settings_schema.end(),
			   b.settings_schema.begin(),
			   [](const NetworkGameConfigSettingSchema &left,
				  const NetworkGameConfigSettingSchema &right) {
				   return left.name == right.name && left.type == right.type &&
						  left.min_value == right.min_value &&
						  left.max_value == right.max_value &&
						  left.max_text_bytes == right.max_text_bytes;
			   }
		   ) &&
		   std::equal(
			   a.settings_values.begin(),
			   a.settings_values.end(),
			   b.settings_values.begin(),
			   [](const NetworkGameConfigSettingValue &left,
				  const NetworkGameConfigSettingValue &right) {
				   return left.name == right.name && left.type == right.type &&
						  left.int_value == right.int_value &&
						  left.text_value == right.text_value;
			   }
		   );
}

std::string DescribeNetworkGameConfigDifference(
	const NetworkGameConfig &expected,
	const NetworkGameConfig &actual
) {
	if (expected.mode_name != actual.mode_name) {
		return "mode expected `" + expected.mode_name + "`, got `" + actual.mode_name + "`";
	}
	if (expected.mode_version != actual.mode_version) {
		return "mode `" + expected.mode_name + "` version expected " +
			   std::to_string(expected.mode_version) + ", got " +
			   std::to_string(actual.mode_version);
	}
	for (const NetworkGameConfigSlot &left : expected.slots) {
		const auto found = std::find_if(
			actual.slots.begin(),
			actual.slots.end(),
			[&](const NetworkGameConfigSlot &right) { return right.slot == left.slot; }
		);
		if (found == actual.slots.end()) {
			return "slot `" + left.slot + "` (`" + left.object_name + "`) is missing";
		}
		if (found->object_name != left.object_name) {
			return "slot `" + left.slot + "` expected object `" + left.object_name +
				   "`, got `" + found->object_name + "`";
		}
	}
	for (const NetworkGameConfigSlot &right : actual.slots) {
		const auto found = std::find_if(
			expected.slots.begin(),
			expected.slots.end(),
			[&](const NetworkGameConfigSlot &left) { return left.slot == right.slot; }
		);
		if (found == expected.slots.end()) {
			return "unexpected slot `" + right.slot + "` (`" + right.object_name + "`)";
		}
	}
	for (const NetworkGameConfigAccess &left : expected.access) {
		const auto found = std::find_if(
			actual.access.begin(),
			actual.access.end(),
			[&](const NetworkGameConfigAccess &right) { return right.slot == left.slot; }
		);
		if (found == actual.access.end()) {
			return "access rule for slot `" + left.slot + "` is missing";
		}
		if (found->create != left.create || found->update != left.update ||
			found->remove != left.remove) {
			return "access rule for slot `" + left.slot + "` differs";
		}
	}
	if (expected.default_access != actual.default_access) {
		return std::string("default_access expected ") +
			   NetworkGameAccessName(expected.default_access) + ", got " +
			   NetworkGameAccessName(actual.default_access);
	}
	for (const NetworkGameConfigSettingSchema &left : expected.settings_schema) {
		const auto found = std::find_if(
			actual.settings_schema.begin(),
			actual.settings_schema.end(),
			[&](const NetworkGameConfigSettingSchema &right) { return right.name == left.name; }
		);
		if (found == actual.settings_schema.end()) {
			return "setting `" + left.name + "` schema is missing";
		}
		if (found->type != left.type || found->min_value != left.min_value ||
			found->max_value != left.max_value || found->max_text_bytes != left.max_text_bytes) {
			return "setting `" + left.name + "` schema differs";
		}
	}
	for (const NetworkGameConfigSettingValue &left : expected.settings_values) {
		const auto found = std::find_if(
			actual.settings_values.begin(),
			actual.settings_values.end(),
			[&](const NetworkGameConfigSettingValue &right) { return right.name == left.name; }
		);
		if (found == actual.settings_values.end()) {
			return "setting `" + left.name + "` value is missing";
		}
		if (found->type != left.type || found->int_value != left.int_value ||
			found->text_value != left.text_value) {
			return "setting `" + left.name + "` value differs";
		}
	}
	if (expected.mod_schema_hash != actual.mod_schema_hash) {
		return "mod_schema_hash expected " + FormatHashForDiagnostic(expected.mod_schema_hash) +
			   ", got " + FormatHashForDiagnostic(actual.mod_schema_hash);
	}
	if (expected.behavior_hash != actual.behavior_hash) {
		return "behavior_hash expected " + FormatHashForDiagnostic(expected.behavior_hash) +
			   ", got " + FormatHashForDiagnostic(actual.behavior_hash);
	}
	if (expected.rules_hash != actual.rules_hash) {
		return "rules_hash expected " + FormatHashForDiagnostic(expected.rules_hash) +
			   ", got " + FormatHashForDiagnostic(actual.rules_hash);
	}
	return {};
}

bool NetworkGameConfigAllows(
	const NetworkGameConfig &config,
	std::string_view object_name,
	NetworkGameOperation operation,
	bool is_host,
	bool is_owner
) {
	const std::string canonical = CanonicalObjectName(object_name);
	std::string slot;
	for (const NetworkGameConfigSlot &entry : config.slots) {
		if (CanonicalObjectName(entry.object_name) == canonical) {
			slot = entry.slot;
			break;
		}
	}
	NetworkGameAccess access = config.default_access;
	if (!slot.empty()) {
		for (const NetworkGameConfigAccess &rule : config.access) {
			if (rule.slot != slot) {
				continue;
			}
			if (operation == NetworkGameOperation::Create) {
				access = rule.create;
			} else if (operation == NetworkGameOperation::Update) {
				access = rule.update;
			} else {
				access = rule.remove;
			}
			break;
		}
	}
	switch (access) {
	case NetworkGameAccess::Owner:
		return operation == NetworkGameOperation::Create || is_owner;
	case NetworkGameAccess::Host:
		return is_host;
	case NetworkGameAccess::Everyone:
		return true;
	}
	return false;
}

NetworkGameConfig BuildNetworkGameConfig(
	const NetworkGameConfigSource &source,
	const NetworkGameConfigHashes &hashes
) {
	NetworkGameConfig config;
	config.mode_name = ModeName(source.game_type);
	config.mode_version = 1;
	config.mod_schema_hash = hashes.mod_schema_hash;
	config.behavior_hash = hashes.behavior_hash;

	AddLegacySetting(&config, "artefacts_using", source.artefacts_using);
	AddLegacySetting(&config, "color", source.color);
	AddLegacySetting(&config, "in_escave_time", source.in_escave_time);
	AddLegacySetting(&config, "initial_cash", source.initial_cash);
	AddModeFields(source, &config);
	FinalizeNetworkGameConfig(&config);
	if (!ValidateNetworkGameConfig(config, nullptr)) {
		return NetworkGameConfig{};
	}
	return config;
}

NetworkGameConfig BuildNetworkGameConfig(
	const script::GameModeDefinition &mode,
	const std::vector<NetworkGameConfigSettingValue> &overrides,
	const NetworkGameConfigHashes &hashes,
	std::string *error
) {
	if (error != nullptr) {
		error->clear();
	}
	NetworkGameConfig config;
	config.mode_name = mode.name;
	config.mode_version = mode.version;
	config.mod_schema_hash = hashes.mod_schema_hash;
	config.behavior_hash = hashes.behavior_hash;
	config.default_access = ToAccess(mode.authority);

	config.slots.reserve(mode.object_slots.size());
	for (const script::GameModeObjectSlot &slot : mode.object_slots) {
		NetworkGameConfigSlot config_slot;
		config_slot.slot = slot.slot;
		config_slot.object_name = slot.object_type;
		config.slots.push_back(std::move(config_slot));
	}
	config.access.reserve(mode.access_rules.size());
	for (const script::GameModeAccessRule &rule : mode.access_rules) {
		NetworkGameConfigAccess access;
		access.slot = rule.slot;
		access.create = ToAccess(rule.create);
		access.update = ToAccess(rule.update);
		access.remove = ToAccess(rule.remove);
		config.access.push_back(std::move(access));
	}

	config.settings_schema.reserve(mode.fields.size());
	config.settings_values.reserve(mode.fields.size());
	for (const script::GameModeField &field : mode.fields) {
		NetworkGameConfigSettingSchema schema;
		schema.name = field.name;
		schema.type = static_cast<std::uint8_t>(field.type);
		schema.min_value = field.min_value;
		schema.max_value = field.max_value;
		schema.max_text_bytes = static_cast<std::uint16_t>(
			std::max(0, std::min(field.max_text_bytes, static_cast<int>(kMaxGameConfigTextBytes)))
		);
		config.settings_schema.push_back(std::move(schema));

		NetworkGameConfigSettingValue value;
		value.name = field.name;
		value.type = static_cast<std::uint8_t>(field.type);
		value.int_value = field.int_value;
		value.text_value = field.text_value;
		NormalizeValue(&value);
		config.settings_values.push_back(std::move(value));
	}

	for (const NetworkGameConfigSettingValue &override_value : overrides) {
		const auto found = std::find_if(
			config.settings_values.begin(),
			config.settings_values.end(),
			[&](const NetworkGameConfigSettingValue &value) {
				return value.name == override_value.name;
			}
		);
		if (found == config.settings_values.end()) {
			if (error != nullptr) {
				*error = "game mode " + mode.name + " has no setting " + override_value.name;
			}
			return NetworkGameConfig{};
		}
		if (found->type != override_value.type) {
			if (error != nullptr) {
				*error = "game mode setting " + override_value.name + " has a different type";
			}
			return NetworkGameConfig{};
		}
		NetworkGameConfigSettingValue value = override_value;
		NormalizeValue(&value);
		*found = std::move(value);
	}

	FinalizeNetworkGameConfig(&config);
	std::string validation_error;
	if (!ValidateNetworkGameConfig(config, &validation_error)) {
		if (error != nullptr) {
			*error = "game mode " + mode.name + ": " + validation_error;
		}
		return NetworkGameConfig{};
	}
	return config;
}

std::vector<std::uint8_t> SerializeNetworkGameConfig(const NetworkGameConfig &config) {
	NetworkGameConfig sorted = config;
	FinalizeNetworkGameConfig(&sorted);
	if (!ValidateNetworkGameConfig(sorted, nullptr)) {
		return {};
	}

	std::vector<std::uint8_t> out;
	out.reserve(
		64 + sorted.slots.size() * 160 + sorted.settings_schema.size() * 40 +
		sorted.settings_values.size() * 96
	);
	AppendU16(&out, kGameConfigVersion);
	AppendString(&out, sorted.mode_name);
	AppendU16(&out, sorted.mode_version);

	AppendU16(&out, static_cast<std::uint16_t>(sorted.slots.size()));
	for (const NetworkGameConfigSlot &slot : sorted.slots) {
		AppendString(&out, slot.slot);
		AppendString(&out, slot.object_name);
	}

	AppendU16(&out, static_cast<std::uint16_t>(sorted.access.size()));
	for (const NetworkGameConfigAccess &access : sorted.access) {
		AppendString(&out, access.slot);
		AppendU8(&out, static_cast<std::uint8_t>(access.create));
		AppendU8(&out, static_cast<std::uint8_t>(access.update));
		AppendU8(&out, static_cast<std::uint8_t>(access.remove));
	}
	AppendU8(&out, static_cast<std::uint8_t>(sorted.default_access));

	AppendU16(&out, static_cast<std::uint16_t>(sorted.settings_schema.size()));
	for (const NetworkGameConfigSettingSchema &setting : sorted.settings_schema) {
		AppendString(&out, setting.name);
		AppendU8(&out, setting.type);
		AppendI64(&out, setting.min_value);
		AppendI64(&out, setting.max_value);
		AppendU16(&out, setting.max_text_bytes);
	}

	AppendU16(&out, static_cast<std::uint16_t>(sorted.settings_values.size()));
	for (const NetworkGameConfigSettingValue &value : sorted.settings_values) {
		AppendString(&out, value.name);
		AppendU8(&out, value.type);
		AppendI64(&out, value.int_value);
		AppendString(&out, value.text_value);
	}

	AppendU64(&out, sorted.mod_schema_hash);
	AppendU64(&out, sorted.behavior_hash);
	return out;
}

bool ParseNetworkGameConfig(
	const std::uint8_t *data,
	std::size_t size,
	NetworkGameConfig *config,
	std::string *error
) {
	if (config == nullptr) {
		if (error != nullptr) {
			*error = "game config destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	std::uint16_t version = 0;
	std::uint16_t mode_version = 0;
	std::uint16_t slot_count = 0;
	std::uint16_t access_count = 0;
	std::uint8_t default_access = 0;
	std::uint16_t schema_count = 0;
	std::uint16_t value_count = 0;
	NetworkGameConfig parsed;
	if (!cursor.ReadU16(&version) || version != kGameConfigVersion ||
		!cursor.ReadString(kMaxGameConfigNameBytes, &parsed.mode_name) ||
		!cursor.ReadU16(&mode_version) || !cursor.ReadU16(&slot_count) ||
		slot_count > kMaxGameConfigSlots) {
		if (error != nullptr) {
			*error = "game config payload is malformed";
		}
		return false;
	}
	parsed.mode_version = mode_version;
	parsed.slots.reserve(slot_count);
	for (std::uint16_t index = 0; index < slot_count; ++index) {
		NetworkGameConfigSlot slot;
		if (!cursor.ReadString(kMaxGameConfigNameBytes, &slot.slot) ||
			!cursor.ReadString(kMaxGameConfigObjectNameBytes, &slot.object_name)) {
			if (error != nullptr) {
				*error = "game config slot is truncated";
			}
			return false;
		}
		parsed.slots.push_back(std::move(slot));
	}

	if (!cursor.ReadU16(&access_count) || access_count > kMaxGameConfigSlots) {
		if (error != nullptr) {
			*error = "game config access list is malformed";
		}
		return false;
	}
	parsed.access.reserve(access_count);
	for (std::uint16_t index = 0; index < access_count; ++index) {
		NetworkGameConfigAccess access;
		std::uint8_t create = 0;
		std::uint8_t update = 0;
		std::uint8_t remove = 0;
		if (!cursor.ReadString(kMaxGameConfigNameBytes, &access.slot) ||
			!cursor.ReadU8(&create) || !cursor.ReadU8(&update) ||
			!cursor.ReadU8(&remove)) {
			if (error != nullptr) {
				*error = "game config access rule is truncated";
			}
			return false;
		}
		access.create = static_cast<NetworkGameAccess>(create);
		access.update = static_cast<NetworkGameAccess>(update);
		access.remove = static_cast<NetworkGameAccess>(remove);
		parsed.access.push_back(std::move(access));
	}
	if (!cursor.ReadU8(&default_access)) {
		if (error != nullptr) {
			*error = "game config default access is truncated";
		}
		return false;
	}
	parsed.default_access = static_cast<NetworkGameAccess>(default_access);

	if (!cursor.ReadU16(&schema_count) || schema_count > kMaxGameConfigSettings) {
		if (error != nullptr) {
			*error = "game config settings schema is malformed";
		}
		return false;
	}
	parsed.settings_schema.reserve(schema_count);
	for (std::uint16_t index = 0; index < schema_count; ++index) {
		NetworkGameConfigSettingSchema setting;
		if (!cursor.ReadString(kMaxGameConfigNameBytes, &setting.name) ||
			!cursor.ReadU8(&setting.type) || !cursor.ReadI64(&setting.min_value) ||
			!cursor.ReadI64(&setting.max_value) ||
			!cursor.ReadU16(&setting.max_text_bytes)) {
			if (error != nullptr) {
				*error = "game config setting schema is truncated";
			}
			return false;
		}
		parsed.settings_schema.push_back(std::move(setting));
	}

	if (!cursor.ReadU16(&value_count) || value_count > kMaxGameConfigSettings) {
		if (error != nullptr) {
			*error = "game config settings values are malformed";
		}
		return false;
	}
	parsed.settings_values.reserve(value_count);
	for (std::uint16_t index = 0; index < value_count; ++index) {
		NetworkGameConfigSettingValue value;
		if (!cursor.ReadString(kMaxGameConfigNameBytes, &value.name) ||
			!cursor.ReadU8(&value.type) || !cursor.ReadI64(&value.int_value) ||
			!cursor.ReadString(kMaxGameConfigTextBytes, &value.text_value)) {
			if (error != nullptr) {
				*error = "game config setting value is truncated";
			}
			return false;
		}
		parsed.settings_values.push_back(std::move(value));
	}

	if (!cursor.ReadU64(&parsed.mod_schema_hash) ||
		!cursor.ReadU64(&parsed.behavior_hash)) {
		if (error != nullptr) {
			*error = "game config hashes are truncated";
		}
		return false;
	}
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "game config has trailing bytes";
		}
		return false;
	}

	FinalizeNetworkGameConfig(&parsed);
	std::string validation_error;
	if (!ValidateNetworkGameConfig(parsed, &validation_error)) {
		if (error != nullptr) {
			*error = "game config: " + validation_error;
		}
		return false;
	}
	*config = std::move(parsed);
	return true;
}

} // namespace vangers::network
