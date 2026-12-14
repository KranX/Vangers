#include "world_api.h"

#include <algorithm>
#include <cmath>
#include <utility>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

WorldReadAdapter *AdapterFromUpvalue(lua_State *L) {
	return static_cast<WorldReadAdapter *>(lua_touserdata(L, lua_upvalueindex(1)));
}

int LuaWorldGet(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}

	const lua_Integer first = luaL_checkinteger(L, 1);
	if (first < 0 || first > 0xffffffffLL) {
		lua_pushnil(L);
		return 1;
	}

	const core::ActorState *actor = nullptr;
	EntityHandle handle;
	if (adapter->HasEntityHandles() && !lua_isnoneornil(L, 2)) {
		const lua_Integer generation = luaL_checkinteger(L, 2);
		if (generation < 0 || generation > 0xffffffffLL) {
			lua_pushnil(L);
			return 1;
		}
		handle.index = static_cast<std::uint32_t>(first);
		handle.generation = static_cast<std::uint32_t>(generation);
		actor = adapter->FindActorByHandle(handle.index, handle.generation);
	} else {
		actor = adapter->FindActor(static_cast<std::uint32_t>(first));
		if (actor != nullptr) {
			handle = adapter->HandleFor(actor->id);
		}
	}

	if (actor == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	PushWorldActorTable(L, *actor, handle);
	return 1;
}

int LuaWorldActors(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}

	const std::vector<WorldActorRow> rows = CollectWorldActors(*adapter);
	lua_newtable(L);
	lua_Integer position = 1;
	for (const WorldActorRow &row : rows) {
		PushWorldActorTable(L, *row.actor, row.handle);
		lua_seti(L, -2, position++);
	}
	return 1;
}

struct WorldFilter {
	std::string kind;
	std::string world;
	std::string town;
	bool has_kind = false;
	bool has_world = false;
	bool has_town = false;
	bool has_id = false;
	std::uint32_t id = 0;
	bool has_x = false;
	bool has_y = false;
	bool has_radius = false;
	lua_Integer x = 0;
	lua_Integer y = 0;
	lua_Integer radius = 0;
	lua_Integer limit = -1;
	bool has_limit = false;
};

// Runs after all filter validation, so a Lua error here never longjmps over an
// unconstructed local row/result container.
int PushFilteredActorsTable(lua_State *L, WorldReadAdapter &adapter, const WorldFilter &filter) {
	const bool any_coordinate = filter.has_x || filter.has_y || filter.has_radius;
	const std::int64_t x = static_cast<std::int64_t>(filter.x);
	const std::int64_t y = static_cast<std::int64_t>(filter.y);
	const std::int64_t radius = static_cast<std::int64_t>(filter.radius);
	const std::int64_t radius_squared = radius * radius;

	const std::vector<WorldActorRow> rows = CollectWorldActors(adapter);
	lua_newtable(L);
	lua_Integer position = 1;
	for (const WorldActorRow &row : rows) {
		const core::ActorState &actor = *row.actor;
		if (filter.has_id && actor.id != filter.id) {
			continue;
		}
		if (filter.has_kind && actor.kind != filter.kind) {
			continue;
		}
		if (filter.has_world && actor.world != filter.world) {
			continue;
		}
		if (filter.has_town && actor.town != filter.town) {
			continue;
		}
		if (any_coordinate) {
			const std::int64_t dx = static_cast<std::int64_t>(actor.x) - x;
			const std::int64_t dy = static_cast<std::int64_t>(actor.y) - y;
			if (dx * dx + dy * dy > radius_squared) {
				continue;
			}
		}
		if (filter.has_limit && position > filter.limit) {
			break;
		}
		PushWorldActorTable(L, actor, row.handle);
		lua_seti(L, -2, position++);
	}
	return 1;
}

