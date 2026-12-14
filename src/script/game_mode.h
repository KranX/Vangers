#ifndef VANGERS_SCRIPT_GAME_MODE_H
#define VANGERS_SCRIPT_GAME_MODE_H

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

// Typed parameter declaration of a mod-defined game mode. The mode schema is
// content: the server stores and compares it but never interprets gameplay
// rules, and clients build the same typed game configuration from it.
enum class GameModeSettingType {
	Int = 1,
	Bool = 2,
	Text = 3,
};

const char *GameModeSettingTypeName(GameModeSettingType type);
bool ParseGameModeSettingType(std::string_view text, GameModeSettingType *type);

struct GameModeSetting {
	std::string name;
	GameModeSettingType type = GameModeSettingType::Int;
	std::int64_t int_value = 0;
	std::string text_value;
	// Declared range for Int fields. Legacy content packs leave 0/0.
	std::int64_t min_value = 0;
	std::int64_t max_value = 0;
	// Maximum UTF-8 byte length for Text fields.
	int max_text_bytes = 256;
};

// One checkpoint declared by a mode. `next` is the index of the following
// checkpoint, or -1 for the terminal one. Validation requires a single chain
// that starts at index 0 and visits every checkpoint exactly once, so a
// non-linear order (for example a snake) is data, not a C++ switch.
struct GameModeCheckpoint {
	int index = 0;
	int x = 0;
	int y = 0;
	int next = -1;
};

// Explicit route edge. A non-empty transition table replaces the per-checkpoint
// `next` chain. Every checkpoint declares exactly one outgoing edge; `to = -1`
// ends the race. Checkpoints outside the route from 0 stay as world objects but
// never become expected, which lets a mode declare optional checkpoints.
struct GameModeTransition {
	int from = 0;
	int to = -1;
};

// One stage of a multi-world mode. A stage owns a checkpoint route and, when
// `world >= 0`, the world those checkpoints live in. The first stage may use
// `world = -1` to inherit the world the legacy base starts in.
struct GameModeStage {
	std::string name;
	int world = -1;
	std::vector<GameModeCheckpoint> checkpoints;
	std::vector<GameModeTransition> transitions;
};

// A deterministic transition between stages. Only `route_complete` is shipped:
// the stage's checkpoint route reached its terminal checkpoint.
struct GameModeStageTransition {
	std::string from;
	std::string to;
	std::string on = "route_complete";
};

// Who may create, update or delete a replicated object of a declared slot.
// The relay enforces this policy; it never interprets the mode itself.
// - Owner: the object owner is authoritative (create is always allowed and the
//   creator becomes the owner).
// - Host: only the client that configured the game may create or modify it.
// - Everyone: any client in the game may create or modify it.
enum class GameModeAccess {
	Owner = 1,
	Host = 2,
	Everyone = 3,
};

const char *GameModeAccessName(GameModeAccess access);
bool ParseGameModeAccess(std::string_view text, GameModeAccess *access);

// Slot bindings carry canonical object type names and are not expanded into
// game settings fields.
struct GameModeObjectSlot {
	std::string slot;
	std::string object_type;
};

struct GameModeAccessRule {
	std::string slot;
	GameModeAccess create = GameModeAccess::Owner;
	GameModeAccess update = GameModeAccess::Owner;
	GameModeAccess remove = GameModeAccess::Owner;
};

// Rendered effect applied when the local player passes a checkpoint. The
// runtime only reports the pass; the world layer applies this descriptor.
struct GameModePassEffect {
	// "success" plays the legacy success sound, "none" stays silent.
	std::string sound = "success";
	// Stationary light at the passed checkpoint. A zero radius disables it.
	int light_radius = 40;
	int light_intensity = 32;
	// Deformation bursts around the checkpoint. Zero disables them.
	int deform_count = 5;
	int deform_radius = 40;
};

// What the client does when the race chain completes. "network_end" keeps the
// historical network game-over/loading flow; "stay" leaves the player in the
// world without a transition.
struct GameModeFinishView {
	std::string message;
	std::string action = "network_end";
};

// How the mode is presented to players. Kept separate from driver rules so a
// rule change does not force a presentation change and vice versa.
struct GameModeView {
	std::string checkpoint_model;
	std::string label_prefix = "#";
	// Visual size of the checkpoint object, in percent of the model's native
	// scale from game.lst.
	int checkpoint_scale_percent = 100;
	// Optional world-enter prompt. Empty shows no prompt.
	std::string start_message;
	GameModePassEffect pass_effect;
	GameModeFinishView finish;
};

// Explicit adapter to a legacy flow. A mod mode owns its rules; the adapter is
// only the legacy engine entry point needed to load worlds, mechs and UI.
struct GameModeCompatibility {
	std::string legacy_base;
};

