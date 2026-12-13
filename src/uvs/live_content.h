#ifndef VANGERS_UVS_LIVE_CONTENT_H
#define VANGERS_UVS_LIVE_CONTENT_H

#include <string>
#include <vector>

namespace vangers::uvs {

// Plain copy of a validated data-only item definition. It deliberately does not
// depend on the script-layer GameData so the live adapter can be tested with
// fake uvs tables.
struct LiveItemDefinition {
	std::string name;
	int type = 0;
	int steeler_full = 0;
	int steeler_empty = 0;
	int size = 0;
	int count = 0;
	int param1 = 0;
	int param2 = 0;
	std::string shop;
	int price = 0;
	int sell_price = 0;
};

struct LiveMechDefinition {
	std::string name;
	std::string model;
	int type = 0;
	int category = 0;
	int price = 0;
	int sell_price = 0;
	int box[4] = {};
	int max_speed = 0;
	int max_armor = 0;
	int max_energy = 0;
	int delta_energy = 0;
	int drop_energy = 0;
	int drop_time = 0;
	int max_fire = 0;
	int max_water = 0;
	int max_oxigen = 0;
	int max_fly = 0;
	int max_damage = 0;
	int max_teleport = 0;
};

// Appends data-only item definitions to the live uvsItemTable after the legacy
// item.prm load. Base entries keep their indices; new entries are appended in
// source order. Invalid or duplicate definitions are skipped and reported.
// The table is left untouched when no definition can be appended.
bool AppendItemDefinitions(
	const std::vector<LiveItemDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);

// Inserts data-only mech definitions into the live uvsMechosTable before the
// normal shop distribution pass. Main and raffa categories keep their group
// boundaries; constructor mechs are deferred. Base indices below the insertion
// point stay unchanged.
bool AppendMechDefinitions(
	const std::vector<LiveMechDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);

// Model name for a live mech type: the override from a data-only definition or
// the legacy type name. Never returns null for a valid type.
const char *LiveMechModelName(int type);

// Plain copy of a validated data-only world replacement. `name` is the existing
// legacy world slot to patch; the mod's canonical type name stays in the type
// registry.
struct LiveWorldDefinition {
	std::string name;
	int x_power = 0;
	int y_power = 0;
	bool add = false;
	std::string template_name;
	int light[3] = {205, 256, 160};
};

// Replaces the size powers of existing uvs worlds without adding a new slot.
// Unknown worlds and invalid entries are skipped and reported; the table is
// left untouched for a definition that fails validation.
bool ApplyWorldDefinitions(
	const std::vector<LiveWorldDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);

// Appends new pack worlds to WorldTail/WorldTable before towns and passages are
// linked. Existing names are skipped on save load. The template copies the
// per-world palette/light tables; missing templates use the first world.
bool ApplyWorldAdditions(
	const std::vector<LiveWorldDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);

// Plain copy of a validated data-only town position replacement. `name` is the
// existing escave/spot slot to patch; world ownership and trade lists remain
// untouched.
struct LiveTownDefinition {
	std::string name;
	std::string world;
	int x = 0;
	int y = 0;
	bool add = false;
	bool escave = false;
	std::string template_name;
};

// Adds pack towns by cloning a base escave/spot template (shop, trade and item
// lists; escaves share the template bunch). New towns must be added before the
// per-world town arrays are linked.
bool ApplyTownAdditions(
	const std::vector<LiveTownDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);

// Repositions existing escaves/spots without adding or re-linking a town. The
// world table must already have its stationary object arrays linked. Unknown
// towns, out-of-bounds positions and duplicate replacements are skipped and
// reported.
bool ApplyTownDefinitions(
	const std::vector<LiveTownDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);

struct LivePassageDefinition {
	std::string name;
	std::string from_world;
	std::string to_world;
	int x = 0;
	int y = 0;
};

struct LiveTabutaskOfferDefinition {
	std::string name;
	std::string town;
	std::string world;
	std::string target;
	std::string target_town;
	std::string work;
	int work_id = -1;
	std::string race_mech;
	int cash = 0;
	int luck = 0;
	int cycle = 0;
	int priority = 0;
	int param = 0;
	int race_start = 0;
	std::vector<std::string> items;
	std::vector<int> counts;
	std::vector<int> flags;
};

// Inserts pack task offers directly after the matching base task town range.
// Base task ids never move; later towns shift by the inserted count. Towns
// without a base task group are skipped.
bool ApplyTabutaskDefinitions(
	const std::vector<LiveTabutaskOfferDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);

// Adds passages between already loaded worlds before the per-world passage
// arrays are linked. Existing passages are untouched.
bool ApplyPassageDefinitions(
	const std::vector<LivePassageDefinition> &definitions,
	std::vector<std::string> *warnings = nullptr,
	std::string *error = nullptr
);

} // namespace vangers::uvs

#endif // VANGERS_UVS_LIVE_CONTENT_H