int FindActors(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}

	WorldFilter filter;
	if (!lua_isnoneornil(L, 1)) {
		luaL_checktype(L, 1, LUA_TTABLE);
		lua_pushnil(L);
		while (lua_next(L, 1) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				return luaL_error(L, "vangers.world.find filter keys must be strings");
			}
			const std::string key = lua_tostring(L, -2);
			if (key == "kind" || key == "actor_kind" || key == "world" ||
				key == "world_id" || key == "town") {
				std::size_t length = 0;
				const char *value = luaL_checklstring(L, -1, &length);
				if (key == "kind" || key == "actor_kind") {
					filter.kind.assign(value, length);
					filter.has_kind = true;
				} else if (key == "world" || key == "world_id") {
					filter.world.assign(value, length);
					filter.has_world = true;
				} else {
					filter.town.assign(value, length);
					filter.has_town = true;
				}
			} else if (key == "actor_id" || key == "id") {
				const lua_Integer value = luaL_checkinteger(L, -1);
				if (value < 0 || value > 0xffffffffLL) {
					lua_pop(L, 2);
					return luaL_error(L, "actor id is out of range");
				}
				filter.id = static_cast<std::uint32_t>(value);
				filter.has_id = true;
			} else if (key == "near") {
				luaL_checktype(L, -1, LUA_TTABLE);
				lua_getfield(L, -1, "x");
				filter.x = luaL_checkinteger(L, -1);
				filter.has_x = true;
				lua_pop(L, 1);
				lua_getfield(L, -1, "y");
				filter.y = luaL_checkinteger(L, -1);
				filter.has_y = true;
				lua_pop(L, 1);
				lua_getfield(L, -1, "radius");
				filter.radius = luaL_checkinteger(L, -1);
				filter.has_radius = true;
				lua_pop(L, 1);
			} else if (key == "x" || key == "y" || key == "radius") {
				const lua_Integer value = luaL_checkinteger(L, -1);
				if (key == "x") {
					filter.x = value;
					filter.has_x = true;
				} else if (key == "y") {
					filter.y = value;
					filter.has_y = true;
				} else {
					filter.radius = value;
					filter.has_radius = true;
				}
			} else if (key == "limit") {
				filter.limit = luaL_checkinteger(L, -1);
				filter.has_limit = true;
			} else {
				lua_pop(L, 2);
				return luaL_error(L, "unknown vangers.world.find filter key: %s", key.c_str());
			}
			lua_pop(L, 1);
		}
	}

	const bool any_coordinate = filter.has_x || filter.has_y || filter.has_radius;
	if (any_coordinate && !(filter.has_x && filter.has_y && filter.has_radius)) {
		return luaL_error(L, "radius query needs x, y and radius");
	}
	if (filter.has_limit && (filter.limit < 0 || filter.limit > 1000000)) {
		return luaL_error(L, "query limit must be 0..1000000");
	}
	if (filter.has_radius && (filter.radius < 0 || filter.radius > 0x7fffffffLL)) {
		return luaL_error(L, "query radius must be 0..2^31-1");
	}

	return PushFilteredActorsTable(L, *adapter, filter);
}

int LuaWorldFind(lua_State *L) {
	return FindActors(L);
}

int LuaWorldListPlayers(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}
	const std::vector<WorldActorRow> rows = CollectWorldActors(*adapter);
	lua_newtable(L);
	lua_Integer position = 1;
	for (const WorldActorRow &row : rows) {
		if (row.actor->kind != "player") {
			continue;
		}
		PushWorldActorTable(L, *row.actor, row.handle);
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaWorldPlayer(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}
	const std::vector<WorldActorRow> rows = CollectWorldActors(*adapter);
	for (const WorldActorRow &row : rows) {
		if (row.actor->kind == "player") {
			PushWorldActorTable(L, *row.actor, row.handle);
			return 1;
		}
	}
	lua_pushnil(L);
	return 1;
}