struct GameModeDefinition {
	std::string name;
	// Optional player-facing name for the mode menu. Empty falls back to name.
	std::string title;
	std::uint16_t version = 1;
	// Explicit legacy adapter. Empty means the mode does not reuse a legacy
	// flow. The `base` content key remains a compatibility alias.
	GameModeCompatibility compatibility;
	// Declarative driver kind. The C++ runtime ships "checkpoint_race" and
	// "timed_race"; content may omit it for the checkpoint default. "lua" hands
	// the rules to the host-side Lua mode; C++ keeps only the replicated
	// primitives.
	std::string kind = "checkpoint_race";
	// Slot values stored in the replicated object properties.
	std::string checkpoint_slot = "checkpoint";
	std::string progress_slot = "progress";
	// Progress property that stores the expected checkpoint index.
	std::string progress_field = "expected";
	// Object property that stores the declared slot of an object.
	std::string slot_field = "slot";
	// Access for slots without an explicit rule. Defaults to the historical
	// owner-based behaviour.
	GameModeAccess default_access = GameModeAccess::Owner;
	// Per-slot create/update/delete policy. Unknown slots use the default.
	std::vector<GameModeAccessRule> slot_rules;
	// Schema 2 slots and access rules, sorted by slot. Empty for legacy modes.
	std::vector<GameModeObjectSlot> object_slots;
	std::vector<GameModeAccessRule> access_rules;
	// Declarative win condition. The C++ drivers support "chain_complete" and
	// "time_expired"; "lua" means the host-side Lua mode decides when to finish.
	std::string win_condition = "chain_complete";
	// Distance in world units at which a checkpoint counts as passed.
	int pass_radius = 48;
	// Sealed object type used for checkpoint objects, e.g.
	// "example:snake_checkpoint".
	std::string checkpoint_object_type;
	GameModeView view;
	int spawn_radius = 0;
	int spawn_ring_slots = 8;
	std::vector<GameModeSetting> settings;
	std::vector<GameModeCheckpoint> checkpoints;
	std::vector<GameModeTransition> transitions;
	// Multi-world/multi-stage modes. Empty keeps the legacy single-stage
	// top-level checkpoints/transitions above.
	std::vector<GameModeStage> stages;
	std::vector<GameModeStageTransition> stage_transitions;
	// Empty selects the first stage.
	std::string start_stage;
	// Timed-race rules. The timer is a replicated host-owned object; the relay
	// stores and forwards it without running the clock.
	int time_limit_seconds = 0;
	std::string timer_object_type;
	std::string timer_slot = "timer";
	std::string timer_field = "remaining_ms";
	std::uint64_t schema_hash = 0;
};

bool ValidateGameMode(const GameModeDefinition &mode, std::string *error = nullptr);
std::uint64_t ComputeGameModeSchemaHash(const GameModeDefinition &mode);

// Resolves the declared route from checkpoint 0. A non-empty transition table
// takes precedence over `next`; unreachable checkpoints are omitted.
std::vector<int> GameModeCheckpointOrder(const GameModeDefinition &mode);
// Successor of one checkpoint, or -1 to finish. Unknown indices also return -1.
int GameModeNextCheckpoint(const GameModeDefinition &mode, int checkpoint_index);

// Stage helpers. The flat single-stage mode is represented by a copy with an
// empty name and `world = context_world`.
const GameModeStage *FindGameModeStage(const GameModeDefinition &mode, std::string_view name);
const GameModeStage *GameModeStartStage(const GameModeDefinition &mode);
GameModeStage GameModeFlatStage(const GameModeDefinition &mode, int context_world);
std::vector<int> GameModeCheckpointOrder(const GameModeStage &stage);
int GameModeNextCheckpoint(const GameModeStage &stage, int checkpoint_index);

struct GameModeSpawnPoint {
	int x = 0;
	int y = 0;
};

// Deterministic spawn position on the mode's ring, relative to the checkpoint
// cluster origin. Slot order is stable so every client can reproduce it.
GameModeSpawnPoint GameModeRingSpawn(const GameModeDefinition &mode, int slot);

class GameModeRegistry {
  public:
	bool Add(GameModeDefinition mode, std::string *error = nullptr);
	void Clear();
	const GameModeDefinition *Find(std::string_view name) const;
	// Deterministic name order.
	std::vector<GameModeDefinition> Modes() const;
	std::size_t Count() const noexcept {
		return modes_.size();
	}
	bool Empty() const noexcept {
		return modes_.empty();
	}
	std::uint64_t CatalogHash() const;

  private:
	std::map<std::string, GameModeDefinition> modes_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_GAME_MODE_H
