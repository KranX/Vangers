#include "live_session.h"

#include "scripted_runtime.h"

#include "core/state_hash.h"
#include "gameplay_hooks.h"
#include "script_host.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <utility>

#include <toml.hpp>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {

using core::BunchCycleTransition;
using core::DamageResult;
using core::DialogSpecialPhrase;
using core::DialogSpecialRequest;
using core::DialogSpecialView;
using core::EmuQuantAction;
using core::ExitDestination;
using core::MainMenuAction;
using core::MechTradePrice;
using core::TabuTaskAdvance;
using core::VangerEvent;
using core::VangerEventAction;
using core::VangerEventDecision;
using core::VangerEventStatus;
using core::VangerEventTimer;

namespace {

constexpr TypeCategory kScriptedCategories[] = {
	TypeCategory::Object,
	TypeCategory::Sensor,
	TypeCategory::Engine,
	TypeCategory::Bullet,
	TypeCategory::Device,
};
constexpr std::size_t kScriptedCategoryCount =
	sizeof(kScriptedCategories) / sizeof(kScriptedCategories[0]);

void AppendU32(std::string &data, std::uint32_t value) {
	for (int i = 0; i < 4; ++i) {
		data.push_back(static_cast<char>((value >> (8 * i)) & 0xFFu));
	}
}

bool ReadU32(std::string_view data, std::size_t *offset, std::uint32_t *value) {
	if (*offset > data.size() || data.size() - *offset < 4) {
		return false;
	}
	std::uint32_t result = 0;
	for (int i = 0; i < 4; ++i) {
		result |= static_cast<std::uint32_t>(static_cast<unsigned char>(data[*offset + i]))
				  << (8 * i);
	}
	*offset += 4;
	*value = result;
	return true;
}

void AppendU64(std::string &data, std::uint64_t value) {
	for (int i = 0; i < 8; ++i) {
		data.push_back(static_cast<char>((value >> (8 * i)) & 0xFFu));
	}
}

bool ReadU64(std::string_view data, std::size_t *offset, std::uint64_t *value) {
	if (*offset > data.size() || data.size() - *offset < 8) {
		return false;
	}
	std::uint64_t result = 0;
	for (int i = 0; i < 8; ++i) {
		result |= static_cast<std::uint64_t>(static_cast<unsigned char>(data[*offset + i]))
				  << (8 * i);
	}
	*offset += 8;
	*value = result;
	return true;
}

void AppendI32(std::string &data, int value) {
	AppendU32(data, static_cast<std::uint32_t>(value));
}

bool ReadI32(std::string_view data, std::size_t *offset, int *value) {
	std::uint32_t raw = 0;
	if (!ReadU32(data, offset, &raw)) {
		return false;
	}
	*value = static_cast<int>(raw);
	return true;
}

void AppendString(std::string &data, std::string_view value) {
	AppendU32(data, static_cast<std::uint32_t>(value.size()));
	data.append(value.data(), value.size());
}

bool ReadString(std::string_view data, std::size_t *offset, std::string *value) {
	std::uint32_t size = 0;
	if (!ReadU32(data, offset, &size) || size > 256 || size > data.size() - *offset) {
		return false;
	}
	value->assign(data.data() + *offset, size);
	*offset += size;
	return true;
}

constexpr std::uint32_t kMaxShopSaveEntries = 4096;

void AppendShopMech(std::string &data, const LiveShopMech &mech) {
	AppendString(data, mech.name);
	AppendI32(data, mech.type);
	AppendI32(data, mech.price);
	AppendI32(data, mech.sell_price);
	AppendI32(data, mech.variant);
	AppendI32(data, mech.param1);
	AppendI32(data, mech.param2);
	AppendU32(data, mech.current ? 1u : 0u);
	AppendI32(data, mech.slot);
	AppendI32(data, mech.stock);
}

bool ReadShopMech(std::string_view data, std::size_t *offset, LiveShopMech *mech) {
	std::uint32_t current = 0;
	if (!ReadString(data, offset, &mech->name) || !ReadI32(data, offset, &mech->type) ||
		!ReadI32(data, offset, &mech->price) || !ReadI32(data, offset, &mech->sell_price) ||
		!ReadI32(data, offset, &mech->variant) || !ReadI32(data, offset, &mech->param1) ||
		!ReadI32(data, offset, &mech->param2) || !ReadU32(data, offset, &current) || current > 1 ||
		!ReadI32(data, offset, &mech->slot) || !ReadI32(data, offset, &mech->stock)) {
		return false;
	}
	mech->current = current != 0;
	return true;
}

void AppendShop(std::string &data, const LiveShop &shop) {
	AppendU32(data, shop.open ? 1u : 0u);
	AppendString(data, shop.town);
	AppendI32(data, shop.stage);
	AppendU32(data, static_cast<std::uint32_t>(shop.items.size()));
	for (const LiveShopItem &item : shop.items) {
		AppendString(data, item.name);
		AppendI32(data, item.price);
		AppendI32(data, item.sell_price);
		AppendI32(data, item.param1);
		AppendI32(data, item.param2);
		AppendI32(data, item.stock);
	}
	auto append_mechs = [&data](const std::vector<LiveShopMech> &mechs) {
		AppendU32(data, static_cast<std::uint32_t>(mechs.size()));
		for (const LiveShopMech &mech : mechs) {
			AppendShopMech(data, mech);
		}
	};
	append_mechs(shop.mechs);
	append_mechs(shop.owned_mechs);
	AppendU32(data, shop.revision);
}

bool ReadShop(std::string_view data, std::size_t *offset, LiveShop *shop) {
	std::uint32_t open = 0;
	if (!ReadU32(data, offset, &open) || open > 1) {
		return false;
	}
	shop->open = open != 0;
	if (!ReadString(data, offset, &shop->town) || !ReadI32(data, offset, &shop->stage)) {
		return false;
	}

	std::uint32_t item_count = 0;
	if (!ReadU32(data, offset, &item_count) || item_count > kMaxShopSaveEntries) {
		return false;
	}
	shop->items.clear();
	shop->items.reserve(item_count);
	for (std::uint32_t i = 0; i < item_count; ++i) {
		LiveShopItem item;
		if (!ReadString(data, offset, &item.name) || !ReadI32(data, offset, &item.price) ||
			!ReadI32(data, offset, &item.sell_price) || !ReadI32(data, offset, &item.param1) ||
			!ReadI32(data, offset, &item.param2) || !ReadI32(data, offset, &item.stock)) {
			return false;
		}
		shop->items.push_back(std::move(item));
	}

	auto read_mechs = [data, offset](std::vector<LiveShopMech> *mechs) {
		std::uint32_t count = 0;
		if (!ReadU32(data, offset, &count) || count > kMaxShopSaveEntries) {
			return false;
		}
		mechs->clear();
		mechs->reserve(count);
		for (std::uint32_t i = 0; i < count; ++i) {
			LiveShopMech mech;
			if (!ReadShopMech(data, offset, &mech)) {
				return false;
			}
			mechs->push_back(std::move(mech));
		}
		return true;
	};
	if (!read_mechs(&shop->mechs) || !read_mechs(&shop->owned_mechs)) {
		return false;
	}
	return ReadU32(data, offset, &shop->revision);
}

LiveScriptSession *SessionFromUpvalue(lua_State *L) {
	return static_cast<LiveScriptSession *>(lua_touserdata(L, lua_upvalueindex(1)));
}

bool ParseScriptedCategory(std::string_view name, TypeCategory *category) {
	if (category == nullptr) {
		return false;
	}
	if (name == "object") {
		*category = TypeCategory::Object;
		return true;
	}
	if (name == "effect") {
		*category = TypeCategory::Effect;
		return true;
	}
	if (name == "sensor") {
		*category = TypeCategory::Sensor;
		return true;
	}
	if (name == "engine") {
		*category = TypeCategory::Engine;
		return true;
	}
	if (name == "bullet") {
		*category = TypeCategory::Bullet;
		return true;
	}
	if (name == "device") {
		*category = TypeCategory::Device;
		return true;
	}
	return false;
}

void PushActorTable(lua_State *L, const core::ActorState &actor) {
	lua_newtable(L);
	lua_pushinteger(L, static_cast<lua_Integer>(actor.id));
	lua_setfield(L, -2, "id");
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

int LuaGameGet(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0) {
		lua_pushnil(L);
		return 1;
	}
	const auto found = session->Actors().find(static_cast<std::uint32_t>(id));
	if (found == session->Actors().end()) {
		lua_pushnil(L);
		return 1;
	}
	PushActorTable(L, found->second);
	return 1;
}

int LuaGameActors(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	lua_newtable(L);
	lua_Integer position = 1;
	for (const auto &actor : session->Actors()) {
		PushActorTable(L, actor.second);
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaGameFind(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	struct Filter {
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
	} filter;

	if (!lua_isnoneornil(L, 1)) {
		luaL_checktype(L, 1, LUA_TTABLE);
		lua_pushnil(L);
		while (lua_next(L, 1) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				return luaL_error(L, "vangers.game.find filter keys must be strings");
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
				return luaL_error(L, "unknown vangers.game.find filter key: %s", key.c_str());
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

	const std::int64_t x = static_cast<std::int64_t>(filter.x);
	const std::int64_t y = static_cast<std::int64_t>(filter.y);
	const std::int64_t radius = static_cast<std::int64_t>(filter.radius);
	const std::int64_t radius_squared = radius * radius;

	lua_newtable(L);
	lua_Integer position = 1;
	for (const auto &entry : session->Actors()) {
		const core::ActorState &actor = entry.second;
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
		PushActorTable(L, actor);
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaGameList(lua_State *L) {
	return LuaGameFind(L);
}

int LuaGameListPlayers(lua_State *L) {
	lua_newtable(L);
	lua_pushliteral(L, "player");
	lua_setfield(L, -2, "actor_kind");
	return LuaGameFind(L);
}

int LuaGamePlayer(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	for (const auto &entry : session->Actors()) {
		if (entry.second.kind == "player") {
			PushActorTable(L, entry.second);
			return 1;
		}
	}
	lua_pushnil(L);
	return 1;
}

int LuaGameNeighbors(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		lua_pushnil(L);
		return 1;
	}
	const auto source = session->Actors().find(static_cast<std::uint32_t>(id));
	if (source == session->Actors().end()) {
		lua_pushnil(L);
		return 1;
	}
	const lua_Integer radius = luaL_checkinteger(L, 2);
	if (radius < 0 || radius > 0x7fffffffLL) {
		return luaL_error(L, "neighbor radius must be 0..2^31-1");
	}

	const std::vector<core::ActorNeighbor> neighbors = core::FindNeighbors(
		session->Actors(), static_cast<std::uint32_t>(id), static_cast<int>(radius)
	);
	lua_newtable(L);
	lua_Integer position = 1;
	for (const core::ActorNeighbor &neighbor : neighbors) {
		const auto actor = session->Actors().find(neighbor.id);
		if (actor == session->Actors().end()) {
			continue;
		}
		PushActorTable(L, actor->second);
		lua_pushinteger(L, neighbor.distance);
		lua_setfield(L, -2, "distance");
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaGameTick(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(session->CurrentTick()));
	return 1;
}

int LuaGameNowMs(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(session->NowMs()));
	return 1;
}

int LuaGameReload(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	session->RequestReload();
	lua_pushboolean(L, 1);
	return 1;
}

std::string HashToHex(std::uint64_t value) {
	static const char digits[] = "0123456789abcdef";
	std::string text(16, '0');
	for (int i = 0; i < 16; ++i) {
		text[15 - i] = digits[value & 0xfu];
		value >>= 4;
	}
	return text;
}

int LuaGameStateHash(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	const std::string text = HashToHex(session->StateHash());
	lua_pushlstring(L, text.data(), text.size());
	return 1;
}

int LuaWorldsList(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.worlds is unavailable");
	}
	const std::vector<WorldDefinition> &base_worlds = session->Data().Worlds();
	std::vector<WorldDefinition> worlds = base_worlds;
	for (const WorldDefinition &world : session->Data().ModWorlds()) {
		if (world.add) {
			worlds.push_back(world);
		}
	}
	lua_newtable(L);
	lua_Integer position = 1;
	for (const WorldDefinition &world : worlds) {
		lua_newtable(L);
		lua_pushlstring(L, world.name.data(), world.name.size());
		lua_setfield(L, -2, "name");
		lua_pushinteger(L, world.x_power);
		lua_setfield(L, -2, "x_power");
		lua_pushinteger(L, world.y_power);
		lua_setfield(L, -2, "y_power");
		const TownDefinition *main_town = session->Data().FindMainTown(world.name);
		if (main_town != nullptr) {
			lua_pushlstring(L, main_town->name.data(), main_town->name.size());
			lua_setfield(L, -2, "main_town");
		}
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaWorldsPassages(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.worlds is unavailable");
	}
	const char *from = luaL_optstring(L, 1, nullptr);
	std::vector<PassageDefinition> passages = session->Data().Passages();
	for (const auto &entry : session->Data().ModPassages()) {
		passages.push_back(entry);
	}
	std::sort(
		passages.begin(),
		passages.end(),
		[](const PassageDefinition &left, const PassageDefinition &right) {
			return left.name < right.name;
		}
	);
	lua_newtable(L);
	lua_Integer position = 1;
	for (const PassageDefinition &passage : passages) {
		if (from != nullptr && passage.from_world != from) {
			continue;
		}
		lua_newtable(L);
		lua_pushlstring(L, passage.name.data(), passage.name.size());
		lua_setfield(L, -2, "name");
		lua_pushlstring(L, passage.from_world.data(), passage.from_world.size());
		lua_setfield(L, -2, "from");
		lua_pushlstring(L, passage.to_world.data(), passage.to_world.size());
		lua_setfield(L, -2, "to");
		lua_pushinteger(L, passage.x);
		lua_setfield(L, -2, "x");
		lua_pushinteger(L, passage.y);
		lua_setfield(L, -2, "y");
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaWorldsRoute(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.worlds is unavailable");
	}
	const char *from = luaL_checkstring(L, 1);
	const char *to = luaL_checkstring(L, 2);
	const std::vector<std::string> route = session->Data().FindWorldRoute(from, to);
	if (route.empty()) {
		lua_pushnil(L);
		return 1;
	}
	lua_newtable(L);
	for (std::size_t index = 0; index < route.size(); ++index) {
		lua_pushlstring(L, route[index].data(), route[index].size());
		lua_seti(L, -2, static_cast<lua_Integer>(index + 1));
	}
	return 1;
}

int LuaWorldsMainTown(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.worlds is unavailable");
	}
	const char *world = luaL_checkstring(L, 1);
	const TownDefinition *town = session->Data().FindMainTown(world);
	if (town == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	lua_pushlstring(L, town->name.data(), town->name.size());
	return 1;
}

int PushCommandResult(lua_State *L, bool ok, const std::string &error) {
	lua_pushboolean(L, ok ? 1 : 0);
	if (ok) {
		return 1;
	}
	lua_pushlstring(L, error.data(), error.size());
	return 2;
}

int QueueItemCommand(lua_State *L, LiveCommandType type) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	LiveCommand command;
	command.type = type;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);

	std::size_t length = 0;
	const char *item = luaL_checklstring(L, 2, &length);
	command.item.assign(item, length);
	command.count = static_cast<int>(luaL_checkinteger(L, 3));

	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandAddItem(lua_State *L) {
	return QueueItemCommand(L, LiveCommandType::AddItem);
}

int LuaGameCommandRemoveItem(lua_State *L) {
	return QueueItemCommand(L, LiveCommandType::RemoveItem);
}

int LuaGameCommandDropItem(lua_State *L) {
	return QueueItemCommand(L, LiveCommandType::DropItem);
}

int LuaGameCommandUseItem(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	LiveCommand command;
	command.type = LiveCommandType::UseItem;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);
	std::size_t length = 0;
	const char *item = luaL_checklstring(L, 2, &length);
	command.item.assign(item, length);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandAttachDevice(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	LiveCommand command;
	command.type = LiveCommandType::AttachDevice;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);
	std::size_t length = 0;
	const char *item = luaL_checklstring(L, 2, &length);
	command.item.assign(item, length);
	const lua_Integer slot = luaL_checkinteger(L, 3);
	if (slot < 0 || slot > 15) {
		return PushCommandResult(L, false, "device slot must be in 0..15");
	}
	command.slot = static_cast<int>(slot);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandDetachDevice(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	LiveCommand command;
	command.type = LiveCommandType::DetachDevice;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);
	std::size_t length = 0;
	const char *item = luaL_checklstring(L, 2, &length);
	command.item.assign(item, length);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandWeapon(lua_State *L, LiveCommandType type) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	LiveCommand command;
	command.type = type;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);
	const lua_Integer slot = luaL_checkinteger(L, 2);
	if (slot < 0 || slot > 15) {
		return PushCommandResult(L, false, "weapon slot must be in 0..15");
	}
	command.slot = static_cast<int>(slot);
	if (type == LiveCommandType::SetWeaponMode) {
		const lua_Integer mode = luaL_checkinteger(L, 3);
		if (mode < 0 || mode > 1) {
			return PushCommandResult(L, false, "weapon mode must be 0 or 1");
		}
		command.count = static_cast<int>(mode);
	}
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandFireWeapon(lua_State *L) {
	return LuaGameCommandWeapon(L, LiveCommandType::FireWeapon);
}

int LuaGameCommandReloadWeapon(lua_State *L) {
	return LuaGameCommandWeapon(L, LiveCommandType::ReloadWeapon);
}

int LuaGameCommandSetWeaponMode(lua_State *L) {
	return LuaGameCommandWeapon(L, LiveCommandType::SetWeaponMode);
}

int LuaGameCommandBuy(lua_State *L) {
	return QueueItemCommand(L, LiveCommandType::Buy);
}

int LuaGameCommandSell(lua_State *L) {
	return QueueItemCommand(L, LiveCommandType::Sell);
}

int LuaGameCommandRestockItem(lua_State *L) {
	return QueueItemCommand(L, LiveCommandType::RestockItem);
}

int LuaGameCommandAssortItem(lua_State *L) {
	return QueueItemCommand(L, LiveCommandType::AssortItem);
}

int LuaGameCommandRestockMech(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	LiveCommand command;
	command.type = LiveCommandType::RestockMech;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);

	std::size_t length = 0;
	const char *mech = luaL_checklstring(L, 2, &length);
	command.mech.assign(mech, length);
	command.count = static_cast<int>(luaL_checkinteger(L, 3));

	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandBuyMech(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	LiveCommand command;
	command.type = LiveCommandType::BuyMech;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);

	std::size_t length = 0;
	const char *mech = luaL_checklstring(L, 2, &length);
	command.mech.assign(mech, length);

	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandSellMech(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	LiveCommand command;
	command.type = LiveCommandType::SellMech;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);

	std::size_t length = 0;
	const char *mech = luaL_checklstring(L, 2, &length);
	command.mech.assign(mech, length);

	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandMove(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	LiveCommand command;
	command.type = LiveCommandType::Move;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);
	const lua_Integer x = luaL_checkinteger(L, 2);
	const lua_Integer y = luaL_checkinteger(L, 3);
	if (x < -1000000 || x > 1000000 || y < -1000000 || y > 1000000) {
		return PushCommandResult(L, false, "live move coordinates are out of range");
	}
	command.x = static_cast<int>(x);
	command.y = static_cast<int>(y);

	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandSpawn(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	if (lua_type(L, 1) != LUA_TSTRING) {
		return PushCommandResult(L, false, "scripted object type must be a string");
	}
	std::size_t length = 0;
	const char *type = lua_tolstring(L, 1, &length);
	const lua_Integer x = luaL_checkinteger(L, 2);
	const lua_Integer y = luaL_checkinteger(L, 3);
	const lua_Integer z = lua_gettop(L) >= 4 ? luaL_checkinteger(L, 4) : 0;
	if (x < -1000000 || x > 1000000 || y < -1000000 || y > 1000000 || z < -1000000 || z > 1000000) {
		return PushCommandResult(L, false, "scripted object coordinates are out of range");
	}
	LiveCommand command;
	command.type = LiveCommandType::SpawnObject;
	command.target.assign(type, length);
	command.x = static_cast<int>(x);
	command.y = static_cast<int>(y);
	command.z = static_cast<int>(z);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandDespawn(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id <= 0 || id > 0x7fffffffLL) {
		return PushCommandResult(L, false, "invalid scripted object id");
	}
	LiveCommand command;
	command.type = LiveCommandType::DespawnObject;
	command.count = static_cast<int>(id);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandSpawnEffect(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	if (lua_type(L, 1) != LUA_TSTRING) {
		return PushCommandResult(L, false, "scripted effect type must be a string");
	}
	std::size_t length = 0;
	const char *type = lua_tolstring(L, 1, &length);
	const lua_Integer x = luaL_checkinteger(L, 2);
	const lua_Integer y = luaL_checkinteger(L, 3);
	const lua_Integer z = lua_gettop(L) >= 4 ? luaL_checkinteger(L, 4) : 0;
	if (x < -1000000 || x > 1000000 || y < -1000000 || y > 1000000 || z < -1000000 || z > 1000000) {
		return PushCommandResult(L, false, "scripted effect coordinates are out of range");
	}
	LiveCommand command;
	command.type = LiveCommandType::SpawnEffect;
	command.target.assign(type, length);
	command.x = static_cast<int>(x);
	command.y = static_cast<int>(y);
	command.z = static_cast<int>(z);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandDespawnEffect(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id <= 0 || id > 0x7fffffffLL) {
		return PushCommandResult(L, false, "invalid scripted effect id");
	}
	LiveCommand command;
	command.type = LiveCommandType::DespawnEffect;
	command.count = static_cast<int>(id);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandSpawnScripted(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	std::size_t category_length = 0;
	const char *category = luaL_checklstring(L, 1, &category_length);
	std::size_t type_length = 0;
	const char *type = luaL_checklstring(L, 2, &type_length);
	const lua_Integer x = luaL_checkinteger(L, 3);
	const lua_Integer y = luaL_checkinteger(L, 4);
	const lua_Integer z = lua_gettop(L) >= 5 ? luaL_checkinteger(L, 5) : 0;
	LiveCommand command;
	command.type = LiveCommandType::SpawnScripted;
	command.category.assign(category, category_length);
	command.target.assign(type, type_length);
	command.x = static_cast<int>(x);
	command.y = static_cast<int>(y);
	command.z = static_cast<int>(z);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandDespawnScripted(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	std::size_t category_length = 0;
	const char *category = luaL_checklstring(L, 1, &category_length);
	const lua_Integer id = luaL_checkinteger(L, 2);
	if (id <= 0 || id > 0x7fffffffLL) {
		return PushCommandResult(L, false, "invalid scripted id");
	}
	LiveCommand command;
	command.type = LiveCommandType::DespawnScripted;
	command.category.assign(category, category_length);
	command.count = static_cast<int>(id);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandDestination(lua_State *L, LiveCommandType type) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	LiveCommand command;
	command.type = type;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);

	std::size_t length = 0;
	const char *target = luaL_checklstring(L, 2, &length);
	command.target.assign(target, length);

	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandEnterTown(lua_State *L) {
	return LuaGameCommandDestination(L, LiveCommandType::EnterTown);
}

int LuaGameCommandTravel(lua_State *L) {
	return LuaGameCommandDestination(L, LiveCommandType::Travel);
}

int LuaGameCommandTravelCall(lua_State *L) {
	lua_remove(L, 1);
	return LuaGameCommandTravel(L);
}

int LuaGameCommandTeleport(lua_State *L) {
	return LuaGameCommandDestination(L, LiveCommandType::Teleport);
}

int LuaGameCommandUniverseEnterTown(lua_State *L) {
	return LuaGameCommandDestination(L, LiveCommandType::UniverseEnterTown);
}

int LuaGameCommandUniverseTravel(lua_State *L) {
	return LuaGameCommandDestination(L, LiveCommandType::UniverseTravel);
}

int LuaGameCommandSetStage(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	LiveCommand command;
	command.type = LiveCommandType::SetStage;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);
	command.count = static_cast<int>(luaL_checkinteger(L, 2));

	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandResource(lua_State *L, LiveCommandType type) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	LiveCommand command;
	command.type = type;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);
	const lua_Integer value = luaL_checkinteger(L, 2);
	if (value < 0 || value > 1000000) {
		return PushCommandResult(L, false, "live resource value must be 0..1000000");
	}
	command.count = static_cast<int>(value);

	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

int LuaGameCommandSetEnergy(lua_State *L) {
	return LuaGameCommandResource(L, LiveCommandType::SetEnergy);
}

int LuaGameCommandSetOxygen(lua_State *L) {
	return LuaGameCommandResource(L, LiveCommandType::SetOxygen);
}

int LuaGameCommandDamage(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	LiveCommand command;
	command.type = LiveCommandType::Damage;
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id <= 0 || id > 0xffffffffLL) {
		return PushCommandResult(L, false, "invalid live actor id");
	}
	command.actor_id = static_cast<std::uint32_t>(id);
	const lua_Integer amount = luaL_checkinteger(L, 2);
	if (amount <= 0 || amount > 100000000) {
		return PushCommandResult(L, false, "live damage must be 1..100000000");
	}
	command.count = static_cast<int>(amount);
	std::string error;
	if (!session->SubmitLiveCommand(command, &error)) {
		return PushCommandResult(L, false, error);
	}
	return PushCommandResult(L, true, {});
}

const char *CommandTypeName(LiveCommandType type) {
	switch (type) {
	case LiveCommandType::AddItem:
		return "add_item";
	case LiveCommandType::RemoveItem:
		return "remove_item";
	case LiveCommandType::DropItem:
		return "drop_item";
	case LiveCommandType::AttachDevice:
		return "attach_device";
	case LiveCommandType::DetachDevice:
		return "detach_device";
	case LiveCommandType::UseItem:
		return "use_item";
	case LiveCommandType::FireWeapon:
		return "fire_weapon";
	case LiveCommandType::ReloadWeapon:
		return "reload_weapon";
	case LiveCommandType::SetWeaponMode:
		return "set_weapon_mode";
	case LiveCommandType::Buy:
		return "buy";
	case LiveCommandType::Sell:
		return "sell";
	case LiveCommandType::RestockItem:
		return "restock_item";
	case LiveCommandType::RestockMech:
		return "restock_mech";
	case LiveCommandType::AssortItem:
		return "assort_item";
	case LiveCommandType::BuyMech:
		return "buy_mech";
	case LiveCommandType::SellMech:
		return "sell_mech";
	case LiveCommandType::SetStage:
		return "set_stage";
	case LiveCommandType::SetEnergy:
		return "set_energy";
	case LiveCommandType::SetOxygen:
		return "set_oxygen";
	case LiveCommandType::Damage:
		return "damage";
	case LiveCommandType::Move:
		return "move";
	case LiveCommandType::EnterTown:
		return "enter_town";
	case LiveCommandType::Travel:
		return "travel";
	case LiveCommandType::Teleport:
		return "teleport";
	case LiveCommandType::UniverseEnterTown:
		return "universe_enter_town";
	case LiveCommandType::UniverseTravel:
		return "universe_travel";
	case LiveCommandType::SpawnObject:
		return "spawn_object";
	case LiveCommandType::DespawnObject:
		return "despawn_object";
	case LiveCommandType::SpawnEffect:
		return "spawn_effect";
	case LiveCommandType::DespawnEffect:
		return "despawn_effect";
	case LiveCommandType::SpawnScripted:
		return "spawn_scripted";
	case LiveCommandType::DespawnScripted:
		return "despawn_scripted";
	}
	return "unknown";
}

int LuaGameCommandResults(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	lua_newtable(L);
	lua_Integer position = 1;
	for (const LiveCommandResult &result : session->CommandResults()) {
		lua_newtable(L);
		lua_pushstring(L, CommandTypeName(result.command.type));
		lua_setfield(L, -2, "type");
		lua_pushinteger(L, result.command.actor_id);
		lua_setfield(L, -2, "actor_id");
		lua_pushlstring(L, result.command.item.data(), result.command.item.size());
		lua_setfield(L, -2, "item");
		lua_pushlstring(L, result.command.mech.data(), result.command.mech.size());
		lua_setfield(L, -2, "mech");
		lua_pushinteger(L, result.command.count);
		lua_setfield(L, -2, "count");
		lua_pushinteger(L, result.command.x);
		lua_setfield(L, -2, "x");
		lua_pushinteger(L, result.command.y);
		lua_setfield(L, -2, "y");
		lua_pushinteger(L, result.command.slot);
		lua_setfield(L, -2, "slot");
		lua_pushlstring(L, result.command.target.data(), result.command.target.size());
		lua_setfield(L, -2, "target");
		lua_pushlstring(L, result.command.category.data(), result.command.category.size());
		lua_setfield(L, -2, "category");
		lua_pushboolean(L, result.applied ? 1 : 0);
		lua_setfield(L, -2, "applied");
		lua_pushlstring(L, result.error.data(), result.error.size());
		lua_setfield(L, -2, "error");
		lua_seti(L, -2, position++);
	}
	return 1;
}

void PushMechList(lua_State *L, const std::vector<LiveShopMech> &mechs) {
	lua_newtable(L);
	lua_Integer position = 1;
	for (const LiveShopMech &mech : mechs) {
		lua_newtable(L);
		lua_pushlstring(L, mech.name.data(), mech.name.size());
		lua_setfield(L, -2, "name");
		lua_pushinteger(L, mech.type);
		lua_setfield(L, -2, "type");
		lua_pushinteger(L, mech.price);
		lua_setfield(L, -2, "price");
		lua_pushinteger(L, mech.sell_price);
		lua_setfield(L, -2, "sell_price");
		lua_pushinteger(L, mech.variant);
		lua_setfield(L, -2, "variant");
		lua_pushinteger(L, mech.param1);
		lua_setfield(L, -2, "param1");
		lua_pushinteger(L, mech.param2);
		lua_setfield(L, -2, "param2");
		lua_pushboolean(L, mech.current ? 1 : 0);
		lua_setfield(L, -2, "current");
		lua_pushinteger(L, mech.slot);
		lua_setfield(L, -2, "slot");
		lua_pushinteger(L, mech.stock);
		lua_setfield(L, -2, "stock");
		lua_seti(L, -2, position++);
	}
}

int LuaGameShop(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	const LiveShop &shop = session->Shop();
	lua_newtable(L);
	lua_pushboolean(L, shop.open ? 1 : 0);
	lua_setfield(L, -2, "open");
	lua_pushlstring(L, shop.town.data(), shop.town.size());
	lua_setfield(L, -2, "town");
	lua_pushinteger(L, shop.stage);
	lua_setfield(L, -2, "stage");
	lua_pushinteger(L, static_cast<lua_Integer>(shop.revision));
	lua_setfield(L, -2, "revision");

	lua_newtable(L);
	lua_Integer position = 1;
	for (const LiveShopItem &item : shop.items) {
		lua_newtable(L);
		lua_pushlstring(L, item.name.data(), item.name.size());
		lua_setfield(L, -2, "name");
		lua_pushinteger(L, item.price);
		lua_setfield(L, -2, "price");
		lua_pushinteger(L, item.sell_price);
		lua_setfield(L, -2, "sell_price");
		lua_pushinteger(L, item.param1);
		lua_setfield(L, -2, "param1");
		lua_pushinteger(L, item.param2);
		lua_setfield(L, -2, "param2");
		lua_pushinteger(L, item.stock);
		lua_setfield(L, -2, "stock");
		lua_seti(L, -2, position++);
	}
	lua_setfield(L, -2, "items");
	PushMechList(L, shop.mechs);
	lua_setfield(L, -2, "mechs");
	PushMechList(L, shop.owned_mechs);
	lua_setfield(L, -2, "owned_mechs");
	return 1;
}

void PushTabutaskTable(lua_State *L, const TabutaskState &task) {
	lua_newtable(L);
	lua_pushinteger(L, static_cast<lua_Integer>(task.id));
	lua_setfield(L, -2, "id");
	lua_pushlstring(L, task.work.data(), task.work.size());
	lua_setfield(L, -2, "work");
	lua_pushlstring(L, task.work_name.data(), task.work_name.size());
	lua_setfield(L, -2, "work_name");
	lua_pushinteger(L, static_cast<lua_Integer>(task.work_id));
	lua_setfield(L, -2, "work_id");
	lua_pushlstring(L, task.target.data(), task.target.size());
	lua_setfield(L, -2, "target");
	lua_pushinteger(L, static_cast<lua_Integer>(task.target_id));
	lua_setfield(L, -2, "target_id");
	lua_pushinteger(L, static_cast<lua_Integer>(task.status));
	lua_setfield(L, -2, "status");
	lua_pushinteger(L, static_cast<lua_Integer>(task.cycle));
	lua_setfield(L, -2, "cycle");
	lua_pushinteger(L, static_cast<lua_Integer>(task.luck));
	lua_setfield(L, -2, "luck");
	lua_pushinteger(L, static_cast<lua_Integer>(task.param));
	lua_setfield(L, -2, "param");
	lua_pushinteger(L, static_cast<lua_Integer>(task.world));
	lua_setfield(L, -2, "world");

	lua_newtable(L);
	for (std::size_t index = 0; index < task.real_counts.size(); ++index) {
		lua_pushinteger(L, static_cast<lua_Integer>(task.real_counts[index]));
		lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
	}
	lua_setfield(L, -2, "real");

	lua_newtable(L);
	for (std::size_t index = 0; index < task.required_counts.size(); ++index) {
		lua_pushinteger(L, static_cast<lua_Integer>(task.required_counts[index]));
		lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
	}
	lua_setfield(L, -2, "required");
}

int LuaTabutaskOn(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.tabutask is unavailable");
	}
	std::size_t event_length = 0;
	std::size_t work_length = 0;
	const char *event = luaL_checklstring(L, 1, &event_length);
	const char *work = luaL_checklstring(L, 2, &work_length);
	luaL_checktype(L, 3, LUA_TFUNCTION);
	TabutaskEventType type;
	if (!ParseTabutaskEvent(std::string_view(event, event_length), &type)) {
		return luaL_error(L, "unknown tabutask event: %s", event);
	}
	lua_pushvalue(L, 3);
	std::string error;
	if (!session->RegisterTabutaskHook(type, std::string_view(work, work_length), &error)) {
		return luaL_error(L, "%s", error.c_str());
	}
	lua_pushboolean(L, 1);
	return 1;
}

int LuaTabutaskCondition(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.tabutask is unavailable");
	}
	std::size_t work_length = 0;
	const char *work = luaL_checklstring(L, 1, &work_length);
	luaL_checktype(L, 2, LUA_TFUNCTION);
	lua_pushvalue(L, 2);
	std::string error;
	if (!session->RegisterTabutaskCondition(std::string_view(work, work_length), &error)) {
		return luaL_error(L, "%s", error.c_str());
	}
	lua_pushboolean(L, 1);
	return 1;
}

int LuaTabutaskActive(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.tabutask is unavailable");
	}
	const std::vector<TabutaskState> &tasks = session->Tabutasks();
	lua_createtable(L, static_cast<int>(tasks.size()), 0);
	lua_Integer position = 1;
	for (const TabutaskState &task : tasks) {
		PushTabutaskTable(L, task);
		lua_seti(L, -2, position++);
	}
	return 1;
}

void HashCommandResult(core::StateHasher &hash, const LiveCommandResult &result) {
	hash.AddInt(static_cast<int>(result.command.type));
	hash.AddUInt32(result.command.actor_id);
	hash.AddString(result.command.item);
	hash.AddString(result.command.mech);
	hash.AddInt(result.command.count);
	hash.AddInt(result.command.x);
	hash.AddInt(result.command.y);
	hash.AddString(result.command.target);
	hash.AddString(result.command.category);
	hash.AddBool(result.applied);
	hash.AddString(result.error);
}

void HashMechList(core::StateHasher &hash, const std::vector<LiveShopMech> &mechs) {
	hash.AddUInt32(static_cast<std::uint32_t>(mechs.size()));
	for (const LiveShopMech &mech : mechs) {
		hash.AddString(mech.name);
		hash.AddInt(mech.type);
		hash.AddInt(mech.price);
		hash.AddInt(mech.sell_price);
		hash.AddInt(mech.variant);
		hash.AddInt(mech.param1);
		hash.AddInt(mech.param2);
		hash.AddBool(mech.current);
	}
}

void HashLiveShop(core::StateHasher &hash, const LiveShop &shop) {
	hash.AddBool(shop.open);
	hash.AddString(shop.town);
	hash.AddInt(shop.stage);

	hash.AddUInt32(static_cast<std::uint32_t>(shop.items.size()));
	for (const LiveShopItem &item : shop.items) {
		hash.AddString(item.name);
		hash.AddInt(item.price);
		hash.AddInt(item.sell_price);
		hash.AddInt(item.param1);
		hash.AddInt(item.param2);
		hash.AddInt(item.stock);
	}

	HashMechList(hash, shop.mechs);
	HashMechList(hash, shop.owned_mechs);
}

bool DomainListEnabled(
	const std::vector<std::string> &module_domains,
	const std::vector<std::string> &allowed_domains
) {
	if (module_domains.empty() || allowed_domains.empty()) {
		return true;
	}
	for (const std::string &domain : module_domains) {
		if (std::find(allowed_domains.begin(), allowed_domains.end(), domain) !=
			allowed_domains.end()) {
			return true;
		}
	}
	return false;
}

std::optional<VangerEventAction> VangerActionFromString(std::string_view value) {
	if (value == "none")
		return VangerEventAction::None;
	if (value == "thief_escave")
		return VangerEventAction::ThiefEscave;
	if (value == "thief_shop")
		return VangerEventAction::ThiefShop;
	if (value == "go_from_escave")
		return VangerEventAction::GoFromEscave;
	if (value == "go_from_spot")
		return VangerEventAction::GoFromSpot;
	if (value == "go_cirt")
		return VangerEventAction::GoCirt;
	if (value == "go_new_escave")
		return VangerEventAction::GoNewEscave;
	if (value == "spot_arrival")
		return VangerEventAction::SpotArrival;
	if (value == "escave_arrival")
		return VangerEventAction::EscaveArrival;
	if (value == "aim_arrival")
		return VangerEventAction::AimArrival;
	if (value == "destroy")
		return VangerEventAction::Destroy;
	return std::nullopt;
}

std::optional<VangerEventStatus> VangerStatusFromString(std::string_view value) {
	if (value == "unchanged")
		return VangerEventStatus::Unchanged;
	if (value == "go_new_escave")
		return VangerEventStatus::GoNewEscave;
	if (value == "spot_sleeping")
		return VangerEventStatus::SpotSleeping;
	if (value == "shopping")
		return VangerEventStatus::Shopping;
	if (value == "escave_sleeping")
		return VangerEventStatus::EscaveSleeping;
	if (value == "passage_gap")
		return VangerEventStatus::PassageGap;
	if (value == "go_new_world")
		return VangerEventStatus::GoNewWorld;
	return std::nullopt;
}

std::optional<VangerEventTimer> VangerTimerFromString(std::string_view value) {
	if (value == "unchanged")
		return VangerEventTimer::Unchanged;
	if (value == "loc")
		return VangerEventTimer::Loc;
	if (value == "one")
		return VangerEventTimer::One;
	if (value == "passage_gap")
		return VangerEventTimer::PassageGap;
	return std::nullopt;
}

std::optional<DialogSpecialPhrase> DialogPhraseFromString(std::string_view value) {
	if (value == "none")
		return DialogSpecialPhrase::None;
	if (value == "prefix")
		return DialogSpecialPhrase::Prefix;
	if (value == "postfix")
		return DialogSpecialPhrase::Postfix;
	if (value == "empty")
		return DialogSpecialPhrase::Empty;
	if (value == "end")
		return DialogSpecialPhrase::End;
	if (value == "end_empty")
		return DialogSpecialPhrase::EndEmpty;
	if (value == "block")
		return DialogSpecialPhrase::Block;
	if (value == "out")
		return DialogSpecialPhrase::Out;
	if (value == "dead")
		return DialogSpecialPhrase::Dead;
	if (value == "last_letter")
		return DialogSpecialPhrase::LastLetter;
	return std::nullopt;
}

std::optional<EmuQuantAction> EmuQuantFromString(std::string_view value) {
	if (value == "none")
		return EmuQuantAction::None;
	if (value == "step")
		return EmuQuantAction::Step;
	return std::nullopt;
}

std::optional<ExitDestination> ExitDestinationFromString(std::string_view value) {
	if (value == "none")
		return ExitDestination::None;
	if (value == "random_spot")
		return ExitDestination::RandomSpot;
	if (value == "spot")
		return ExitDestination::Spot;
	if (value == "escave")
		return ExitDestination::Escave;
	return std::nullopt;
}

std::optional<MainMenuAction> MainMenuActionFromString(std::string_view value) {
	if (value == "quit")
		return MainMenuAction::Quit;
	if (value == "new_game")
		return MainMenuAction::NewGame;
	return std::nullopt;
}

std::uint32_t ShopRevision(const LiveShop &shop) {
	core::StateHasher hash;
	hash.AddInt(shop.stage);
	hash.AddUInt32(static_cast<std::uint32_t>(shop.items.size()));
	for (const LiveShopItem &item : shop.items) {
		hash.AddString(item.name);
		hash.AddInt(item.price);
		hash.AddInt(item.sell_price);
		hash.AddInt(item.param1);
		hash.AddInt(item.param2);
		hash.AddInt(item.stock);
	}
	HashMechList(hash, shop.mechs);
	HashMechList(hash, shop.owned_mechs);
	const std::uint64_t value = hash.Value();
	return static_cast<std::uint32_t>(value ^ (value >> 32));
}

} // namespace

const char *LiveScriptSession::CommandDomain(LiveCommandType type) {
	switch (type) {
	case LiveCommandType::AddItem:
	case LiveCommandType::RemoveItem:
	case LiveCommandType::DropItem:
	case LiveCommandType::AttachDevice:
	case LiveCommandType::DetachDevice:
	case LiveCommandType::UseItem:
	case LiveCommandType::FireWeapon:
	case LiveCommandType::ReloadWeapon:
	case LiveCommandType::SetWeaponMode:
		return "items";
	case LiveCommandType::Buy:
	case LiveCommandType::Sell:
	case LiveCommandType::RestockItem:
	case LiveCommandType::RestockMech:
	case LiveCommandType::AssortItem:
	case LiveCommandType::BuyMech:
	case LiveCommandType::SellMech:
	case LiveCommandType::SetStage:
		return "trade";
	case LiveCommandType::Move:
	case LiveCommandType::EnterTown:
	case LiveCommandType::Travel:
	case LiveCommandType::Teleport:
		return "movement";
	case LiveCommandType::UniverseEnterTown:
	case LiveCommandType::UniverseTravel:
		return "universe";
	case LiveCommandType::SetEnergy:
	case LiveCommandType::SetOxygen:
		return "resources";
	case LiveCommandType::Damage:
		return "combat";
	case LiveCommandType::SpawnObject:
	case LiveCommandType::DespawnObject:
	case LiveCommandType::SpawnScripted:
	case LiveCommandType::DespawnScripted:
		return "objects";
	case LiveCommandType::SpawnEffect:
	case LiveCommandType::DespawnEffect:
		return "effects";
	}
	return "unknown";
}

bool LiveScriptSession::CommandDomainAllowed(LiveCommandType type) const {
	if (allowed_domains_.empty()) {
		return true;
	}
	const char *domain = CommandDomain(type);
	for (const std::string &allowed : allowed_domains_) {
		if (allowed == domain) {
			return true;
		}
	}
	return false;
}

LiveScriptSession::LiveScriptSession(std::string scripts_root, std::string data_root)
	: scripts_root_(std::move(scripts_root)), data_root_(std::move(data_root)) {}

LiveScriptSession::~LiveScriptSession() {
	Shutdown();
}

const std::unordered_map<std::string, std::string> &
LiveScriptSession::FailedModules() const noexcept {
	static const std::unordered_map<std::string, std::string> empty;
	return host_ ? host_->FailedModules() : empty;
}

bool LiveScriptSession::LoadModules(std::string_view relative_manifest, std::string *error) {
	modules_.clear();
	if (!host_) {
		if (error != nullptr) {
			*error = "live script host is not initialized";
		}
		return false;
	}

	std::string resolved;
	if (!host_->ResolvePath(relative_manifest, &resolved, error)) {
		return false;
	}

	std::error_code ec;
	if (!std::filesystem::exists(resolved, ec)) {
		if (ec) {
			if (error != nullptr) {
				*error = "cannot inspect module plan " + resolved + ": " + ec.message();
			}
			return false;
		}
		// A script tree without a module plan keeps the old live/init.lua
		// behaviour: no gameplay modules are loaded.
		return true;
	}
	if (!std::filesystem::is_regular_file(resolved, ec) || ec) {
		if (error != nullptr) {
			*error = "module plan is not a file: " + resolved;
		}
		return false;
	}

	toml::value document;
	try {
		document = toml::parse(resolved);
	} catch (const std::exception &exception) {
		if (error != nullptr) {
			*error = "module plan " + resolved + ": " + exception.what();
		}
		return false;
	}
	if (!document.is_table()) {
		if (error != nullptr) {
			*error = "module plan " + resolved + ": expected a table";
		}
		return false;
	}

	const toml::table &table = document.as_table();
	const auto api_entry = table.find("api_version");
	if (api_entry != table.end()) {
		if (!api_entry->second.is_integer()) {
			if (error != nullptr) {
				*error = "module plan " + resolved + ": api_version must be an integer";
			}
			return false;
		}
		const std::int64_t api_version = api_entry->second.as_integer();
		if (api_version < 1 || api_version > ScriptEngine::kApiVersion) {
			if (error != nullptr) {
				*error = "module plan " + resolved + " requires API " +
						 std::to_string(api_version) + ", host has " +
						 std::to_string(ScriptEngine::kApiVersion);
			}
			return false;
		}
	}

	const auto modules_entry = table.find("modules");
	if (modules_entry == table.end()) {
		return true;
	}
	if (!modules_entry->second.is_array()) {
		if (error != nullptr) {
			*error = "module plan " + resolved + ": modules must be an array";
		}
		return false;
	}

	struct PlannedModule {
		LiveModuleInfo info;
		bool eligible = false;
	};
	std::vector<PlannedModule> planned;
	planned.reserve(modules_entry->second.as_array().size());
	std::unordered_map<std::string, std::size_t> names;
	for (const toml::value &entry : modules_entry->second.as_array()) {
		if (!entry.is_table()) {
			if (error != nullptr) {
				*error = "module plan " + resolved + ": module entries must be tables";
			}
			return false;
		}
		const toml::table &module = entry.as_table();

		const auto name_entry = module.find("name");
		if (name_entry == module.end() || !name_entry->second.is_string() ||
			name_entry->second.as_string().empty()) {
			if (error != nullptr) {
				*error = "module plan " + resolved + ": module name must be a non-empty string";
			}
			return false;
		}
		LiveModuleInfo info;
		info.name = name_entry->second.as_string();
		if (!names.emplace(info.name, planned.size()).second) {
			if (error != nullptr) {
				*error = "module plan " + resolved + ": duplicate module " + info.name;
			}
			return false;
		}

		const auto domains_entry = module.find("domains");
		if (domains_entry != module.end()) {
			if (!domains_entry->second.is_array()) {
				if (error != nullptr) {
					*error = "module " + info.name + ": domains must be an array";
				}
				return false;
			}
			for (const toml::value &domain : domains_entry->second.as_array()) {
				if (!domain.is_string() || domain.as_string().empty()) {
					if (error != nullptr) {
						*error = "module " + info.name + ": domain names must be non-empty strings";
					}
					return false;
				}
				info.domains.push_back(domain.as_string());
			}
		}

		bool enabled = true;
		const auto enabled_entry = module.find("enabled");
		if (enabled_entry != module.end()) {
			if (!enabled_entry->second.is_boolean()) {
				if (error != nullptr) {
					*error = "module " + info.name + ": enabled must be a boolean";
				}
				return false;
			}
			enabled = enabled_entry->second.as_boolean();
		}

		PlannedModule module_plan;
		module_plan.info = std::move(info);
		if (!enabled) {
			module_plan.info.status = LiveModuleStatus::Disabled;
			module_plan.info.detail = "disabled in module plan";
		} else if (!DomainListEnabled(module_plan.info.domains, allowed_domains_)) {
			module_plan.info.status = LiveModuleStatus::Skipped;
			module_plan.info.detail = "domain not enabled";
		} else {
			module_plan.eligible = true;
		}
		planned.push_back(std::move(module_plan));
	}

	// The whole plan is validated before any module runs, so a malformed
	// entry cannot leave a half-loaded live session behind.
	for (PlannedModule &module_plan : planned) {
		if (module_plan.eligible) {
			std::string module_error;
			if (host_->RequireModule(module_plan.info.name, &module_error)) {
				module_plan.info.status = LiveModuleStatus::Loaded;
				module_plan.info.detail.clear();
			} else {
				module_plan.info.status = LiveModuleStatus::Failed;
				module_plan.info.detail = std::move(module_error);
			}
		}
		modules_.push_back(std::move(module_plan.info));
	}
	return true;
}

void LiveScriptSession::RecordDecisionError(std::string message) {
	++decision_failures_;
	last_decision_error_ = std::move(message);
}

void LiveScriptSession::RecordTabutaskError(std::string message) {
	++tabutask_failures_;
	last_tabutask_error_ = std::move(message);
}

bool LiveScriptSession::CallLiveDecision(
	std::string_view function_name,
	std::initializer_list<DecisionValue> arguments,
	std::vector<DecisionValue> *results
) {
	std::string error;
	if (engine_.CallDecision(
			function_name, std::vector<DecisionValue>(arguments), results, &error
		)) {
		return true;
	}
	RecordDecisionError(std::move(error));
	return false;
}

void LiveScriptSession::InstallTextBridge() {
	ClearTextBridge();
	bool available = false;
	for (const LiveModuleInfo &module : modules_) {
		if (module.name == "live/text" && module.status == LiveModuleStatus::Loaded) {
			available = true;
			break;
		}
	}
	if (!available) {
		return;
	}

	text_bridge_.load = [this](std::string_view path) -> std::optional<std::string> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.text.load", {DecisionValue::String(std::string(path))}, &result
			) ||
			result.empty() || result[0].kind != DecisionValueKind::String) {
			return std::nullopt;
		}
		return result[0].text;
	};
	core::SetTextBridge(&text_bridge_);
	text_bridge_installed_ = true;
}

