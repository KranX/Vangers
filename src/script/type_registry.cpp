#include "script/type_registry.h"

#include "script/game_data.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace vangers::script {
namespace {

constexpr std::uint32_t kFirstScriptedRuntimeId = 0x10000;
constexpr std::uint64_t kFnvOffset = 14695981039346656037ull;
constexpr std::uint64_t kFnvPrime = 1099511628211ull;

struct ParsedName {
	std::string_view namespace_name;
	std::string_view category;
	std::string_view leaf;
};

std::string_view Trim(std::string_view text) {
	while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
		text.remove_prefix(1);
	}
	while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
		text.remove_suffix(1);
	}
	return text;
}

bool IsNameCharacter(char character) {
	const unsigned char value = static_cast<unsigned char>(character);
	return std::isalnum(value) != 0 || character == '_' || character == '-' || character == '.';
}

bool ParseCanonicalName(std::string_view name, ParsedName *parsed) {
	const std::size_t colon = name.find(':');
	if (colon == std::string_view::npos || colon == 0 || colon + 1 >= name.size()) {
		return false;
	}
	const std::string_view rest = name.substr(colon + 1);
	const std::size_t slash = rest.find('/');
	if (slash == std::string_view::npos || slash == 0 || slash + 1 >= rest.size()) {
		return false;
	}
	if (parsed != nullptr) {
		parsed->namespace_name = name.substr(0, colon);
		parsed->category = rest.substr(0, slash);
		parsed->leaf = rest.substr(slash + 1);
	}
	return true;
}

bool ValidSegment(std::string_view segment, bool allow_dot, bool allow_slash = false) {
	const std::size_t max_bytes = allow_slash ? 96u : 64u;
	if (segment.empty() || segment.size() > max_bytes) {
		return false;
	}
	if (allow_slash && segment.find('/') != std::string_view::npos) {
		std::size_t start = 0;
		while (start <= segment.size()) {
			const std::size_t slash = segment.find('/', start);
			const std::size_t length =
				slash == std::string_view::npos ? segment.size() - start : slash - start;
			if (!ValidSegment(segment.substr(start, length), allow_dot, false)) {
				return false;
			}
			if (slash == std::string_view::npos) {
				break;
			}
			start = slash + 1;
		}
		return true;
	}
	if (segment.front() == '.' || segment.back() == '.') {
		return false;
	}
	if (segment.find("..") != std::string_view::npos) {
		return false;
	}
	if (segment.front() == '/' || segment.back() == '/') {
		return false;
	}
	for (char character : segment) {
		if (character == '.' && !allow_dot) {
			return false;
		}
		if (!IsNameCharacter(character)) {
			return false;
		}
	}
	return true;
}

std::string SanitizeLeaf(std::string_view legacy_name, std::int32_t legacy_id) {
	const std::string_view trimmed = Trim(legacy_name);
	std::string result;
	result.reserve(trimmed.size());
	for (char character : trimmed) {
		result.push_back(IsNameCharacter(character) ? character : '_');
	}
	if (result.empty()) {
		result = "type_" + std::to_string(legacy_id);
	}
	return result;
}

std::string CategoryPrefix(TypeCategory category) {
	return std::string("base:") + TypeCategorySlug(category) + "/";
}

void Fail(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
}

std::uint64_t HashBytes(std::uint64_t hash, std::string_view text) {
	for (char character : text) {
		hash ^= static_cast<unsigned char>(character);
		hash *= kFnvPrime;
	}
	return hash;
}

std::uint64_t HashInteger(std::uint64_t hash, std::uint64_t value) {
	hash ^= value;
	hash *= kFnvPrime;
	return hash;
}

std::uint64_t HashRecordSim(const TypeRecord &record) {
	std::uint64_t hash = kFnvOffset;
	hash = HashBytes(hash, TypeCategorySlug(record.category));
	hash = HashBytes(hash, record.name);
	hash = HashInteger(hash, record.version);
	hash = HashInteger(hash, static_cast<std::uint64_t>(record.legacy_id));
	return hash;
}

