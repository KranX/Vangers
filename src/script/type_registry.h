#ifndef VANGERS_SCRIPT_TYPE_REGISTRY_H
#define VANGERS_SCRIPT_TYPE_REGISTRY_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vangers::script {

class GameData;

// Runtime type categories from the extensible-type plan. Base types keep their
// legacy ids; new types receive deterministic ids after Seal().
enum class TypeCategory {
	Object,
	Effect,
	Bullet,
	Sensor,
	Engine,
	World,
	Town,
	Passage,
	Bunch,
	Mech,
	Item,
	Device,
	Tabutask,
	Music,
	Sound,
	Message,
	Model,
};

const char *TypeCategoryName(TypeCategory category);
const char *TypeCategorySlug(TypeCategory category);
bool ParseTypeCategory(std::string_view text, TypeCategory *category);
// Categories whose records may carry a Lua behavior module and participate in
// behavior-host registration.
bool IsScriptedTypeCategory(TypeCategory category);

// Declarative schema of the replicated state carried by entities of a scripted
// type. The server validates state against this sealed schema and relays it;
// it never interprets the field values as gameplay.
enum class EntityStateFieldType {
	Int = 1,
	Bool = 2,
	Text = 3,
};

inline constexpr std::size_t kMaxEntityStateSchemaFields = 64;
inline constexpr std::size_t kMaxEntityStateFieldNameBytes = 96;
inline constexpr std::size_t kMaxEntityStateTextBytes = 256;

const char *EntityStateFieldTypeName(EntityStateFieldType type);
bool ParseEntityStateFieldType(std::string_view text, EntityStateFieldType *type);

struct EntityStateFieldSchema {
	std::string name;
	EntityStateFieldType type = EntityStateFieldType::Int;
	// Inclusive range for Int fields. Ignored for Bool/Text.
	std::int64_t min_value = 0;
	std::int64_t max_value = 0;
	// Maximum UTF-8 byte length for Text fields.
	int max_text_bytes = 256;
	// Required fields must be present in create and update state.
	bool required = false;
	// Opaque fields keep their declared wire type but their value is not
	// range/length checked by the relay: only the owning client interprets it.
	bool opaque = false;
};

struct TypeRecord {
	TypeCategory category = TypeCategory::Object;
	// Canonical name: "<namespace>:<category>/<name>". Base types use the
	// reserved "base" namespace.
	std::string name;
	// Original legacy name for base records. New types leave this empty.
	std::string legacy_name;
	std::string source_mod = "base";
	std::uint32_t runtime_id = 0;
	std::int32_t legacy_id = -1;
	std::uint32_t version = 1;
	// Optional Lua behavior module for scripted object types. Empty for base
	// and data-only types without hooks.
	std::string behavior;
	// Optional game.lst model name for a rendered/physical scripted object, or
	// a mobile-location (.vot) name for a physical Engine driver. Empty keeps
	// the type headless (behavior-only).
	std::string model;
	// Optional base template for a physical driver: a base bullet name for
	// Bullet types or a base device/item name for Device types.
	std::string template_name;
	// Optional data-only [[items]] name that gives a Device type its inventory
	// record, save identity and slot size. Empty keeps the device physical-only.
	std::string item_name;
	// Touch volume used by physical Sensor/Engine drivers.
	int radius = 32;
	int height = 128;
	// Physical Engine driver state machine. Mode is 0 (door: open on touch,
	// close when clear), 1 (cyclic: timed open/close loop) or 2 (elevator:
	// attached to an existing town EnterCenter and teleports through it).
	// Times are seconds.
	int engine_mode = 0;
	int open_time = 1;
	int close_time = 1;
	int active_phase = 0;
	int deactive_phase = 0;
	int sound_id = 0;
	int lock_flag = 0;
	// Existing uvs escave/spot name used by an elevator Engine driver.
	std::string town;
	// Physical Device driver rules. `device_energy` is spent per active tick,
	// `device_cooldown` is the minimum delay between ticks in seconds and
	// `device_ammo` is the number of ticks before the device runs empty.
	int device_energy = 0;
	int device_cooldown = 0;
	int device_ammo = 0;
	// Declarative schema for the replicated entity state of this type. Empty
	// keeps the legacy untyped behavior: the relay only enforces generic field
	// limits. A non-empty schema makes state validation strict.
	std::vector<EntityStateFieldSchema> state_schema;
	// Object wire visibility (`ObjectVisibility` values 1..4) and optional
	// team. Content packs keep the same-world default with no team.
	std::uint8_t visible_to = 1;
	int team = -1;
	std::uint64_t sim_hash = 0;
	std::uint64_t content_hash = 0;
};

// Startup-built, sealed type catalog. The registry stores metadata only; the
// C++ dispatchers and drivers remain the owners of simulation and rendering.
class TypeRegistry {
  public:
	bool AddBase(
		TypeCategory category,
		std::string_view legacy_name,
		std::int32_t legacy_id,
		std::string *error = nullptr
	);
	bool Register(TypeRecord record, std::string *error = nullptr);
	bool Seal(std::string *error = nullptr);
	void Reset();

	bool IsSealed() const noexcept {
		return sealed_;
	}
	const TypeRecord *Find(TypeCategory category, std::string_view name) const;
	const TypeRecord *Find(TypeCategory category, std::uint32_t runtime_id) const;
	std::vector<TypeRecord> List(TypeCategory category) const;
	std::size_t Count(TypeCategory category) const;
	std::int32_t LegacyId(TypeCategory category, std::string_view name) const;
	std::uint64_t SimHash() const noexcept {
		return sim_hash_;
	}
	std::uint64_t ContentHash() const noexcept {
		return content_hash_;
	}
	const std::vector<TypeRecord> &Records() const noexcept {
		return records_;
	}

	static bool ValidateName(
		std::string_view canonical_name,
		TypeCategory category,
		std::string *error = nullptr
	);

  private:
	bool Insert(TypeRecord record, std::string *error);
	void RecomputeHashes();

	std::vector<TypeRecord> records_;
	std::unordered_map<std::string, std::size_t> by_name_;
	std::unordered_map<std::uint64_t, std::size_t> by_runtime_;
	std::uint64_t sim_hash_ = 0;
	std::uint64_t content_hash_ = 0;
	bool sealed_ = false;
};

// Builds the read-only base catalog from the already loaded GameData. The base
// catalog currently covers items, mechs, worlds, towns, passages, bunches,
// music, named particle effects/sounds, base bullet ids and tabutask work
// handlers. Models remain for a later EXT phase and are not silently invented
// here.
bool BuildBaseTypeCatalog(
	const GameData &data,
	TypeRegistry &registry,
	std::string *error = nullptr
);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_TYPE_REGISTRY_H