void LiveScriptSession::ClearTextBridge() {
	if (!text_bridge_installed_) {
		return;
	}
	if (core::CurrentTextBridge() == &text_bridge_) {
		core::SetTextBridge(nullptr);
	}
	text_bridge_ = {};
	text_bridge_installed_ = false;
}

void LiveScriptSession::ClearDecisions() {
	if (!decisions_installed_) {
		return;
	}
	if (core::CurrentGameplayDecisions() == &decisions_) {
		core::SetGameplayDecisions(nullptr);
	}
	decisions_ = {};
	decisions_installed_ = false;
}

bool LiveScriptSession::InstallDecisions() {
	ClearDecisions();

	decisions_.decide_vanger_event =
		[this](VangerEvent event, bool is_gamer) -> std::optional<VangerEventDecision> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.vanger_event",
				{DecisionValue::Number(static_cast<int>(event)), DecisionValue::Boolean(is_gamer)},
				&result
			) ||
			result.size() < 4) {
			return std::nullopt;
		}
		const auto action = VangerActionFromString(result[0].text);
		const auto status = VangerStatusFromString(result[1].text);
		const auto timer = VangerTimerFromString(result[2].text);
		if (!action || !status || !timer) {
			RecordDecisionError(
				"vangers.live.decisions.vanger_event returned an unknown action/status/timer"
			);
			return std::nullopt;
		}
		return VangerEventDecision{*action, *status, *timer, result[3].AsBool()};
	};

	decisions_.tick_bunch_cycle = [this](
									  bool unable,
									  int resource,
									  int cirt_q,
									  int cirt_max,
									  bool dolly_unavailable,
									  bool has_game,
									  bool network
								  ) -> std::optional<BunchCycleTransition> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.bunch_tick",
				{DecisionValue::Boolean(unable),
					DecisionValue::Number(resource),
					DecisionValue::Number(cirt_q),
					DecisionValue::Number(cirt_max),
					DecisionValue::Boolean(dolly_unavailable),
					DecisionValue::Boolean(has_game),
					DecisionValue::Boolean(network)},
				&result
			) ||
			result.size() < 6) {
			return std::nullopt;
		}
		BunchCycleTransition transition;
		transition.resource = result[0].AsInt();
		transition.reroll_resource = result[1].AsBool();
		transition.cirt_q = result[2].AsInt();
		transition.cycle_complete = result[3].AsBool();
		transition.update_resource = result[4].AsBool();
		transition.end_game = result[5].AsBool();
		return transition;
	};

	decisions_.can_receive_cult_goods =
		[this](bool awaiting_escave, bool awaiting_spot) -> std::optional<bool> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.can_receive_cult_goods",
				{DecisionValue::Boolean(awaiting_escave), DecisionValue::Boolean(awaiting_spot)},
				&result
			) ||
			result.empty()) {
			return std::nullopt;
		}
		return result[0].AsBool();
	};

	decisions_.advance_tabu_task =
		[this](int real_count, int item_count, int delta) -> std::optional<TabuTaskAdvance> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.advance_tabu_task",
				{DecisionValue::Number(real_count),
					DecisionValue::Number(item_count),
					DecisionValue::Number(delta)},
				&result
			) ||
			result.size() < 2) {
			return std::nullopt;
		}
		TabuTaskAdvance advance;
		advance.real_count = result[0].AsInt();
		advance.completed = result[1].AsBool();
		return advance;
	};

	decisions_.apply_bullet_damage = [this](
										 int armor,
										 int energy,
										 int power,
										 int original_scale_size,
										 int scale_size,
										 bool clamp_armor
									 ) -> std::optional<DamageResult> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.bullet_damage",
				{DecisionValue::Number(armor),
					DecisionValue::Number(energy),
					DecisionValue::Number(power),
					DecisionValue::Number(original_scale_size),
					DecisionValue::Number(scale_size),
					DecisionValue::Boolean(clamp_armor)},
				&result
			) ||
			result.size() < 2) {
			return std::nullopt;
		}
		DamageResult damage;
		damage.armor = result[0].AsInt();
		damage.energy = result[1].AsInt();
		return damage;
	};

	decisions_.apply_collision_damage = [this](int armor, int damage) -> std::optional<int> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.collision_damage",
				{DecisionValue::Number(armor), DecisionValue::Number(damage)},
				&result
			) ||
			result.empty()) {
			return std::nullopt;
		}
		return result[0].AsInt();
	};

	decisions_.adjust_mech_trade_price = [this](
											 int base_buy,
											 int base_sell,
											 int cirt_q,
											 int cirt_max,
											 int dominance,
											 bool apply_cycle,
											 bool integer_dt
										 ) -> std::optional<MechTradePrice> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.mech_trade_price",
				{DecisionValue::Number(base_buy),
					DecisionValue::Number(base_sell),
					DecisionValue::Number(cirt_q),
					DecisionValue::Number(cirt_max),
					DecisionValue::Number(dominance),
					DecisionValue::Boolean(apply_cycle),
					DecisionValue::Boolean(integer_dt)},
				&result
			) ||
			result.size() < 2) {
			return std::nullopt;
		}
		MechTradePrice price;
		price.buy = result[0].AsInt();
		price.sell = result[1].AsInt();
		return price;
	};

	decisions_.clamp_mech_trade_price =
		[this](int buy, int sell, bool dead_world) -> std::optional<MechTradePrice> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.clamp_mech_trade_price",
				{DecisionValue::Number(buy),
					DecisionValue::Number(sell),
					DecisionValue::Boolean(dead_world)},
				&result
			) ||
			result.size() < 2) {
			return std::nullopt;
		}
		MechTradePrice price;
		price.buy = result[0].AsInt();
		price.sell = result[1].AsInt();
		return price;
	};

	decisions_.select_dialog_special_phrase = [this](
												  DialogSpecialRequest request,
												  const DialogSpecialView &view
											  ) -> std::optional<DialogSpecialPhrase> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.dialog_special_phrase",
				{DecisionValue::Number(static_cast<int>(request)),
					DecisionValue::Boolean(view.has_room),
					DecisionValue::Boolean(view.has_variant),
					DecisionValue::Boolean(view.clear_status),
					DecisionValue::Boolean(view.room_prefix_p),
					DecisionValue::Boolean(view.spummy_death)},
				&result
			) ||
			result.empty()) {
			return std::nullopt;
		}
		const auto phrase = DialogPhraseFromString(result[0].text);
		if (!phrase) {
			RecordDecisionError(
				"vangers.live.decisions.dialog_special_phrase returned an unknown phrase"
			);
			return std::nullopt;
		}
		return phrase;
	};

	decisions_.plan_emu_quant =
		[this](
			bool emu_shape, bool active_status, bool free_movement, bool roll_nonzero
		) -> std::optional<EmuQuantAction> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.emu_quant",
				{DecisionValue::Boolean(emu_shape),
					DecisionValue::Boolean(active_status),
					DecisionValue::Boolean(free_movement),
					DecisionValue::Boolean(roll_nonzero)},
				&result
			) ||
			result.empty()) {
			return std::nullopt;
		}
		const auto action = EmuQuantFromString(result[0].text);
		if (!action) {
			RecordDecisionError("vangers.live.decisions.emu_quant returned an unknown action");
			return std::nullopt;
		}
		return action;
	};

	decisions_.plan_escave_exit = [this](
									  bool has_trade_name, bool spot_found, bool escave_found
								  ) -> std::optional<ExitDestination> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.escave_exit",
				{DecisionValue::Boolean(has_trade_name),
					DecisionValue::Boolean(spot_found),
					DecisionValue::Boolean(escave_found)},
				&result
			) ||
			result.empty()) {
			return std::nullopt;
		}
		const auto destination = ExitDestinationFromString(result[0].text);
		if (!destination) {
			RecordDecisionError(
				"vangers.live.decisions.escave_exit returned an unknown destination"
			);
			return std::nullopt;
		}
		return destination;
	};

	decisions_.plan_spot_exit = [this](
									bool has_trade_name, bool spot_found, bool escave_found
								) -> std::optional<ExitDestination> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.spot_exit",
				{DecisionValue::Boolean(has_trade_name),
					DecisionValue::Boolean(spot_found),
					DecisionValue::Boolean(escave_found)},
				&result
			) ||
			result.empty()) {
			return std::nullopt;
		}
		const auto destination = ExitDestinationFromString(result[0].text);
		if (!destination) {
			RecordDecisionError("vangers.live.decisions.spot_exit returned an unknown destination");
			return std::nullopt;
		}
		return destination;
	};

	decisions_.can_shift_vanger_orders = [this](bool gamer, bool network) -> std::optional<bool> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.can_shift_vanger_orders",
				{DecisionValue::Boolean(gamer), DecisionValue::Boolean(network)},
				&result
			) ||
			result.empty()) {
			return std::nullopt;
		}
		return result[0].AsBool();
	};

	decisions_.plan_main_menu_exit = [this](bool quit) -> std::optional<MainMenuAction> {
		std::vector<DecisionValue> result;
		if (!CallLiveDecision(
				"vangers.live.decisions.main_menu", {DecisionValue::Boolean(quit)}, &result
			) ||
			result.empty()) {
			return std::nullopt;
		}
		const auto action = MainMenuActionFromString(result[0].text);
		if (!action) {
			RecordDecisionError("vangers.live.decisions.main_menu returned an unknown action");
			return std::nullopt;
		}
		return action;
	};

	core::SetGameplayDecisions(&decisions_);
	decisions_installed_ = true;
	return true;
}