std::uint64_t HashRecordContent(const TypeRecord &record) {
	std::uint64_t hash = HashRecordSim(record);
	hash = HashBytes(hash, record.source_mod);
	hash = HashBytes(hash, record.legacy_name);
	hash = HashBytes(hash, record.behavior);
	hash = HashBytes(hash, record.model);
	hash = HashBytes(hash, record.template_name);
	hash = HashBytes(hash, record.item_name);
	hash = HashBytes(hash, record.town);
	if (record.source_mod != "base") {
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.radius));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.height));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.engine_mode));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.open_time));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.close_time));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.active_phase));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.deactive_phase));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.sound_id));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.lock_flag));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.device_energy));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.device_cooldown));
		hash = HashInteger(hash, static_cast<std::uint64_t>(record.device_ammo));
		if (record.visible_to != 1 || record.team != -1) {
			hash = HashInteger(hash, static_cast<std::uint64_t>(record.visible_to));
			hash = HashInteger(hash, static_cast<std::uint64_t>(record.team));
		}
		if (!record.state_schema.empty()) {
			hash = HashInteger(hash, static_cast<std::uint64_t>(record.state_schema.size()));
			for (const EntityStateFieldSchema &field : record.state_schema) {
				hash = HashBytes(hash, field.name);
				hash = HashInteger(hash, static_cast<std::uint64_t>(field.type));
				hash = HashInteger(hash, static_cast<std::uint64_t>(field.min_value));
				hash = HashInteger(hash, static_cast<std::uint64_t>(field.max_value));
				hash = HashInteger(hash, static_cast<std::uint64_t>(field.max_text_bytes));
				hash = HashInteger(hash, static_cast<std::uint64_t>(field.required));
				hash = HashInteger(hash, static_cast<std::uint64_t>(field.opaque));
			}
		}
	}
	return hash;
}

std::uint64_t RuntimeKey(TypeCategory category, std::uint32_t runtime_id) {
	return (static_cast<std::uint64_t>(category) << 32) | runtime_id;
}

} // namespace

const char *TypeCategoryName(TypeCategory category) {
	switch (category) {
	case TypeCategory::Object:
		return "object";
	case TypeCategory::Effect:
		return "effect";
	case TypeCategory::Bullet:
		return "bullet";
	case TypeCategory::Sensor:
		return "sensor";
	case TypeCategory::Engine:
		return "engine";
	case TypeCategory::World:
		return "world";
	case TypeCategory::Town:
		return "town";
	case TypeCategory::Passage:
		return "passage";
	case TypeCategory::Bunch:
		return "bunch";
	case TypeCategory::Mech:
		return "mech";
	case TypeCategory::Item:
		return "item";
	case TypeCategory::Device:
		return "device";
	case TypeCategory::Tabutask:
		return "tabutask";
	case TypeCategory::Music:
		return "music";
	case TypeCategory::Sound:
		return "sound";
	case TypeCategory::Message:
		return "message";
	case TypeCategory::Model:
		return "model";
	}
	return "object";
}

const char *TypeCategorySlug(TypeCategory category) {
	return TypeCategoryName(category);
}

bool ParseTypeCategory(std::string_view text, TypeCategory *category) {
	if (category == nullptr) {
		return false;
	}
	static const TypeCategory categories[] = {
		TypeCategory::Object,
		TypeCategory::Effect,
		TypeCategory::Bullet,
		TypeCategory::Sensor,
		TypeCategory::Engine,
		TypeCategory::World,
		TypeCategory::Town,
		TypeCategory::Passage,
		TypeCategory::Bunch,
		TypeCategory::Mech,
		TypeCategory::Item,
		TypeCategory::Device,
		TypeCategory::Tabutask,
		TypeCategory::Music,
		TypeCategory::Sound,
		TypeCategory::Message,
		TypeCategory::Model,
	};
	for (TypeCategory candidate : categories) {
		const std::string_view name = TypeCategoryName(candidate);
		const bool plural = text.size() == name.size() + 1 && text.back() == 's' &&
							text.substr(0, name.size()) == name;
		if (text == name || plural) {
			*category = candidate;
			return true;
		}
	}
	return false;
}

bool IsScriptedTypeCategory(TypeCategory category) {
	switch (category) {
	case TypeCategory::Object:
	case TypeCategory::Effect:
	case TypeCategory::Sensor:
	case TypeCategory::Engine:
	case TypeCategory::Bullet:
	case TypeCategory::Device:
		return true;
	default:
		return false;
	}
}

const char *EntityStateFieldTypeName(EntityStateFieldType type) {
	switch (type) {
	case EntityStateFieldType::Int:
		return "int";
	case EntityStateFieldType::Bool:
		return "bool";
	case EntityStateFieldType::Text:
		return "text";
	}
	return "int";
}

bool ParseEntityStateFieldType(std::string_view text, EntityStateFieldType *type) {
	if (type == nullptr) {
		return false;
	}
	if (text == "int") {
		*type = EntityStateFieldType::Int;
		return true;
	}
	if (text == "bool") {
		*type = EntityStateFieldType::Bool;
		return true;
	}
	if (text == "text") {
		*type = EntityStateFieldType::Text;
		return true;
	}
	return false;
}

