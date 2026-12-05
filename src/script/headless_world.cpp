#include "headless_world.h"

#include "script_engine.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <utility>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

bool ReadHandle(lua_State *L, HeadlessWorld &world, int index_argument, EntityHandle *handle) {
	const lua_Integer index = luaL_checkinteger(L, index_argument);
	const lua_Integer generation = luaL_checkinteger(L, index_argument + 1);
	if (index < 0 || generation < 0) {
		return false;
	}

	handle->index = static_cast<std::uint32_t>(index);
	handle->generation = static_cast<std::uint32_t>(generation);
	return world.Alive(*handle);
}

void PushEntityTable(lua_State *L, const HeadlessEntity &entity) {
	lua_newtable(L);
	lua_pushinteger(L, static_cast<lua_Integer>(entity.handle.index));
	lua_setfield(L, -2, "index");
	lua_pushinteger(L, static_cast<lua_Integer>(entity.handle.generation));
	lua_setfield(L, -2, "generation");
	lua_pushlstring(L, entity.name.data(), entity.name.size());
	lua_setfield(L, -2, "name");
	lua_pushlstring(L, entity.kind.data(), entity.kind.size());
	lua_setfield(L, -2, "kind");
	lua_pushinteger(L, entity.x);
	lua_setfield(L, -2, "x");
	lua_pushinteger(L, entity.y);
	lua_setfield(L, -2, "y");
	lua_pushinteger(L, entity.armor);
	lua_setfield(L, -2, "armor");
	lua_pushinteger(L, entity.credits);
	lua_setfield(L, -2, "credits");

	lua_newtable(L);
	for (const auto &entry : entity.inventory) {
		lua_pushinteger(L, entry.second);
		lua_setfield(L, -2, entry.first.c_str());
	}
	lua_setfield(L, -2, "inventory");
}

HeadlessWorld *WorldFromUpvalue(lua_State *L) {
	return static_cast<HeadlessWorld *>(lua_touserdata(L, lua_upvalueindex(1)));
}

int LuaSimGet(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}
	EntityHandle handle;
	if (!ReadHandle(L, *world, 1, &handle) || world->Get(handle) == nullptr) {
		lua_pushnil(L);
		return 1;
	}
	PushEntityTable(L, *world->Get(handle));
	return 1;
}