namespace {

void HashModBytes(std::uint64_t *hash, const void *data, std::size_t size) {
	const auto *bytes = static_cast<const unsigned char *>(data);
	for (std::size_t index = 0; index < size; ++index) {
		*hash ^= static_cast<std::uint64_t>(bytes[index]);
		*hash *= 0x100000001b3ull;
	}
}

void HashModU64(std::uint64_t *hash, std::uint64_t value) {
	std::uint8_t bytes[8];
	for (int index = 0; index < 8; ++index) {
		bytes[index] = static_cast<std::uint8_t>((value >> (index * 8)) & 0xff);
	}
	HashModBytes(hash, bytes, sizeof(bytes));
}

void HashModText(std::uint64_t *hash, std::string_view text) {
	HashModU64(hash, static_cast<std::uint64_t>(text.size()));
	HashModBytes(hash, text.data(), text.size());
}

// Hashes the actual mod payload, not just its declaration. File names are
// relative to the mod root and sorted, so the result is stable across machines
// with different install paths.
void HashModDirectory(std::uint64_t *hash, const std::string &directory) {
	if (directory.empty()) {
		return;
	}
	std::error_code error;
	const std::filesystem::path root(directory);
	if (!std::filesystem::is_directory(root, error)) {
		HashModText(hash, "<missing-mod-directory>");
		return;
	}
	std::vector<std::string> files;
	for (std::filesystem::recursive_directory_iterator iterator(
			 root,
			 std::filesystem::directory_options::skip_permission_denied,
			 error
		 ),
		 end;
		 iterator != end;
		 iterator.increment(error)) {
		if (error) {
			error.clear();
			continue;
		}
		if (!iterator->is_regular_file(error)) {
			error.clear();
			continue;
		}
		const std::filesystem::path relative = iterator->path().lexically_relative(root);
		files.push_back(relative.generic_string());
	}
	std::sort(files.begin(), files.end());
	for (const std::string &file : files) {
		HashModText(hash, file);
		const std::filesystem::path path = root / file;
		std::error_code size_error;
		const std::uint64_t size = std::filesystem::file_size(path, size_error);
		if (size_error) {
			HashModText(hash, "<unreadable-file>");
			continue;
		}
		HashModU64(hash, size);
		std::ifstream stream(path, std::ios::binary);
		if (!stream) {
			HashModText(hash, "<unreadable-file>");
			continue;
		}
		char buffer[8192];
		while (stream) {
			stream.read(buffer, sizeof(buffer));
			const std::streamsize read = stream.gcount();
			if (read > 0) {
				HashModBytes(hash, buffer, static_cast<std::size_t>(read));
			}
		}
	}
}

} // namespace

