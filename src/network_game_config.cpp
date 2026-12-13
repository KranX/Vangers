#include "network_game_config.h"

#include "multiplayer.h"
#include "script/game_mode.h"

#include <algorithm>

namespace vangers::network {

namespace {

constexpr std::uint64_t kFnvOffset = 0xcbf29ce484222325ull;
constexpr std::uint64_t kFnvPrime = 0x100000001b3ull;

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

NetworkGameConfigField IntField(const char *name, std::int64_t value) {
	NetworkGameConfigField field;
	field.name = name;
	field.type = 1;
	field.int_value = value;
	return field;
}

NetworkGameConfigField TextField(std::string_view name, const std::string &value) {
	NetworkGameConfigField field;
	field.name.assign(name.data(), name.size());
	field.type = 3;
	field.text_value = value;
	return field;
}

void AddModeFields(const NetworkGameConfigSource &source, NetworkGameConfig *config) {
	switch (source.game_type) {
	case 0: // VAN_WAR
		config->fields.push_back(IntField("nascency", source.mode_values[0]));
		config->fields.push_back(IntField("team_mode", source.mode_values[1]));
		config->fields.push_back(IntField("world_access", source.mode_values[2]));
		config->fields.push_back(IntField("max_kills", source.mode_values[3]));
		config->fields.push_back(IntField("max_time", source.mode_values[4]));
		break;
	case 1: // MECHOSOMA
		config->fields.push_back(IntField("world", source.mode_values[0]));
		config->fields.push_back(IntField("product_quantity1", source.mode_values[1]));
		config->fields.push_back(IntField("product_quantity2", source.mode_values[2]));
		config->fields.push_back(IntField("one_at_a_time", source.mode_values[3]));
		config->fields.push_back(IntField("team_mode", source.mode_values[4]));
		break;
	case 2: // PASSEMBLOSS
		config->fields.push_back(IntField("checkpoints_number", source.mode_values[0]));
		config->fields.push_back(IntField("random_escave", source.mode_values[1]));
		break;
	case 5: // MUSTODONT
		config->fields.push_back(IntField("unique_mechos_name", source.mode_values[0]));
		config->fields.push_back(IntField("team_mode", source.mode_values[1]));
		break;
	default: // HUNTAGE, unconfigured and unknown modes
		break;
	}
}

const char *ModeName(int game_type) {
	switch (game_type) {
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

} // namespace

void FinalizeNetworkGameConfig(NetworkGameConfig *config) {
	if (config == nullptr) {
		return;
	}
	std::sort(
		config->fields.begin(),
		config->fields.end(),
		[](const NetworkGameConfigField &a, const NetworkGameConfigField &b) {
			return a.name < b.name;
		}
	);
	config->rules_hash = ComputeNetworkGameConfigHash(*config);
}

std::uint64_t ComputeNetworkGameConfigHash(const NetworkGameConfig &config) {
	std::uint64_t hash = kFnvOffset;
	HashString(&hash, config.mode_name);
	HashU16(&hash, config.mode_version);
	HashU64(&hash, config.rng_seed);
	HashU16(&hash, static_cast<std::uint16_t>(config.fields.size()));
	for (const NetworkGameConfigField &field : config.fields) {
		HashString(&hash, field.name);
		HashU8(&hash, field.type);
		HashU64(&hash, static_cast<std::uint64_t>(field.int_value));
		HashString(&hash, field.text_value);
	}
	return hash;
}

bool SameNetworkGameConfig(const NetworkGameConfig &a, const NetworkGameConfig &b) {
	return a.mode_name == b.mode_name && a.mode_version == b.mode_version &&
		   a.rng_seed == b.rng_seed && a.rules_hash == b.rules_hash &&
		   a.fields.size() == b.fields.size() &&
		   std::equal(
			   a.fields.begin(),
			   a.fields.end(),
			   b.fields.begin(),
			   [](const NetworkGameConfigField &left, const NetworkGameConfigField &right) {
				   return left.name == right.name && left.type == right.type &&
						  left.int_value == right.int_value && left.text_value == right.text_value;
			   }
		   );
}

NetworkGameConfig BuildNetworkGameConfig(const NetworkGameConfigSource &source) {
	NetworkGameConfig config;
	config.mode_name = ModeName(source.game_type);
	config.mode_version = 1;
	config.rng_seed = static_cast<std::uint64_t>(source.initial_rnd);

	config.fields.push_back(IntField("color", source.color));
	config.fields.push_back(IntField("in_escave_time", source.in_escave_time));
	config.fields.push_back(IntField("initial_cash", source.initial_cash));
	config.fields.push_back(IntField("artefacts_using", source.artefacts_using));
	AddModeFields(source, &config);
	FinalizeNetworkGameConfig(&config);
	return config;
}

NetworkGameConfig BuildNetworkGameConfig(
	const script::GameModeDefinition &mode,
	std::uint64_t rng_seed,
	const std::vector<NetworkGameConfigField> &overrides,
	std::string *error
) {
	NetworkGameConfig config;
	config.mode_name = mode.name;
	config.mode_version = mode.version;
	config.rng_seed = rng_seed;

	for (const script::GameModeField &schema : mode.fields) {
		NetworkGameConfigField field;
		field.name = schema.name;
		field.type = static_cast<std::uint8_t>(schema.type);
		field.int_value = schema.int_value;
		field.text_value = schema.text_value;
		config.fields.push_back(std::move(field));
	}

	for (const NetworkGameConfigField &override_value : overrides) {
		const auto found = std::find_if(
			config.fields.begin(),
			config.fields.end(),
			[&](const NetworkGameConfigField &field) {
				return field.name == override_value.name;
			}
		);
		if (found == config.fields.end()) {
			if (error != nullptr) {
				*error = "game mode " + mode.name + " has no field " + override_value.name;
			}
			return NetworkGameConfig{};
		}
		if (found->type != override_value.type) {
			if (error != nullptr) {
				*error = "game mode field " + override_value.name + " has a different type";
			}
			return NetworkGameConfig{};
		}
		NetworkGameConfigField value = override_value;
		if (value.type == 2) {
			value.int_value = value.int_value != 0 ? 1 : 0;
		}
		if (value.type == 3) {
			value.int_value = 0;
		} else {
			value.text_value.clear();
		}
		*found = std::move(value);
	}

	if (mode.schema_hash == 0) {
		if (error != nullptr) {
			*error = "game mode schema was not validated";
		}
		return NetworkGameConfig{};
	}
	NetworkGameConfigField schema_hash;
	schema_hash.name = kGameModeSchemaHashField;
	schema_hash.type = 1;
	schema_hash.int_value = static_cast<std::int64_t>(mode.schema_hash);
	config.fields.push_back(std::move(schema_hash));
	config.fields.push_back(
		TextField(kAuthorityField, script::GameModeAuthorityName(mode.authority))
	);
	config.fields.push_back(TextField(kAuthorityRoleField, mode.role_field));
	for (const script::GameModeAuthorityRule &rule : mode.authority_rules) {
		const std::string prefix = std::string(kAuthorityRolePrefix) + rule.role;
		config.fields.push_back(TextField(
			(prefix + kAuthorityCreateSuffix).c_str(),
			script::GameModeAuthorityName(rule.create)
		));
		config.fields.push_back(TextField(
			(prefix + kAuthorityUpdateSuffix).c_str(),
			script::GameModeAuthorityName(rule.update)
		));
		config.fields.push_back(TextField(
			(prefix + kAuthorityDeleteSuffix).c_str(),
			script::GameModeAuthorityName(rule.remove)
		));
	}
	FinalizeNetworkGameConfig(&config);
	return config;
}

bool IsReservedNetworkGameConfigField(std::string_view name) {
	if (name == kGameModeSchemaHashField || name == kAuthorityField) {
		return true;
	}
	return name.compare(0, std::string_view(kAuthorityRolePrefix).size(), kAuthorityRolePrefix) == 0;
}

std::vector<std::uint8_t> SerializeNetworkGameConfig(const NetworkGameConfig &config) {
	if (config.fields.size() > kMaxGameConfigFields) {
		return {};
	}
	for (const NetworkGameConfigField &field : config.fields) {
		if (field.name.size() > kMaxGameConfigNameBytes ||
			field.text_value.size() > kMaxGameConfigTextBytes) {
			return {};
		}
	}

	NetworkGameConfig sorted = config;
	FinalizeNetworkGameConfig(&sorted);

	std::vector<std::uint8_t> out;
	out.reserve(64 + sorted.fields.size() * 96);
	AppendU16(&out, kGameConfigVersion);
	AppendString(&out, sorted.mode_name);
	AppendU16(&out, sorted.mode_version);
	AppendU64(&out, sorted.rng_seed);
	AppendU64(&out, sorted.rules_hash);
	AppendU16(&out, static_cast<std::uint16_t>(sorted.fields.size()));
	for (const NetworkGameConfigField &field : sorted.fields) {
		AppendString(&out, field.name);
		AppendU8(&out, field.type);
		AppendU64(&out, static_cast<std::uint64_t>(field.int_value));
		AppendString(&out, field.text_value);
	}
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
	std::uint64_t rng_seed = 0;
	std::uint64_t declared_hash = 0;
	std::uint16_t count = 0;
	NetworkGameConfig parsed;
	if (!cursor.ReadU16(&version) || version != kGameConfigVersion ||
		!cursor.ReadString(kMaxGameConfigNameBytes, &parsed.mode_name) ||
		!cursor.ReadU16(&mode_version) || !cursor.ReadU64(&rng_seed) ||
		!cursor.ReadU64(&declared_hash) || !cursor.ReadU16(&count)) {
		if (error != nullptr) {
			*error = "game config payload is malformed";
		}
		return false;
	}
	if (count > kMaxGameConfigFields) {
		if (error != nullptr) {
			*error = "game config has too many fields";
		}
		return false;
	}
	parsed.mode_version = mode_version;
	parsed.rng_seed = rng_seed;
	parsed.fields.reserve(count);
	for (std::uint16_t index = 0; index < count; ++index) {
		NetworkGameConfigField field;
		std::uint64_t int_value = 0;
		if (!cursor.ReadString(kMaxGameConfigNameBytes, &field.name) ||
			!cursor.ReadU8(&field.type) || !cursor.ReadU64(&int_value) ||
			!cursor.ReadString(kMaxGameConfigTextBytes, &field.text_value)) {
			if (error != nullptr) {
				*error = "game config field is truncated";
			}
			return false;
		}
		field.int_value = static_cast<std::int64_t>(int_value);
		parsed.fields.push_back(std::move(field));
	}
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "game config has trailing bytes";
		}
		return false;
	}

	FinalizeNetworkGameConfig(&parsed);
	if (parsed.rules_hash != declared_hash) {
		if (error != nullptr) {
			*error = "game config rules hash mismatch";
		}
		return false;
	}
	*config = std::move(parsed);
	return true;
}

} // namespace vangers::network