// Kept separate from the Lua entry point so validation errors longjmp over a
// frame with no unconstructed non-trivial locals.
int PushNeighborsTable(
	lua_State *L,
	WorldReadAdapter &adapter,
	const core::ActorState &source,
	lua_Integer radius_value
) {
	const std::uint32_t source_id = source.id;
	const std::string source_world = source.world;
	const int source_x = source.x;
	const int source_y = source.y;
	const std::int64_t radius = static_cast<std::int64_t>(radius_value);
	const std::int64_t radius_squared = radius * radius;

	struct NeighborRow {
		const core::ActorState *actor = nullptr;
		EntityHandle handle;
		int distance = 0;
	};
	std::vector<NeighborRow> neighbors;
	const std::vector<WorldActorRow> rows = CollectWorldActors(adapter);
	for (const WorldActorRow &row : rows) {
		if (row.actor->id == source_id || row.actor->world != source_world) {
			continue;
		}
		const std::int64_t dx = static_cast<std::int64_t>(row.actor->x) - source_x;
		const std::int64_t dy = static_cast<std::int64_t>(row.actor->y) - source_y;
		const std::int64_t distance_squared = dx * dx + dy * dy;
		if (distance_squared > radius_squared) {
			continue;
		}
		neighbors.push_back(
			NeighborRow{
				row.actor,
				row.handle,
				static_cast<int>(std::sqrt(static_cast<double>(distance_squared))),
			}
		);
	}
	std::sort(
		neighbors.begin(),
		neighbors.end(),
		[](const NeighborRow &left, const NeighborRow &right) {
			if (left.distance != right.distance) {
				return left.distance < right.distance;
			}
			return left.actor->id < right.actor->id;
		}
	);

	lua_newtable(L);
	lua_Integer position = 1;
	for (const NeighborRow &neighbor : neighbors) {
		PushWorldActorTable(L, *neighbor.actor, neighbor.handle);
		lua_pushinteger(L, neighbor.distance);
		lua_setfield(L, -2, "distance");
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaWorldNeighbors(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}

	const lua_Integer first = luaL_checkinteger(L, 1);
	if (first < 0 || first > 0xffffffffLL) {
		lua_pushnil(L);
		return 1;
	}

	const bool handle_form = adapter->HasEntityHandles() && !lua_isnoneornil(L, 3);
	const lua_Integer generation =
		handle_form ? luaL_checkinteger(L, 2) : static_cast<lua_Integer>(1);
	const lua_Integer radius_value = luaL_checkinteger(L, handle_form ? 3 : 2);
	if (radius_value < 0 || radius_value > 0x7fffffffLL) {
		return luaL_error(L, "neighbor radius must be 0..2^31-1");
	}
	if (handle_form && (generation < 0 || generation > 0xffffffffLL)) {
		lua_pushnil(L);
		return 1;
	}

	const core::ActorState *source = nullptr;
	if (handle_form) {
		source = adapter->FindActorByHandle(
			static_cast<std::uint32_t>(first), static_cast<std::uint32_t>(generation)
		);
	} else {
		source = adapter->FindActor(static_cast<std::uint32_t>(first));
	}
	if (source == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	return PushNeighborsTable(L, *adapter, *source, radius_value);
}

int LuaWorldTick(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(adapter->CurrentTick()));
	return 1;
}

int LuaWorldTimeMs(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(adapter->TimeMs()));
	return 1;
}

int LuaWorldReload(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}
	lua_pushboolean(L, adapter->RequestReload() ? 1 : 0);
	return 1;
}

int LuaWorldStateHash(lua_State *L) {
	WorldReadAdapter *adapter = AdapterFromUpvalue(L);
	if (adapter == nullptr) {
		return luaL_error(L, "vangers.world is unavailable");
	}
	const std::string text = WorldHashToHex(adapter->StateHash());
	lua_pushlstring(L, text.data(), text.size());
	return 1;
}

} // namespace

std::vector<WorldActorRow> CollectWorldActors(const WorldReadAdapter &adapter) {
	std::vector<WorldActorRow> rows;
	adapter.ForEachActor([&](const core::ActorState &actor, EntityHandle handle) {
		rows.push_back(WorldActorRow{&actor, handle});
	});
	std::sort(
		rows.begin(),
		rows.end(),
		[](const WorldActorRow &left, const WorldActorRow &right) {
			if (left.actor->id != right.actor->id) {
				return left.actor->id < right.actor->id;
			}
			if (left.handle.index != right.handle.index) {
				return left.handle.index < right.handle.index;
			}
			return left.handle.generation < right.handle.generation;
		}
	);
	return rows;
}