std::vector<LiveModManifestEntry> LiveScriptSession::NetworkMods() const {
	std::vector<LiveModManifestEntry> result;
	if (!host_) {
		return result;
	}

	for (const ScriptModInfo &mod : host_->Mods()) {
		if (!mod.enabled) {
			continue;
		}
		LiveModManifestEntry entry;
		entry.name = mod.name;
		entry.version = std::to_string(mod.api_version);
		entry.flags = mod.trusted ? 1u : 0u;

		std::uint64_t hash = 0xcbf29ce484222325ull;
		HashModText(&hash, entry.name);
		HashModText(&hash, mod.entry);
		HashModText(&hash, entry.version);
		std::vector<std::string> dependencies = mod.dependencies;
		std::sort(dependencies.begin(), dependencies.end());
		for (const std::string &dependency : dependencies) {
			HashModText(&hash, dependency);
		}
		HashModDirectory(&hash, mod.directory);
		entry.hash = hash;
		result.push_back(std::move(entry));
	}

	std::sort(
		result.begin(),
		result.end(),
		[](const LiveModManifestEntry &a, const LiveModManifestEntry &b) {
			return a.name < b.name;
		}
	);
	return result;
}

bool LiveScriptSession::Initialize(std::string *error) {
	if (initialized_) {
		return true;
	}
	if (!engine_.Initialize(error)) {
		return false;
	}
	tabutask_ = std::make_unique<TabutaskHost>(engine_, &data_);
	if (!RegisterLua(error)) {
		tabutask_.reset();
		engine_.Shutdown();
		return false;
	}
	if (!data_root_.empty()) {
		data_.SetExtTypesEnabled(ext_types_enabled_);
		if (!data_.LoadDirectory(data_root_, error) || !data_.RegisterLua(engine_, error)) {
			data_.Clear();
			tabutask_.reset();
			engine_.Shutdown();
			return false;
		}
	}

	host_ = std::make_unique<ScriptHost>(engine_, scripts_root_);
	host_->SetExtTypesEnabled(ext_types_enabled_);
	if (!host_->Load("live/init.lua", error)) {
		host_.reset();
		tabutask_.reset();
		engine_.Shutdown();
		return false;
	}
	if (!LoadModules("live/modules.toml", error)) {
		modules_.clear();
		host_.reset();
		tabutask_.reset();
		engine_.Shutdown();
		return false;
	}
	std::error_code mods_ec;
	if (std::filesystem::is_directory(std::filesystem::path(scripts_root_) / "mods", mods_ec)) {
		std::string mod_error;
		if (!host_->LoadMods("mods", &mod_error)) {
			// A bad mod must not stop the game or the rest of the live session.
			mod_error_ = std::move(mod_error);
		}
	}
	mod_types_.Reset();
	mod_modes_.Clear();
	if (!host_->CompileModSchemas(&mod_types_, &mod_modes_, error)) {
		mod_types_.Reset();
		mod_modes_.Clear();
		host_.reset();
		tabutask_.reset();
		engine_.Shutdown();
		return false;
	}
	if (ext_types_enabled_ && !data_root_.empty()) {
		const std::filesystem::path mods_root = std::filesystem::path(scripts_root_) / "mods";
		std::vector<std::string> warnings;
		std::error_code mods_ec;
		if (std::filesystem::is_directory(mods_root, mods_ec)) {
			if (!data_.LoadContentPacks(mods_root.string(), &warnings, error)) {
				modules_.clear();
				host_.reset();
				tabutask_.reset();
				engine_.Shutdown();
				return false;
			}
		}
		for (const std::string &warning : warnings) {
			std::cerr << warning << '\n';
		}
		if (!data_.SealTypes(error)) {
			modules_.clear();
			host_.reset();
			tabutask_.reset();
			engine_.Shutdown();
			return false;
		}
	}
	if (data_.Types().IsSealed()) {
		auto create_runtime = [&](TypeCategory category,
								  std::unique_ptr<ScriptedObjectRuntime> *target) {
			*target = std::make_unique<ScriptedObjectRuntime>(engine_, *host_, data_, category);
			(*target)->SetNetworkSink(network_sink_);
			(*target)->SetModeIntentCallbacks(
				[this](int x, int y, int world) {
					if (mode_sink_ != nullptr) {
						mode_sink_->SetCompass(x, y, world);
					}
				},
				[this](int x, int y) {
					if (mode_sink_ != nullptr) {
						mode_sink_->SetSpawn(x, y);
					}
				}
			);
			(*target)->SetModeContext(
				game_mode_context_.active,
				game_mode_context_.host,
				game_mode_context_.world,
				game_mode_context_.station,
				game_mode_context_.tick,
				game_mode_context_.now_ms,
				game_mode_context_.map_size_x,
				game_mode_context_.map_size_y
			);
			std::string runtime_error;
			if (!(*target)->Initialize(&runtime_error)) {
				// A missing or broken behavior module must not stop the game.
				last_scripted_error_ = runtime_error;
				target->reset();
			}
		};
		create_runtime(TypeCategory::Object, &scripted_runtime_);
		create_runtime(TypeCategory::Effect, &scripted_effects_);
		create_runtime(TypeCategory::Sensor, &scripted_sensors_);
		create_runtime(TypeCategory::Engine, &scripted_engines_);
		create_runtime(TypeCategory::Bullet, &scripted_bullets_);
		create_runtime(TypeCategory::Device, &scripted_devices_);
	}
	if (!InstallDecisions()) {
		modules_.clear();
		host_.reset();
		tabutask_.reset();
		engine_.Shutdown();
		return false;
	}
	InstallTextBridge();
	hooks_ = std::make_unique<LuaGameplayHooks>(engine_);
	initialized_ = true;
	return true;
}

void LiveScriptSession::Shutdown() {
	ClearTextBridge();
	ClearDecisions();
	if (scripted_runtime_ != nullptr) {
		// mod:on_stop runs while the VM is still alive, before host lifetimes
		// are torn down.
		scripted_runtime_->Stop(nullptr);
	}
	if (host_) {
		host_.reset();
	}
	if (hooks_ != nullptr) {
		hooks_.reset();
	}
	if (tabutask_ != nullptr) {
		tabutask_.reset();
	}
	ClearGameModeHandlers();
	if (engine_.IsInitialized()) {
		engine_.Shutdown();
	}
	actors_.clear();
	commands_.clear();
	command_results_.clear();
	modules_.clear();
	decision_failures_ = 0;
	last_decision_error_.clear();
	mod_error_.clear();
	shop_ = {};
	data_.Clear();
	command_sink_ = nullptr;
	effect_sink_ = nullptr;
	audio_sink_ = nullptr;
	mode_sink_ = nullptr;
	game_mode_context_ = LiveGameModeContext{};
	mode_failures_ = 0;
	last_mode_error_.clear();
	live_mode_name_.clear();
	live_mode_started_ = false;
	live_mode_finished_reported_ = false;
	live_mode_last_now_ms_ = 0;
	mod_types_.Reset();
	mod_modes_.Clear();
	scripted_runtime_.reset();
	scripted_effects_.reset();
	scripted_sensors_.reset();
	scripted_engines_.reset();
	scripted_bullets_.reset();
	scripted_devices_.reset();
	tabutasks_.clear();
	completed_tabutasks_.clear();
	tabutask_failures_ = 0;
	last_tabutask_error_.clear();
	last_scripted_error_.clear();
	effect_requests_applied_ = 0;
	audio_requests_applied_ = 0;
	intent_requests_dropped_ = 0;
	last_intent_error_.clear();
	allowed_domains_.clear();
	command_application_enabled_ = true;
	initialized_ = false;
	tick_ = 0;
	input_events_.clear();
}

bool LiveScriptSession::IsInitialized() const noexcept {
	return initialized_;
}

ScriptedObjectRuntime *LiveScriptSession::ScriptedRuntime(TypeCategory category) noexcept {
	switch (category) {
	case TypeCategory::Object:
		return scripted_runtime_.get();
	case TypeCategory::Effect:
		return scripted_effects_.get();
	case TypeCategory::Sensor:
		return scripted_sensors_.get();
	case TypeCategory::Engine:
		return scripted_engines_.get();
	case TypeCategory::Bullet:
		return scripted_bullets_.get();
	case TypeCategory::Device:
		return scripted_devices_.get();
	default:
		return nullptr;
	}
}

bool LiveScriptSession::SetActors(std::vector<core::ActorState> actors, std::string *error) {
	std::map<std::uint32_t, core::ActorState> next;
	for (core::ActorState &actor : actors) {
		if (next.find(actor.id) != next.end()) {
			if (error != nullptr) {
				*error = "duplicate live actor id";
			}
			return false;
		}
		next.emplace(actor.id, std::move(actor));
	}
	actors_ = std::move(next);
	return true;
}

void LiveScriptSession::QueueInputKey(int scancode, std::string name, bool down, bool repeat) {
	constexpr std::size_t kMaxInputEvents = 64;
	if (input_events_.size() >= kMaxInputEvents) {
		input_events_.erase(input_events_.begin());
	}
	LiveInputEvent event;
	event.scancode = scancode;
	event.name = std::move(name);
	event.down = down;
	event.repeat = repeat;
	input_events_.push_back(std::move(event));
}

int LuaInputPending(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.input is unavailable");
	}
	lua_newtable(L);
	lua_Integer position = 1;
	for (const LiveInputEvent &event : session->PendingInput()) {
		lua_newtable(L);
		lua_pushinteger(L, event.scancode);
		lua_setfield(L, -2, "scancode");
		lua_pushlstring(L, event.name.data(), event.name.size());
		lua_setfield(L, -2, "name");
		lua_pushboolean(L, event.down ? 1 : 0);
		lua_setfield(L, -2, "down");
		lua_pushboolean(L, event.repeat ? 1 : 0);
		lua_setfield(L, -2, "is_repeat");
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaInputClear(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.input is unavailable");
	}
	session->ClearPendingInput();
	return 0;
}

int LuaInputRequest(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.input is unavailable");
	}
	const lua_Integer scancode = luaL_checkinteger(L, 1);
	if (scancode < 0 || scancode > 1024) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "invalid scancode");
		return 2;
	}
	const char *name = luaL_checkstring(L, 2);
	const bool down = lua_toboolean(L, 3) != 0;
	session->QueueInputKey(
		static_cast<int>(scancode),
		std::string(name),
		down,
		false
	);
	lua_pushboolean(L, 1);
	return 1;
}

void LiveScriptSession::QueueNetworkEvent(LiveNetworkEventKind kind, LiveNetworkEntity entity) {
	constexpr std::size_t kMaxNetworkEvents = 256;
	if (!initialized_) {
		++network_events_dropped_;
		return;
	}
	if (network_events_.size() >= kMaxNetworkEvents) {
		network_events_.erase(network_events_.begin());
		++network_events_dropped_;
	}
	QueuedNetworkEvent event;
	event.kind = kind;
	event.entity = std::move(entity);
	network_events_.push_back(std::move(event));
}

bool LiveScriptSession::QueueNetworkCreate(
	LiveNetworkCreateRequest request,
	std::string *error
) {
	constexpr std::size_t kMaxNetworkIntents = 32;
	if (network_creates_.size() >= kMaxNetworkIntents) {
		if (error != nullptr) {
			*error = "too many queued network creates";
		}
		return false;
	}
	network_creates_.push_back(std::move(request));
	return true;
}

bool LiveScriptSession::QueueNetworkUpdate(
	LiveNetworkUpdateRequest request,
	std::string *error
) {
	constexpr std::size_t kMaxNetworkIntents = 32;
	if (network_updates_.size() >= kMaxNetworkIntents) {
		if (error != nullptr) {
			*error = "too many queued network updates";
		}
		return false;
	}
	network_updates_.push_back(std::move(request));
	return true;
}

bool LiveScriptSession::QueueNetworkDelete(std::uint64_t id, std::string *error) {
	constexpr std::size_t kMaxNetworkIntents = 32;
	if (network_deletes_.size() >= kMaxNetworkIntents) {
		if (error != nullptr) {
			*error = "too many queued network deletes";
		}
		return false;
	}
	network_deletes_.push_back(id);
	return true;
}

void LiveScriptSession::QueueNetworkAction(std::string action, std::string payload) {
	constexpr std::size_t kMaxNetworkActions = 32;
	if (net_actions_.size() >= kMaxNetworkActions) {
		return;
	}
	net_actions_.push_back({std::move(action), std::move(payload)});
}

bool LiveScriptSession::Tick(std::uint64_t tick, std::string *error) {
	if (!initialized_ || hooks_ == nullptr) {
		if (error != nullptr) {
			*error = "live script session is not initialized";
		}
		return false;
	}

	if (reload_requested_) {
		reload_requested_ = false;
		if (!Reload(error)) {
			return false;
		}
	}

	tick_ = tick;
	game_mode_context_.tick = tick;
	if (game_mode_context_.now_ms == 0) {
		game_mode_context_.now_ms = now_ms_;
	}
	SetGameModeContext(game_mode_context_);
	completed_tabutasks_.clear();
	if (scripted_runtime_ != nullptr) {
		std::string scripted_error;
		if (!scripted_runtime_->FlushNetwork(&scripted_error) && !scripted_error.empty()) {
			last_scripted_error_ = std::move(scripted_error);
		}
	}
	if (!hooks_->OnTickStart(tick, error)) {
		return false;
	}
	for (const QueuedNetworkEvent &event : network_events_) {
		std::vector<EventField> fields;
		fields.push_back(
			{"id", EventFieldType::Integer, {}, static_cast<std::int64_t>(event.entity.id)}
		);
		fields.push_back({"type", EventFieldType::String, event.entity.type});
		fields.push_back(
			{"version", EventFieldType::Integer, {}, event.entity.type_version}
		);
		fields.push_back({"owner", EventFieldType::Integer, {}, event.entity.owner});
		fields.push_back({"world", EventFieldType::Integer, {}, event.entity.world});
		fields.push_back(
			{"revision", EventFieldType::Integer, {}, event.entity.revision}
		);
		const char *event_name = "entity_updated";
		if (event.kind == LiveNetworkEventKind::Created) {
			event_name = "entity_created";
		} else if (event.kind == LiveNetworkEventKind::Removed) {
			event_name = "entity_removed";
		}
		if (!engine_.Emit(event_name, tick_, fields, error)) {
			network_events_.clear();
			return false;
		}
	}
	network_events_.clear();
	for (const LiveInputEvent &input : input_events_) {
		std::vector<EventField> fields;
		fields.push_back({"scancode", EventFieldType::Integer, {}, input.scancode});
		fields.push_back({"name", EventFieldType::String, input.name});
		fields.push_back({"down", EventFieldType::Boolean, {}, 0, input.down});
		fields.push_back({"is_repeat", EventFieldType::Boolean, {}, 0, input.repeat});
		if (!engine_.Emit("input.key", tick_, fields, error)) {
			input_events_.clear();
			return false;
		}
	}
	input_events_.clear();
	TickLiveMode();
	if (!DispatchGameModeHooks(error)) {
		return false;
	}
	if (!hooks_->OnGameEvent("pre_tick", tick, error)) {
		return false;
	}
	for (const auto &actor : actors_) {
		EntityHandle handle;
		handle.index = actor.first;
		handle.generation = 1;
		if (!hooks_->OnEntityTick(handle, tick, error)) {
			return false;
		}
	}
	if (!hooks_->OnGameEvent("world.tick", tick, error) ||
		!hooks_->OnGameEvent("post_tick", tick, error)) {
		return false;
	}
	if (tabutask_ != nullptr && tabutask_->ConditionCount() > 0 && command_application_enabled_) {
		std::string tabutask_error;
		if (!tabutask_->EvaluateConditions(tabutasks_, &completed_tabutasks_, &tabutask_error)) {
			RecordTabutaskError(std::move(tabutask_error));
		}
	}
	if (scripted_runtime_ != nullptr) {
		std::string scripted_error;
		if (!scripted_runtime_->Tick(tick, &scripted_error)) {
			last_scripted_error_ = std::move(scripted_error);
		}
	}
	if (scripted_effects_ != nullptr) {
		std::string scripted_error;
		if (!scripted_effects_->Tick(tick, &scripted_error)) {
			last_scripted_error_ = std::move(scripted_error);
		}
	}
	auto tick_runtime = [&](std::unique_ptr<ScriptedObjectRuntime> &runtime) {
		if (runtime == nullptr) {
			return;
		}
		std::string scripted_error;
		if (!runtime->Tick(tick, &scripted_error)) {
			last_scripted_error_ = std::move(scripted_error);
		}
	};
	tick_runtime(scripted_sensors_);
	tick_runtime(scripted_engines_);
	tick_runtime(scripted_bullets_);
	tick_runtime(scripted_devices_);
	DrainIntents();
	DrainNetworkIntents();
	return ApplyCommands(error);
}

