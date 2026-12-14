#include "core/tabutask_names.h"
#include "core/universe.h"
#include "script/live_session.h"
#include "script/script_engine.h"
#include "script/scripted_runtime.h"

#include <algorithm>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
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

bool NumberIs(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double expected
) {
	std::string error;
	double value = 0;
	if (!engine.EvaluateNumber(expression, &value, &error)) {
		Check(false, "evaluate " + expression, error);
		return false;
	}
	return value == expected;
}

class RecordingSink: public vangers::script::LiveCommandSink {
  public:
	bool Apply(const vangers::script::LiveCommand &command, std::string *error) override {
		commands.push_back(command);
		if (reject) {
			if (error != nullptr) {
				*error = "rejected by test sink";
			}
			return false;
		}
		return true;
	}

	std::vector<vangers::script::LiveCommand> commands;
	bool reject = false;
};

class RecordingPhysicalSink: public vangers::script::LivePhysicalSink {
  public:
	struct SpawnCall {
		vangers::script::TypeCategory category = vangers::script::TypeCategory::Object;
		std::string type;
		std::uint32_t id = 0;
		std::int64_t x = 0;
		std::int64_t y = 0;
		std::int64_t z = 0;
	};

	bool Spawn(const vangers::script::LivePhysicalSpawn &spawn, std::string *error) override {
		if (reject) {
			if (error != nullptr) {
				*error = "rejected by test physical sink";
			}
			return false;
		}
		SpawnCall call;
		call.category = spawn.category;
		call.type = spawn.type;
		call.id = spawn.id;
		call.x = spawn.x;
		call.y = spawn.y;
		call.z = spawn.z;
		spawns.push_back(std::move(call));
		return true;
	}

	bool
	Despawn(vangers::script::TypeCategory category, std::uint32_t id, std::string *error) override {
		(void)error;
		(void)category;
		despawns.push_back(id);
		return true;
	}

	void Reset() override {
		++resets;
	}

	bool SaveState(std::string *data, std::string *error) override {
		(void)error;
		if (data != nullptr) {
			*data = state;
		}
		return true;
	}

	bool LoadState(std::string_view data, std::string *error) override {
		(void)error;
		loaded_state.assign(data);
		return true;
	}

	std::vector<SpawnCall> spawns;
	std::vector<std::uint32_t> despawns;
	std::string state;
	std::string loaded_state;
	int resets = 0;
	bool reject = false;
};

class RecordingModeSink: public vangers::script::LiveModeSink {
  public:
	void Finish(const std::string &reason) override {
		finishes.push_back(reason);
	}

	void SetCompass(int x, int y, int world) override {
		compass_calls.push_back({x, y, world});
	}

	void SetSpawn(int x, int y) override {
		spawn_calls.push_back({x, y});
	}

	void Message(const std::string &text) override {
		messages.push_back(text);
	}

	struct CompassCall {
		int x = 0;
		int y = 0;
		int world = 0;
	};
	struct SpawnCall {
		int x = 0;
		int y = 0;
	};

	std::vector<std::string> finishes;
	std::vector<CompassCall> compass_calls;
	std::vector<SpawnCall> spawn_calls;
	std::vector<std::string> messages;
};

class RecordingNetworkSink: public vangers::script::LiveNetworkSink {
  public:
	int LocalStation() const override {
		return station;
	}

	int LocalWorld() const override {
		return world;
	}

	int MapSizeX() const override {
		return map_size_x;
	}

	int MapSizeY() const override {
		return map_size_y;
	}

	std::vector<vangers::script::LiveNetworkEntity> Entities() override {
		return entities;
	}

	bool SubmitCreate(
		const vangers::script::LiveNetworkCreateRequest &request,
		std::string *error
	) override {
		(void)error;
		if (defer_accept) {
			creates.push_back(request);
			return true;
		}
		vangers::script::LiveNetworkEntity entity;
		entity.id = next_id++;
		entity.type = request.type;
		entity.type_version = request.type_version;
		entity.owner = static_cast<std::uint8_t>(station);
		entity.world = request.world >= 0 ? static_cast<std::uint16_t>(request.world)
										 : static_cast<std::uint16_t>(world);
		entity.x = request.x;
		entity.y = request.y;
		entity.radius = request.radius;
		entity.client_seq = request.client_seq;
		entity.visible_to = request.visible_to;
		entity.team = request.team;
		entity.properties = request.properties;
		entities.push_back(entity);
		creates.push_back(request);
		return true;
	}

	bool SubmitUpdate(
		const vangers::script::LiveNetworkUpdateRequest &request,
		std::string *error
	) override {
		(void)error;
		for (vangers::script::LiveNetworkEntity &entity : entities) {
			if (entity.id != request.id) {
				continue;
			}
			if (request.has_position) {
				entity.x = request.x;
				entity.y = request.y;
			}
			if (request.has_radius) {
				entity.radius = request.radius;
			}
			if (request.has_visible_to) {
				entity.visible_to = request.visible_to;
			}
			if (request.has_team) {
				entity.team = request.team;
			}
			for (const vangers::script::LiveNetworkField &field : request.properties) {
				bool replaced = false;
				for (vangers::script::LiveNetworkField &existing : entity.properties) {
					if (existing.name == field.name) {
						existing = field;
						replaced = true;
						break;
					}
				}
				if (!replaced) {
					entity.properties.push_back(field);
				}
			}
			updates.push_back(request);
			return true;
		}
		return false;
	}

	bool SubmitDelete(std::uint64_t id, std::string *error) override {
		(void)error;
		for (auto it = entities.begin(); it != entities.end(); ++it) {
			if (it->id == id) {
				entities.erase(it);
				deletes.push_back(id);
				return true;
			}
		}
		return false;
	}

	std::vector<vangers::script::LiveNetworkEntity> entities;
	std::vector<vangers::script::LiveNetworkCreateRequest> creates;
	std::vector<vangers::script::LiveNetworkUpdateRequest> updates;
	std::vector<std::uint64_t> deletes;
	std::uint64_t next_id = 1;
	int station = 7;
	int world = 0;
	int map_size_x = 16384;
	int map_size_y = 16384;
	bool defer_accept = false;
};

struct SharedRelay {
	std::vector<vangers::script::LiveNetworkEntity> entities;
	std::uint64_t next_id = 1;
	bool reject = false;
	bool force_stale_once = false;
	std::string reject_error = "not_authorized";
};

// Test relay shared by two LiveScriptSession clients. It enforces revisions
// like the real entity channel: an update with a stale revision is rejected.
class RelayNetworkSink final: public vangers::script::LiveNetworkSink {
  public:
	RelayNetworkSink(SharedRelay &relay_value, int station_value, int world_value)
		: relay(relay_value), station(station_value), world(world_value) {}

	std::vector<vangers::script::LiveNetworkEntity> Entities() override {
		return relay.entities;
	}

	bool SubmitCreate(
		const vangers::script::LiveNetworkCreateRequest &request,
		std::string *error
	) override {
		if (relay.reject) {
			if (error != nullptr) {
				*error = relay.reject_error;
			}
			return false;
		}
		vangers::script::LiveNetworkEntity entity;
		entity.id = relay.next_id++;
		entity.type = request.type;
		entity.type_version = request.type_version;
		entity.owner = static_cast<std::uint8_t>(station);
		entity.world = request.world >= 0 ? static_cast<std::uint16_t>(request.world)
										 : static_cast<std::uint16_t>(world);
		entity.x = request.x;
		entity.y = request.y;
		entity.radius = request.radius;
		entity.revision = 1;
		entity.client_seq = request.client_seq;
		entity.visible_to = request.visible_to;
		entity.team = request.team;
		entity.properties = request.properties;
		relay.entities.push_back(entity);
		return true;
	}

	bool SubmitUpdate(
		const vangers::script::LiveNetworkUpdateRequest &request,
		std::string *error
	) override {
		if (relay.reject) {
			if (error != nullptr) {
				*error = relay.reject_error;
			}
			return false;
		}
		for (vangers::script::LiveNetworkEntity &entity : relay.entities) {
			if (entity.id != request.id) {
				continue;
			}
			if (relay.force_stale_once) {
				relay.force_stale_once = false;
				++entity.revision;
				if (error != nullptr) {
					*error = "stale_revision";
				}
				return false;
			}
			if (request.revision != 0 && request.revision != entity.revision) {
				if (error != nullptr) {
					*error = "stale_revision";
				}
				return false;
			}
			if (request.has_position) {
				entity.x = request.x;
				entity.y = request.y;
			}
			if (request.has_radius) {
				entity.radius = request.radius;
			}
			if (request.has_visible_to) {
				entity.visible_to = request.visible_to;
			}
			if (request.has_team) {
				entity.team = request.team;
			}
			for (const vangers::script::LiveNetworkField &field : request.properties) {
				bool replaced = false;
				for (vangers::script::LiveNetworkField &existing : entity.properties) {
					if (existing.name == field.name) {
						existing = field;
						replaced = true;
						break;
					}
				}
				if (!replaced) {
					entity.properties.push_back(field);
				}
			}
			++entity.revision;
			return true;
		}
		if (error != nullptr) {
			*error = "object_not_found";
		}
		return false;
	}

	bool SubmitDelete(std::uint64_t id, std::string *error) override {
		if (relay.reject) {
			if (error != nullptr) {
				*error = relay.reject_error;
			}
			return false;
		}
		for (auto it = relay.entities.begin(); it != relay.entities.end(); ++it) {
			if (it->id == id) {
				relay.entities.erase(it);
				return true;
			}
		}
		if (error != nullptr) {
			*error = "object_not_found";
		}
		return false;
	}

	int LocalStation() const override {
		return station;
	}
	int LocalWorld() const override {
		return world;
	}
	int MapSizeX() const override {
		return 16384;
	}
	int MapSizeY() const override {
		return 16384;
	}

	SharedRelay &relay;
	int station = 0;
	int world = 0;
};

bool Load(
	vangers::script::ScriptEngine &engine,
	const std::string &chunk,
	const std::string &name
) {
	std::string error;
	const bool loaded = engine.LoadString(chunk, name, &error);
	Check(loaded, name, error);
	return loaded;
}

std::uint32_t ReadLE32(const std::string &data, std::size_t offset) {
	std::uint32_t value = 0;
	for (int i = 0; i < 4; ++i) {
		value |= static_cast<std::uint32_t>(static_cast<unsigned char>(data[offset + i]))
				 << (8 * i);
	}
	return value;
}

// Drops the optional type-aware save header, producing the section-only shape
// used by legacy state tests.
std::string StripSaveHeader(const std::string &data) {
	const std::size_t header = data.rfind("VSH1");
	if (header == std::string::npos) {
		return data;
	}
	return data.substr(0, header);
}

// Drops the trailing section of a live state, producing the previous on-disk
// shape used before shop snapshots were added.
// Rebuilds a live state without one length-prefixed section. The replay
// metadata section carries the source hash, which legitimately changes when a
// behavior module file is loaded even if gameplay state does not.
std::string WithoutSection(const std::string &data, std::size_t skip_index) {
	std::string result;
	std::size_t offset = 0;
	std::size_t index = 0;
	while (offset + 4 <= data.size()) {
		const std::uint32_t size = ReadLE32(data, offset);
		if (size > data.size() - offset - 4) {
			return data;
		}
		if (index != skip_index) {
			result.append(data, offset, 4 + size);
		}
		offset += 4 + size;
		++index;
	}
	return result;
}