int LuaSimEntities(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	lua_newtable(L);
	lua_Integer position = 1;
	for (EntityHandle handle : world->Handles()) {
		const HeadlessEntity *entity = world->Get(handle);
		if (entity == nullptr) {
			continue;
		}
		PushEntityTable(L, *entity);
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaSimMove(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::Move;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.x = static_cast<int>(luaL_checkinteger(L, 3));
	command.y = static_cast<int>(luaL_checkinteger(L, 4));
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

int LuaSimDamage(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::Damage;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.amount = static_cast<int>(luaL_checkinteger(L, 3));
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

int LuaSimAddItem(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::AddItem;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.item = luaL_checkstring(L, 3);
	command.count = static_cast<int>(luaL_checkinteger(L, 4));
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

int LuaSimBuy(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::Buy;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.town = luaL_checkstring(L, 3);
	command.item = luaL_checkstring(L, 4);
	command.count = static_cast<int>(luaL_checkinteger(L, 5));
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace

HeadlessWorld::HeadlessWorld(GameData &data): data_(data) {}

EntityHandle
HeadlessWorld::Spawn(std::string name, std::string kind, int x, int y, int armor, int credits) {
	const EntityHandle handle = registry_.Create();
	HeadlessEntity entity;
	entity.handle = handle;
	entity.name = std::move(name);
	entity.kind = std::move(kind);
	entity.x = x;
	entity.y = y;
	entity.armor = armor;
	entity.credits = credits;

	entities_[handle.index] = std::move(entity);
	order_.push_back(handle);
	return handle;
}

bool HeadlessWorld::Alive(EntityHandle handle) const {
	return registry_.Alive(handle) && entities_.find(handle.index) != entities_.end();
}

const HeadlessEntity *HeadlessWorld::Get(EntityHandle handle) const {
	if (!Alive(handle)) {
		return nullptr;
	}
	const auto found = entities_.find(handle.index);
	if (found == entities_.end() || found->second.handle != handle) {
		return nullptr;
	}
	return &found->second;
}

bool HeadlessWorld::Submit(const HeadlessCommand &command, std::string *error) {
	(void)error;
	commands_.Push(command);
	return true;
}

bool HeadlessWorld::Apply(std::string *error) {
	const std::vector<HeadlessCommand> commands = commands_.Take();
	for (const HeadlessCommand &command : commands) {
		HeadlessEntity *entity = nullptr;
		const auto found = entities_.find(command.entity.index);
		if (found != entities_.end() && found->second.handle == command.entity &&
			registry_.Alive(command.entity)) {
			entity = &found->second;
		}
		if (entity == nullptr) {
			if (error != nullptr) {
				*error = "headless command targets a stale entity";
			}
			return false;
		}

		switch (command.type) {
		case HeadlessCommandType::Move:
			entity->x = command.x;
			entity->y = command.y;
			break;
		case HeadlessCommandType::Damage:
			if (command.amount < 0) {
				if (error != nullptr) {
					*error = "negative damage";
				}
				return false;
			}
			entity->armor = std::max(0, entity->armor - command.amount);
			break;
		case HeadlessCommandType::AddItem:
			if (command.item.empty() || command.count <= 0) {
				if (error != nullptr) {
					*error = "invalid item command";
				}
				return false;
			}
			entity->inventory[command.item] += command.count;
			break;
		case HeadlessCommandType::Buy: {
			if (command.item.empty() || command.count <= 0) {
				if (error != nullptr) {
					*error = "invalid buy command";
				}
				return false;
			}
			const PriceDefinition *price = data_.FindPrice(command.town, command.item);
			if (price == nullptr) {
				if (error != nullptr) {
					*error = "unknown town/item price";
				}
				return false;
			}
			const long long total =
				static_cast<long long>(price->buy) * static_cast<long long>(command.count);
			if (entity->credits < total) {
				if (error != nullptr) {
					*error = "insufficient credits";
				}
				return false;
			}
			entity->credits -= static_cast<int>(total);
			entity->inventory[command.item] += command.count;
			break;
		}
		}
	}
	return true;
}

bool HeadlessWorld::Tick(GameplayHooks &hooks, std::uint64_t tick, std::string *error) {
	for (EntityHandle handle : order_) {
		if (!Alive(handle)) {
			continue;
		}
		if (!hooks.OnEntityTick(handle, tick, error)) {
			return false;
		}
	}
	if (!hooks.OnGameEvent("world.tick", tick, error)) {
		return false;
	}
	return Apply(error);
}

bool HeadlessWorld::Save(std::string *data, std::string *error) const {
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "save buffer is null";
		}
		return false;
	}

	std::vector<const HeadlessEntity *> entities;
	for (EntityHandle handle : order_) {
		if (const HeadlessEntity *entity = Get(handle)) {
			entities.push_back(entity);
		}
	}

	std::ostringstream output;
	output << "VANGERS_HEADLESS 1\n";
	output << entities.size() << '\n';
	for (const HeadlessEntity *entity : entities) {
		output << entity->handle.index << ' ' << entity->handle.generation << ' '
			   << std::quoted(entity->name) << ' ' << std::quoted(entity->kind) << ' ' << entity->x
			   << ' ' << entity->y << ' ' << entity->armor << ' ' << entity->credits << ' '
			   << entity->inventory.size() << '\n';
		for (const auto &entry : entity->inventory) {
			output << std::quoted(entry.first) << ' ' << entry.second << ' ';
		}
		output << '\n';
	}

	*data = output.str();
	return true;
}

bool HeadlessWorld::Load(std::string_view data, std::string *error) {
	std::istringstream input{std::string(data)};
	std::string signature;
	int version = 0;
	if (!(input >> signature >> version) || signature != "VANGERS_HEADLESS" || version != 1) {
		if (error != nullptr) {
			*error = "bad headless save header";
		}
		return false;
	}

	std::size_t count = 0;
	if (!(input >> count)) {
		if (error != nullptr) {
			*error = "bad headless entity count";
		}
		return false;
	}

	registry_.Clear();
	entities_.clear();
	order_.clear();
	commands_.Clear();

	for (std::size_t i = 0; i < count; ++i) {
		std::uint32_t index = 0;
		std::uint32_t generation = 0;
		HeadlessEntity entity;
		std::size_t inventory_count = 0;
		if (!(input >> index >> generation >> std::quoted(entity.name) >>
				std::quoted(entity.kind) >> entity.x >> entity.y >> entity.armor >>
				entity.credits >> inventory_count)) {
			if (error != nullptr) {
				*error = "truncated headless entity";
			}
			return false;
		}

		entity.handle.index = index;
		entity.handle.generation = generation;
		if (!registry_.Restore(entity.handle)) {
			if (error != nullptr) {
				*error = "duplicate headless entity handle";
			}
			return false;
		}

		for (std::size_t j = 0; j < inventory_count; ++j) {
			std::string item;
			int quantity = 0;
			if (!(input >> std::quoted(item) >> quantity)) {
				if (error != nullptr) {
					*error = "truncated headless inventory";
				}
				return false;
			}
			entity.inventory[item] = quantity;
		}

		entities_[index] = std::move(entity);
		order_.push_back(entities_[index].handle);
	}
	return true;
}

bool HeadlessWorld::RegisterLua(ScriptEngine &engine, std::string *error) {
	lua_State *L = engine.LuaState();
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

	lua_newtable(L);

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimGet, 1);
	lua_setfield(L, -2, "get");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimEntities, 1);
	lua_setfield(L, -2, "entities");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimMove, 1);
	lua_setfield(L, -2, "move");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimDamage, 1);
	lua_setfield(L, -2, "damage");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimAddItem, 1);
	lua_setfield(L, -2, "add_item");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimBuy, 1);
	lua_setfield(L, -2, "buy");

	lua_setfield(L, -2, "sim");
	lua_pop(L, 1); // vangers
	return true;
}

} // namespace vangers::script