bool LiveScriptSession::Reload(std::string *error) {
	if (!initialized_ || !host_) {
		if (error != nullptr) {
			*error = "live script session is not initialized";
		}
		return false;
	}
	if (tabutask_ != nullptr) {
		tabutask_->Clear();
	}
	completed_tabutasks_.clear();
	network_events_.clear();
	network_creates_.clear();
	network_updates_.clear();
	network_deletes_.clear();
	ClearGameModeHandlers();
	return host_->ReloadAll(error);
}

void LiveScriptSession::SetShop(LiveShop shop) {
	shop.revision = ShopRevision(shop);
	shop_ = std::move(shop);
}

void LiveScriptSession::SetNetworkSink(LiveNetworkSink *sink) noexcept {
	network_sink_ = sink;
	net_actions_.clear();
	auto propagate = [sink](std::unique_ptr<ScriptedObjectRuntime> &runtime) {
		if (runtime != nullptr) {
			runtime->SetNetworkSink(sink);
		}
	};
	propagate(scripted_runtime_);
	propagate(scripted_effects_);
	propagate(scripted_sensors_);
	propagate(scripted_engines_);
	propagate(scripted_bullets_);
	propagate(scripted_devices_);
}

void LiveScriptSession::SetModeSink(LiveModeSink *sink) noexcept {
	mode_sink_ = sink;
	auto propagate = [this](std::unique_ptr<ScriptedObjectRuntime> &runtime) {
		if (runtime == nullptr) {
			return;
		}
		runtime->SetModeIntentCallbacks(
			[this](int x, int y, int world) {
				if (mode_sink_ != nullptr) {
					mode_sink_->SetCompass(x, y, world);
				}
			},
			[this](int x, int y) {
				if (mode_sink_ != nullptr) {
					mode_sink_->SetSpawn(x, y);
				}
			}
		);
	};
	propagate(scripted_runtime_);
	propagate(scripted_effects_);
	propagate(scripted_sensors_);
	propagate(scripted_engines_);
	propagate(scripted_bullets_);
	propagate(scripted_devices_);
}

bool LiveScriptSession::RegisterTabutaskHook(
	TabutaskEventType event,
	std::string_view work,
	std::string *error
) {
	if (!ext_types_enabled_) {
		if (error != nullptr) {
			*error = "tabutask hooks require --ext-types=on";
		}
		lua_State *L = engine_.LuaState();
		if (L != nullptr && lua_gettop(L) > 0) {
			lua_pop(L, 1);
		}
		return false;
	}
	if (tabutask_ == nullptr) {
		if (error != nullptr) {
			*error = "tabutask hooks are unavailable";
		}
		lua_State *L = engine_.LuaState();
		if (L != nullptr && lua_gettop(L) > 0) {
			lua_pop(L, 1);
		}
		return false;
	}
	return tabutask_->Register(event, work, engine_.LuaState(), error);
}

bool LiveScriptSession::RegisterTabutaskCondition(std::string_view work, std::string *error) {
	if (!ext_types_enabled_) {
		if (error != nullptr) {
			*error = "tabutask hooks require --ext-types=on";
		}
		lua_State *L = engine_.LuaState();
		if (L != nullptr && lua_gettop(L) > 0) {
			lua_pop(L, 1);
		}
		return false;
	}
	if (tabutask_ == nullptr) {
		if (error != nullptr) {
			*error = "tabutask hooks are unavailable";
		}
		lua_State *L = engine_.LuaState();
		if (L != nullptr && lua_gettop(L) > 0) {
			lua_pop(L, 1);
		}
		return false;
	}
	return tabutask_->RegisterCondition(work, engine_.LuaState(), error);
}

bool LiveScriptSession::DispatchTabutaskEvents(
	const std::vector<TabutaskEvent> &events,
	std::string *error
) {
	if (error != nullptr) {
		error->clear();
	}
	if (tabutask_ == nullptr) {
		if (error != nullptr) {
			*error = "tabutask hooks are unavailable";
		}
		return false;
	}
	std::string first_error;
	for (const TabutaskEvent &event : events) {
		std::string event_error;
		if (!tabutask_->Notify(event, &event_error) && first_error.empty()) {
			first_error = std::move(event_error);
		}
	}
	if (!first_error.empty()) {
		RecordTabutaskError(first_error);
		if (error != nullptr) {
			*error = first_error;
		}
		return false;
	}
	return true;
}

void LiveScriptSession::SetTabutasks(std::vector<TabutaskState> tasks) {
	tabutasks_ = std::move(tasks);
}

std::uint64_t LiveScriptSession::StateHash() {
	if (!initialized_) {
		return 0;
	}

	core::StateHasher hash;
	hash.AddUInt64(tick_);

	hash.AddUInt32(static_cast<std::uint32_t>(actors_.size()));
	for (const auto &entry : actors_) {
		core::HashActor(hash, entry.second);
	}

	HashLiveShop(hash, shop_);

	hash.AddUInt32(static_cast<std::uint32_t>(command_results_.size()));
	for (const LiveCommandResult &result : command_results_) {
		HashCommandResult(hash, result);
	}

	std::string state;
	std::string error;
	if (engine_.SaveState(&state, &error)) {
		hash.AddBool(true);
		hash.AddString(state);
	} else {
		hash.AddBool(false);
		hash.AddString(error);
	}

	const auto streams = engine_.RandomStreams();
	hash.AddUInt32(static_cast<std::uint32_t>(streams.size()));
	for (const auto &stream : streams) {
		hash.AddString(stream.first);
		hash.AddUInt32(stream.second);
	}
	return hash.Value();
}

bool LiveScriptSession::SaveScriptState(std::string *data, std::string *error) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "live script session is not initialized";
		}
		return false;
	}
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "live script state output is null";
		}
		return false;
	}

	std::string values;
	std::string streams;
	std::string runtime;
	std::string metadata;
	std::string shop;
	std::string scripted;
	if (!engine_.SaveState(&values, error) || !engine_.SaveRandomStreams(&streams, error) ||
		!engine_.SaveRuntimeState(&runtime, error) ||
		!engine_.SaveReplayMetadata(&metadata, error)) {
		return false;
	}
	AppendShop(shop, shop_);
	if (scripted_runtime_ != nullptr) {
		scripted = scripted_runtime_->Save();
	}

	data->clear();
	AppendU32(*data, static_cast<std::uint32_t>(values.size()));
	data->append(values);
	AppendU32(*data, static_cast<std::uint32_t>(streams.size()));
	data->append(streams);
	AppendU32(*data, static_cast<std::uint32_t>(runtime.size()));
	data->append(runtime);
	AppendU32(*data, static_cast<std::uint32_t>(metadata.size()));
	data->append(metadata);
	AppendU32(*data, static_cast<std::uint32_t>(shop.size()));
	data->append(shop);
	if (!scripted.empty()) {
		AppendU32(*data, static_cast<std::uint32_t>(scripted.size()));
		data->append(scripted);
	}
	// Newer saves also carry every scripted category. Older loaders ignore the
	// section; newer loaders accept the object-only shape.
	bool has_scripted_runtime = false;
	for (TypeCategory category : kScriptedCategories) {
		ScriptedObjectRuntime *runtime = ScriptedRuntime(category);
		if (runtime != nullptr && runtime->Objects().Count() > 0) {
			has_scripted_runtime = true;
			break;
		}
	}
	if (has_scripted_runtime) {
		std::string multi = "VSM1";
		AppendU32(multi, static_cast<std::uint32_t>(kScriptedCategoryCount));
		for (TypeCategory category : kScriptedCategories) {
			ScriptedObjectRuntime *runtime = ScriptedRuntime(category);
			const std::string state = runtime != nullptr ? runtime->Save() : std::string();
			AppendU32(multi, static_cast<std::uint32_t>(state.size()));
			multi.append(state);
		}
		data->append(multi);
	}
	// Optional physical driver state (engine phases/timers). Headless sessions
	// and sinks without physical state keep the previous save shape.
	if (physical_sink_ != nullptr) {
		std::string physical;
		if (!physical_sink_->SaveState(&physical, error)) {
			return false;
		}
		if (!physical.empty()) {
			data->append("VPH1");
			AppendU32(*data, static_cast<std::uint32_t>(physical.size()));
			data->append(physical);
		}
	}
	// Type-aware saves carry a trailing header so a later load can reject a
	// different catalog or content-pack set before applying state. Base saves
	// with --ext-types=off keep the legacy byte shape.
	if (data_.Types().IsSealed()) {
		data->append("VSH1");
		AppendU32(*data, 1);
		AppendU64(*data, data_.Types().SimHash());
		AppendU64(*data, data_.Types().ContentHash());
		const std::vector<std::string> &packs = data_.LoadedContentPacks();
		AppendU32(*data, static_cast<std::uint32_t>(packs.size()));
		for (const std::string &pack : packs) {
			AppendString(*data, pack);
		}
	}
	return true;
}

bool LiveScriptSession::LoadScriptState(std::string_view data, std::string *error) {
	last_save_warnings_.clear();
	const bool ok = LoadScriptStateImpl(data, error, save_recovery_enabled_, &last_save_warnings_);
	return ok;
}

bool LiveScriptSession::LoadScriptStateRecovering(
	std::string_view data,
	std::string *error,
	std::vector<std::string> *warnings
) {
	last_save_warnings_.clear();
	const bool ok = LoadScriptStateImpl(data, error, true, &last_save_warnings_);
	if (warnings != nullptr) {
		*warnings = last_save_warnings_;
	}
	return ok;
}

bool LiveScriptSession::LoadScriptStateImpl(
	std::string_view data,
	std::string *error,
	bool recover,
	std::vector<std::string> *warnings
) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "live script session is not initialized";
		}
		return false;
	}
	auto add_warning = [warnings](std::string message) {
		if (warnings != nullptr) {
			warnings->push_back(std::move(message));
		}
	};

	std::size_t offset = 0;
	auto parse_save_header = [&]() -> bool {
		if (data.size() - offset < 4 || data.substr(offset, 4) != "VSH1") {
			return true;
		}
		offset += 4;
		std::uint32_t version = 0;
		std::uint64_t sim_hash = 0;
		std::uint64_t content_hash = 0;
		if (!ReadU32(data, &offset, &version) || !ReadU64(data, &offset, &sim_hash) ||
			!ReadU64(data, &offset, &content_hash)) {
			if (error != nullptr) {
				*error = "live save header is truncated";
			}
			return false;
		}
		if (version != 1) {
			if (error != nullptr) {
				*error = "unsupported live save version";
			}
			return false;
		}
		std::uint32_t pack_count = 0;
		if (!ReadU32(data, &offset, &pack_count) || pack_count > 256) {
			if (error != nullptr) {
				*error = "live save header is invalid";
			}
			return false;
		}
		std::vector<std::string> packs;
		packs.reserve(pack_count);
		for (std::uint32_t index = 0; index < pack_count; ++index) {
			std::string pack;
			if (!ReadString(data, &offset, &pack)) {
				if (error != nullptr) {
					*error = "live save header is invalid";
				}
				return false;
			}
			packs.push_back(std::move(pack));
		}
		if (offset != data.size()) {
			if (error != nullptr) {
				*error = "live script state has trailing data";
			}
			return false;
		}
		if (!data_.Types().IsSealed()) {
			if (error != nullptr) {
				*error = "live save requires --ext-types=on";
			}
			return false;
		}
		if (sim_hash != data_.Types().SimHash() || content_hash != data_.Types().ContentHash()) {
			if (!recover) {
				if (error != nullptr) {
					*error = "live save type catalog mismatch";
				}
				return false;
			}
			add_warning(
				"live save type catalog differs; unknown scripted entities will be dropped"
			);
		}
		if (packs != data_.LoadedContentPacks()) {
			if (!recover) {
				if (error != nullptr) {
					*error = "live save content packs do not match";
				}
				return false;
			}
			add_warning("live save content pack list differs; loading with unknown-type recovery");
		}
		return true;
	};

	std::uint32_t values_size = 0;
	std::uint32_t streams_size = 0;
	if (!ReadU32(data, &offset, &values_size) || values_size > data.size() - offset) {
		if (error != nullptr) {
			*error = "live script state is truncated";
		}
		return false;
	}
	const std::string_view values = data.substr(offset, values_size);
	offset += values_size;
	if (!ReadU32(data, &offset, &streams_size) || streams_size > data.size() - offset) {
		if (error != nullptr) {
			*error = "live script state is truncated";
		}
		return false;
	}
	const std::string_view streams = data.substr(offset, streams_size);
	offset += streams_size;

	std::string_view runtime;
	if (offset < data.size()) {
		std::uint32_t runtime_size = 0;
		if (!ReadU32(data, &offset, &runtime_size) || runtime_size > data.size() - offset) {
			if (error != nullptr) {
				*error = "live script state is truncated";
			}
			return false;
		}
		runtime = data.substr(offset, runtime_size);
		offset += runtime_size;
	}
	std::string_view metadata;
	if (offset < data.size()) {
		std::uint32_t metadata_size = 0;
		if (!ReadU32(data, &offset, &metadata_size) || metadata_size > data.size() - offset) {
			if (error != nullptr) {
				*error = "live script state is truncated";
			}
			return false;
		}
		metadata = data.substr(offset, metadata_size);
		offset += metadata_size;
	}

	LiveShop saved_shop;
	if (offset < data.size()) {
		std::uint32_t shop_size = 0;
		if (!ReadU32(data, &offset, &shop_size) || shop_size > data.size() - offset) {
			if (error != nullptr) {
				*error = "live script state is truncated";
			}
			return false;
		}
		const std::string_view shop_data = data.substr(offset, shop_size);
		offset += shop_size;
		std::size_t shop_offset = 0;
		if (!ReadShop(shop_data, &shop_offset, &saved_shop) || shop_offset != shop_data.size()) {
			if (error != nullptr) {
				*error = "live shop state is invalid";
			}
			return false;
		}
	}
	std::string_view scripted_objects;
	if (offset < data.size() && data.substr(offset, 4) != "VSH1" &&
		data.substr(offset, 4) != "VSM1") {
		std::uint32_t scripted_size = 0;
		if (!ReadU32(data, &offset, &scripted_size) || scripted_size > data.size() - offset) {
			if (error != nullptr) {
				*error = "live script state is truncated";
			}
			return false;
		}
		scripted_objects = data.substr(offset, scripted_size);
		offset += scripted_size;
	}
	std::vector<std::string_view> multi_scripted;
	if (offset < data.size() && data.substr(offset, 4) == "VSM1") {
		offset += 4;
		std::uint32_t count = 0;
		if (!ReadU32(data, &offset, &count) || count > 16) {
			if (error != nullptr) {
				*error = "live scripted category state is invalid";
			}
			return false;
		}
		multi_scripted.reserve(count);
		for (std::uint32_t index = 0; index < count; ++index) {
			std::uint32_t size = 0;
			if (!ReadU32(data, &offset, &size) || size > data.size() - offset) {
				if (error != nullptr) {
					*error = "live scripted category state is truncated";
				}
				return false;
			}
			multi_scripted.push_back(data.substr(offset, size));
			offset += size;
		}
	}
	std::string_view physical_state;
	if (offset < data.size() && data.substr(offset, 4) == "VPH1") {
		offset += 4;
		std::uint32_t size = 0;
		if (!ReadU32(data, &offset, &size) || size > data.size() - offset) {
			if (error != nullptr) {
				*error = "live physical state is truncated";
			}
			return false;
		}
		physical_state = data.substr(offset, size);
		offset += size;
	}
	if (!parse_save_header()) {
		return false;
	}
	if (offset != data.size()) {
		if (error != nullptr) {
			*error = "live script state has trailing data";
		}
		return false;
	}

	commands_.clear();
	command_results_.clear();
	if (!engine_.LoadRandomStreams(streams, error)) {
		return false;
	}
	if (!engine_.LoadState(values, error)) {
		return false;
	}
	if (!runtime.empty() && !engine_.LoadRuntimeState(runtime, error)) {
		return false;
	}
	if (!metadata.empty()) {
		ReplayMetadata parsed;
		if (!engine_.LoadReplayMetadata(metadata, &parsed, error)) {
			return false;
		}
		if (parsed.api_version != ScriptEngine::kApiVersion) {
			if (error != nullptr) {
				*error = "live script state requires a different scripting API";
			}
			return false;
		}
	}
	shop_ = std::move(saved_shop);
	ScriptedLoadReport load_report;
	if (!scripted_objects.empty() && scripted_runtime_ != nullptr) {
		if (!scripted_runtime_->Load(scripted_objects, error, recover, &load_report)) {
			return false;
		}
	}
	for (std::size_t index = 0; index < multi_scripted.size(); ++index) {
		if (multi_scripted[index].empty() || index >= kScriptedCategoryCount) {
			continue;
		}
		ScriptedObjectRuntime *runtime = ScriptedRuntime(kScriptedCategories[index]);
		if (runtime != nullptr &&
			!runtime->Load(multi_scripted[index], error, recover, &load_report)) {
			return false;
		}
	}
	for (const std::string &warning : load_report.warnings) {
		add_warning(warning);
	}
	if (physical_sink_ != nullptr) {
		physical_sink_->Reset();
		for (TypeCategory category : kScriptedCategories) {
			ScriptedObjectRuntime *runtime = ScriptedRuntime(category);
			if (runtime == nullptr) {
				continue;
			}
			for (const ScriptedObject &object : runtime->Objects().Objects()) {
				LivePhysicalSpawn spawn;
				spawn.category = category;
				spawn.type = object.type;
				spawn.id = object.id;
				spawn.x = object.x;
				spawn.y = object.y;
				spawn.z = object.z;
				std::string physical_error;
				if (!physical_sink_->Spawn(spawn, &physical_error)) {
					add_warning(
						"physical " + std::string(TypeCategorySlug(category)) +
						" skipped: " + object.type + ": " + physical_error
					);
				}
			}
		}
		if (!physical_state.empty()) {
			std::string physical_error;
			if (!physical_sink_->LoadState(physical_state, &physical_error)) {
				if (error != nullptr) {
					*error = physical_error;
				}
				return false;
			}
		}
	}
	return true;
}