void PushWorldActorTable(lua_State *L, const core::ActorState &actor, EntityHandle handle) {
	lua_newtable(L);
	lua_pushinteger(L, static_cast<lua_Integer>(actor.id));
	lua_setfield(L, -2, "id");
	if (handle.IsValid()) {
		lua_pushinteger(L, static_cast<lua_Integer>(handle.index));
		lua_setfield(L, -2, "index");
		lua_pushinteger(L, static_cast<lua_Integer>(handle.generation));
		lua_setfield(L, -2, "generation");
	}
	lua_pushlstring(L, actor.name.data(), actor.name.size());
	lua_setfield(L, -2, "name");
	lua_pushlstring(L, actor.kind.data(), actor.kind.size());
	lua_setfield(L, -2, "kind");
	lua_pushlstring(L, actor.world.data(), actor.world.size());
	lua_setfield(L, -2, "world");
	lua_pushlstring(L, actor.town.data(), actor.town.size());
	lua_setfield(L, -2, "town");
	lua_pushinteger(L, actor.x);
	lua_setfield(L, -2, "x");
	lua_pushinteger(L, actor.y);
	lua_setfield(L, -2, "y");
	lua_pushinteger(L, actor.angle);
	lua_setfield(L, -2, "angle");
	lua_pushinteger(L, actor.armor);
	lua_setfield(L, -2, "armor");
	lua_pushinteger(L, actor.max_armor);
	lua_setfield(L, -2, "max_armor");
	lua_pushboolean(L, actor.has_unit ? 1 : 0);
	lua_setfield(L, -2, "has_unit");
	lua_pushinteger(L, actor.energy);
	lua_setfield(L, -2, "energy");
	lua_pushinteger(L, actor.max_energy);
	lua_setfield(L, -2, "max_energy");
	lua_pushinteger(L, actor.oxygen);
	lua_setfield(L, -2, "oxygen");
	lua_pushinteger(L, actor.max_oxygen);
	lua_setfield(L, -2, "max_oxygen");
	lua_pushinteger(L, actor.volume);
	lua_setfield(L, -2, "volume");
	lua_pushinteger(L, actor.max_volume);
	lua_setfield(L, -2, "max_volume");
	lua_pushlstring(L, actor.mech.data(), actor.mech.size());
	lua_setfield(L, -2, "mech");
	lua_pushinteger(L, actor.mech_type);
	lua_setfield(L, -2, "mech_type");
	lua_pushinteger(L, actor.credits);
	lua_setfield(L, -2, "credits");

	lua_newtable(L);
	for (const auto &entry : actor.inventory.Items()) {
		lua_pushinteger(L, entry.second);
		lua_setfield(L, -2, entry.first.c_str());
	}
	lua_setfield(L, -2, "inventory");

	lua_newtable(L);
	lua_Integer item_index = 1;
	for (const core::ItemInstance &item : actor.items) {
		lua_newtable(L);
		lua_pushlstring(L, item.name.data(), item.name.size());
		lua_setfield(L, -2, "name");
		lua_pushinteger(L, item.param1);
		lua_setfield(L, -2, "param1");
		lua_pushinteger(L, item.param2);
		lua_setfield(L, -2, "param2");
		lua_seti(L, -2, item_index++);
	}
	lua_setfield(L, -2, "items");
}

std::string WorldHashToHex(std::uint64_t value) {
	static const char digits[] = "0123456789abcdef";
	std::string text(16, '0');
	for (int i = 0; i < 16; ++i) {
		text[15 - i] = digits[value & 0xfu];
		value >>= 4;
	}
	return text;
}

void PushWorldApi(lua_State *L, WorldReadAdapter *adapter) {
	lua_newtable(L);
	auto set_function = [&](const char *name, lua_CFunction function) {
		lua_pushlightuserdata(L, adapter);
		lua_pushcclosure(L, function, 1);
		lua_setfield(L, -2, name);
	};
	set_function("get", LuaWorldGet);
	set_function("actors", LuaWorldActors);
	set_function("entities", LuaWorldActors);
	set_function("list", LuaWorldFind);
	set_function("list_actors", LuaWorldFind);
	set_function("list_players", LuaWorldListPlayers);
	set_function("find", LuaWorldFind);
	set_function("player", LuaWorldPlayer);
	set_function("local_player", LuaWorldPlayer);
	set_function("neighbors", LuaWorldNeighbors);
	set_function("tick", LuaWorldTick);
	set_function("now_ms", LuaWorldTimeMs);
	set_function("time_ms", LuaWorldTimeMs);
	set_function("reload", LuaWorldReload);
	set_function("state_hash", LuaWorldStateHash);
}

} // namespace vangers::script