namespace {

bool ValidateStateSchema(
	const std::vector<EntityStateFieldSchema> &schema,
	std::string *error
) {
	if (schema.size() > kMaxEntityStateSchemaFields) {
		Fail(error, "entity state schema has too many fields");
		return false;
	}
	std::set<std::string> names;
	for (const EntityStateFieldSchema &field : schema) {
		if (field.name.empty() || field.name.size() > kMaxEntityStateFieldNameBytes ||
			field.name.find('\0') != std::string::npos) {
			Fail(error, "entity state field name must be 1..96 bytes");
			return false;
		}
		for (char character : field.name) {
			if (!IsNameCharacter(character)) {
				Fail(error, "entity state field name has invalid characters");
				return false;
			}
		}
		if (!names.insert(field.name).second) {
			Fail(error, "duplicate entity state field: " + field.name);
			return false;
		}
		if (field.max_text_bytes < 1 ||
			field.max_text_bytes > static_cast<int>(kMaxEntityStateTextBytes)) {
			Fail(error, "entity state text limit must be 1..256 bytes");
			return false;
		}
		if (field.min_value > field.max_value) {
			Fail(error, "entity state field range is inverted: " + field.name);
			return false;
		}
	}
	return true;
}

} // namespace

bool TypeRegistry::ValidateName(
	std::string_view canonical_name,
	TypeCategory category,
	std::string *error
) {
	if (canonical_name.empty() || canonical_name.size() > 96) {
		Fail(error, "type name must be 1..96 bytes");
		return false;
	}
	ParsedName parsed;
	if (!ParseCanonicalName(canonical_name, &parsed)) {
		Fail(error, "type name must be <namespace>:<category>/<name>");
		return false;
	}
	if (!ValidSegment(parsed.namespace_name, false)) {
		Fail(error, "invalid type namespace");
		return false;
	}
	if (parsed.category != TypeCategorySlug(category)) {
		Fail(error, "type category does not match its name");
		return false;
	}
	const bool object_category = category == TypeCategory::Object;
	if (!ValidSegment(parsed.leaf, true, object_category)) {
		Fail(error, "invalid type name");
		return false;
	}
	return true;
}

bool TypeRegistry::AddBase(
	TypeCategory category,
	std::string_view legacy_name,
	std::int32_t legacy_id,
	std::string *error
) {
	TypeRecord record;
	record.category = category;
	record.legacy_name = std::string(Trim(legacy_name));
	record.source_mod = "base";
	record.legacy_id = legacy_id;
	record.name = CategoryPrefix(category) + SanitizeLeaf(legacy_name, legacy_id);
	return Insert(std::move(record), error);
}

bool TypeRegistry::Register(TypeRecord record, std::string *error) {
	if (record.version == 0) {
		Fail(error, "type version must be at least 1");
		return false;
	}
	// Content packs use the short form "mod:beacon" with the category carried
	// by the pack section. Expand it before validation and source derivation.
	const std::size_t colon = record.name.find(':');
	if (colon != std::string::npos && record.name.find('/') == std::string::npos) {
		const std::string_view rest = std::string_view(record.name).substr(colon + 1);
		if (rest.empty()) {
			Fail(error, "type name must be <namespace>:<category>/<name>");
			return false;
		}
		record.name = record.name.substr(0, colon + 1) + TypeCategorySlug(record.category) + "/" +
					  std::string(rest);
	}
	if (record.name.find(':') == std::string::npos) {
		Fail(error, "type name must be <namespace>:<category>/<name>");
		return false;
	}
	if (record.source_mod.empty()) {
		record.source_mod = record.name.substr(0, colon);
	}
	if (record.source_mod != record.name.substr(0, colon)) {
		Fail(error, "type source does not match its namespace");
		return false;
	}
	if (record.source_mod != "base" &&
		(record.source_mod == "vangers" || record.source_mod == "system")) {
		Fail(error, "reserved type namespace: " + record.source_mod);
		return false;
	}
	if (record.source_mod != "base" && record.legacy_id != -1) {
		Fail(error, "new types cannot claim a legacy id");
		return false;
	}
	if (record.source_mod == "base" && record.legacy_id < 0) {
		Fail(error, "base types require a non-negative legacy id");
		return false;
	}
	if (!record.state_schema.empty()) {
		if (!IsScriptedTypeCategory(record.category)) {
			Fail(error, "entity state schema is only valid for entity type categories");
			return false;
		}
		if (!ValidateStateSchema(record.state_schema, error)) {
			return false;
		}
	}
	return Insert(std::move(record), error);
}