bool LiveScriptSession::SubmitLiveCommand(const LiveCommand &command, std::string *error) {
	static constexpr std::size_t kMaxPendingCommands = 64;
	static constexpr int kMaxItemCount = 100;
	static constexpr std::size_t kMaxItemNameLength = 64;

	if (!initialized_) {
		if (error != nullptr) {
			*error = "live script session is not initialized";
		}
		return false;
	}
	if (commands_.size() >= kMaxPendingCommands) {
		if (error != nullptr) {
			*error = "live command queue is full";
		}
		return false;
	}
	if (!CommandDomainAllowed(command.type)) {
		if (error != nullptr) {
			*error = "script domain is disabled: " + std::string(CommandDomain(command.type));
		}
		return false;
	}
	if (actors_.find(command.actor_id) == actors_.end() &&
		command.type != LiveCommandType::SpawnObject &&
		command.type != LiveCommandType::DespawnObject &&
		command.type != LiveCommandType::SpawnEffect &&
		command.type != LiveCommandType::DespawnEffect &&
		command.type != LiveCommandType::SpawnScripted &&
		command.type != LiveCommandType::DespawnScripted) {
		if (error != nullptr) {
			*error = "unknown live actor id";
		}
		return false;
	}
	switch (command.type) {
	case LiveCommandType::DropItem:
		if (command.item.empty() || command.item.size() > kMaxItemNameLength) {
			if (error != nullptr) {
				*error = "invalid live item name";
			}
			return false;
		}
		if (command.count <= 0 || command.count > kMaxItemCount) {
			if (error != nullptr) {
				*error = "live item count must be 1..100";
			}
			return false;
		}
		break;
	case LiveCommandType::AttachDevice:
		if (command.item.empty() || command.item.size() > kMaxItemNameLength) {
			if (error != nullptr) {
				*error = "invalid live item name";
			}
			return false;
		}
		if (command.slot < 0 || command.slot > 15) {
			if (error != nullptr) {
				*error = "device slot must be in 0..15";
			}
			return false;
		}
		break;
	case LiveCommandType::DetachDevice:
	case LiveCommandType::UseItem:
		if (command.item.empty() || command.item.size() > kMaxItemNameLength) {
			if (error != nullptr) {
				*error = "invalid live item name";
			}
			return false;
		}
		break;
	case LiveCommandType::FireWeapon:
	case LiveCommandType::ReloadWeapon:
		if (command.slot < 0 || command.slot > 15) {
			if (error != nullptr) {
				*error = "weapon slot must be in 0..15";
			}
			return false;
		}
		break;
	case LiveCommandType::SetWeaponMode:
		if (command.slot < 0 || command.slot > 15) {
			if (error != nullptr) {
				*error = "weapon slot must be in 0..15";
			}
			return false;
		}
		if (command.count < 0 || command.count > 1) {
			if (error != nullptr) {
				*error = "weapon mode must be 0 or 1";
			}
			return false;
		}
		break;
	case LiveCommandType::SetStage:
		if (command.count < 0 || command.count > 15) {
			if (error != nullptr) {
				*error = "bunch stage must be 0..15";
			}
			return false;
		}
		break;
	case LiveCommandType::SetEnergy:
	case LiveCommandType::SetOxygen:
		if (command.count < 0 || command.count > 1000000) {
			if (error != nullptr) {
				*error = "live resource value must be 0..1000000";
			}
			return false;
		}
		break;
	case LiveCommandType::Damage:
		if (command.count <= 0 || command.count > 100000000) {
			if (error != nullptr) {
				*error = "live damage must be 1..100000000";
			}
			return false;
		}
		break;
	case LiveCommandType::Move:
		if (command.x < -1000000 || command.x > 1000000 || command.y < -1000000 ||
			command.y > 1000000) {
			if (error != nullptr) {
				*error = "live move coordinates are out of range";
			}
			return false;
		}
		break;
	case LiveCommandType::SpawnObject:
	case LiveCommandType::SpawnEffect:
		if (command.target.empty() || command.target.size() > 96) {
			if (error != nullptr) {
				*error = "invalid scripted type";
			}
			return false;
		}
		if (command.x < -1000000 || command.x > 1000000 || command.y < -1000000 ||
			command.y > 1000000 || command.z < -1000000 || command.z > 1000000) {
			if (error != nullptr) {
				*error = "scripted coordinates are out of range";
			}
			return false;
		}
		break;
	case LiveCommandType::DespawnObject:
	case LiveCommandType::DespawnEffect:
		if (command.count <= 0) {
			if (error != nullptr) {
				*error = "invalid scripted id";
			}
			return false;
		}
		break;
	case LiveCommandType::SpawnScripted: {
		TypeCategory category;
		if (!ParseScriptedCategory(command.category, &category) ||
			category == TypeCategory::Object || category == TypeCategory::Effect) {
			if (error != nullptr) {
				*error = "scripted category must be sensor, engine, bullet or device";
			}
			return false;
		}
		if (command.target.empty() || command.target.size() > 96) {
			if (error != nullptr) {
				*error = "invalid scripted type";
			}
			return false;
		}
		if (command.x < -1000000 || command.x > 1000000 || command.y < -1000000 ||
			command.y > 1000000 || command.z < -1000000 || command.z > 1000000) {
			if (error != nullptr) {
				*error = "scripted coordinates are out of range";
			}
			return false;
		}
		break;
	}
	case LiveCommandType::DespawnScripted: {
		TypeCategory category;
		if (!ParseScriptedCategory(command.category, &category) ||
			category == TypeCategory::Object || category == TypeCategory::Effect) {
			if (error != nullptr) {
				*error = "scripted category must be sensor, engine, bullet or device";
			}
			return false;
		}
		if (command.count <= 0) {
			if (error != nullptr) {
				*error = "invalid scripted id";
			}
			return false;
		}
		break;
	}
	case LiveCommandType::EnterTown:
	case LiveCommandType::Travel:
	case LiveCommandType::Teleport:
	case LiveCommandType::UniverseEnterTown:
	case LiveCommandType::UniverseTravel:
		if (command.target.empty() || command.target.size() > kMaxItemNameLength) {
			if (error != nullptr) {
				*error = "invalid live destination name";
			}
			return false;
		}
		break;
	case LiveCommandType::BuyMech:
	case LiveCommandType::SellMech:
		if (command.mech.empty() || command.mech.size() > kMaxItemNameLength) {
			if (error != nullptr) {
				*error = "invalid live mech name";
			}
			return false;
		}
		break;
	case LiveCommandType::RestockMech:
		if (command.mech.empty() || command.mech.size() > kMaxItemNameLength) {
			if (error != nullptr) {
				*error = "invalid live mech name";
			}
			return false;
		}
		if (command.count <= 0 || command.count > kMaxItemCount) {
			if (error != nullptr) {
				*error = "live mech count must be 1..100";
			}
			return false;
		}
		break;
	default:
		if (command.item.empty() || command.item.size() > kMaxItemNameLength) {
			if (error != nullptr) {
				*error = "invalid live item name";
			}
			return false;
		}
		if (command.count <= 0 || command.count > kMaxItemCount) {
			if (error != nullptr) {
				*error = "live item count must be 1..100";
			}
			return false;
		}
		break;
	}
	commands_.push_back(command);
	return true;
}

bool LiveScriptSession::DrainIntents(std::string *error) {
	constexpr std::size_t kMaxEffectsPerTick = 16;
	constexpr std::size_t kMaxAudioPerTick = 8;

	const std::vector<EffectRequest> effects = engine_.EffectRequests();
	const std::vector<AudioRequest> audio = engine_.AudioRequests();
	engine_.ClearEffectRequests();
	engine_.ClearAudioRequests();

	for (std::size_t i = 0; i < effects.size(); ++i) {
		if (i >= kMaxEffectsPerTick || effect_sink_ == nullptr) {
			++intent_requests_dropped_;
			continue;
		}
		std::string intent_error;
		if (effect_sink_->Apply(effects[i], &intent_error)) {
			++effect_requests_applied_;
		} else {
			++intent_requests_dropped_;
			if (last_intent_error_.empty()) {
				last_intent_error_ = std::move(intent_error);
			}
		}
	}
	for (std::size_t i = 0; i < audio.size(); ++i) {
		if (i >= kMaxAudioPerTick || audio_sink_ == nullptr) {
			++intent_requests_dropped_;
			continue;
		}
		std::string intent_error;
		if (audio_sink_->Apply(audio[i], &intent_error)) {
			++audio_requests_applied_;
		} else {
			++intent_requests_dropped_;
			if (last_intent_error_.empty()) {
				last_intent_error_ = std::move(intent_error);
			}
		}
	}
	(void)error;
	return true;
}

void LiveScriptSession::DrainNetworkIntents() {
	if (!command_application_enabled_ || network_sink_ == nullptr) {
		network_creates_.clear();
		network_updates_.clear();
		network_deletes_.clear();
		return;
	}
	std::string error;
	for (const LiveNetworkCreateRequest &request : network_creates_) {
		error.clear();
		if (network_sink_->SubmitCreate(request, &error)) {
			++network_intents_applied_;
		} else if (last_network_error_.empty()) {
			last_network_error_ = error.empty() ? "network create rejected" : error;
		}
	}
	for (const LiveNetworkUpdateRequest &request : network_updates_) {
		error.clear();
		if (network_sink_->SubmitUpdate(request, &error)) {
			++network_intents_applied_;
		} else if (last_network_error_.empty()) {
			last_network_error_ = error.empty() ? "network update rejected" : error;
		}
	}
	for (std::uint64_t id : network_deletes_) {
		error.clear();
		if (network_sink_->SubmitDelete(id, &error)) {
			++network_intents_applied_;
		} else if (last_network_error_.empty()) {
			last_network_error_ = error.empty() ? "network delete rejected" : error;
		}
	}
	network_creates_.clear();
	network_updates_.clear();
	network_deletes_.clear();
}

bool LiveScriptSession::ApplyCommands(std::string *error) {
	command_results_.clear();
	for (const LiveCommand &command : commands_) {
		LiveCommandResult result;
		result.command = command;
		if (!command_application_enabled_) {
			result.error = "live commands are disabled in shadow mode";
		} else if (command.type == LiveCommandType::SpawnObject ||
				   command.type == LiveCommandType::DespawnObject ||
				   command.type == LiveCommandType::SpawnEffect ||
				   command.type == LiveCommandType::DespawnEffect ||
				   command.type == LiveCommandType::SpawnScripted ||
				   command.type == LiveCommandType::DespawnScripted) {
			const bool effect = command.type == LiveCommandType::SpawnEffect ||
								command.type == LiveCommandType::DespawnEffect;
			const bool generic = command.type == LiveCommandType::SpawnScripted ||
								 command.type == LiveCommandType::DespawnScripted;
			TypeCategory category = effect ? TypeCategory::Effect : TypeCategory::Object;
			if (generic) {
				ParseScriptedCategory(command.category, &category);
			}
			ScriptedObjectRuntime *runtime = ScriptedRuntime(category);
			if (runtime == nullptr) {
				result.error = generic ? "scripted runtime is unavailable"
									   : (effect ? "scripted effect runtime is unavailable"
												 : "scripted object runtime is unavailable");
			} else if (command.type == LiveCommandType::SpawnObject ||
					   command.type == LiveCommandType::SpawnEffect ||
					   command.type == LiveCommandType::SpawnScripted) {
				const char *capability = effect ? "effect.spawn" : "object.spawn";
				const TypeRecord *record = data_.Types().Find(category, command.target);
				if (record != nullptr && record->source_mod != "base" &&
					!data_.ModHasCapability(record->source_mod, capability)) {
					result.error = "mod lacks the " + std::string(capability) + " capability";
				} else {
					const std::uint32_t id = runtime->Spawn(
						command.target,
						command.target,
						command.x,
						command.y,
						command.z,
						&result.error
					);
					result.applied = id != 0;
					result.object_id = id;
					result.has_object_id = id != 0;
					if (id != 0 && effect && effect_sink_ != nullptr) {
						const EffectDefinition *definition = data_.FindEffect(command.target);
						if (definition != nullptr && definition->effect_id >= 0) {
							EffectRequest request;
							request.kind = "effect";
							request.name = command.target;
							request.effect_id = definition->effect_id;
							request.x = command.x;
							request.y = command.y;
							request.power = 1 << 15;
							std::string effect_error;
							if (!effect_sink_->Apply(request, &effect_error)) {
								runtime->Despawn(id, nullptr);
								result.applied = false;
								result.object_id = 0;
								result.has_object_id = false;
								result.error = std::move(effect_error);
							}
						}
					}
					if (id != 0 && category != TypeCategory::Effect && physical_sink_ != nullptr) {
						LivePhysicalSpawn spawn;
						spawn.category = category;
						spawn.type = record != nullptr ? record->name : command.target;
						spawn.id = id;
						spawn.x = command.x;
						spawn.y = command.y;
						spawn.z = command.z;
						std::string physical_error;
						if (!physical_sink_->Spawn(spawn, &physical_error)) {
							runtime->Despawn(id, nullptr);
							result.applied = false;
							result.object_id = 0;
							result.has_object_id = false;
							result.error = std::move(physical_error);
						}
					}
				}
			} else {
				const std::uint32_t id = static_cast<std::uint32_t>(command.count);
				std::string physical_error;
				if (category != TypeCategory::Effect && physical_sink_ != nullptr) {
					physical_sink_->Despawn(category, id, &physical_error);
				}
				result.applied = runtime->Despawn(id, &result.error);
				if (result.error.empty() && !physical_error.empty()) {
					result.error = std::move(physical_error);
				}
			}
		} else if (command_sink_ == nullptr) {
			result.error = "no live command sink is registered";
		} else {
			result.applied = command_sink_->Apply(command, &result.error);
		}
		command_results_.push_back(std::move(result));
	}
	commands_.clear();

	std::string first_error;
	auto emit = [&](std::string_view name, const std::vector<EventField> &fields) {
		std::string event_error;
		if (!engine_.Emit(name, tick_, fields, &event_error) && first_error.empty()) {
			first_error = event_error;
		}
	};

	for (const LiveCommandResult &result : command_results_) {
		std::vector<EventField> fields;
		fields.push_back({"type", EventFieldType::String, CommandTypeName(result.command.type)});
		fields.push_back({"actor_id", EventFieldType::Integer, {}, result.command.actor_id});
		fields.push_back({"item", EventFieldType::String, result.command.item});
		fields.push_back({"mech", EventFieldType::String, result.command.mech});
		fields.push_back({"count", EventFieldType::Integer, {}, result.command.count});
		fields.push_back({"x", EventFieldType::Integer, {}, result.command.x});
		fields.push_back({"y", EventFieldType::Integer, {}, result.command.y});
		fields.push_back({"z", EventFieldType::Integer, {}, result.command.z});
		fields.push_back({"slot", EventFieldType::Integer, {}, result.command.slot});
		fields.push_back({"category", EventFieldType::String, result.command.category});
		fields.push_back({"target", EventFieldType::String, result.command.target});
		fields.push_back({"applied", EventFieldType::Boolean, {}, 0, result.applied});
		if (result.has_object_id) {
			fields.push_back({"id", EventFieldType::Integer, {}, result.object_id});
		}
		fields.push_back({"error", EventFieldType::String, result.error});
		emit("command.result", fields);
		if (!result.applied) {
			emit("command.rejected", fields);
			continue;
		}

		const char *domain = nullptr;
		switch (result.command.type) {
		case LiveCommandType::Buy:
			domain = "trade.bought";
			break;
		case LiveCommandType::Sell:
			domain = "trade.sold";
			break;
		case LiveCommandType::BuyMech:
			domain = "mech.bought";
			break;
		case LiveCommandType::SellMech:
			domain = "mech.sold";
			break;
		case LiveCommandType::RestockItem:
			domain = "shop.item_restocked";
			break;
		case LiveCommandType::RestockMech:
			domain = "shop.mech_restocked";
			break;
		default:
			break;
		}
		if (domain != nullptr) {
			emit(domain, fields);
		}
	}

	if (!first_error.empty()) {
		if (error != nullptr) {
			*error = first_error;
		}
		return false;
	}
	return true;
}

bool IsSafeLuaIdentifier(const std::string &name) {
	if (name.empty() || name.size() > 64) {
		return false;
	}
	for (unsigned char character : name) {
		if (!std::isalnum(character) && character != '_') {
			return false;
		}
	}
	return true;
}

void PushLiveFieldValue(lua_State *L, const LiveNetworkField &field) {
	switch (field.type) {
	case LiveNetworkFieldType::Int:
		lua_pushinteger(L, static_cast<lua_Integer>(field.int_value));
		break;
	case LiveNetworkFieldType::Bool:
		lua_pushboolean(L, field.int_value != 0 ? 1 : 0);
		break;
	case LiveNetworkFieldType::Text:
		lua_pushlstring(L, field.text_value.data(), field.text_value.size());
		break;
	}
}

void PushNetworkEntityTable(lua_State *L, const LiveNetworkEntity &entity) {
	lua_newtable(L);
	lua_pushinteger(L, static_cast<lua_Integer>(entity.id));
	lua_setfield(L, -2, "id");
	lua_pushlstring(L, entity.type.data(), entity.type.size());
	lua_setfield(L, -2, "type");
	lua_pushinteger(L, entity.type_version);
	lua_setfield(L, -2, "version");
	lua_pushinteger(L, entity.owner);
	lua_setfield(L, -2, "owner");
	lua_pushinteger(L, entity.world);
	lua_setfield(L, -2, "world");
	lua_pushinteger(L, entity.x);
	lua_setfield(L, -2, "x");
	lua_pushinteger(L, entity.y);
	lua_setfield(L, -2, "y");
	lua_pushinteger(L, entity.radius);
	lua_setfield(L, -2, "radius");
	lua_pushinteger(L, entity.revision);
	lua_setfield(L, -2, "revision");
	lua_newtable(L);
	for (const LiveNetworkField &field : entity.state) {
		switch (field.type) {
		case LiveNetworkFieldType::Int:
			lua_pushinteger(L, static_cast<lua_Integer>(field.int_value));
			break;
		case LiveNetworkFieldType::Bool:
			lua_pushboolean(L, field.int_value != 0 ? 1 : 0);
			break;
		case LiveNetworkFieldType::Text:
			lua_pushlstring(L, field.text_value.data(), field.text_value.size());
			break;
		}
		lua_setfield(L, -2, field.name.c_str());
	}
	lua_setfield(L, -2, "state");
}

bool ReadNetworkFieldValue(lua_State *L, int index, LiveNetworkField *field, std::string *error) {
	switch (lua_type(L, index)) {
	case LUA_TBOOLEAN:
		field->type = LiveNetworkFieldType::Bool;
		field->int_value = lua_toboolean(L, index) ? 1 : 0;
		return true;
	case LUA_TNUMBER:
		if (lua_isinteger(L, index)) {
			field->type = LiveNetworkFieldType::Int;
			field->int_value = lua_tointeger(L, index);
			return true;
		}
		{
			const lua_Number number = lua_tonumber(L, index);
			if (number < static_cast<lua_Number>(std::numeric_limits<std::int64_t>::min()) ||
				number > static_cast<lua_Number>(std::numeric_limits<std::int64_t>::max()) ||
				number != static_cast<lua_Number>(static_cast<std::int64_t>(number))) {
				if (error != nullptr) {
					*error = "integer state values must fit in 64 bits";
				}
				return false;
			}
			field->type = LiveNetworkFieldType::Int;
			field->int_value = static_cast<std::int64_t>(number);
			return true;
		}
	case LUA_TSTRING: {
		std::size_t length = 0;
		const char *text = lua_tolstring(L, index, &length);
		if (length > 256) {
			if (error != nullptr) {
				*error = "text state values must be at most 256 bytes";
			}
			return false;
		}
		field->type = LiveNetworkFieldType::Text;
		field->text_value.assign(text, length);
		return true;
	}
	default:
		if (error != nullptr) {
			*error = "state values must be int, bool or text";
		}
		return false;
	}
}