std::string StripLastSection(const std::string &data) {
	std::size_t offset = 0;
	std::size_t previous_end = 0;
	std::size_t last_end = 0;
	while (data.size() - offset >= 4) {
		const std::uint32_t size = ReadLE32(data, offset);
		const std::size_t start = offset + 4;
		if (size > data.size() - start) {
			return data;
		}
		previous_end = last_end;
		last_end = start + size;
		offset = last_end;
	}
	if (offset != data.size() || previous_end == 0) {
		return data;
	}
	return data.substr(0, previous_end);
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	LiveScriptSession session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	std::string error;
	Check(session.Initialize(&error), "initialize live session", error);

	const std::vector<vangers::script::LiveModManifestEntry> network_mods =
		session.NetworkMods();
	Check(!network_mods.empty(), "network mod manifest is populated");
	for (const auto &mod : network_mods) {
		Check(mod.hash != 0, "network mod content hash is set");
	}

	core::ActorState alpha;
	alpha.id = 1;
	alpha.name = "Alpha";
	alpha.kind = "vanger";
	alpha.world = "TestWorld";
	alpha.town = "TestTown";
	alpha.x = 10;
	alpha.y = 20;
	alpha.armor = 100;
	alpha.max_armor = 120;
	alpha.has_unit = true;
	alpha.energy = 300;
	alpha.max_energy = 400;
	alpha.oxygen = 50;
	alpha.max_oxygen = 100;
	alpha.volume = 7;
	alpha.max_volume = 10;
	alpha.mech_type = 3;
	alpha.credits = 500;
	Check(alpha.inventory.Add("TEST_GUN", 2, &error), "alpha inventory", error);
	alpha.items.push_back(core::ItemInstance{"TEST_GUN", 7, 9});
	alpha.items.push_back(core::ItemInstance{"TEST_GUN", 8, 10});

	core::ActorState beta;
	beta.id = 2;
	beta.name = "Beta";
	beta.kind = "vanger";
	beta.world = "Second";
	beta.x = 1;
	beta.y = 2;

	std::vector<core::ActorState> actors;
	actors.push_back(alpha);
	actors.push_back(beta);
	Check(session.SetActors(actors, &error), "set live actors", error);
	session.QueueInputKey(28, "Y", true, false);
	Check(NumberIs(session.Engine(), "#vangers.input.pending()", 1), "input pending count");
	Check(
		Load(
			session.Engine(),
			"assert(vangers.player == vangers.input); "
			"assert(vangers.input.pending()[1].name == 'Y'); "
			"assert(vangers.input.pending()[1].down == true); "
			"vangers.input.clear(); "
			"assert(#vangers.input.pending() == 0); "
			"assert(vangers.input.request(29, 'U', true)); "
			"assert(#vangers.input.pending() == 1)",
			"input api"
		),
		"input pending/clear/request"
	);
	session.ClearPendingInput();
	Check(session.Tick(10, &error), "tick 10", error);
	Check(session.Actors().size() == 2, "two live actors");

	ScriptEngine &engine = session.Engine();
	Check(NumberIs(engine, "vangers.save.get('live_actors')", 2), "live actor count");
	Check(NumberIs(engine, "vangers.save.get('live_tick')", 10), "live tick");
	Check(NumberIs(engine, "vangers.save.get('game_tick')", 10), "game tick");
	Check(
		Load(
			engine,
			"assert(vangers.world == vangers.game); "
			"assert(vangers.sim == vangers.world)",
			"world aliases"
		),
		"vangers.world and vangers.sim alias the game table"
	);
	Check(NumberIs(engine, "#vangers.world.list()", 2), "world list");
	Check(NumberIs(engine, "#vangers.world.list_actors()", 2), "world list actors");
	Check(NumberIs(engine, "#vangers.world.list_players()", 0), "world list players");
	Check(
		NumberIs(engine, "vangers.world.local_player() == nil and 1 or 0", 1),
		"world local player is nil without a player actor"
	);
	Check(NumberIs(engine, "vangers.world.tick()", 10), "world tick alias");
	Check(NumberIs(engine, "vangers.world.time_ms()", 0), "world time_ms alias");
	Check(
		NumberIs(engine, "#vangers.world.find({ actor_id = 2 })", 1),
		"world find actor_id"
	);
	Check(
		NumberIs(engine, "#vangers.world.find({ actor_kind = 'vanger' })", 2),
		"world find actor_kind"
	);
	Check(
		NumberIs(
			engine,
			"#vangers.world.find({ near = { x = 10, y = 20, radius = 1 } })",
			1
		),
		"world find near"
	);
	Check(
		Load(
			engine,
			"assert(type(vangers.world.command.inventory.add) == 'function'); "
			"assert(type(vangers.world.command.inventory.use) == 'function'); "
			"assert(type(vangers.world.command.trade.buy) == 'function'); "
			"assert(type(vangers.world.command.trade.get_results) == 'function'); "
			"assert(type(vangers.world.command.combat.damage) == 'function'); "
			"assert(type(vangers.world.command.spawn.object) == 'function'); "
			"assert(type(vangers.world.command.spawn.effect) == 'function'); "
			"assert(type(vangers.world.command.travel.enter_town) == 'function'); "
			"assert(type(vangers.world.command.get_results) == 'function'); "
			"assert(type(vangers.game.command.add_item) == 'function')",
			"world command aliases"
		),
		"world.command structured aliases"
	);
	Check(NumberIs(engine, "vangers.data.item_count()", 2), "live data items");
	Check(
		Load(
			engine,
			"assert(vangers.content.data == vangers.data); "
			"assert(vangers.content.types == vangers.types); "
			"assert(type(vangers.content.packs) == 'table'); "
			"assert(type(vangers.content.text) == 'table'); "
			"assert(vangers.content.text == vangers.text); "
			"assert(vangers.content.text == vangers.data.text); "
			"assert(type(vangers.content.toml) == 'table'); "
			"assert(vangers.content.toml == vangers.toml); "
			"assert(vangers.content.toml == vangers.data.toml)",
			"content aliases"
		),
		"vangers.content aliases vangers.data"
	);
	Check(NumberIs(engine, "vangers.data.items.TEST_GUN.param2", 50), "live data item params");
	Check(NumberIs(engine, "vangers.save.get('seen_Alpha')", 1), "alpha tick count");
	Check(NumberIs(engine, "vangers.save.get('seen_Beta')", 1), "beta tick count");
	Check(NumberIs(engine, "vangers.game.get(1).inventory.TEST_GUN", 2), "live inventory snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).armor", 100), "live armor snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).max_armor", 120), "live max armor snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).has_unit and 1 or 0", 1), "live unit snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).energy", 300), "live energy snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).max_energy", 400), "live max energy snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).oxygen", 50), "live oxygen snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).max_oxygen", 100), "live max oxygen snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).volume", 7), "live volume snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).max_volume", 10), "live max volume snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).mech_type", 3), "live mech type snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).items[1].param1", 7), "item param1");
	Check(NumberIs(engine, "vangers.game.get(1).items[2].param2", 10), "item param2");
	Check(
		NumberIs(engine, "vangers.game.get(1).items[1].name == 'TEST_GUN' and 1 or 0", 1),
		"item name"
	);
	Check(NumberIs(engine, "vangers.game.get(1).world == 'TestWorld' and 1 or 0", 1), "world");
	Check(NumberIs(engine, "vangers.game.get(1).town == 'TestTown' and 1 or 0", 1), "town");

	LiveShop shop;
	shop.open = true;
	shop.town = "TestTown";
	shop.items.push_back(LiveShopItem{"TEST_GUN", 100, 40, 7, 9});
	shop.mechs.push_back(LiveShopMech{"TEST_MECH", 5, 1000, 400, 0, 1, 2, false, 0, 2});
	shop.owned_mechs.push_back(LiveShopMech{"TEST_MECH", 5, 1, 1, 0, 1, 2, true, 0, 1});
	session.SetShop(shop);
	Check(NumberIs(engine, "vangers.game.shop().open and 1 or 0", 1), "shop open");
	Check(NumberIs(engine, "vangers.game.shop().town == 'TestTown' and 1 or 0", 1), "shop town");
	Check(NumberIs(engine, "#vangers.game.shop().items", 1), "shop item count");
	Check(NumberIs(engine, "vangers.game.shop().items[1].price", 100), "shop item price");
	Check(NumberIs(engine, "vangers.game.shop().items[1].param2", 9), "shop item params");
	Check(NumberIs(engine, "#vangers.game.shop().mechs", 1), "shop mech count");
	Check(
		NumberIs(engine, "vangers.game.shop().mechs[1].name == 'TEST_MECH' and 1 or 0", 1),
		"shop mech name"
	);
	Check(NumberIs(engine, "vangers.game.shop().mechs[1].price", 1000), "shop mech price");
	Check(NumberIs(engine, "vangers.game.shop().mechs[1].sell_price", 400), "shop mech sell price");
	Check(NumberIs(engine, "vangers.game.shop().mechs[1].variant", 0), "shop mech variant");
	Check(NumberIs(engine, "vangers.game.shop().mechs[1].slot", 0), "shop mech slot");
	Check(NumberIs(engine, "vangers.game.shop().mechs[1].stock", 2), "shop mech stock");
	Check(
		NumberIs(engine, "vangers.game.shop().owned_mechs[1].current and 1 or 0", 1),
		"owned mech current"
	);
	Check(NumberIs(engine, "vangers.game.shop().owned_mechs[1].stock", 1), "owned mech stock");

	RecordingSink sink;
	session.SetCommandSink(&sink);
	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.add_item(1, 'TEST_GUN', 2)\n"
			"assert(ok, err)",
			"queue add item"
		),
		"queue add item"
	);
	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.remove_item(1, 'TEST_GUN', 1)\n"
			"assert(ok, err)",
			"queue remove item"
		),
		"queue remove item"
	);
	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.add_item(99, 'TEST_GUN', 1)\n"
			"assert(not ok and #err > 0)",
			"reject unknown actor"
		),
		"reject unknown actor"
	);
	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.add_item(1, 'TEST_GUN', 0)\n"
			"assert(not ok and #err > 0)",
			"reject zero count"
		),
		"reject zero count"
	);

	actors.clear();
	actors.push_back(alpha);
	Check(session.SetActors(actors, &error), "remove beta", error);
	Check(session.Tick(11, &error), "tick 11", error);
	Check(session.CommandResults().size() == 2, "two command results");
	if (session.CommandResults().size() == 2) {
		const auto &add = session.CommandResults()[0];
		Check(add.applied, "add command applied", add.error);
		Check(add.command.type == LiveCommandType::AddItem, "add command type");
		Check(add.command.actor_id == 1, "add command actor");
		Check(add.command.item == "TEST_GUN", "add command item");
		Check(add.command.count == 2, "add command count");

		const auto &remove = session.CommandResults()[1];
		Check(remove.applied, "remove command applied", remove.error);
		Check(remove.command.type == LiveCommandType::RemoveItem, "remove command type");
		Check(remove.command.count == 1, "remove command count");
	}
	Check(sink.commands.size() == 2, "sink saw both commands");
	Check(NumberIs(engine, "#vangers.game.command.results()", 2), "lua command results count");
	Check(
		NumberIs(engine, "vangers.game.command.results()[1].applied and 1 or 0", 1),
		"lua command result applied"
	);
	Check(
		NumberIs(engine, "vangers.game.command.results()[1].type == 'add_item' and 1 or 0", 1),
		"lua command result type"
	);
	Check(NumberIs(engine, "vangers.save.get('live_actors')", 1), "actor count after remove");
	Check(NumberIs(engine, "vangers.save.get('seen_Alpha')", 2), "alpha tick count after remove");
	Check(NumberIs(engine, "vangers.save.get('seen_Beta')", 1), "beta stopped ticking");
	Check(
		engine.LoadString("assert(vangers.game.get(2) == nil)", "removed actor", &error),
		"removed actor is nil",
		error
	);

	sink.reject = true;
	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.add_item(1, 'TEST_GUN', 1)\n"
			"assert(ok, err)",
			"queue rejected command"
		),
		"queue rejected command"
	);
	Check(session.Tick(12, &error), "tick 12", error);
	Check(session.CommandResults().size() == 1, "one rejected command result");
	if (session.CommandResults().size() == 1) {
		Check(!session.CommandResults()[0].applied, "sink rejection is reported");
		Check(!session.CommandResults()[0].error.empty(), "sink rejection has an error");
	}
	Check(
		NumberIs(engine, "vangers.game.command.results()[1].applied and 1 or 0", 0),
		"lua rejection is reported"
	);
	Check(NumberIs(engine, "vangers.game.tick()", 12), "session survives rejected command");

	Check(session.Tick(13, &error), "tick 13", error);
	Check(session.CommandResults().empty(), "command results clear each tick");

	sink.reject = false;
	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.buy(1, 'TEST_GUN', 1)\n"
			"assert(ok, err)\n"
			"local ok2, err2 = vangers.game.command.sell(1, 'TEST_GUN', 1)\n"
			"assert(ok2, err2)\n"
			"local ok3, err3 = vangers.game.command.restock_item(1, 'TEST_GUN', 1)\n"
			"assert(ok3, err3)\n"
			"local ok4, err4 = vangers.game.command.assort_item(1, 'TEST_GUN', 1)\n"
			"assert(ok4, err4)\n"
			"local ok5, err5 = vangers.game.command.set_stage(1, 2)\n"
			"assert(ok5, err5)\n"
			"local ok6, err6 = vangers.game.command.set_stage(1, -1)\n"
			"assert(not ok6 and #err6 > 0)",
			"queue trade commands"
		),
		"queue trade commands"
	);
	Check(session.Tick(14, &error), "tick 14", error);
	Check(session.CommandResults().size() == 5, "five trade command results");
	if (session.CommandResults().size() == 5) {
		Check(session.CommandResults()[0].command.type == LiveCommandType::Buy, "buy command type");
		Check(
			session.CommandResults()[1].command.type == LiveCommandType::Sell, "sell command type"
		);
		Check(
			session.CommandResults()[2].command.type == LiveCommandType::RestockItem,
			"restock command type"
		);
		Check(session.CommandResults()[2].command.count == 1, "restock command count");
		Check(
			session.CommandResults()[3].command.type == LiveCommandType::AssortItem,
			"assort command type"
		);
		Check(session.CommandResults()[3].command.count == 1, "assort command count");
		Check(
			session.CommandResults()[4].command.type == LiveCommandType::SetStage,
			"set stage command type"
		);
		Check(session.CommandResults()[4].command.count == 2, "set stage command value");
	}
	Check(sink.commands.size() == 8, "sink saw trade commands");

	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.move(1, 100, 200)\n"
			"assert(ok, err)\n"
			"local ok2, err2 = vangers.game.command.enter_town(1, 'TestTown')\n"
			"assert(ok2, err2)\n"
			"local ok3, err3 = vangers.game.command.travel(1, 'Second')\n"
			"assert(ok3, err3)\n"
			"local ok4, err4 = vangers.game.command.move(1, 1000001, 0)\n"
			"assert(not ok4 and #err4 > 0)\n"
			"local ok5, err5 = vangers.game.command.enter_town(1, '')\n"
			"assert(not ok5 and #err5 > 0)\n"
			"local ok6, err6 = vangers.game.command.travel(1, string.rep('W', 65))\n"
			"assert(not ok6 and #err6 > 0)",
			"queue movement commands"
		),
		"queue movement commands"
	);
	Check(session.Tick(15, &error), "tick 15", error);
	Check(session.CommandResults().size() == 3, "three movement command results");
	if (session.CommandResults().size() == 3) {
		const auto &move = session.CommandResults()[0];
		Check(move.applied, "move command applied", move.error);
		Check(move.command.type == LiveCommandType::Move, "move command type");
		Check(move.command.x == 100, "move command x");
		Check(move.command.y == 200, "move command y");

		const auto &enter = session.CommandResults()[1];
		Check(enter.applied, "enter town command applied", enter.error);
		Check(enter.command.type == LiveCommandType::EnterTown, "enter town command type");
		Check(enter.command.target == "TestTown", "enter town command target");

		const auto &travel = session.CommandResults()[2];
		Check(travel.applied, "travel command applied", travel.error);
		Check(travel.command.type == LiveCommandType::Travel, "travel command type");
		Check(travel.command.target == "Second", "travel command target");
	}
	Check(sink.commands.size() == 11, "sink saw movement commands");
	Check(NumberIs(engine, "vangers.game.command.results()[1].x", 100), "lua move result x");
	Check(NumberIs(engine, "vangers.game.command.results()[1].y", 200), "lua move result y");
	Check(
		NumberIs(engine, "vangers.game.command.results()[2].target == 'TestTown' and 1 or 0", 1),
		"lua enter town result target"
	);
	Check(
		NumberIs(engine, "vangers.game.command.results()[3].type == 'travel' and 1 or 0", 1),
		"lua travel result type"
	);
	Check(session.Tick(16, &error), "tick 16", error);
	Check(session.CommandResults().empty(), "movement results clear");

	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.buy_mech(1, 'TEST_MECH')\n"
			"assert(ok, err)\n"
			"local ok2, err2 = vangers.game.command.sell_mech(1, 'TEST_MECH')\n"
			"assert(ok2, err2)\n"
			"local ok3, err3 = vangers.game.command.restock_mech(1, 'TEST_MECH', 2)\n"
			"assert(ok3, err3)\n"
			"local ok4, err4 = vangers.game.command.buy_mech(1, '')\n"
			"assert(not ok4 and #err4 > 0)\n"
			"local ok5, err5 = vangers.game.command.restock_mech(1, '', 1)\n"
			"assert(not ok5 and #err5 > 0)",
			"queue mech commands"
		),
		"queue mech commands"
	);
	Check(session.Tick(17, &error), "tick 17", error);
	Check(session.CommandResults().size() == 3, "three mech command results");
	if (session.CommandResults().size() == 3) {
		const auto &buy_mech = session.CommandResults()[0];
		Check(buy_mech.applied, "buy mech command applied", buy_mech.error);
		Check(buy_mech.command.type == LiveCommandType::BuyMech, "buy mech command type");
		Check(buy_mech.command.mech == "TEST_MECH", "buy mech command name");

		const auto &sell_mech = session.CommandResults()[1];
		Check(sell_mech.applied, "sell mech command applied", sell_mech.error);
		Check(sell_mech.command.type == LiveCommandType::SellMech, "sell mech command type");
		Check(sell_mech.command.mech == "TEST_MECH", "sell mech command name");

		const auto &restock_mech = session.CommandResults()[2];
		Check(restock_mech.applied, "restock mech command applied", restock_mech.error);
		Check(
			restock_mech.command.type == LiveCommandType::RestockMech, "restock mech command type"
		);
		Check(restock_mech.command.mech == "TEST_MECH", "restock mech command name");
		Check(restock_mech.command.count == 2, "restock mech command count");
	}
	Check(sink.commands.size() == 14, "sink saw mech commands");
	Check(
		NumberIs(engine, "vangers.game.command.results()[1].type == 'buy_mech' and 1 or 0", 1),
		"lua buy_mech result type"
	);
	Check(
		NumberIs(engine, "vangers.game.command.results()[2].mech == 'TEST_MECH' and 1 or 0", 1),
		"lua sell_mech result name"
	);
	Check(
		NumberIs(engine, "vangers.game.command.results()[3].type == 'restock_mech' and 1 or 0", 1),
		"lua restock_mech result type"
	);

	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.universe_enter_town(1, 'TestTown')\n"
			"assert(ok, err)\n"
			"local ok2, err2 = vangers.game.command.universe_travel(1, 'Second')\n"
			"assert(ok2, err2)",
			"queue universe commands"
		),
		"queue universe commands"
	);
	Check(session.Tick(18, &error), "tick 18", error);
	Check(session.CommandResults().size() == 2, "two universe command results");
	if (session.CommandResults().size() == 2) {
		Check(
			session.CommandResults()[0].command.type == LiveCommandType::UniverseEnterTown,
			"universe enter town type"
		);
		Check(
			session.CommandResults()[0].command.target == "TestTown", "universe enter town target"
		);
		Check(
			session.CommandResults()[1].command.type == LiveCommandType::UniverseTravel,
			"universe travel type"
		);
		Check(session.CommandResults()[1].command.target == "Second", "universe travel target");
	}
	Check(sink.commands.size() == 16, "sink saw universe commands");
	Check(
		NumberIs(
			engine, "vangers.game.command.results()[1].type == 'universe_enter_town' and 1 or 0", 1
		),
		"lua universe result type"
	);

	Check(
		Load(
			engine,
			"local ok, err = vangers.game.command.set_energy(1, 250)\n"
			"assert(ok, err)\n"
			"local ok2, err2 = vangers.game.command.set_oxygen(1, 60)\n"
			"assert(ok2, err2)\n"
			"local ok3, err3 = vangers.game.command.set_energy(1, -1)\n"
			"assert(not ok3 and #err3 > 0)\n"
			"local ok4, err4 = vangers.game.command.set_oxygen(1, 1000001)\n"
			"assert(not ok4 and #err4 > 0)\n"
			"local ok5, err5 = vangers.game.command.damage(1, 9000)\n"
			"assert(ok5, err5)\n"
			"local ok6, err6 = vangers.game.command.damage(1, 0)\n"
			"assert(not ok6 and #err6 > 0)",
			"queue resource commands"
		),
		"queue resource commands"
	);
	Check(session.Tick(19, &error), "tick 19", error);
	Check(session.CommandResults().size() == 3, "three resource command results");
	if (session.CommandResults().size() == 3) {
		Check(
			session.CommandResults()[0].command.type == LiveCommandType::SetEnergy,
			"set energy command type"
		);
		Check(session.CommandResults()[0].command.count == 250, "set energy command value");
		Check(
			session.CommandResults()[1].command.type == LiveCommandType::SetOxygen,
			"set oxygen command type"
		);
		Check(session.CommandResults()[1].command.count == 60, "set oxygen command value");
		Check(
			session.CommandResults()[2].command.type == LiveCommandType::Damage,
			"damage command type"
		);
		Check(session.CommandResults()[2].command.count == 9000, "damage command value");
	}
	Check(sink.commands.size() == 19, "sink saw resource commands");
	Check(
		NumberIs(engine, "vangers.game.command.results()[1].type == 'set_energy' and 1 or 0", 1),
		"lua set_energy result type"
	);
	Check(
		NumberIs(engine, "vangers.game.command.results()[2].type == 'set_oxygen' and 1 or 0", 1),
		"lua set_oxygen result type"
	);
	Check(
		NumberIs(engine, "vangers.game.command.results()[3].type == 'damage' and 1 or 0", 1),
		"lua damage result type"
	);
	Check(session.Tick(20, &error), "tick 20", error);
	Check(session.CommandResults().empty(), "resource results clear");

	error.clear();
	actors.push_back(alpha);
	Check(!session.SetActors(actors, &error), "duplicate actor ids fail");
	Check(!error.empty(), "duplicate actor error", error);

	LiveScriptSession uninitialized;
	error.clear();
	Check(!uninitialized.Tick(1, &error), "uninitialized session tick fails");
	Check(!error.empty(), "uninitialized tick error", error);

	LiveCommand uninitialized_command;
	uninitialized_command.actor_id = 1;
	uninitialized_command.item = "TEST_GUN";
	uninitialized_command.count = 1;
	error.clear();
	Check(
		!uninitialized.SubmitLiveCommand(uninitialized_command, &error),
		"uninitialized command fails"
	);
	Check(!error.empty(), "uninitialized command error", error);

	LiveCommand bounded_command;
	bounded_command.actor_id = 1;
	bounded_command.item = "TEST_GUN";
	bounded_command.count = 1;
	for (int i = 0; i < 64; ++i) {
		Check(session.SubmitLiveCommand(bounded_command, &error), "queue command within limit");
	}
	Check(!session.SubmitLiveCommand(bounded_command, &error), "command queue limit");
	Check(!error.empty(), "command queue limit error", error);

	// The live script registry survives a game save/load through a fresh VM.
	Check(NumberIs(engine, "vangers.save.get('live_actors')", 1), "pre-save live actor count");
	Check(
		Load(
			engine,
			"vangers.rng.seed('live_persist', 123); "
			"vangers.rng.legacy_set_state('live_persist.legacy', 456)",
			"live persistence rng"
		),
		"seed live persistence rng"
	);
	Check(
		Load(
			engine,
			"persisted_timer_ticks = 0\n"
			"vangers.timer.after(5, function()\n"
			"  persisted_timer_ticks = persisted_timer_ticks + 1\n"
			"end, 'persist_live')",
			"live persistence timer"
		),
		"register live persistence timer"
	);
	std::string script_state;
	Check(session.SaveScriptState(&script_state, &error), "save live script state", error);
	Check(!script_state.empty(), "live script state is not empty");
	Check(script_state.find("VRM1") != std::string::npos, "live state includes replay metadata");
	Check(script_state.find("VSH1") == std::string::npos, "base live state has no type header");

	LiveScriptSession restored(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	Check(restored.Initialize(&error), "initialize restored live session", error);
	Check(
		Load(
			restored.Engine(),
			"persisted_timer_ticks = 0\n"
			"vangers.timer.after(100, function()\n"
			"  persisted_timer_ticks = persisted_timer_ticks + 1\n"
			"end, 'persist_live')",
			"restored live persistence timer"
		),
		"re-register restored live timer"
	);
	Check(restored.LoadScriptState(script_state, &error), "load live script state", error);
	Check(
		NumberIs(restored.Engine(), "vangers.game.shop().open and 1 or 0", 1),
		"restored live shop is open"
	);
	Check(
		NumberIs(restored.Engine(), "vangers.game.shop().town == 'TestTown' and 1 or 0", 1),
		"restored live shop town"
	);
	Check(
		NumberIs(restored.Engine(), "vangers.game.shop().items[1].price", 100),
		"restored live shop item price"
	);
	Check(
		NumberIs(restored.Engine(), "vangers.game.shop().mechs[1].stock", 2),
		"restored live shop mech stock"
	);
	Check(
		NumberIs(restored.Engine(), "vangers.game.shop().owned_mechs[1].current and 1 or 0", 1),
		"restored live shop owned mech"
	);
	Check(NumberIs(restored.Engine(), "vangers.save.get('live_tick')", 20), "restored live tick");
	Check(
		NumberIs(restored.Engine(), "vangers.save.get('live_actors')", 1),
		"restored live actor count"
	);
	Check(
		NumberIs(restored.Engine(), "vangers.rng.get_state('live_persist')", 123),
		"restored modern rng state"
	);
	Check(
		NumberIs(restored.Engine(), "vangers.rng.legacy_get_state('live_persist.legacy')", 456),
		"restored legacy rng state"
	);
	double original_next = 0;
	double restored_next = 0;
	Check(
		engine.EvaluateNumber("vangers.rng.int('live_persist', 1000000)", &original_next, &error),
		"original next rng",
		error
	);
	Check(
		restored.Engine().EvaluateNumber(
			"vangers.rng.int('live_persist', 1000000)", &restored_next, &error
		),
		"restored next rng",
		error
	);
	Check(
		original_next == restored_next,
		"restored rng continues the sequence",
		std::to_string(original_next) + " != " + std::to_string(restored_next)
	);

	Check(restored.Tick(24, &error), "restored tick 24", error);
	Check(NumberIs(restored.Engine(), "persisted_timer_ticks", 0), "restored live timer waits");
	Check(restored.Tick(25, &error), "restored tick 25", error);
	Check(
		NumberIs(restored.Engine(), "persisted_timer_ticks", 1),
		"restored live timer fires on schedule"
	);

	// Saves written before the shop section existed still load; the restored
	// shop starts closed until the next tick republishes legacy state.
	LiveScriptSession legacy_shape(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	Check(legacy_shape.Initialize(&error), "initialize legacy-shape session", error);
	Check(
		legacy_shape.LoadScriptState(StripLastSection(StripSaveHeader(script_state)), &error),
		"load pre-shop live state",
		error
	);
	Check(
		NumberIs(legacy_shape.Engine(), "vangers.save.get('live_tick')", 20),
		"pre-shop live state keeps values"
	);
	Check(
		NumberIs(legacy_shape.Engine(), "vangers.game.shop().open and 1 or 0", 0),
		"pre-shop live state has no shop snapshot"
	);
	legacy_shape.Shutdown();

	error.clear();
	Check(!restored.LoadScriptState("not a live state", &error), "bad live state fails");
	Check(!error.empty(), "bad live state error", error);
	restored.Shutdown();

	// Shadow mode records and validates commands but never sends them to the
	// sink. Domain filtering rejects other categories at submission time.
	LiveScriptSession controlled(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	Check(controlled.Initialize(&error), "initialize controlled live session", error);
	Check(controlled.SetActors({alpha}, &error), "controlled live actors", error);
	RecordingSink control_sink;
	controlled.SetCommandSink(&control_sink);

	LiveCommand shadow_command;
	shadow_command.type = LiveCommandType::AddItem;
	shadow_command.actor_id = 1;
	shadow_command.item = "TEST_GUN";
	shadow_command.count = 1;
	controlled.SetCommandApplicationEnabled(false);
	error.clear();
	Check(controlled.SubmitLiveCommand(shadow_command, &error), "queue shadow command", error);
	Check(controlled.Tick(1, &error), "controlled shadow tick", error);
	Check(controlled.CommandResults().size() == 1, "one shadow command result");
	if (controlled.CommandResults().size() == 1) {
		Check(!controlled.CommandResults()[0].applied, "shadow command not applied");
		Check(
			controlled.CommandResults()[0].error.find("shadow") != std::string::npos,
			"shadow command error"
		);
	}
	Check(control_sink.commands.empty(), "shadow sink untouched");
	controlled.SetCommandApplicationEnabled(true);

	controlled.SetAllowedDomains({"items"});
	Check(controlled.SubmitLiveCommand(shadow_command, &error), "items domain allows add", error);
	LiveCommand domain_buy;
	domain_buy.type = LiveCommandType::Buy;
	domain_buy.actor_id = 1;
	domain_buy.item = "TEST_GUN";
	domain_buy.count = 1;
	error.clear();
	Check(!controlled.SubmitLiveCommand(domain_buy, &error), "domain rejects trade");
	Check(
		error.find("trade") != std::string::npos,
		"domain rejection names the disabled domain",
		error
	);
	Check(controlled.Tick(2, &error), "controlled domain tick", error);
	Check(controlled.CommandResults().size() == 1, "one domain command result");
	if (controlled.CommandResults().size() == 1) {
		Check(controlled.CommandResults()[0].applied, "domain command applied");
	}
	Check(control_sink.commands.size() == 1, "domain sink saw one command");
	controlled.SetAllowedDomains(std::vector<std::string>{});
	controlled.Shutdown();

	LiveScriptSession neighbors_session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	Check(neighbors_session.Initialize(&error), "initialize neighbors session", error);
	core::ActorState n1;
	n1.id = 10;
	n1.name = "N1";
	n1.kind = "vanger";
	n1.world = "TestWorld";
	n1.x = 100;
	n1.y = 100;
	core::ActorState n2 = n1;
	n2.id = 11;
	n2.name = "N2";
	n2.kind = "player";
	n2.x = 103;
	n2.y = 104;
	core::ActorState n3 = n1;
	n3.id = 12;
	n3.name = "N3";
	n3.x = 106;
	n3.y = 108;
	core::ActorState other_world = n1;
	other_world.id = 13;
	other_world.name = "OtherWorld";
	other_world.world = "Second";
	core::ActorState far = n1;
	far.id = 14;
	far.name = "Far";
	far.x = 200;
	far.y = 200;
	core::ActorState same_point = n1;
	same_point.id = 15;
	same_point.name = "SamePoint";
	Check(
		neighbors_session.SetActors({n1, n2, n3, other_world, far, same_point}, &error),
		"set neighbor actors",
		error
	);
	Check(neighbors_session.Tick(1, &error), "neighbors tick", error);
	ScriptEngine &neighbor_engine = neighbors_session.Engine();
	Check(
		NumberIs(neighbor_engine, "#vangers.game.neighbors(10, 9)", 2),
		"neighbor radius excludes boundary"
	);
	Check(
		NumberIs(neighbor_engine, "#vangers.game.neighbors(10, 10)", 3),
		"neighbor radius includes boundary"
	);
	Check(
		NumberIs(neighbor_engine, "vangers.game.neighbors(10, 10)[1].id", 15),
		"neighbor distance ordering"
	);
	Check(
		NumberIs(neighbor_engine, "vangers.game.neighbors(10, 10)[1].distance", 0),
		"neighbor distance field"
	);
	Check(
		NumberIs(neighbor_engine, "vangers.game.neighbors(10, 10)[2].id", 11), "neighbor second id"
	);
	Check(
		NumberIs(neighbor_engine, "vangers.game.neighbors(10, 10)[3].id", 12),
		"neighbor boundary id"
	);
	Check(
		NumberIs(neighbor_engine, "vangers.game.neighbors(999, 10) == nil and 1 or 0", 1),
		"neighbor unknown source"
	);
	Check(
		NumberIs(neighbor_engine, "(pcall(vangers.game.neighbors, 10, -1) and 1 or 0)", 0),
		"neighbor negative radius"
	);
	Check(
		NumberIs(neighbor_engine, "#vangers.game.neighbors(10, 0)", 1),
		"neighbor zero radius includes same point"
	);

	// General query layer: exact filters, optional radius and limit.
	Check(NumberIs(neighbor_engine, "#vangers.game.find()", 6), "find all actors");
	Check(NumberIs(neighbor_engine, "#vangers.game.find({ kind = 'player' })", 1), "find by kind");
	Check(
		NumberIs(neighbor_engine, "vangers.game.find({ kind = 'player' })[1].id", 11),
		"find player id"
	);
	Check(
		NumberIs(neighbor_engine, "#vangers.game.find({ world = 'TestWorld' })", 5), "find by world"
	);
	Check(
		NumberIs(
			neighbor_engine,
			"#vangers.game.find({ world = 'TestWorld', x = 100, y = 100, radius = 10 })",
			4
		),
		"find radius and world"
	);
	Check(
		NumberIs(
			neighbor_engine,
			"#vangers.game.find({ world = 'TestWorld', x = 100, y = 100, radius = 9 })",
			3
		),
		"find radius excludes boundary"
	);
	Check(NumberIs(neighbor_engine, "#vangers.game.find({ limit = 2 })", 2), "find limit");
	Check(
		NumberIs(neighbor_engine, "#vangers.game.find({ kind = 'missing' })", 0),
		"find empty result"
	);
	Check(
		NumberIs(
			neighbor_engine,
			"vangers.game.player() and vangers.game.player().id == 11 and 1 or 0",
			1
		),
		"player snapshot"
	);
	Check(
		NumberIs(neighbor_engine, "(pcall(vangers.game.find, { kindd = 'x' }) and 1 or 0)", 0),
		"find rejects unknown filter keys"
	);
	Check(
		NumberIs(neighbor_engine, "(pcall(vangers.game.find, { x = 1, y = 2 }) and 1 or 0)", 0),
		"find rejects incomplete radius"
	);
	Check(
		NumberIs(neighbor_engine, "(pcall(vangers.game.find, { limit = -1 }) and 1 or 0)", 0),
		"find rejects negative limit"
	);
	neighbors_session.Shutdown();

	// Lifecycle commands share the items domain and carry count/slot fields.
	{
		LiveScriptSession lifecycle(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
		Check(lifecycle.Initialize(&error), "initialize lifecycle session", error);
		std::vector<core::ActorState> lifecycle_actors;
		core::ActorState actor;
		actor.id = 1;
		actor.name = "Lifecycle";
		actor.kind = "vanger";
		actor.world = "TestWorld";
		actor.has_unit = true;
		actor.mech_type = 3;
		Check(actor.inventory.Add("TEST_GUN", 2, &error), "lifecycle inventory", error);
		lifecycle_actors.push_back(actor);
		Check(lifecycle.SetActors(lifecycle_actors, &error), "lifecycle actors", error);
		RecordingSink lifecycle_sink;
		lifecycle.SetCommandSink(&lifecycle_sink);
		Check(
			Load(
				lifecycle.Engine(),
				"assert(vangers.game.command.drop_item(1, 'TEST_GUN', 1))\n"
				"assert(vangers.game.command.attach_device(1, 'TEST_GUN', 0))\n"
				"assert(vangers.game.command.detach_device(1, 'TEST_GUN'))\n"
				"assert(vangers.game.command.use_item(1, 'TEST_GUN'))\n"
				"assert(vangers.game.command.fire_weapon(1, 0))\n"
				"assert(vangers.game.command.reload_weapon(1, 0))\n"
				"assert(vangers.game.command.set_weapon_mode(1, 0, 1))\n"
				"assert(not vangers.game.command.attach_device(1, 'TEST_GUN', 16))\n"
				"assert(not vangers.game.command.set_weapon_mode(1, 0, 2))",
				"queue lifecycle commands"
			),
			"queue lifecycle commands"
		);
		Check(lifecycle.Tick(1, &error), "lifecycle tick", error);
		Check(lifecycle.CommandResults().size() == 7, "lifecycle result count");
		if (lifecycle.CommandResults().size() == 7) {
			Check(
				lifecycle.CommandResults()[0].command.type == LiveCommandType::DropItem,
				"drop command type"
			);
			Check(lifecycle.CommandResults()[0].command.count == 1, "drop command count");
			Check(
				lifecycle.CommandResults()[1].command.type == LiveCommandType::AttachDevice,
				"attach command type"
			);
			Check(lifecycle.CommandResults()[1].command.slot == 0, "attach command slot");
			Check(
				lifecycle.CommandResults()[2].command.type == LiveCommandType::DetachDevice,
				"detach command type"
			);
			Check(
				lifecycle.CommandResults()[3].command.type == LiveCommandType::UseItem,
				"use command type"
			);
			Check(
				lifecycle.CommandResults()[4].command.type == LiveCommandType::FireWeapon,
				"fire command type"
			);
			Check(
				lifecycle.CommandResults()[5].command.type == LiveCommandType::ReloadWeapon,
				"reload command type"
			);
			Check(
				lifecycle.CommandResults()[6].command.type == LiveCommandType::SetWeaponMode,
				"weapon mode command type"
			);
			Check(lifecycle.CommandResults()[6].command.count == 1, "weapon mode value");
		}
		Check(lifecycle_sink.commands.size() == 7, "lifecycle sink count");
		Check(
			NumberIs(
				lifecycle.Engine(),
				"vangers.game.command.results()[2].type == 'attach_device' and 1 or 0",
				1
			),
			"lua attach result type"
		);
		Check(
			NumberIs(
				lifecycle.Engine(), "vangers.game.command.results()[2].slot == 0 and 1 or 0", 1
			),
			"lua attach result slot"
		);
		lifecycle.Shutdown();
	}

	session.Shutdown();
	Check(!session.IsInitialized(), "session shutdown");

	{
		LiveScriptSession input_session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
		Check(input_session.Initialize(&error), "initialize input session", error);
		core::ActorState actor;
		actor.id = 1;
		actor.kind = "player";
		actor.x = 10;
		actor.y = 20;
		actor.angle = 1234;
		Check(input_session.SetActors({actor}, &error), "set input session actor", error);
		double ignored = 0;
		Check(
			input_session.Engine().EvaluateNumber(
				"(function()\n"
				"  vangers.events.on('input.key', function(ev)\n"
				"    vangers.save.set('input_key', ev.name .. ':' ..\n"
				"      tostring(ev.down) .. ':' .. tostring(ev.is_repeat))\n"
				"  end)\n"
				"  return 1\n"
				"end)()",
				&ignored,
				&error
			),
			"register input.key listener",
			error
		);
		input_session.QueueInputKey(27, "X", true, false);
		Check(input_session.Tick(1, &error), "tick input session", error);
		double value = 0;
		Check(
			input_session.Engine().EvaluateNumber(
				"vangers.save.get('input_key') == 'X:true:false' and 1 or 0", &value, &error
			) && value == 1,
			"input.key event payload"
		);
		value = 0;
		Check(
			input_session.Engine().EvaluateNumber(
				"vangers.game.player() and vangers.game.player().angle or -1", &value, &error
			) && value == 1234,
			"player facing angle"
		);
		RecordingSink teleport_sink;
		input_session.SetCommandSink(&teleport_sink);
		value = 0;
		Check(
			input_session.Engine().EvaluateNumber(
				"vangers.game.command.teleport(1, 'B-Zone') and 1 or 0", &value, &error
			) && value == 1,
			"queue teleport command"
		);
		Check(input_session.Tick(2, &error), "tick teleport command", error);
		Check(
			teleport_sink.commands.size() == 1 &&
				teleport_sink.commands[0].type == vangers::script::LiveCommandType::Teleport &&
				teleport_sink.commands[0].target == "B-Zone",
			"teleport command reaches the sink"
		);
		input_session.Shutdown();
	}

	// Loading the sealed catalog and its behaviors must not change the
	// deterministic base live state when scripts do not use the new types.
	LiveScriptSession parity_base(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	Check(parity_base.Initialize(&error), "initialize parity base session", error);
	Check(parity_base.Tick(1, &error), "tick parity base session", error);
	LiveScriptSession parity_ext(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	parity_ext.SetExtTypesEnabled(true);
	Check(parity_ext.Initialize(&error), "initialize parity ext session", error);
	Check(parity_ext.Tick(1, &error), "tick parity ext session", error);
	std::string parity_base_state;
	std::string parity_ext_state;
	Check(parity_base.SaveScriptState(&parity_base_state, &error), "save parity base state", error);
	Check(parity_ext.SaveScriptState(&parity_ext_state, &error), "save parity ext state", error);
	const std::string parity_stripped = StripLastSection(StripSaveHeader(parity_ext_state));
	Check(
		WithoutSection(parity_stripped, 3) == WithoutSection(parity_base_state, 3),
		"ext catalog leaves the base live state byte-identical"
	);
	parity_base.Shutdown();
	parity_ext.Shutdown();

	LiveScriptSession types_session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	RecordingPhysicalSink types_physical;
	types_session.SetExtTypesEnabled(true);
	types_session.SetPhysicalSink(&types_physical);
	Check(types_session.Initialize(&error), "initialize ext-types session", error);
	Check(
		types_session.ScriptedObjects() != nullptr,
		"ext-types session creates the scripted runtime",
		types_session.LastScriptedError()
	);
	if (types_session.ScriptedObjects() != nullptr) {
		Check(
			types_session.ScriptedObjects()->Objects().Count() == 0, "scripted runtime starts empty"
		);
		Check(
			types_session.ScriptedObjects()->Behaviors().Has("behaviorpack:object/beacon"),
			"live scripted behavior is registered from the pack"
		);
		const vangers::script::TypeRecord *beacon_record = types_session.Data().Types().Find(
			vangers::script::TypeCategory::Object, "behaviorpack:beacon"
		);
		Check(
			beacon_record != nullptr && beacon_record->model == "Bug",
			"live pack object model is defined"
		);
		Check(
			beacon_record != nullptr && beacon_record->state_schema.size() == 2 &&
				beacon_record->state_schema[0].name == "state" &&
				beacon_record->state_schema[0].type ==
					vangers::script::EntityStateFieldType::Int &&
				beacon_record->state_schema[0].min_value == 0 &&
				beacon_record->state_schema[0].max_value == 2 &&
				beacon_record->state_schema[1].type ==
					vangers::script::EntityStateFieldType::Text &&
				beacon_record->state_schema[1].max_text_bytes == 32,
			"live pack object state schema is defined"
		);
		Check(
			types_session.Engine().LoadString(
				"local beacon = vangers.types.get('object', 'behaviorpack:beacon'); "
				"assert(#beacon.state == 2); "
				"assert(beacon.state[1].name == 'state' and beacon.state[1].type == 'int'); "
				"assert(beacon.state[2].max_length == 32)",
				"types state schema query",
				&error
			),
			"vangers.types exposes the object state schema",
			error
		);
		Check(
			types_session.Engine().LoadString(
				"assert(vangers.types.get('object', 'behaviorpack:beacon').model == 'Bug')",
				"types model query",
				&error
			),
			"vangers.types exposes the object model",
			error
		);
		const vangers::script::TypeRecord *sensor_record = types_session.Data().Types().Find(
			vangers::script::TypeCategory::Sensor, "behaviorpack:sensor"
		);
		const vangers::script::TypeRecord *bullet_record = types_session.Data().Types().Find(
			vangers::script::TypeCategory::Bullet, "behaviorpack:bullet"
		);
		const vangers::script::TypeRecord *device_record = types_session.Data().Types().Find(
			vangers::script::TypeCategory::Device, "behaviorpack:device"
		);
		Check(
			sensor_record != nullptr && sensor_record->radius == 48 && sensor_record->height == 96,
			"live pack sensor volume is defined"
		);
		Check(
			bullet_record != nullptr && bullet_record->template_name == "rocket",
			"live pack bullet template is defined"
		);
		Check(
			device_record != nullptr && device_record->template_name == "TestDevice" &&
				device_record->model == "Bug",
			"live pack device template and model are defined"
		);
		const std::vector<vangers::script::ItemDefinition> pack_items =
			types_session.Data().ModItems();
		Check(
			pack_items.size() == 1 && pack_items[0].name == "behaviorpack:corn",
			"live pack item is defined"
		);
		const std::vector<vangers::script::MechDefinition> pack_mechs =
			types_session.Data().ModMechs();
		Check(
			pack_mechs.size() == 2 && pack_mechs[0].name == "behaviorpack:builder" &&
				pack_mechs[0].category == 2 && pack_mechs[1].name == "behaviorpack:runner",
			"live pack mechs are defined"
		);
		const std::vector<vangers::script::TabutaskOfferDefinition> pack_tasks =
			types_session.Data().ModTabutaskOffers();
		bool found_courier = false;
		bool found_scan = false;
		for (const vangers::script::TabutaskOfferDefinition &task : pack_tasks) {
			if (task.name == "behaviorpack:tabutask/courier" && task.town == "TestTown" &&
				task.cash == 150) {
				found_courier = true;
			}
			if (task.name == "behaviorpack:tabutask/scan" &&
				task.work == "behaviorpack:tabutask_work/scan") {
				found_scan = true;
			}
		}
		Check(
			pack_tasks.size() == 2 && found_courier && found_scan,
			"live pack tabutask offers are defined"
		);
		const int custom_work_id =
			types_session.Data().FindTabutaskWorkId("behaviorpack:tabutask_work/scan");
		Check(
			custom_work_id == static_cast<int>(vangers::core::kNamedTabutaskCount) &&
				types_session.Data().FindTabutaskWorkName(custom_work_id) != nullptr &&
				std::string(types_session.Data().FindTabutaskWorkName(custom_work_id)) ==
					"behaviorpack:tabutask_work/scan",
			"live pack custom tabutask work id is deterministic"
		);
		Check(
			types_session.Engine().LoadString(
				"vangers.tabutask.on('resolve',\n"
				"  'behaviorpack:tabutask_work/scan', function(task) end)",
				"custom work hook",
				&error
			),
			"custom tabutask work hook registers",
			error
		);
		Check(types_session.TabutaskHandlerCount() == 1, "custom tabutask work hook count");
		Check(
			!types_session.Engine().LoadString(
				"vangers.tabutask.on('resolve',\n"
				"  'behaviorpack:tabutask_work/missing', function(task) end)",
				"missing work hook",
				&error
			),
			"unknown custom tabutask work is rejected"
		);
		Check(
			types_session.Engine().LoadString(
				"local worlds = vangers.worlds.list()\n"
				"assert(#worlds == 3, #worlds)\n"
				"assert(worlds[1].name == 'TestWorld', worlds[1].name)\n"
				"assert(worlds[2].name == 'Second', worlds[2].name)\n"
				"assert(worlds[3].name == 'behaviorpack:world/neworld', worlds[3].name)\n"
				"assert(worlds[1].main_town == 'TestTown', worlds[1].main_town)\n"
				"assert(vangers.worlds.main_town('Second') == nil)\n"
				"assert(worlds[3].main_town == nil)\n"
				"local route = vangers.worlds.route('TestWorld', 'Second')\n"
				"assert(#route == 2 and route[1] == 'TestWorld' and route[2] == 'Second')\n"
				"local pack_route = vangers.worlds.route('TestWorld', "
				"'behaviorpack:world/neworld')\n"
				"assert(#pack_route == 2 and pack_route[2] == 'behaviorpack:world/neworld')\n"
				"assert(vangers.worlds.route('TestWorld', 'Missing') == nil)\n"
				"local passages = vangers.worlds.passages('TestWorld')\n"
				"assert(#passages >= 3, #passages)\n"
				"local found_loop = false\n"
				"local found_neworld = false\n"
				"for _, passage in ipairs(passages) do\n"
				"  if passage.name == 'behaviorpack:loop' then found_loop = true end\n"
				"  if passage.name == 'behaviorpack:to_neworld' then found_neworld = true end\n"
				"end\n"
				"assert(found_loop, 'pack passage is listed')\n"
				"assert(found_neworld, 'new-world passage is listed')",
				"world graph",
				&error
			),
			"world graph is exposed to Lua",
			error
		);
		const std::vector<vangers::script::WorldDefinition> pack_worlds =
			types_session.Data().ModWorlds();
		bool found_world_replacement = false;
		bool found_world_addition = false;
		for (const vangers::script::WorldDefinition &world : pack_worlds) {
			if (world.name == "TestWorld" && !world.add && world.x_power == 4) {
				found_world_replacement = true;
			}
			if (world.name == "behaviorpack:world/neworld" && world.add &&
				world.template_name == "TestWorld" && world.x_power == 3 && world.y_power == 4 &&
				world.light[0] == 210) {
				found_world_addition = true;
			}
		}
		Check(
			pack_worlds.size() == 2 && found_world_replacement && found_world_addition,
			"live pack world replacement and addition are defined"
		);
		const std::vector<vangers::script::TownDefinition> pack_towns =
			types_session.Data().ModTowns();
		bool found_replacement = false;
		bool found_addition = false;
		for (const vangers::script::TownDefinition &town : pack_towns) {
			if (town.name == "TestTown" && !town.add && town.x == 5) {
				found_replacement = true;
			}
			if (town.name == "behaviorpack:town/newtown" && town.add &&
				town.template_name == "TestTown") {
				found_addition = true;
			}
		}
		Check(
			pack_towns.size() == 2 && found_replacement && found_addition,
			"live pack town replacement and addition are defined"
		);
		Check(
			types_session.Data().FindSound("behaviorpack:beep") != nullptr &&
				types_session.Data().FindSound("behaviorpack:beep")->file ==
					"resource/sound/behavior.wav",
			"live pack sound is defined"
		);
		Check(
			types_session.Data().FindMusic("behaviorpack:theme") != nullptr,
			"live pack music is defined"
		);
		Check(
			types_session.Data().FindEffect("behaviorpack:spark") != nullptr &&
				types_session.Data().FindEffect("behaviorpack:spark")->effect_id == 6,
			"live pack effect is defined"
		);
		const std::vector<vangers::script::PassageDefinition> pack_passages =
			types_session.Data().ModPassages();
		bool found_loop_passage = false;
		bool found_neworld_passage = false;
		for (const vangers::script::PassageDefinition &passage : pack_passages) {
			if (passage.name == "behaviorpack:loop") {
				found_loop_passage = true;
			}
			if (passage.name == "behaviorpack:to_neworld" &&
				passage.to_world == "behaviorpack:world/neworld") {
				found_neworld_passage = true;
			}
		}
		Check(
			pack_passages.size() == 2 && found_loop_passage && found_neworld_passage,
			"live pack passages are defined"
		);
		const std::vector<vangers::script::MessageDefinition> pack_messages =
			types_session.Data().ModMessages();
		Check(
			pack_messages.size() == 1 && pack_messages[0].name == "behaviorpack:warning",
			"live pack message is defined"
		);
		Check(
			NumberIs(types_session.Engine(), "#vangers.data.mod_messages()", 1),
			"live data exposes pack messages"
		);
		Check(
			types_session.Engine().LoadString(
				"assert(vangers.game.command.spawn_object('behaviorpack:beacon', 1, 2, 3))",
				"spawn object command",
				&error
			),
			"queue spawn object",
			error
		);
		Check(types_session.Tick(1, &error), "tick spawned object", error);
		Check(types_session.ScriptedObjects()->Objects().Count() == 1, "live spawn applies");
		Check(types_session.ScriptedObjects()->Objects().Get(1) != nullptr, "live spawn id");
		Check(
			types_physical.spawns.size() == 1 &&
				types_physical.spawns[0].type == "behaviorpack:object/beacon" &&
				types_physical.spawns[0].id == 1 && types_physical.spawns[0].x == 1 &&
				types_physical.spawns[0].y == 2 && types_physical.spawns[0].z == 3,
			"live spawn reaches the physical sink"
		);
		std::string saved_state;
		Check(
			types_session.SaveScriptState(&saved_state, &error), "save scripted object state", error
		);
		Check(
			saved_state.find("VSH1") != std::string::npos, "ext live state includes a type header"
		);
		LiveScriptSession base_loader(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
		Check(base_loader.Initialize(&error), "initialize base save loader", error);
		error.clear();
		Check(!base_loader.LoadScriptState(saved_state, &error), "ext save requires ext types");
		Check(
			error.find("--ext-types=on") != std::string::npos,
			"ext save reports the missing flag",
			error
		);
		base_loader.Shutdown();

		std::string tampered = saved_state;
		const std::size_t header = tampered.rfind("VSH1");
		if (header != std::string::npos && header + 16 <= tampered.size()) {
			tampered[header + 8] ^= 0x01;
		}
		LiveScriptSession tampered_types(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
		tampered_types.SetExtTypesEnabled(true);
		Check(tampered_types.Initialize(&error), "initialize tampered ext session", error);
		error.clear();
		Check(!tampered_types.LoadScriptState(tampered, &error), "tampered type hash is rejected");
		Check(
			error.find("catalog mismatch") != std::string::npos,
			"tampered type hash reports a catalog mismatch",
			error
		);
		tampered_types.Shutdown();
		error.clear();

		std::string pack_tampered = saved_state;
		const std::size_t pack_header = pack_tampered.rfind("VSH1");
		// Header layout: magic(4), version(4), sim(8), content(8), count(4),
		// first pack name length(4), then the name bytes.
		if (pack_header != std::string::npos && pack_header + 33 <= pack_tampered.size()) {
			pack_tampered[pack_header + 32] ^= 0x01;
		}
		LiveScriptSession pack_mismatch(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
		pack_mismatch.SetExtTypesEnabled(true);
		Check(pack_mismatch.Initialize(&error), "initialize pack-mismatch session", error);
		error.clear();
		Check(
			!pack_mismatch.LoadScriptState(pack_tampered, &error),
			"unknown content pack is rejected"
		);
		Check(
			error.find("content packs") != std::string::npos,
			"unknown content pack reports a pack mismatch",
			error
		);
		pack_mismatch.Shutdown();
		error.clear();

		// Recovery mode keeps a save loadable when the catalog or pack list
		// differs; strict callers still reject it.
		LiveScriptSession recover_session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
		recover_session.SetExtTypesEnabled(true);
		recover_session.SetSaveRecoveryEnabled(true);
		Check(recover_session.Initialize(&error), "initialize recovery session", error);
		Check(recover_session.SaveRecoveryEnabled(), "save recovery is enabled");
		Check(
			recover_session.LoadScriptState(tampered, &error),
			"recovery accepts a catalog mismatch",
			error
		);
		Check(!recover_session.LastSaveWarnings().empty(), "catalog recovery reports a warning");
		Check(
			recover_session.ScriptedObjects() != nullptr &&
				recover_session.ScriptedObjects()->Objects().Get(1) != nullptr,
			"catalog recovery keeps known scripted objects"
		);
		Check(
			recover_session.LoadScriptState(pack_tampered, &error),
			"recovery accepts a pack-list mismatch",
			error
		);
		Check(!recover_session.LastSaveWarnings().empty(), "pack recovery reports a warning");
		recover_session.Shutdown();
		error.clear();

		LiveScriptSession restored_types(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
		RecordingPhysicalSink restored_physical;
		restored_types.SetExtTypesEnabled(true);
		restored_types.SetPhysicalSink(&restored_physical);
		Check(restored_types.Initialize(&error), "initialize restored ext session", error);
		Check(
			restored_types.LoadScriptState(saved_state, &error), "load scripted object state", error
		);
		Check(
			restored_types.ScriptedObjects() != nullptr &&
				restored_types.ScriptedObjects()->Objects().Get(1) != nullptr,
			"scripted object survives save/load"
		);
		Check(
			restored_physical.resets == 1 && restored_physical.spawns.size() == 1 &&
				restored_physical.spawns[0].type == "behaviorpack:object/beacon" &&
				restored_physical.spawns[0].id == 1,
			"save/load restores the physical object",
			"resets=" + std::to_string(restored_physical.resets) +
				" spawns=" + std::to_string(restored_physical.spawns.size()) + " type=" +
				(restored_physical.spawns.empty() ? std::string()
												  : restored_physical.spawns[0].type) +
				" id=" +
				(restored_physical.spawns.empty() ? std::string()
												  : std::to_string(restored_physical.spawns[0].id))
		);
		restored_types.Shutdown();
		Check(
			types_session.Engine().LoadString(
				"assert(vangers.game.command.despawn_object(1))", "despawn object command", &error
			),
			"queue despawn object",
			error
		);
		Check(types_session.Tick(2, &error), "tick despawned object", error);
		Check(types_session.ScriptedObjects()->Objects().Count() == 0, "live despawn applies");
		Check(
			types_physical.despawns.size() == 1 && types_physical.despawns[0] == 1,
			"live despawn reaches the physical sink"
		);
		types_physical.reject = true;
		Check(
			types_session.Engine().LoadString(
				"assert(vangers.game.command.spawn_object('behaviorpack:beacon', 7, 8, 9))",
				"queue rejected physical spawn",
				&error
			),
			"queue rejected physical spawn",
			error
		);
		Check(types_session.Tick(3, &error), "tick rejected physical spawn", error);
		Check(
			types_session.ScriptedObjects()->Objects().Count() == 0,
			"failed physical spawn rolls back the scripted store"
		);
		Check(
			!types_session.CommandResults().empty() &&
				types_session.CommandResults().back().error.find(
					"rejected by test physical sink"
				) != std::string::npos,
			"failed physical spawn reports the sink error"
		);
		types_physical.reject = false;
		Check(
			types_session.ScriptedEffects() != nullptr,
			"ext-types session creates the scripted effect runtime"
		);
		Check(
			types_session.Engine().LoadString(
				"assert(vangers.game.command.spawn_effect('behaviorpack:spark', 4, 5, 6))",
				"spawn effect command",
				&error
			),
			"queue spawn effect",
			error
		);
		Check(types_session.Tick(3, &error), "tick spawned effect", error);
		Check(
			types_session.ScriptedEffects()->Objects().Count() == 1 &&
				types_session.ScriptedEffects()->Objects().Get(1) != nullptr,
			"live effect spawn applies"
		);
		Check(
			types_session.Engine().LoadString(
				"assert(vangers.game.command.despawn_effect(1))", "despawn effect command", &error
			),
			"queue despawn effect",
			error
		);
		Check(types_session.Tick(4, &error), "tick despawned effect", error);
		Check(
			types_session.ScriptedEffects()->Objects().Count() == 0, "live effect despawn applies"
		);
		Check(
			types_session.Data().ModHasCapability("behaviorpack", "object.spawn"),
			"spawn capability is recorded"
		);
		Check(
			!types_session.Data().ModHasCapability("deniedpack", "object.spawn"),
			"missing spawn capability is recorded"
		);
		Check(
			types_session.Engine().LoadString(
				"assert(vangers.game.command.spawn_object('deniedpack:beacon', 0, 0, 0))",
				"denied spawn command",
				&error
			),
			"queue denied spawn",
			error
		);
		Check(types_session.Tick(5, &error), "tick denied spawn", error);
		Check(
			types_session.ScriptedObjects()->Objects().Count() == 0,
			"spawn without capability is rejected"
		);
		Check(
			!types_session.CommandResults().empty() &&
				!types_session.CommandResults().back().applied &&
				types_session.CommandResults().back().error.find("object.spawn") !=
					std::string::npos,
			"spawn capability error"
		);
		Check(
			types_session.Engine().LoadString(
				"assert(vangers.game.command.spawn_effect('deniedpack:spark', 0, 0, 0))",
				"denied effect spawn command",
				&error
			),
			"queue denied effect spawn",
			error
		);
		Check(types_session.Tick(6, &error), "tick denied effect spawn", error);
		Check(
			types_session.ScriptedEffects()->Objects().Count() == 0,
			"effect spawn without capability is rejected"
		);
		Check(
			!types_session.CommandResults().empty() &&
				!types_session.CommandResults().back().applied &&
				types_session.CommandResults().back().error.find("effect.spawn") !=
					std::string::npos,
			"effect spawn capability error"
		);
	}
	types_session.Shutdown();

	LiveScriptSession multi_session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	RecordingPhysicalSink multi_physical;
	multi_session.SetExtTypesEnabled(true);
	multi_session.SetPhysicalSink(&multi_physical);
	Check(multi_session.Initialize(&error), "initialize multi-runtime session", error);
	Check(
		multi_session.Engine().LoadString(
			"assert(vangers.game.command.spawn_scripted('sensor', 'behaviorpack:sensor', 1, 2, "
			"3))\n"
			"assert(vangers.game.command.spawn_scripted('engine', 'behaviorpack:engine', 4, 5, "
			"6))\n"
			"assert(vangers.game.command.spawn_scripted('bullet', 'behaviorpack:bullet', 7, 8, "
			"9))\n"
			"assert(vangers.game.command.spawn_scripted('device', 'behaviorpack:device', 10, 11, "
			"12))\n",
			"multi-runtime spawn commands",
			&error
		),
		"queue multi-runtime spawns",
		error
	);
	Check(multi_session.Tick(1, &error), "multi-runtime spawn tick", error);
	const TypeCategory categories[] = {
		TypeCategory::Sensor,
		TypeCategory::Engine,
		TypeCategory::Bullet,
		TypeCategory::Device,
	};
	for (TypeCategory category : categories) {
		ScriptedObjectRuntime *runtime = multi_session.ScriptedRuntime(category);
		Check(runtime != nullptr, "multi-runtime category exists");
		Check(
			runtime != nullptr && runtime->Objects().Count() == 1, "multi-runtime object spawned"
		);
	}
	Check(multi_physical.spawns.size() == 4, "multi-runtime physical spawns reach the sink");
	for (TypeCategory category : categories) {
		bool found = false;
		for (const RecordingPhysicalSink::SpawnCall &spawn : multi_physical.spawns) {
			if (spawn.category == category) {
				found = true;
			}
		}
		Check(found, "physical sink receives the multi-runtime category");
	}
	multi_physical.state = "VSE1physical";
	std::string multi_state;
	Check(multi_session.SaveScriptState(&multi_state, &error), "save multi-runtime state", error);
	Check(multi_state.find("VPH1") != std::string::npos, "physical state section is saved");
	LiveScriptSession multi_restored(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	RecordingPhysicalSink multi_restored_physical;
	multi_restored.SetExtTypesEnabled(true);
	multi_restored.SetPhysicalSink(&multi_restored_physical);
	Check(multi_restored.Initialize(&error), "initialize restored multi-runtime session", error);
	Check(multi_restored.LoadScriptState(multi_state, &error), "load multi-runtime state", error);
	for (TypeCategory category : categories) {
		ScriptedObjectRuntime *runtime = multi_restored.ScriptedRuntime(category);
		Check(
			runtime != nullptr && runtime->Objects().Count() == 1, "multi-runtime object restored"
		);
	}
	Check(
		multi_restored_physical.resets == 1 && multi_restored_physical.spawns.size() == 4,
		"multi-runtime physical objects restore"
	);
	Check(
		multi_restored_physical.loaded_state == "VSE1physical", "physical state section is restored"
	);
	Check(
		multi_restored.Engine().LoadString(
			"assert(vangers.game.command.despawn_scripted('sensor', 1))",
			"multi-runtime despawn command",
			&error
		),
		"queue multi-runtime despawn",
		error
	);
	Check(multi_restored.Tick(2, &error), "multi-runtime despawn tick", error);
	Check(
		multi_restored.ScriptedRuntime(TypeCategory::Sensor) != nullptr &&
			multi_restored.ScriptedRuntime(TypeCategory::Sensor)->Objects().Count() == 0,
		"multi-runtime object despawned"
	);
	Check(
		multi_restored_physical.despawns.size() == 1 && multi_restored_physical.despawns[0] == 1,
		"multi-runtime physical despawn reaches the sink"
	);
	multi_restored.Shutdown();
	multi_session.Shutdown();

	RecordingModeSink mode_sink;
	LiveScriptSession mode_session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	mode_session.SetModeSink(&mode_sink);
	Check(mode_session.Initialize(&error), "initialize scripted mode session", error);
	Check(
		mode_session.Engine().LoadString(
			R"(
local starts = 0
local host_starts = 0
local finishes = 0
vangers.mode.register("test:scripted", {
	on_start = function(ctx)
		starts = starts + 1
		mode_start_count = starts
		mode_name_ok = (ctx.name == "test:scripted") and 1 or 0
		mode_kind_ok = (ctx.kind == "scripted") and 1 or 0
		mode_host_ok = ctx.host and 1 or 0
		mode_station_ok = (ctx.station == 7) and 1 or 0
		mode_target_ok = (vangers.mode.config("target_ms") == 45000) and 1 or 0
		mode_alias_ok = (vangers.multiplayer_mode == vangers.mode) and 1 or 0
		mode_setting_ok =
			(vangers.multiplayer_mode.setting("target_ms") == 45000) and 1 or 0
		mode_show_message_ok =
			(type(vangers.multiplayer_mode.show_message) == "function") and 1 or 0
		local type_handle, type_error = vangers.multiplayer_mode.object_type("slot")
		mode_object_type_ok = (type_handle == nil and type_error == "not_available") and 1 or 0
	end,
	on_host_start = function(ctx)
		host_starts = host_starts + 1
		mode_host_start_count = host_starts
	end,
	on_tick = function(ctx)
		local current = vangers.mode.context()
		mode_context_host = current.host and 1 or 0
		mode_context_finished = current.finished and 1 or 0
		vangers.mode.set_compass(123, 456, ctx.world)
		vangers.mode.message("hold 12 / 30")
		vangers.mode.finish("score_target")
	end,
	on_finish = function(ctx)
		finishes = finishes + 1
		mode_finish_count = finishes
		mode_finish_reason_ok = (ctx.reason == "score_target") and 1 or 0
		mode_finished_flag_ok = ctx.finished and 1 or 0
	end,
})
)",
			"scripted_mode_test.lua",
			&error
		),
		"load scripted mode handler",
		error
	);

	LiveGameModeContext mode_context;
	mode_context.active = true;
	mode_context.host = true;
	mode_context.name = "test:scripted";
	mode_context.kind = "scripted";
	mode_context.world = 3;
	mode_context.world_name = "TestWorld";
	mode_context.station = 7;
	mode_context.now_ms = 1000;
	LiveNetworkField target_field;
	target_field.name = "target_ms";
	target_field.type = LiveNetworkFieldType::Int;
	target_field.int_value = 45000;
	mode_context.fields.push_back(target_field);
	mode_session.SetGameModeContext(mode_context);
	Check(mode_session.Tick(1, &error), "scripted mode tick", error);
	Check(NumberIs(mode_session.Engine(), "mode_start_count", 1), "scripted mode on_start");
	Check(NumberIs(mode_session.Engine(), "mode_host_start_count", 1), "scripted mode host start");
	Check(NumberIs(mode_session.Engine(), "mode_name_ok", 1), "scripted mode context name");
	Check(NumberIs(mode_session.Engine(), "mode_kind_ok", 1), "scripted mode context kind");
	Check(NumberIs(mode_session.Engine(), "mode_host_ok", 1), "scripted mode context host");
	Check(NumberIs(mode_session.Engine(), "mode_station_ok", 1), "scripted mode context station");
	Check(NumberIs(mode_session.Engine(), "mode_target_ok", 1), "scripted mode config field");
	Check(NumberIs(mode_session.Engine(), "mode_alias_ok", 1), "multiplayer_mode alias");
	Check(NumberIs(mode_session.Engine(), "mode_setting_ok", 1), "multiplayer_mode setting");
	Check(
		NumberIs(mode_session.Engine(), "mode_show_message_ok", 1),
		"multiplayer_mode show_message"
	);
	Check(
		NumberIs(mode_session.Engine(), "mode_object_type_ok", 1),
		"multiplayer_mode object_type stub"
	);
	Check(NumberIs(mode_session.Engine(), "mode_context_host", 1), "scripted mode context lookup");
	Check(
		NumberIs(mode_session.Engine(), "mode_context_finished", 0),
		"scripted mode context is not finished in on_tick"
	);
	Check(mode_sink.compass_calls.size() == 1, "scripted mode compass intent");
	Check(
		!mode_sink.compass_calls.empty() && mode_sink.compass_calls[0].x == 123 &&
			mode_sink.compass_calls[0].y == 456 && mode_sink.compass_calls[0].world == 3,
		"scripted mode compass values"
	);
	Check(
		mode_sink.messages.size() == 1 && mode_sink.messages[0] == "hold 12 / 30",
		"scripted mode message intent"
	);
	Check(
		mode_sink.finishes.size() == 1 && mode_sink.finishes[0] == "score_target",
		"scripted mode finish intent"
	);
	Check(NumberIs(mode_session.Engine(), "mode_finish_count", 1), "scripted mode on_finish once");
	Check(
		NumberIs(mode_session.Engine(), "mode_finish_reason_ok", 1),
		"scripted mode finish reason"
	);
	Check(
		NumberIs(mode_session.Engine(), "mode_finished_flag_ok", 1),
		"scripted mode finish context"
	);

	mode_context.host = false;
	mode_session.SetGameModeContext(mode_context);
	Check(mode_session.Tick(2, &error), "scripted mode finished tick", error);
	Check(NumberIs(mode_session.Engine(), "mode_start_count", 1), "scripted mode on_start once");
	Check(NumberIs(mode_session.Engine(), "mode_finish_count", 1), "scripted mode finish once");
	Check(mode_sink.compass_calls.size() == 1, "finished mode stops ticking");
	mode_session.Shutdown();

	RecordingNetworkSink network_sink;
	RecordingModeSink scripted_sink;
	LiveScriptSession scripted_session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	scripted_session.SetNetworkSink(&network_sink);
	scripted_session.SetModeSink(&scripted_sink);
	Check(scripted_session.Initialize(&error), "initialize hot zone session", error);
	Check(
		scripted_session.Engine().LoadFile(
			std::string(TEST_SCRIPTS_DIR) + "/legacy_mods/example/hot_zone.lua", &error
		),
		"load hot zone script",
		error
	);

	LiveGameModeContext hot_zone_context;
	hot_zone_context.active = true;
	hot_zone_context.host = true;
	hot_zone_context.name = "example:hot_zone";
	hot_zone_context.kind = "scripted";
	hot_zone_context.world = 0;
	hot_zone_context.world_name = "TestWorld";
	hot_zone_context.map_size_y = 16384;
	hot_zone_context.station = 7;
	hot_zone_context.now_ms = 1000;
	LiveNetworkField hot_zone_target;
	hot_zone_target.name = "target_ms";
	hot_zone_target.type = LiveNetworkFieldType::Int;
	hot_zone_target.int_value = 250;
	hot_zone_context.fields.push_back(hot_zone_target);
	LiveNetworkField hot_zone_x;
	hot_zone_x.name = "zone_x";
	hot_zone_x.type = LiveNetworkFieldType::Int;
	hot_zone_x.int_value = 1500;
	hot_zone_context.fields.push_back(hot_zone_x);
	LiveNetworkField hot_zone_y;
	hot_zone_y.name = "zone_y";
	hot_zone_y.type = LiveNetworkFieldType::Int;
	hot_zone_y.int_value = -1;
	hot_zone_context.fields.push_back(hot_zone_y);
	LiveNetworkField hot_zone_margin;
	hot_zone_margin.name = "zone_margin";
	hot_zone_margin.type = LiveNetworkFieldType::Int;
	hot_zone_margin.int_value = 1000;
	hot_zone_context.fields.push_back(hot_zone_margin);
	LiveNetworkField hot_zone_radius;
	hot_zone_radius.name = "zone_radius";
	hot_zone_radius.type = LiveNetworkFieldType::Int;
	hot_zone_radius.int_value = 500;
	hot_zone_context.fields.push_back(hot_zone_radius);

	core::ActorState hot_zone_player;
	hot_zone_player.id = 1;
	hot_zone_player.kind = "player";
	hot_zone_player.world = "TestWorld";
	hot_zone_player.x = 1500;
	hot_zone_player.y = 15384;
	hot_zone_player.has_unit = true;
	std::vector<core::ActorState> hot_zone_actors;
	hot_zone_actors.push_back(hot_zone_player);
	Check(scripted_session.SetActors(hot_zone_actors, &error), "hot zone actors", error);
	scripted_session.SetGameModeContext(hot_zone_context);
	Check(scripted_session.Tick(1, &error), "hot zone start tick", error);
	Check(
		scripted_session.ModeFailures() == 0,
		"hot zone hooks do not fail",
		scripted_session.LastModeError()
	);
	Check(
		network_sink.creates.size() == 3,
		"hot zone creates zone, result and score",
		std::to_string(network_sink.creates.size())
	);

	auto text_field = [](const char *name, const char *value) {
		vangers::script::LiveNetworkField field;
		field.name = name;
		field.type = vangers::script::LiveNetworkFieldType::Text;
		field.text_value = value;
		return field;
	};
	auto int_field = [](const char *name, std::int64_t value) {
		vangers::script::LiveNetworkField field;
		field.name = name;
		field.type = vangers::script::LiveNetworkFieldType::Int;
		field.int_value = value;
		return field;
	};

	vangers::script::LiveNetworkEntity remote_score;
	remote_score.id = 900;
	remote_score.type = "example:hot_zone_score";
	remote_score.type_version = 1;
	remote_score.owner = 9;
	remote_score.world = 0;
	remote_score.properties.push_back(text_field("mode", "example:hot_zone"));
	remote_score.properties.push_back(text_field("role", "score"));
	remote_score.properties.push_back(text_field("visibility", "global"));
	remote_score.properties.push_back(int_field("station", 9));
	remote_score.properties.push_back(int_field("hold_ms", 250));
	remote_score.properties.push_back(int_field("target_ms", 250));
	network_sink.entities.push_back(remote_score);

	hot_zone_context.now_ms = 2000;
	scripted_session.SetGameModeContext(hot_zone_context);
	Check(scripted_session.Tick(2, &error), "hot zone scoring tick", error);
	Check(scripted_sink.finishes.empty(), "hot zone does not finish before the result is seen");
	bool remote_winner = false;
	for (const vangers::script::LiveNetworkUpdateRequest &update : network_sink.updates) {
		bool finished = false;
		std::int64_t winner = 0;
		for (const vangers::script::LiveNetworkField &field : update.properties) {
			if (field.name == "finished" && field.int_value == 1) {
				finished = true;
			}
			if (field.name == "winner") {
				winner = field.int_value;
			}
		}
		if (finished && winner == 9) {
			remote_winner = true;
		}
	}
	Check(remote_winner, "hot zone host picks the remote score winner");
	Check(
		!scripted_sink.compass_calls.empty() &&
			scripted_sink.compass_calls.back().x == 1500 &&
			scripted_sink.compass_calls.back().y == 15384 &&
			scripted_sink.compass_calls.back().world == 0,
		"hot zone compass follows the zone"
	);
	bool result_finished = false;
	for (const vangers::script::LiveNetworkUpdateRequest &update : network_sink.updates) {
		for (const vangers::script::LiveNetworkField &field : update.properties) {
			if (field.name == "finished" && field.int_value == 1) {
				result_finished = true;
			}
		}
	}
	Check(result_finished, "hot zone replicates the result");
	Check(
		!scripted_sink.messages.empty() &&
			scripted_sink.messages.back().find("Hot zone:") == 0 &&
			scripted_sink.messages.back().find("reach") == std::string::npos,
		"hot zone shows inside HUD status"
	);

	hot_zone_context.now_ms = 5000;
	scripted_session.SetGameModeContext(hot_zone_context);
	Check(scripted_session.Tick(3, &error), "hot zone winner tick", error);
	Check(scripted_sink.finishes.empty(), "hot zone shows the winner before finishing");
	Check(
		!scripted_sink.messages.empty() &&
			scripted_sink.messages.back().find("station 9 won") != std::string::npos,
		"hot zone reports the station winner"
	);

	hot_zone_context.now_ms = 8000;
	scripted_session.SetGameModeContext(hot_zone_context);
	Check(scripted_session.Tick(4, &error), "hot zone finish tick", error);
	Check(
		scripted_sink.finishes.size() == 1 &&
			scripted_sink.finishes[0] == "score_target",
		"hot zone finishes after the winner message"
	);
	scripted_session.Shutdown();

	RecordingNetworkSink turret_network;
	RecordingSink turret_commands;
	LiveScriptSession turret_session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	turret_session.SetNetworkSink(&turret_network);
	turret_session.SetCommandSink(&turret_commands);
	Check(turret_session.Initialize(&error), "initialize turret session", error);
	Check(
		turret_session.Engine().LoadFile(
			std::string(TEST_SCRIPTS_DIR) + "/legacy_mods/turret/turret.lua", &error
		),
		"load turret script",
		error
	);

	core::ActorState turret_player;
	turret_player.id = 1;
	turret_player.kind = "player";
	turret_player.world = "TestWorld";
	turret_player.x = 1000;
	turret_player.y = 2000;
	turret_player.angle = 0;
	turret_player.max_armor = 100 << 16;
	turret_player.has_unit = true;
	std::vector<core::ActorState> turret_actors;
	turret_actors.push_back(turret_player);
	Check(turret_session.SetActors(turret_actors, &error), "turret actors", error);
	turret_session.SetNowMs(1000);
	Check(turret_session.Tick(1, &error), "turret idle tick", error);
	Check(turret_network.creates.empty(), "turret idle does not create");

	turret_session.QueueInputKey(28, "Y", true, false);
	turret_session.SetNowMs(1100);
	Check(turret_session.Tick(2, &error), "turret deploy tick", error);
	Check(turret_network.creates.size() == 1, "turret deploy creates one entity");
	if (turret_network.creates.size() == 1) {
		const vangers::script::LiveNetworkCreateRequest &create = turret_network.creates[0];
		Check(create.type == "turret:turret", "turret entity type");
		Check(create.x == 1160 && create.y == 2000, "turret deploys in front of the mech");
		Check(create.world == 0, "turret uses the current world");
	}
	Check(turret_network.entities.size() == 1, "turret entity replicated");
	if (!turret_network.entities.empty()) {
		// The real bridge reports canonical type names; the side mod uses the
		// short content-pack names, so the filter must accept both.
		turret_network.entities[0].type = "turret:object/turret";
	}

	turret_session.SetNowMs(1200);
	Check(turret_session.Tick(3, &error), "turret discovery tick", error);
	Check(turret_network.creates.size() == 1, "turret does not fire before the interval");

	turret_session.SetNowMs(3200);
	Check(turret_session.Tick(4, &error), "turret fire tick", error);
	Check(turret_network.creates.size() == 9, "turret fires a radial volley");
	int fireball_creates = 0;
	for (const vangers::script::LiveNetworkCreateRequest &create : turret_network.creates) {
		if (create.type == "turret:fireball") {
			++fireball_creates;
			Check(create.world == 0, "fireball uses the turret world");
		}
	}
	Check(fireball_creates == 8, "turret fires eight fireballs");
	auto create_field = [](const vangers::script::LiveNetworkCreateRequest &create,
						   const char *name) -> const vangers::script::LiveNetworkField * {
		for (const vangers::script::LiveNetworkField &field : create.properties) {
			if (field.name == name) {
				return &field;
			}
		}
		return nullptr;
	};
	if (turret_network.creates.size() == 9) {
		const vangers::script::LiveNetworkField *turret_z =
			create_field(turret_network.creates[0], "z");
		Check(turret_z != nullptr && turret_z->int_value == 0, "turret sits on the ground");
		bool low_fireball = false;
		bool high_fireball = false;
		for (const vangers::script::LiveNetworkCreateRequest &create : turret_network.creates) {
			if (create.type != "turret:fireball") {
				continue;
			}
			const vangers::script::LiveNetworkField *z = create_field(create, "z");
			if (z != nullptr && z->int_value <= 8) {
				low_fireball = true;
			}
			if (z != nullptr && z->int_value >= 56) {
				high_fireball = true;
			}
		}
		Check(low_fireball && high_fireball, "fireball volley spans the mech height");
	}
	Check(
		NumberIs(
			turret_session.Engine(),
			"#vangers.net.entities({ type = 'turret:fireball' })",
			8
		),
		"turret sees its replicated fireballs"
	);
	Check(
		NumberIs(
			turret_session.Engine(),
			"#vangers.net.entities({ type = 'turret:turret' })",
			1
		),
		"turret sees the canonical turret type"
	);

	// A fireball owned by another station still damages the local player.
	vangers::script::LiveNetworkEntity incoming_fireball;
	incoming_fireball.id = 100;
	incoming_fireball.type = "turret:object/fireball";
	incoming_fireball.type_version = 1;
	incoming_fireball.owner = 9;
	incoming_fireball.world = 0;
	incoming_fireball.x = 1000;
	incoming_fireball.y = 2000;
	incoming_fireball.radius = 64;
	incoming_fireball.properties.push_back(text_field("role", "turret_fireball"));
	incoming_fireball.properties.push_back(text_field("visibility", "global"));
	incoming_fireball.properties.push_back(text_field("model", "Elec"));
	incoming_fireball.properties.push_back(text_field("label", " "));
	incoming_fireball.properties.push_back(int_field("z", 128));
	incoming_fireball.properties.push_back(int_field("scale_percent", 140));
	incoming_fireball.properties.push_back(int_field("angle", 0));
	incoming_fireball.properties.push_back(int_field("speed", 220));
	incoming_fireball.properties.push_back(int_field("damage", 9000));
	incoming_fireball.properties.push_back(int_field("damage_percent", 10));
	turret_network.entities.push_back(incoming_fireball);

	turret_session.SetNowMs(3300);
	Check(turret_session.Tick(5, &error), "turret hit tick", error);
	bool turret_damage = false;
	for (const vangers::script::LiveCommand &command : turret_commands.commands) {
		if (command.type == vangers::script::LiveCommandType::Damage &&
			command.actor_id == 1 && command.count == 655360) {
			turret_damage = true;
		}
	}
	Check(turret_damage, "fireball applies chip damage to the local player");
	bool remote_fireball_updated = false;
	for (const vangers::script::LiveNetworkUpdateRequest &update : turret_network.updates) {
		if (update.id == 100) {
			remote_fireball_updated = true;
		}
	}
	Check(!remote_fireball_updated, "non-owner fireball is not updated");
	Check(
		std::find(turret_network.deletes.begin(), turret_network.deletes.end(), 100) ==
			turret_network.deletes.end(),
		"non-owner fireball is not deleted"
	);
	turret_session.SetNowMs(3450);
	Check(turret_session.Tick(6, &error), "turret movement tick", error);
	bool owner_fireball_updated = false;
	for (const vangers::script::LiveNetworkUpdateRequest &update : turret_network.updates) {
		if (update.id >= 2 && update.id <= 9) {
			owner_fireball_updated = true;
		}
	}
	Check(owner_fireball_updated, "owner fireballs replicate movement");

	turret_session.QueueInputKey(28, "Y", true, false);
	turret_session.SetNowMs(4000);
	Check(turret_session.Tick(7, &error), "turret redeploy tick", error);
	Check(
		std::find(turret_network.deletes.begin(), turret_network.deletes.end(), 1) !=
			turret_network.deletes.end(),
		"turret redeploy removes the previous turret"
	);
	int turret_creates = 0;
	for (const vangers::script::LiveNetworkCreateRequest &create : turret_network.creates) {
		if (create.type == "turret:turret") {
			++turret_creates;
		}
	}
	Check(turret_creates == 2, "turret redeploy creates a replacement");
	turret_session.Shutdown();

	// Schema 2 integration: LiveScriptSession loads a schema 2 mod, creates a
	// network object through ctx.net.objects and flushes it through the sink.
	RecordingNetworkSink schema2_network;
	LiveScriptSession schema2_session(
		std::string(TEST_SCRIPTS_DIR) + "/schema2_live",
		TEST_DATA_DIR
	);
	schema2_session.SetExtTypesEnabled(true);
	schema2_session.SetNetworkSink(&schema2_network);
	error.clear();
	Check(schema2_session.Initialize(&error), "initialize schema2 live session", error);
	Check(schema2_session.ScriptedObjects() != nullptr, "schema2 live runtime exists");
	if (schema2_session.ScriptedObjects() != nullptr) {
		Check(
			schema2_session.ScriptedObjects()->Behaviors().Has("net:object/marker"),
			"schema2 live mod type is registered"
		);
	}
	Check(
		schema2_session.Engine().LoadString(
			"assert(vangers.mods.net.net_create() == 'pending')",
			"schema2 live create",
			&error
		),
		"schema2 live create starts pending",
		error
	);
	Check(schema2_session.Tick(1, &error), "schema2 live create tick", error);
	Check(schema2_network.creates.size() == 1, "schema2 live create reaches the sink");
	if (schema2_network.creates.size() == 1) {
		Check(
			schema2_network.creates[0].type == "net:object/marker",
			"schema2 live create type"
		);
		Check(
			schema2_network.creates[0].client_seq != 0,
			"schema2 live create client sequence"
		);
	}
	Check(
		schema2_session.Engine().LoadString(
			"assert(vangers.mods.net.net_state() == 'pending')",
			"schema2 live create still pending",
			&error
		),
		"schema2 live create waits for server record",
		error
	);
	Check(
		schema2_session.ScriptedObjects() != nullptr &&
			schema2_session.ScriptedObjects()->FlushNetwork(&error),
		"schema2 live create settle",
		error
	);
	Check(
		schema2_session.Engine().LoadString(
			"assert(vangers.mods.net.net_state() == 'created')",
			"schema2 live created state",
			&error
		),
		"schema2 live create resolves",
		error
	);
	Check(
		schema2_session.Engine().LoadString(
			"assert(vangers.mods.net.net_value() == 4)",
			"schema2 live property",
			&error
		),
		"schema2 live property value",
		error
	);
	Check(
		schema2_session.Engine().LoadString(
			"assert(vangers.mods.net.net_set() == 1)",
			"schema2 live set",
			&error
		),
		"schema2 live update queues at revision 1",
		error
	);
	Check(schema2_session.Tick(2, &error), "schema2 live update tick", error);
	Check(schema2_network.updates.size() == 1, "schema2 live update reaches the sink");
	if (schema2_network.updates.size() == 1) {
		bool value_ok = false;
		for (const vangers::script::LiveNetworkField &field :
			 schema2_network.updates[0].properties) {
			if (field.name == "value" && field.int_value == 42) {
				value_ok = true;
			}
		}
		Check(value_ok, "schema2 live update value");
	}
	Check(
		schema2_session.Engine().LoadString(
			"assert(vangers.mods.net.net_value() == 42)",
			"schema2 live updated value",
			&error
		),
		"schema2 live updated property",
		error
	);

	// Asynchronous OBJECT_REJECTED: the pending creation stays pending until
	// the session drains the rejection into the behavior host.
	schema2_network.defer_accept = true;
	Check(
		schema2_session.Engine().LoadString(
			"assert(vangers.mods.net.net_create() == 'pending')",
			"schema2 live async create",
			&error
		),
		"schema2 live async create starts pending",
		error
	);
	Check(schema2_session.Tick(2, &error), "schema2 live async create tick", error);
	Check(
		schema2_network.creates.size() == 2 &&
			schema2_network.creates.back().client_seq != 0,
		"schema2 live async create sequence"
	);
	vangers::script::LiveNetworkRejection schema2_rejection;
	schema2_rejection.client_seq = schema2_network.creates.back().client_seq;
	schema2_rejection.code = "not_authorized";
	schema2_rejection.message = "slot denied";
	schema2_session.QueueNetworkRejection(schema2_rejection);
	Check(schema2_session.Tick(2, &error), "schema2 live rejection tick", error);
	Check(
		schema2_session.Engine().LoadString(
			"assert(vangers.mods.net.net_state() == 'rejected')",
			"schema2 live async rejected",
			&error
		),
		"schema2 live rejection reaches the creation",
		error
	);
	schema2_network.defer_accept = false;

	std::vector<std::string> schema2_logs;
	if (schema2_session.ScriptedObjects() != nullptr) {
		schema2_session.ScriptedObjects()->Behaviors().SetLogCallback(
			[&](std::string_view module, std::string_view line) {
				schema2_logs.push_back(std::string(module) + ":" + std::string(line));
			}
		);
	}
	Check(
		schema2_session.ModGameModes().Find("net:round") != nullptr,
		"schema2 live mode compiled into the registry"
	);
	RecordingModeSink schema2_mode_sink;
	schema2_session.SetModeSink(&schema2_mode_sink);
	LiveGameModeContext schema2_mode;
	schema2_mode.active = true;
	schema2_mode.host = true;
	schema2_mode.name = "net:round";
	schema2_mode.world = 5;
	schema2_mode.station = 9;
	schema2_mode.map_size_x = 100;
	schema2_mode.map_size_y = 200;
	schema2_mode.now_ms = 1000;
	schema2_mode.host = false;
	schema2_session.SetGameModeContext(schema2_mode);
	Check(schema2_session.Tick(3, &error), "schema2 live mode start tick", error);
	Check(
		std::any_of(schema2_logs.begin(), schema2_logs.end(), [](const std::string &line) {
			return line == "net:mode start\t2";
		}),
		"schema2 live mode starts"
	);
	Check(
		std::any_of(schema2_logs.begin(), schema2_logs.end(), [](const std::string &line) {
			return line == "net:mode tick\t16\t1";
		}),
		"schema2 live mode ticks"
	);
	Check(schema2_session.ModeFailures() == 0, "schema2 live mode has no duplicate handler error");
	schema2_mode.now_ms = 1033;
	schema2_mode.host = true;
	schema2_session.SetGameModeContext(schema2_mode);
	Check(schema2_session.Tick(4, &error), "schema2 live mode finish tick", error);
	Check(
		std::any_of(schema2_logs.begin(), schema2_logs.end(), [](const std::string &line) {
			return line == "net:mode host";
		}),
		"schema2 live mode host migration hook"
	);
	Check(
		std::any_of(schema2_logs.begin(), schema2_logs.end(), [](const std::string &line) {
			return line == "net:mode tick\t33\t2";
		}),
		"schema2 live mode uses the live dt"
	);
	Check(
		std::any_of(schema2_logs.begin(), schema2_logs.end(), [](const std::string &line) {
			return line == "net:mode finish\tround_done";
		}),
		"schema2 live mode finishes from Lua"
	);
	Check(
		schema2_mode_sink.finishes.size() == 1 &&
			schema2_mode_sink.finishes[0] == "round_done",
		"schema2 live mode finish reaches the mode sink"
	);
	schema2_session.Shutdown();

	// Two clients share a relay: A creates and updates, B sees the replicated
	// object through ctx.net.objects. A server rejection surfaces as
	// not_authorized in on_rejected.
	SharedRelay relay;
	RelayNetworkSink relay_a(relay, 1, 7);
	RelayNetworkSink relay_b(relay, 2, 7);
	const std::string schema2_root = std::string(TEST_SCRIPTS_DIR) + "/schema2_live";
	LiveScriptSession client_a(schema2_root, TEST_DATA_DIR);
	LiveScriptSession client_b(schema2_root, TEST_DATA_DIR);
	client_a.SetExtTypesEnabled(true);
	client_b.SetExtTypesEnabled(true);
	client_a.SetNetworkSink(&relay_a);
	client_b.SetNetworkSink(&relay_b);
	error.clear();
	Check(client_a.Initialize(&error), "initialize relay client A", error);
	Check(client_b.Initialize(&error), "initialize relay client B", error);
	std::vector<std::string> logs_a;
	if (client_a.ScriptedObjects() != nullptr) {
		client_a.ScriptedObjects()->Behaviors().SetLogCallback(
			[&](std::string_view module, std::string_view line) {
				logs_a.push_back(std::string(module) + ":" + std::string(line));
			}
		);
	}
	Check(
		client_a.Engine().LoadString(
			"assert(vangers.mods.net.net_create() == 'pending')",
			"relay create A",
			&error
		),
		"relay client A queues a create",
		error
	);
	Check(client_a.Tick(1, &error), "relay client A create tick", error);
	Check(relay.entities.size() == 1, "relay stores the created entity");
	Check(
		client_a.ScriptedObjects() != nullptr &&
			client_a.ScriptedObjects()->FlushNetwork(&error),
		"relay client A create settle",
		error
	);
	Check(
		client_b.Tick(1, &error),
		"relay client B replication tick",
		error
	);
	Check(
		client_b.Engine().LoadString(
			"assert(vangers.mods.net.net_find_value() == 4)",
			"relay B replicated value",
			&error
		),
		"relay client B sees the created object",
		error
	);
	Check(
		client_a.Engine().LoadString(
			"assert(vangers.mods.net.net_set() == 1)",
			"relay update A",
			&error
		),
		"relay client A updates the object",
		error
	);
	Check(client_a.Tick(2, &error), "relay client A update tick", error);
	Check(client_b.Tick(2, &error), "relay client B update tick", error);
	Check(
		client_b.Engine().LoadString(
			"assert(vangers.mods.net.net_find_value() == 42)",
			"relay B updated value",
			&error
		),
		"relay client B sees the replicated update",
		error
	);
	Check(
		client_a.Engine().LoadString(
			"assert(vangers.mods.net.net_set() == 2)",
			"relay stale set",
			&error
		),
		"relay client A queues a stale update",
		error
	);
	relay.force_stale_once = true;
	Check(client_a.Tick(3, &error), "relay stale first tick", error);
	Check(client_a.Tick(4, &error), "relay stale retry tick", error);
	Check(
		client_a.Engine().LoadString(
			"assert(vangers.mods.net.net_revision() == 4)",
			"relay stale revision",
			&error
		),
		"relay stale revision is refreshed and retried",
		error
	);
	Check(client_b.Tick(4, &error), "relay B stale retry tick", error);
	Check(
		client_b.Engine().LoadString(
			"assert(vangers.mods.net.net_find_value() == 42)",
			"relay B stale value",
			&error
		),
		"relay client B sees the retried update",
		error
	);
	relay.reject = true;
	Check(
		client_a.Engine().LoadString(
			"assert(vangers.mods.net.net_create() == 'pending')",
			"relay rejected create A",
			&error
		),
		"relay client A queues a rejected create",
		error
	);
	Check(client_a.Tick(5, &error), "relay rejected tick", error);
	Check(
		client_a.Engine().LoadString(
			"assert(vangers.mods.net.net_state() == 'rejected')",
			"relay rejected state",
			&error
		),
		"relay create resolves rejected",
		error
	);
	std::string relay_log_dump;
	for (const std::string &line : logs_a) {
		relay_log_dump += line;
		relay_log_dump += '\n';
	}
	if (client_a.ScriptedObjects() != nullptr) {
		for (const std::string &warning :
			 client_a.ScriptedObjects()->Behaviors().Warnings()) {
			relay_log_dump += "warning: ";
			relay_log_dump += warning;
			relay_log_dump += '\n';
		}
	}
	Check(
		std::any_of(logs_a.begin(), logs_a.end(), [](const std::string &line) {
			return line.find("net:rejected_cb\tnot_authorized") != std::string::npos;
		}),
		"relay not_authorized reaches on_rejected",
		relay_log_dump
	);
	relay.reject = false;
	client_a.Shutdown();
	client_b.Shutdown();
	Check(
		std::any_of(logs_a.begin(), logs_a.end(), [](const std::string &line) {
			return line == "net:stop";
		}),
		"relay unload calls mod:on_stop"
	);

	return failures == 0 ? 0 : 1;
}