bool TypeRegistry::Insert(TypeRecord record, std::string *error) {
	if (sealed_) {
		Fail(error, "type registry is sealed");
		return false;
	}
	if (!ValidateName(record.name, record.category, error)) {
		return false;
	}
	if (record.source_mod == "base" && record.runtime_id != 0 &&
		record.runtime_id != static_cast<std::uint32_t>(record.legacy_id)) {
		Fail(error, "base type runtime id must match its legacy id");
		return false;
	}
	if (record.source_mod == "base") {
		record.runtime_id = static_cast<std::uint32_t>(record.legacy_id);
	} else {
		// Assigned deterministically by Seal().
		record.runtime_id = 0;
	}
	if (by_name_.find(record.name) != by_name_.end()) {
		Fail(error, "duplicate type name: " + record.name);
		return false;
	}
	if (record.source_mod == "base") {
		const std::uint64_t key = RuntimeKey(record.category, record.runtime_id);
		if (by_runtime_.find(key) != by_runtime_.end()) {
			Fail(
				error,
				"duplicate base runtime id for " + std::string(TypeCategorySlug(record.category))
			);
			return false;
		}
	}
	record.sim_hash = HashRecordSim(record);
	record.content_hash = HashRecordContent(record);
	const std::size_t index = records_.size();
	by_name_.emplace(record.name, index);
	if (record.source_mod == "base") {
		by_runtime_.emplace(RuntimeKey(record.category, record.runtime_id), index);
	}
	records_.push_back(std::move(record));
	RecomputeHashes();
	return true;
}

bool TypeRegistry::Seal(std::string *error) {
	if (sealed_) {
		return true;
	}

	std::vector<std::size_t> scripted;
	for (std::size_t index = 0; index < records_.size(); ++index) {
		if (records_[index].source_mod != "base") {
			scripted.push_back(index);
		}
	}
	std::sort(scripted.begin(), scripted.end(), [this](std::size_t left, std::size_t right) {
		return records_[left].name < records_[right].name;
	});

	std::uint32_t next_id = kFirstScriptedRuntimeId;
	for (std::size_t index : scripted) {
		TypeRecord &record = records_[index];
		while (by_runtime_.find(RuntimeKey(record.category, next_id)) != by_runtime_.end()) {
			if (next_id == 0xffffffffu) {
				Fail(error, "type registry exhausted runtime ids");
				return false;
			}
			++next_id;
		}
		record.runtime_id = next_id++;
		by_runtime_.emplace(RuntimeKey(record.category, record.runtime_id), index);
	}

	sealed_ = true;
	RecomputeHashes();
	return true;
}

void TypeRegistry::Reset() {
	records_.clear();
	by_name_.clear();
	by_runtime_.clear();
	sim_hash_ = kFnvOffset;
	content_hash_ = kFnvOffset;
	sealed_ = false;
}

void TypeRegistry::RecomputeHashes() {
	sim_hash_ = kFnvOffset;
	content_hash_ = kFnvOffset;
	std::vector<const TypeRecord *> sorted;
	sorted.reserve(records_.size());
	for (const TypeRecord &record : records_) {
		sorted.push_back(&record);
	}
	std::sort(sorted.begin(), sorted.end(), [](const TypeRecord *left, const TypeRecord *right) {
		return left->name < right->name;
	});
	for (const TypeRecord *record : sorted) {
		sim_hash_ = HashInteger(sim_hash_, record->sim_hash);
		content_hash_ = HashInteger(content_hash_, record->content_hash);
	}
}

const TypeRecord *TypeRegistry::Find(TypeCategory category, std::string_view name) const {
	auto exact = by_name_.find(std::string(name));
	if (exact != by_name_.end() && records_[exact->second].category == category) {
		return &records_[exact->second];
	}

	std::string canonical;
	const std::size_t colon = name.find(':');
	if (colon != std::string_view::npos) {
		const std::string_view rest = name.substr(colon + 1);
		if (rest.find('/') == std::string_view::npos) {
			canonical = std::string(name.substr(0, colon + 1));
			canonical += TypeCategorySlug(category);
			canonical += '/';
			canonical += rest;
			exact = by_name_.find(canonical);
			if (exact != by_name_.end()) {
				return &records_[exact->second];
			}
		}
	} else if (name.find('/') == std::string_view::npos) {
		canonical = CategoryPrefix(category) + std::string(name);
		exact = by_name_.find(canonical);
		if (exact != by_name_.end()) {
			return &records_[exact->second];
		}
	}

	// Legacy names may have been sanitized into the canonical leaf. Keep the
	// original alias queryable without creating a global alias collision
	// between categories.
	for (const TypeRecord &record : records_) {
		if (record.category == category && record.legacy_name == name) {
			return &record;
		}
	}
	return nullptr;
}