bool ReadNetworkState(
	lua_State *L,
	int index,
	const char *field,
	std::vector<LiveNetworkField> *state,
	std::string *error
) {
	lua_getfield(L, index, field);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		return true;
	}
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "`state` must be a table";
		}
		return false;
	}
	const int table_index = lua_gettop(L);
	lua_pushnil(L);
	while (lua_next(L, table_index) != 0) {
		if (lua_type(L, -2) != LUA_TSTRING) {
			lua_pop(L, 2);
			lua_pop(L, 1);
			if (error != nullptr) {
				*error = "state keys must be strings";
			}
			return false;
		}
		LiveNetworkField value;
		value.name = lua_tostring(L, -2);
		if (!IsSafeLuaIdentifier(value.name)) {
			lua_pop(L, 2);
			lua_pop(L, 1);
			if (error != nullptr) {
				*error = "state field names must be identifiers";
			}
			return false;
		}
		if (!ReadNetworkFieldValue(L, -1, &value, error)) {
			lua_pop(L, 2);
			lua_pop(L, 1);
			return false;
		}
		state->push_back(std::move(value));
		if (state->size() > 64) {
			lua_pop(L, 2);
			lua_pop(L, 1);
			if (error != nullptr) {
				*error = "too many state fields";
			}
			return false;
		}
		lua_pop(L, 1);
	}
	lua_pop(L, 1);
	return true;
}

bool NetworkFieldMatches(const LiveNetworkField &actual, const LiveNetworkField &expected) {
	return actual.name == expected.name && actual.type == expected.type &&
		   actual.int_value == expected.int_value && actual.text_value == expected.text_value;
}

// Replicated records carry the canonical `mod:category/leaf` type name, while
// content packs and Lua rules usually use the short `mod:leaf` form. Accept
// both, mirroring NetworkEntityTypeSymbol on the create path.
bool NetworkEntityTypeMatches(const std::string &actual, const std::string &expected) {
	if (actual == expected) {
		return true;
	}
	const std::size_t colon = expected.find(':');
	if (colon == std::string::npos || expected.find('/', colon + 1) != std::string::npos) {
		return false;
	}
	if (actual.size() <= colon || actual.compare(0, colon + 1, expected, 0, colon + 1) != 0) {
		return false;
	}
	const std::size_t slash = actual.find('/', colon + 1);
	return slash != std::string::npos &&
		   actual.compare(slash + 1, std::string::npos, expected, colon + 1, std::string::npos) == 0;
}

const LiveNetworkField *FindNetworkField(
	const std::vector<LiveNetworkField> &state,
	const std::string &name
) {
	for (const LiveNetworkField &field : state) {
		if (field.name == name) {
			return &field;
		}
	}
	return nullptr;
}

struct LiveNetworkFilter {
	bool has_id = false;
	std::uint64_t id = 0;
	bool has_type = false;
	std::string type;
	bool has_owner = false;
	int owner = 0;
	bool has_world = false;
	int world = 0;
	bool has_role = false;
	std::string role;
	std::vector<LiveNetworkField> state;
	int limit = -1;
};

int LuaNetEntities(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	LiveNetworkFilter filter;
	if (!lua_isnoneornil(L, 1)) {
		luaL_checktype(L, 1, LUA_TTABLE);
		lua_pushnil(L);
		while (lua_next(L, 1) != 0) {
			if (lua_type(L, -2) != LUA_TSTRING) {
				lua_pop(L, 2);
				return luaL_error(L, "vangers.net.entities filter keys must be strings");
			}
			const std::string key = lua_tostring(L, -2);
			if (key == "id") {
				filter.has_id = true;
				const lua_Integer value = luaL_checkinteger(L, -1);
				if (value < 0) {
					lua_pop(L, 2);
					return luaL_error(L, "entity id must be non-negative");
				}
				filter.id = static_cast<std::uint64_t>(value);
			} else if (key == "type") {
				filter.has_type = true;
				filter.type = luaL_checkstring(L, -1);
			} else if (key == "owner") {
				filter.has_owner = true;
				filter.owner = static_cast<int>(luaL_checkinteger(L, -1));
			} else if (key == "world") {
				filter.has_world = true;
				filter.world = static_cast<int>(luaL_checkinteger(L, -1));
			} else if (key == "role") {
				filter.has_role = true;
				filter.role = luaL_checkstring(L, -1);
			} else if (key == "limit") {
				filter.limit = static_cast<int>(luaL_checkinteger(L, -1));
			} else if (key == "state") {
				luaL_checktype(L, -1, LUA_TTABLE);
				lua_pushnil(L);
				while (lua_next(L, -2) != 0) {
					if (lua_type(L, -2) != LUA_TSTRING) {
						lua_pop(L, 2);
						lua_pop(L, 2);
						return luaL_error(L, "state filter keys must be strings");
					}
					LiveNetworkField expected;
					expected.name = lua_tostring(L, -2);
					std::string error;
					if (!ReadNetworkFieldValue(L, -1, &expected, &error)) {
						lua_pop(L, 2);
						lua_pop(L, 2);
						return luaL_error(L, "%s", error.c_str());
					}
					filter.state.push_back(std::move(expected));
					lua_pop(L, 1);
				}
			} else {
				lua_pop(L, 2);
				return luaL_error(L, "unknown vangers.net.entities filter key: %s", key.c_str());
			}
			lua_pop(L, 1);
		}
	}

	lua_newtable(L);
	LiveNetworkSink *sink = session->NetworkSink();
	if (sink == nullptr) {
		return 1;
	}
	const std::vector<LiveNetworkEntity> entities = sink->Entities();
	lua_Integer position = 1;
	for (const LiveNetworkEntity &entity : entities) {
		if (filter.limit >= 0 && position > filter.limit) {
			break;
		}
		if (filter.has_id && entity.id != filter.id) {
			continue;
		}
		if (filter.has_type && !NetworkEntityTypeMatches(entity.type, filter.type)) {
			continue;
		}
		if (filter.has_owner && entity.owner != filter.owner) {
			continue;
		}
		if (filter.has_world && entity.world != filter.world) {
			continue;
		}
		if (filter.has_role) {
			const LiveNetworkField *role = FindNetworkField(entity.state, "role");
			if (role == nullptr || role->type != LiveNetworkFieldType::Text ||
				role->text_value != filter.role) {
				continue;
			}
		}
		bool matches = true;
		for (const LiveNetworkField &expected : filter.state) {
			const LiveNetworkField *actual = FindNetworkField(entity.state, expected.name);
			if (actual == nullptr || !NetworkFieldMatches(*actual, expected)) {
				matches = false;
				break;
			}
		}
		if (!matches) {
			continue;
		}
		PushNetworkEntityTable(L, entity);
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaNetGet(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0) {
		lua_pushnil(L);
		return 1;
	}
	LiveNetworkSink *sink = session->NetworkSink();
	if (sink == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	const std::vector<LiveNetworkEntity> entities = sink->Entities();
	for (const LiveNetworkEntity &entity : entities) {
		if (entity.id == static_cast<std::uint64_t>(id)) {
			PushNetworkEntityTable(L, entity);
			return 1;
		}
	}
	lua_pushnil(L);
	return 1;
}

int LuaNetCreate(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	luaL_checktype(L, 1, LUA_TTABLE);
	LiveNetworkCreateRequest request;
	lua_getfield(L, 1, "type");
	if (lua_type(L, -1) != LUA_TSTRING) {
		lua_pop(L, 1);
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "create requires a type string");
		return 2;
	}
	request.type = lua_tostring(L, -1);
	lua_pop(L, 1);
	lua_getfield(L, 1, "version");
	if (!lua_isnil(L, -1)) {
		request.type_version = static_cast<std::uint16_t>(luaL_checkinteger(L, -1));
	}
	lua_pop(L, 1);
	lua_getfield(L, 1, "world");
	if (!lua_isnil(L, -1)) {
		request.world = static_cast<int>(luaL_checkinteger(L, -1));
	}
	lua_pop(L, 1);
	lua_getfield(L, 1, "x");
	if (!lua_isnil(L, -1)) {
		request.x = static_cast<std::int32_t>(luaL_checkinteger(L, -1));
	}
	lua_pop(L, 1);
	lua_getfield(L, 1, "y");
	if (!lua_isnil(L, -1)) {
		request.y = static_cast<std::int32_t>(luaL_checkinteger(L, -1));
	}
	lua_pop(L, 1);
	lua_getfield(L, 1, "radius");
	if (!lua_isnil(L, -1)) {
		request.radius = static_cast<std::int16_t>(luaL_checkinteger(L, -1));
	}
	lua_pop(L, 1);
	std::string error;
	if (!ReadNetworkState(L, 1, "state", &request.state, &error)) {
		lua_pushboolean(L, 0);
		lua_pushlstring(L, error.data(), error.size());
		return 2;
	}
	if (session->NetworkSink() == nullptr) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "network entity channel is unavailable");
		return 2;
	}
	lua_pushboolean(L, session->QueueNetworkCreate(request, &error) ? 1 : 0);
	if (!error.empty()) {
		lua_pushlstring(L, error.data(), error.size());
		return 2;
	}
	return 1;
}

int LuaNetUpdate(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	luaL_checktype(L, 1, LUA_TTABLE);
	LiveNetworkUpdateRequest request;
	lua_getfield(L, 1, "id");
	if (lua_type(L, -1) != LUA_TNUMBER) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "update requires an entity id");
		return 2;
	}
	const lua_Integer id = lua_tointeger(L, -1);
	lua_pop(L, 1);
	if (id <= 0) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "entity id must be positive");
		return 2;
	}
	request.id = static_cast<std::uint64_t>(id);
	lua_getfield(L, 1, "revision");
	if (!lua_isnil(L, -1)) {
		request.revision = static_cast<std::uint32_t>(luaL_checkinteger(L, -1));
	}
	lua_pop(L, 1);
	lua_getfield(L, 1, "x");
	const bool has_x = !lua_isnil(L, -1);
	if (has_x) {
		request.x = static_cast<std::int32_t>(luaL_checkinteger(L, -1));
	}
	lua_pop(L, 1);
	lua_getfield(L, 1, "y");
	const bool has_y = !lua_isnil(L, -1);
	if (has_y) {
		request.y = static_cast<std::int32_t>(luaL_checkinteger(L, -1));
	}
	lua_pop(L, 1);
	if (has_x != has_y) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "update must provide both x and y");
		return 2;
	}
	request.has_position = has_x && has_y;
	lua_getfield(L, 1, "radius");
	if (!lua_isnil(L, -1)) {
		request.has_radius = true;
		request.radius = static_cast<std::int16_t>(luaL_checkinteger(L, -1));
	}
	lua_pop(L, 1);
	std::string error;
	if (!ReadNetworkState(L, 1, "state", &request.state, &error)) {
		lua_pushboolean(L, 0);
		lua_pushlstring(L, error.data(), error.size());
		return 2;
	}
	if (session->NetworkSink() == nullptr) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "network entity channel is unavailable");
		return 2;
	}
	lua_pushboolean(L, session->QueueNetworkUpdate(request, &error) ? 1 : 0);
	if (!error.empty()) {
		lua_pushlstring(L, error.data(), error.size());
		return 2;
	}
	return 1;
}

int LuaNetDelete(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id <= 0) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "entity id must be positive");
		return 2;
	}
	if (session->NetworkSink() == nullptr) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "network entity channel is unavailable");
		return 2;
	}
	std::string error;
	lua_pushboolean(
		L, session->QueueNetworkDelete(static_cast<std::uint64_t>(id), &error) ? 1 : 0
	);
	if (!error.empty()) {
		lua_pushlstring(L, error.data(), error.size());
		return 2;
	}
	return 1;
}

int LuaNetActionChat(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	std::size_t length = 0;
	const char *text = luaL_checklstring(L, 1, &length);
	if (session->NetworkSink() == nullptr) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "network entity channel is unavailable");
		return 2;
	}
	if (session->NetworkActions().size() >= 32 || length > 256) {
		lua_pushboolean(L, 0);
		lua_pushstring(L, length > 256 ? "chat is too long" : "queue_full");
		return 2;
	}
	session->QueueNetworkAction("chat", std::string(text, length));
	lua_pushboolean(L, 1);
	return 1;
}

int LuaNetActionRespawn(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	if (session->NetworkSink() == nullptr) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "network entity channel is unavailable");
		return 2;
	}
	if (session->NetworkActions().size() >= 32) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "queue_full");
		return 2;
	}
	session->QueueNetworkAction("respawn");
	lua_pushboolean(L, 1);
	return 1;
}

int LuaNetActionTeam(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	const lua_Integer team = luaL_checkinteger(L, 1);
	if (team < 0 || team > 255) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "team must be 0..255");
		return 2;
	}
	if (session->NetworkSink() == nullptr) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "network entity channel is unavailable");
		return 2;
	}
	if (session->NetworkActions().size() >= 32) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "queue_full");
		return 2;
	}
	session->QueueNetworkAction("team", std::to_string(team));
	lua_pushboolean(L, 1);
	return 1;
}

int LuaNetActionRequest(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	const char *action = luaL_checkstring(L, 1);
	std::string payload;
	if (!lua_isnoneornil(L, 2)) {
		std::size_t length = 0;
		const char *text = luaL_checklstring(L, 2, &length);
		payload.assign(text, length);
	}
	if (session->NetworkSink() == nullptr) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "network entity channel is unavailable");
		return 2;
	}
	if (session->NetworkActions().size() >= 32) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "queue_full");
		return 2;
	}
	session->QueueNetworkAction(action, std::move(payload));
	lua_pushboolean(L, 1);
	return 1;
}

int LuaNetActionsPending(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	lua_newtable(L);
	lua_Integer position = 1;
	for (const auto &entry : session->NetworkActions()) {
		lua_newtable(L);
		lua_pushlstring(L, entry.first.data(), entry.first.size());
		lua_setfield(L, -2, "action");
		lua_pushlstring(L, entry.second.data(), entry.second.size());
		lua_setfield(L, -2, "payload");
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaNetActionsClear(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.net is unavailable");
	}
	session->ClearNetworkActions();
	return 0;
}

int LuaNetStation(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr || session->NetworkSink() == nullptr) {
		lua_pushinteger(L, -1);
		return 1;
	}
	lua_pushinteger(L, session->NetworkSink()->LocalStation());
	return 1;
}

int LuaNetWorld(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr || session->NetworkSink() == nullptr) {
		lua_pushinteger(L, -1);
		return 1;
	}
	lua_pushinteger(L, session->NetworkSink()->LocalWorld());
	return 1;
}

int LuaNetMapSize(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr || session->NetworkSink() == nullptr) {
		lua_pushinteger(L, 0);
		lua_pushinteger(L, 0);
		return 2;
	}
	lua_pushinteger(L, session->NetworkSink()->MapSizeX());
	lua_pushinteger(L, session->NetworkSink()->MapSizeY());
	return 2;
}

int LiveScriptSession::LuaModeRegister(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.mode is unavailable");
	}
	const char *name = luaL_checkstring(L, 1);
	luaL_checktype(L, 2, LUA_TTABLE);
	const std::string mode_name(name);
	if (mode_name.empty() || mode_name.size() > 96) {
		return luaL_error(L, "mode name must be 1..96 bytes");
	}
	lua_pushvalue(L, 2);
	const int reference = luaL_ref(L, LUA_REGISTRYINDEX);
	const auto existing = session->game_mode_handlers_.find(mode_name);
	if (existing != session->game_mode_handlers_.end()) {
		luaL_unref(L, LUA_REGISTRYINDEX, existing->second);
		session->game_mode_handlers_[mode_name] = reference;
	} else {
		session->game_mode_handlers_.emplace(mode_name, reference);
	}
	lua_pushboolean(L, 1);
	return 1;
}

void LiveScriptSession::PushGameModeContext(lua_State *L, bool finished) {
	lua_newtable(L);
	lua_pushboolean(L, game_mode_context_.active ? 1 : 0);
	lua_setfield(L, -2, "active");
	lua_pushboolean(L, game_mode_context_.host ? 1 : 0);
	lua_setfield(L, -2, "host");
	lua_pushlstring(L, game_mode_context_.name.data(), game_mode_context_.name.size());
	lua_setfield(L, -2, "name");
	lua_pushlstring(L, game_mode_context_.kind.data(), game_mode_context_.kind.size());
	lua_setfield(L, -2, "kind");
	lua_pushinteger(L, game_mode_context_.world);
	lua_setfield(L, -2, "world");
	lua_pushlstring(
		L, game_mode_context_.world_name.data(), game_mode_context_.world_name.size()
	);
	lua_setfield(L, -2, "world_name");
	lua_pushinteger(L, game_mode_context_.map_size_x);
	lua_setfield(L, -2, "map_size_x");
	lua_pushinteger(L, game_mode_context_.map_size_y);
	lua_setfield(L, -2, "map_size_y");
	lua_pushinteger(L, game_mode_context_.station);
	lua_setfield(L, -2, "station");
	lua_pushinteger(L, static_cast<lua_Integer>(game_mode_context_.tick));
	lua_setfield(L, -2, "tick");
	lua_pushinteger(L, static_cast<lua_Integer>(game_mode_context_.now_ms));
	lua_setfield(L, -2, "now_ms");
	lua_pushlstring(
		L, game_mode_context_.role_field.data(), game_mode_context_.role_field.size()
	);
	lua_setfield(L, -2, "role_field");
	lua_pushboolean(L, finished ? 1 : 0);
	lua_setfield(L, -2, "finished");
	lua_pushlstring(
		L, game_mode_finish_reason_.data(), game_mode_finish_reason_.size()
	);
	lua_setfield(L, -2, "reason");
	lua_newtable(L);
	for (const LiveNetworkField &field : game_mode_context_.fields) {
		PushLiveFieldValue(L, field);
		lua_setfield(L, -2, field.name.c_str());
	}
	lua_setfield(L, -2, "config");
}

int LiveScriptSession::LuaModeContext(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.mode is unavailable");
	}
	session->PushGameModeContext(L, session->game_mode_finished_);
	return 1;
}

int LiveScriptSession::LuaModeConfig(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.mode is unavailable");
	}
	if (lua_isnoneornil(L, 1)) {
		lua_newtable(L);
		for (const LiveNetworkField &field : session->game_mode_context_.fields) {
			PushLiveFieldValue(L, field);
			lua_setfield(L, -2, field.name.c_str());
		}
		return 1;
	}
	const char *name = luaL_checkstring(L, 1);
	for (const LiveNetworkField &field : session->game_mode_context_.fields) {
		if (field.name == name) {
			PushLiveFieldValue(L, field);
			return 1;
		}
	}
	lua_pushnil(L);
	return 1;
}

int LiveScriptSession::LuaModeObjectType(lua_State *L) {
	(void)L;
	lua_pushnil(L);
	lua_pushliteral(L, "not_available");
	return 2;
}

int LiveScriptSession::LuaModeFinish(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.mode is unavailable");
	}
	if (!session->game_mode_context_.active ||
		session->game_mode_context_.kind != "scripted") {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "no active scripted game mode");
		return 2;
	}
	if (session->game_mode_finished_ || session->game_mode_finish_requested_) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "game mode is already finished");
		return 2;
	}
	std::string reason;
	if (!lua_isnoneornil(L, 1)) {
		const char *text = luaL_checkstring(L, 1);
		reason = text != nullptr ? text : "";
	}
	if (reason.size() > 96) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "finish reason is too long");
		return 2;
	}
	session->game_mode_finish_requested_ = true;
	session->game_mode_finish_reason_ = reason;
	if (session->mode_sink_ != nullptr) {
		session->mode_sink_->Finish(reason);
	}
	lua_pushboolean(L, 1);
	return 1;
}

int LiveScriptSession::LuaModeSetCompass(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.mode is unavailable");
	}
	if (!session->game_mode_context_.active ||
		session->game_mode_context_.kind != "scripted") {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "no active scripted game mode");
		return 2;
	}
	const lua_Integer x = luaL_checkinteger(L, 1);
	const lua_Integer y = luaL_checkinteger(L, 2);
	lua_Integer world = session->game_mode_context_.world;
	if (!lua_isnoneornil(L, 3)) {
		world = luaL_checkinteger(L, 3);
	}
	constexpr lua_Integer kMinCoordinate = std::numeric_limits<std::int32_t>::min();
	constexpr lua_Integer kMaxCoordinate = std::numeric_limits<std::int32_t>::max();
	if (x < kMinCoordinate || x > kMaxCoordinate || y < kMinCoordinate ||
		y > kMaxCoordinate || world < -1 || world > 65535) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "compass target is out of range");
		return 2;
	}
	if (session->mode_sink_ != nullptr) {
		session->mode_sink_->SetCompass(
			static_cast<int>(x), static_cast<int>(y), static_cast<int>(world)
		);
	}
	lua_pushboolean(L, 1);
	return 1;
}

int LiveScriptSession::LuaModeSetSpawn(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.mode is unavailable");
	}
	if (!session->game_mode_context_.active ||
		session->game_mode_context_.kind != "scripted") {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "no active scripted game mode");
		return 2;
	}
	const lua_Integer x = luaL_checkinteger(L, 1);
	const lua_Integer y = luaL_checkinteger(L, 2);
	constexpr lua_Integer kMinCoordinate = std::numeric_limits<std::int32_t>::min();
	constexpr lua_Integer kMaxCoordinate = std::numeric_limits<std::int32_t>::max();
	if (x < kMinCoordinate || x > kMaxCoordinate || y < kMinCoordinate ||
		y > kMaxCoordinate) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "spawn point is out of range");
		return 2;
	}
	if (session->mode_sink_ != nullptr) {
		session->mode_sink_->SetSpawn(static_cast<int>(x), static_cast<int>(y));
	}
	lua_pushboolean(L, 1);
	return 1;
}

int LiveScriptSession::LuaModeMessage(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.mode is unavailable");
	}
	if (!session->game_mode_context_.active ||
		session->game_mode_context_.kind != "scripted") {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "no active scripted game mode");
		return 2;
	}
	const char *text = luaL_checkstring(L, 1);
	const std::string message = text != nullptr ? text : "";
	if (message.empty() || message.size() > 256) {
		lua_pushboolean(L, 0);
		lua_pushliteral(L, "mode message must be 1..256 bytes");
		return 2;
	}
	if (session->mode_sink_ != nullptr) {
		session->mode_sink_->Message(message);
	}
	lua_pushboolean(L, 1);
	return 1;
}

int LiveScriptSession::LuaModeDispatch(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return 0;
	}
	const char *hook = luaL_checkstring(L, 1);
	const bool finished = lua_toboolean(L, 2) != 0;
	const auto handler = session->game_mode_handlers_.find(session->active_game_mode_name_);
	if (handler == session->game_mode_handlers_.end()) {
		return 0;
	}
	lua_rawgeti(L, LUA_REGISTRYINDEX, handler->second);
	lua_getfield(L, -1, hook);
	if (!lua_isfunction(L, -1)) {
		lua_pop(L, 2);
		return 0;
	}
	session->PushGameModeContext(L, finished);
	lua_call(L, 1, 0);
	lua_pop(L, 1);
	return 0;
}

void LiveScriptSession::RecordModeError(std::string message) {
	++mode_failures_;
	last_mode_error_ = std::move(message);
}

bool LiveScriptSession::CallGameModeHook(
	std::string_view hook,
	bool finished,
	std::string *error
) {
	if (game_mode_handlers_.find(active_game_mode_name_) == game_mode_handlers_.end()) {
		return true;
	}
	std::vector<DecisionValue> arguments;
	arguments.push_back(DecisionValue::String(std::string(hook)));
	arguments.push_back(DecisionValue::Boolean(finished));
	return engine_.CallDecision("vangers.mode.__dispatch", arguments, nullptr, error);
}

void LiveScriptSession::TickLiveMode() {
	if (scripted_runtime_ == nullptr) {
		return;
	}
	BehaviorHost &behaviors = scripted_runtime_->Behaviors();
	const std::string &name = game_mode_context_.name;
	const bool context_mode =
		game_mode_context_.active && !name.empty() && behaviors.HasMode(name);
	if (!context_mode) {
		if (live_mode_started_ && !live_mode_name_.empty() &&
			behaviors.HasMode(live_mode_name_) && !behaviors.ModeFinished(live_mode_name_)) {
			std::string finish_error;
			if (!behaviors.FinishMode(live_mode_name_, "context_lost", &finish_error)) {
				RecordModeError(finish_error);
			}
		}
		live_mode_started_ = false;
		return;
	}
	std::string mode_error;
	if (!live_mode_started_ || live_mode_name_ != name) {
		live_mode_name_ = name;
		live_mode_started_ = true;
		live_mode_finished_reported_ = false;
		live_mode_last_now_ms_ = game_mode_context_.now_ms;
		if (!behaviors.StartMode(name, &mode_error)) {
			live_mode_started_ = false;
			RecordModeError(mode_error);
			return;
		}
		if (game_mode_context_.host) {
			if (!behaviors.HostStartMode(name, &mode_error)) {
				RecordModeError(mode_error);
			}
		}
	}
	int dt_ms = 16;
	const std::int64_t now = game_mode_context_.now_ms;
	if (now > live_mode_last_now_ms_ && now - live_mode_last_now_ms_ <= 1000) {
		dt_ms = static_cast<int>(now - live_mode_last_now_ms_);
	}
	live_mode_last_now_ms_ = now;
	if (!behaviors.TickMode(name, dt_ms, &mode_error)) {
		RecordModeError(mode_error);
		return;
	}
	if (behaviors.ModeFinished(name) && !live_mode_finished_reported_) {
		live_mode_finished_reported_ = true;
		if (mode_sink_ != nullptr) {
			mode_sink_->Finish(behaviors.ModeFinishReason(name));
		}
	}
}

bool LiveScriptSession::DispatchGameModeHooks(std::string *error) {
	(void)error;
	if (game_mode_context_.active && scripted_runtime_ != nullptr &&
		scripted_runtime_->Behaviors().HasMode(game_mode_context_.name)) {
		// Schema 2 modes own their hooks in LiveBehaviorHost; do not also report
		// a missing legacy vangers.mode handler.
		return true;
	}
	if (game_mode_context_.active && game_mode_context_.kind != "scripted") {
		// Built-in C++ drivers keep their own runtime; Lua mode hooks are only
		// for the scripted kind.
		active_game_mode_name_.clear();
		game_mode_started_ = false;
		game_mode_host_ = false;
		game_mode_finished_ = false;
		game_mode_finish_requested_ = false;
		game_mode_finish_reason_.clear();
		return true;
	}
	if (!game_mode_context_.active) {
		active_game_mode_name_.clear();
		game_mode_started_ = false;
		game_mode_host_ = false;
		game_mode_finished_ = false;
		game_mode_finish_requested_ = false;
		game_mode_finish_reason_.clear();
		return true;
	}
	if (game_mode_context_.name != active_game_mode_name_) {
		active_game_mode_name_ = game_mode_context_.name;
		game_mode_started_ = false;
		game_mode_host_ = false;
		game_mode_finished_ = false;
		game_mode_finish_requested_ = false;
		game_mode_finish_reason_.clear();
	}
	if (game_mode_handlers_.find(active_game_mode_name_) == game_mode_handlers_.end()) {
		if (!game_mode_started_) {
			game_mode_started_ = true;
			RecordModeError(
				"scripted mode has no Lua handler: " + active_game_mode_name_
			);
		}
		return true;
	}

	auto invoke = [&](const char *hook, bool finished) {
		std::string hook_error;
		if (!CallGameModeHook(hook, finished, &hook_error)) {
			RecordModeError(std::string(hook) + ": " + hook_error);
		}
	};
	if (!game_mode_started_) {
		game_mode_started_ = true;
		invoke("on_start", false);
	}
	if (game_mode_context_.host && !game_mode_host_) {
		game_mode_host_ = true;
		invoke("on_host_start", false);
	} else if (!game_mode_context_.host) {
		game_mode_host_ = false;
	}
	if (!game_mode_finished_ && game_mode_finish_requested_) {
		game_mode_finished_ = true;
		invoke("on_finish", true);
	}
	if (!game_mode_finished_) {
		invoke("on_tick", false);
	}
	if (!game_mode_finished_ && game_mode_finish_requested_) {
		game_mode_finished_ = true;
		invoke("on_finish", true);
	}
	return true;
}

void LiveScriptSession::ClearGameModeHandlers() {
	lua_State *L = engine_.LuaState();
	if (L != nullptr) {
		for (const auto &entry : game_mode_handlers_) {
			luaL_unref(L, LUA_REGISTRYINDEX, entry.second);
		}
	}
	game_mode_handlers_.clear();
	active_game_mode_name_.clear();
	game_mode_started_ = false;
	game_mode_host_ = false;
	game_mode_finished_ = false;
	game_mode_finish_requested_ = false;
	game_mode_finish_reason_.clear();
}

void LiveScriptSession::SetGameModeContext(LiveGameModeContext context) {
	game_mode_context_ = std::move(context);
	auto propagate = [this](std::unique_ptr<ScriptedObjectRuntime> &runtime) {
		if (runtime == nullptr) {
			return;
		}
		runtime->SetModeContext(
			game_mode_context_.active,
			game_mode_context_.host,
			game_mode_context_.world,
			game_mode_context_.station,
			game_mode_context_.tick,
			game_mode_context_.now_ms,
			game_mode_context_.map_size_x,
			game_mode_context_.map_size_y
		);
	};
	propagate(scripted_runtime_);
	propagate(scripted_effects_);
	propagate(scripted_sensors_);
	propagate(scripted_engines_);
	propagate(scripted_bullets_);
	propagate(scripted_devices_);
}

bool LiveScriptSession::RegisterLua(std::string *error) {
	lua_State *L = engine_.LuaState();
	if (L == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}

	lua_getglobal(L, "vangers");
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "vangers host table is missing";
		}
		return false;
	}
	const int vangers_index = lua_gettop(L);

	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameGet, 1);
	lua_setfield(L, -2, "get");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameActors, 1);
	lua_setfield(L, -2, "actors");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameList, 1);
	lua_setfield(L, -2, "list");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameList, 1);
	lua_setfield(L, -2, "list_actors");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameListPlayers, 1);
	lua_setfield(L, -2, "list_players");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameFind, 1);
	lua_setfield(L, -2, "find");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGamePlayer, 1);
	lua_setfield(L, -2, "player");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGamePlayer, 1);
	lua_setfield(L, -2, "local_player");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameNeighbors, 1);
	lua_setfield(L, -2, "neighbors");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameTick, 1);
	lua_setfield(L, -2, "tick");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameNowMs, 1);
	lua_setfield(L, -2, "now_ms");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameNowMs, 1);
	lua_setfield(L, -2, "time_ms");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameReload, 1);
	lua_setfield(L, -2, "reload");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameStateHash, 1);
	lua_setfield(L, -2, "state_hash");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameShop, 1);
	lua_setfield(L, -2, "shop");

	lua_newtable(L);
	auto set_world_command = [&](const char *name, lua_CFunction function) {
		lua_pushlightuserdata(L, this);
		lua_pushcclosure(L, function, 1);
		lua_setfield(L, -2, name);
	};
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandAddItem, 1);
	lua_setfield(L, -2, "add_item");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandRemoveItem, 1);
	lua_setfield(L, -2, "remove_item");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandDropItem, 1);
	lua_setfield(L, -2, "drop_item");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandAttachDevice, 1);
	lua_setfield(L, -2, "attach_device");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandDetachDevice, 1);
	lua_setfield(L, -2, "detach_device");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandUseItem, 1);
	lua_setfield(L, -2, "use_item");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandFireWeapon, 1);
	lua_setfield(L, -2, "fire_weapon");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandReloadWeapon, 1);
	lua_setfield(L, -2, "reload_weapon");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandSetWeaponMode, 1);
	lua_setfield(L, -2, "set_weapon_mode");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandBuy, 1);
	lua_setfield(L, -2, "buy");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandSell, 1);
	lua_setfield(L, -2, "sell");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandRestockItem, 1);
	lua_setfield(L, -2, "restock_item");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandAssortItem, 1);
	lua_setfield(L, -2, "assort_item");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandRestockMech, 1);
	lua_setfield(L, -2, "restock_mech");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandBuyMech, 1);
	lua_setfield(L, -2, "buy_mech");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandSellMech, 1);
	lua_setfield(L, -2, "sell_mech");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandSetStage, 1);
	lua_setfield(L, -2, "set_stage");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandSetEnergy, 1);
	lua_setfield(L, -2, "set_energy");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandSetOxygen, 1);
	lua_setfield(L, -2, "set_oxygen");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandDamage, 1);
	lua_setfield(L, -2, "damage");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandMove, 1);
	lua_setfield(L, -2, "move");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandSpawn, 1);
	lua_setfield(L, -2, "spawn_object");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandDespawn, 1);
	lua_setfield(L, -2, "despawn_object");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandSpawnEffect, 1);
	lua_setfield(L, -2, "spawn_effect");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandDespawnEffect, 1);
	lua_setfield(L, -2, "despawn_effect");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandSpawnScripted, 1);
	lua_setfield(L, -2, "spawn_scripted");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandDespawnScripted, 1);
	lua_setfield(L, -2, "despawn_scripted");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandEnterTown, 1);
	lua_setfield(L, -2, "enter_town");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandTravel, 1);
	lua_setfield(L, -2, "travel");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandTeleport, 1);
	lua_setfield(L, -2, "teleport");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandUniverseEnterTown, 1);
	lua_setfield(L, -2, "universe_enter_town");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandUniverseTravel, 1);
	lua_setfield(L, -2, "universe_travel");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandResults, 1);
	lua_setfield(L, -2, "results");

	lua_newtable(L);
	set_world_command("add", LuaGameCommandAddItem);
	set_world_command("remove", LuaGameCommandRemoveItem);
	set_world_command("drop", LuaGameCommandDropItem);
	set_world_command("attach", LuaGameCommandAttachDevice);
	set_world_command("detach", LuaGameCommandDetachDevice);
	set_world_command("use", LuaGameCommandUseItem);
	lua_setfield(L, -2, "inventory");

	lua_newtable(L);
	set_world_command("buy", LuaGameCommandBuy);
	set_world_command("sell", LuaGameCommandSell);
	set_world_command("restock_item", LuaGameCommandRestockItem);
	set_world_command("assort_item", LuaGameCommandAssortItem);
	set_world_command("restock_mech", LuaGameCommandRestockMech);
	set_world_command("buy_mech", LuaGameCommandBuyMech);
	set_world_command("sell_mech", LuaGameCommandSellMech);
	set_world_command("get_results", LuaGameCommandResults);
	lua_setfield(L, -2, "trade");

	lua_newtable(L);
	set_world_command("damage", LuaGameCommandDamage);
	lua_setfield(L, -2, "combat");

	lua_newtable(L);
	set_world_command("object", LuaGameCommandSpawn);
	set_world_command("effect", LuaGameCommandSpawnEffect);
	set_world_command("scripted", LuaGameCommandSpawnScripted);
	lua_setfield(L, -2, "spawn");

	lua_newtable(L);
	set_world_command("enter_town", LuaGameCommandEnterTown);
	set_world_command("travel", LuaGameCommandTravel);
	set_world_command("teleport", LuaGameCommandTeleport);
	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameCommandTravelCall, 1);
	lua_setfield(L, -2, "__call");
	lua_setmetatable(L, -2);
	lua_setfield(L, -2, "travel");

	set_world_command("get_results", LuaGameCommandResults);
	lua_setfield(L, -2, "command");

	lua_pushvalue(L, -1);
	lua_setfield(L, vangers_index, "world");
	lua_pushvalue(L, -1);
	lua_setfield(L, vangers_index, "sim");
	lua_setfield(L, vangers_index, "game");

	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetEntities, 1);
	lua_setfield(L, -2, "entities");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetGet, 1);
	lua_setfield(L, -2, "get");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetCreate, 1);
	lua_setfield(L, -2, "create");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetUpdate, 1);
	lua_setfield(L, -2, "update");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetDelete, 1);
	lua_setfield(L, -2, "delete");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetStation, 1);
	lua_setfield(L, -2, "station");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetWorld, 1);
	lua_setfield(L, -2, "world");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetMapSize, 1);
	lua_setfield(L, -2, "map_size");

	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetEntities, 1);
	lua_setfield(L, -2, "entities");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetGet, 1);
	lua_setfield(L, -2, "get");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetCreate, 1);
	lua_setfield(L, -2, "create");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetUpdate, 1);
	lua_setfield(L, -2, "update");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetDelete, 1);
	lua_setfield(L, -2, "delete");
	lua_setfield(L, -2, "objects");

	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetActionChat, 1);
	lua_setfield(L, -2, "chat");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetActionRespawn, 1);
	lua_setfield(L, -2, "respawn");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetActionTeam, 1);
	lua_setfield(L, -2, "team");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetActionRequest, 1);
	lua_setfield(L, -2, "request");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetActionsPending, 1);
	lua_setfield(L, -2, "pending");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaNetActionsClear, 1);
	lua_setfield(L, -2, "clear");
	lua_setfield(L, -2, "actions");
	lua_setfield(L, -2, "net");

	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaWorldsList, 1);
	lua_setfield(L, -2, "list");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaWorldsPassages, 1);
	lua_setfield(L, -2, "passages");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaWorldsRoute, 1);
	lua_setfield(L, -2, "route");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaWorldsMainTown, 1);
	lua_setfield(L, -2, "main_town");
	lua_setfield(L, -2, "worlds");

	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaTabutaskOn, 1);
	lua_setfield(L, -2, "on");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaTabutaskCondition, 1);
	lua_setfield(L, -2, "condition");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaTabutaskActive, 1);
	lua_setfield(L, -2, "active");
	lua_setfield(L, -2, "tabutask");

	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaInputPending, 1);
	lua_setfield(L, -2, "pending");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaInputClear, 1);
	lua_setfield(L, -2, "clear");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaInputRequest, 1);
	lua_setfield(L, -2, "request");
	lua_newtable(L);
	lua_setfield(L, -2, "actions");
	lua_pushvalue(L, -1);
	lua_setfield(L, vangers_index, "player");
	lua_setfield(L, vangers_index, "input");

	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeRegister, 1);
	lua_setfield(L, -2, "register");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeContext, 1);
	lua_setfield(L, -2, "context");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeConfig, 1);
	lua_setfield(L, -2, "config");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeConfig, 1);
	lua_setfield(L, -2, "setting");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeObjectType, 1);
	lua_setfield(L, -2, "object_type");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeFinish, 1);
	lua_setfield(L, -2, "finish");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeSetCompass, 1);
	lua_setfield(L, -2, "set_compass");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeSetSpawn, 1);
	lua_setfield(L, -2, "set_spawn");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeMessage, 1);
	lua_setfield(L, -2, "message");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeMessage, 1);
	lua_setfield(L, -2, "show_message");
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LiveScriptSession::LuaModeDispatch, 1);
	lua_setfield(L, -2, "__dispatch");
	lua_pushvalue(L, -1);
	lua_setfield(L, vangers_index, "multiplayer_mode");
	lua_setfield(L, vangers_index, "mode");

	lua_pop(L, 1); // vangers
	return true;
}

} // namespace vangers::script