const TypeRecord *TypeRegistry::Find(TypeCategory category, std::uint32_t runtime_id) const {
	const auto found = by_runtime_.find(RuntimeKey(category, runtime_id));
	if (found == by_runtime_.end()) {
		return nullptr;
	}
	return &records_[found->second];
}

std::vector<TypeRecord> TypeRegistry::List(TypeCategory category) const {
	std::vector<TypeRecord> result;
	for (const TypeRecord &record : records_) {
		if (record.category == category) {
			result.push_back(record);
		}
	}
	std::sort(result.begin(), result.end(), [](const TypeRecord &left, const TypeRecord &right) {
		return left.name < right.name;
	});
	return result;
}

std::size_t TypeRegistry::Count(TypeCategory category) const {
	std::size_t count = 0;
	for (const TypeRecord &record : records_) {
		if (record.category == category) {
			++count;
		}
	}
	return count;
}

std::int32_t TypeRegistry::LegacyId(TypeCategory category, std::string_view name) const {
	const TypeRecord *record = Find(category, name);
	return record != nullptr ? record->legacy_id : -1;
}

bool BuildBaseTypeCatalog(const GameData &data, TypeRegistry &registry, std::string *error) {
	registry.Reset();
	for (std::size_t index = 0; index < data.Items().size(); ++index) {
		if (!registry.AddBase(
				TypeCategory::Item,
				data.Items()[index].name,
				static_cast<std::int32_t>(index + 1),
				error
			)) {
			return false;
		}
	}
	for (std::size_t index = 0; index < data.Mechs().size(); ++index) {
		if (!registry.AddBase(
				TypeCategory::Mech,
				data.Mechs()[index].name,
				static_cast<std::int32_t>(index + 1),
				error
			)) {
			return false;
		}
	}
	for (std::size_t index = 0; index < data.Worlds().size(); ++index) {
		if (!registry.AddBase(
				TypeCategory::World,
				data.Worlds()[index].name,
				static_cast<std::int32_t>(index + 1),
				error
			)) {
			return false;
		}
	}
	for (std::size_t index = 0; index < data.Towns().size(); ++index) {
		if (!registry.AddBase(
				TypeCategory::Town,
				data.Towns()[index].name,
				static_cast<std::int32_t>(index + 1),
				error
			)) {
			return false;
		}
	}
	for (std::size_t index = 0; index < data.Passages().size(); ++index) {
		if (!registry.AddBase(
				TypeCategory::Passage,
				data.Passages()[index].name,
				static_cast<std::int32_t>(index + 1),
				error
			)) {
			return false;
		}
	}

	std::set<std::string> bunch_names;
	for (const TownDefinition &town : data.Towns()) {
		if (!town.bios.empty() && town.bios != "none") {
			bunch_names.insert(town.bios);
		}
	}
	std::int32_t bunch_id = 1;
	for (const std::string &name : bunch_names) {
		if (!registry.AddBase(TypeCategory::Bunch, name, bunch_id++, error)) {
			return false;
		}
	}

	for (const MusicDefinition &music : data.Music()) {
		if (!registry.AddBase(TypeCategory::Music, music.name, music.legacy_id, error)) {
			return false;
		}
	}

	for (const EffectDefinition &effect : data.BaseEffects()) {
		if (!registry.AddBase(TypeCategory::Effect, effect.name, effect.effect_id, error)) {
			return false;
		}
	}

	for (const SoundDefinition &sound : data.BaseSounds()) {
		if (!registry.AddBase(TypeCategory::Sound, sound.name, sound.legacy_id, error)) {
			return false;
		}
	}

	for (const BulletDefinition &bullet : data.BaseBullets()) {
		if (!registry.AddBase(TypeCategory::Bullet, bullet.name, bullet.bullet_id, error)) {
			return false;
		}
	}

	for (const TabutaskDefinition &task : data.BaseTabutasks()) {
		if (!registry.AddBase(TypeCategory::Tabutask, task.name, task.work_id, error)) {
			return false;
		}
	}

	for (const ModelDefinition &model : data.BaseModels()) {
		if (!registry.AddBase(TypeCategory::Model, model.name, model.model_id, error)) {
			return false;
		}
	}

	return true;
}

} // namespace vangers::script
