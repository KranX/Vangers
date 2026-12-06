#include "headless_world.h"

#include "core/trade_rules.h"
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

std::uint32_t Fnv1a(std::string_view text, std::uint32_t hash) {
	for (char character : text) {
		hash ^= static_cast<unsigned char>(character);
		hash *= 16777619u;
	}
	return hash;
}

// Headless-only stand-in for the legacy RND(3)/RND(2) shop price word. The
// live game keeps generating words at runtime; this makes headless replays
// deterministic while still exercising the real coefficient table.
int StableTradePriceWord(std::string_view town, std::string_view item) {
	std::uint32_t hash = 2166136261u;
	hash = Fnv1a(town, hash);
	hash = Fnv1a("/", hash);
	hash = Fnv1a(item, hash);
	const int high = static_cast<int>(hash % 3);
	const int low = static_cast<int>((hash >> 8) & 1u);
	return core::MakePriceWord(high, low);
}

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
	lua_pushlstring(L, entity.town.data(), entity.town.size());
	lua_setfield(L, -2, "town");
	lua_pushinteger(L, entity.x);
	lua_setfield(L, -2, "x");
	lua_pushinteger(L, entity.y);
	lua_setfield(L, -2, "y");
	lua_pushinteger(L, entity.armor);
	lua_setfield(L, -2, "armor");
	lua_pushinteger(L, entity.credits);
	lua_setfield(L, -2, "credits");

	lua_newtable(L);
	for (const auto &entry : entity.inventory.Items()) {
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

int LuaSimSell(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::Sell;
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

int LuaSimEnterTown(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::EnterTown;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.town = luaL_checkstring(L, 3);
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

int LuaSimSetStage(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::SetBunchStage;
	command.town = luaL_checkstring(L, 1);
	command.amount = static_cast<int>(luaL_checkinteger(L, 2));
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

int LuaSimStock(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	const std::string town = luaL_checkstring(L, 1);
	const std::string item = luaL_checkstring(L, 2);
	const core::Shop *shop = world->FindShop(town);
	const core::ShopItem *shop_item = shop != nullptr ? shop->FindItem(item) : nullptr;
	lua_pushinteger(L, shop_item != nullptr ? shop_item->stock : -1);
	return 1;
}

} // namespace

HeadlessWorld::HeadlessWorld(GameData &data): data_(data) {
	std::string error;
	if (!BuildShops(&error)) {
		// GameData has already validated the files; an invalid price entry is a
		// programming/data error and leaves the shop registry empty.
		shops_.clear();
	}
}

bool HeadlessWorld::BuildShops(std::string *error) {
	shops_.clear();

	auto ensure_shop = [this](const std::string &name) -> core::Shop & {
		auto found = shops_.find(name);
		if (found == shops_.end()) {
			found = shops_.emplace(name, core::Shop(name)).first;
		}
		return found->second;
	};

	for (const auto &town : data_.Prices()) {
		core::Shop &shop = ensure_shop(town.first);
		for (const auto &entry : town.second) {
			int stock = 1;
			if (const ItemDefinition *item = data_.FindItem(entry.first)) {
				// item.prm count is the legacy world supply; negative values mark
				// special/unique items. The extracted shop needs an explicit,
				// finite stock, so seed it with at least one unit.
				stock = item->count > 0 ? item->count : 1;
			}

			std::string item_error;
			if (!shop.AddItem(
					entry.first,
					core::ShopPrice{entry.second.buy, entry.second.sell},
					stock,
					-1,
					&item_error
				)) {
				if (error != nullptr) {
					*error = town.first + ": " + item_error;
				}
				return false;
			}
		}
	}

	// Towns without a price list still need a shop entry so scripts can enter
	// them and receive a precise "unknown item" error.
	for (const TownDefinition &town : data_.Towns()) {
		ensure_shop(town.name);
	}

	// Legacy uvsItem::GetCoef() walks escaves and then spots, returning the
	// first town that trades the item. Reproduce that order for every shop.
	for (const TownDefinition &town : data_.Towns()) {
		for (const TradeDefinition &trade : town.trades) {
			const int price_word = StableTradePriceWord(town.name, trade.item);
			for (auto &shop_entry : shops_) {
				const core::ShopItem *item = shop_entry.second.FindItem(trade.item);
				if (item == nullptr || item->trade_price_word >= 0) {
					continue;
				}
				if (!shop_entry.second.SetTradePriceWord(trade.item, price_word, error)) {
					return false;
				}
			}
		}
	}

	// Pgood: a town pays double base for goods that another town delivers here.
	for (const TownDefinition &town : data_.Towns()) {
		const auto shop = shops_.find(town.name);
		if (shop == shops_.end()) {
			continue;
		}
		for (const std::string &item : town.demands) {
			if (shop->second.FindItem(item) != nullptr &&
				!shop->second.SetDemanded(item, true, error)) {
				return false;
			}
		}
	}
	return true;
}

const core::Shop *HeadlessWorld::FindShop(std::string_view town) const {
	const auto found = shops_.find(std::string(town));
	return found == shops_.end() ? nullptr : &found->second;
}

core::Shop *HeadlessWorld::FindShop(std::string_view town) {
	const auto found = shops_.find(std::string(town));
	return found == shops_.end() ? nullptr : &found->second;
}

HeadlessEntity *HeadlessWorld::Mutable(EntityHandle handle) {
	const auto found = entities_.find(handle.index);
	if (found == entities_.end() || found->second.handle != handle || !registry_.Alive(handle)) {
		return nullptr;
	}
	return &found->second;
}

bool HeadlessWorld::EnterTown(EntityHandle handle, const std::string &town, std::string *error) {
	HeadlessEntity *entity = Mutable(handle);
	if (entity == nullptr) {
		if (error != nullptr) {
			*error = "headless command targets a stale entity";
		}
		return false;
	}
	if (FindShop(town) == nullptr) {
		if (error != nullptr) {
			*error = "unknown town: " + town;
		}
		return false;
	}
	entity->town = town;
	return true;
}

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
		if (command.type == HeadlessCommandType::SetBunchStage) {
			if (command.amount < 0 || command.amount > 2) {
				if (error != nullptr) {
					*error = "bunch stage must be 0..2";
				}
				return false;
			}
			core::Shop *shop = FindShop(command.town);
			if (shop == nullptr) {
				if (error != nullptr) {
					*error = "unknown town: " + command.town;
				}
				return false;
			}
			shop->SetCycleStage(command.amount);
			continue;
		}

		HeadlessEntity *entity = Mutable(command.entity);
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
			if (!entity->inventory.Add(command.item, command.count, error)) {
				return false;
			}
			break;
		case HeadlessCommandType::EnterTown: {
			if (FindShop(command.town) == nullptr) {
				if (error != nullptr) {
					*error = "unknown town: " + command.town;
				}
				return false;
			}
			entity->town = command.town;
			break;
		}
		case HeadlessCommandType::Buy: {
			if (command.item.empty() || command.count <= 0) {
				if (error != nullptr) {
					*error = "invalid buy command";
				}
				return false;
			}
			if (entity->town.empty() || entity->town != command.town) {
				if (error != nullptr) {
					*error = "entity is not in the requested town";
				}
				return false;
			}
			core::Shop *shop = FindShop(command.town);
			if (shop == nullptr) {
				if (error != nullptr) {
					*error = "unknown town: " + command.town;
				}
				return false;
			}
			if (!shop->Buy(
					command.item, command.count, &entity->credits, &entity->inventory, error
				)) {
				return false;
			}
			break;
		}
		case HeadlessCommandType::Sell: {
			if (command.item.empty() || command.count <= 0) {
				if (error != nullptr) {
					*error = "invalid sell command";
				}
				return false;
			}
			if (entity->town.empty()) {
				if (error != nullptr) {
					*error = "entity is not in a town";
				}
				return false;
			}
			core::Shop *shop = FindShop(entity->town);
			if (shop == nullptr) {
				if (error != nullptr) {
					*error = "unknown town: " + entity->town;
				}
				return false;
			}
			if (!shop->Sell(
					command.item, command.count, &entity->credits, &entity->inventory, error
				)) {
				return false;
			}
			break;
		}
		case HeadlessCommandType::SetBunchStage:
			break;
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
	output << "VANGERS_HEADLESS 3\n";
	output << entities.size() << '\n';
	for (const HeadlessEntity *entity : entities) {
		output << entity->handle.index << ' ' << entity->handle.generation << ' '
			   << std::quoted(entity->name) << ' ' << std::quoted(entity->kind) << ' '
			   << std::quoted(entity->town) << ' ' << entity->x << ' ' << entity->y << ' '
			   << entity->armor << ' ' << entity->credits << ' ' << entity->inventory.Items().size()
			   << '\n';
		for (const auto &entry : entity->inventory.Items()) {
			output << std::quoted(entry.first) << ' ' << entry.second << ' ';
		}
		output << '\n';
	}

	output << shops_.size() << '\n';
	for (const auto &shop : shops_) {
		output << std::quoted(shop.first) << ' ' << shop.second.CycleStage() << ' '
			   << shop.second.Items().size() << '\n';
		for (const auto &item : shop.second.Items()) {
			output << std::quoted(item.first) << ' ' << item.second.stock << ' ';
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
	if (!(input >> signature >> version) || signature != "VANGERS_HEADLESS" ||
		(version != 1 && version != 2 && version != 3)) {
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
	shops_.clear();
	if (!BuildShops(error)) {
		return false;
	}

	for (std::size_t i = 0; i < count; ++i) {
		std::uint32_t index = 0;
		std::uint32_t generation = 0;
		HeadlessEntity entity;
		std::size_t inventory_count = 0;
		bool parsed = false;
		if (version >= 2) {
			parsed = static_cast<bool>(
				input >> index >> generation >> std::quoted(entity.name) >>
				std::quoted(entity.kind) >> std::quoted(entity.town) >> entity.x >> entity.y >>
				entity.armor >> entity.credits >> inventory_count
			);
		} else {
			parsed = static_cast<bool>(
				input >> index >> generation >> std::quoted(entity.name) >>
				std::quoted(entity.kind) >> entity.x >> entity.y >> entity.armor >>
				entity.credits >> inventory_count
			);
		}
		if (!parsed) {
			if (error != nullptr) {
				*error = "truncated headless entity";
			}
			return false;
		}
		if (!entity.town.empty() && FindShop(entity.town) == nullptr) {
			if (error != nullptr) {
				*error = "unknown town in headless save: " + entity.town;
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
			if (!entity.inventory.Add(item, quantity, error)) {
				return false;
			}
		}

		entities_[index] = std::move(entity);
		order_.push_back(entities_[index].handle);
	}

	if (version >= 2) {
		std::size_t shop_count = 0;
		if (!(input >> shop_count)) {
			if (error != nullptr) {
				*error = "truncated headless shop list";
			}
			return false;
		}
		for (std::size_t i = 0; i < shop_count; ++i) {
			std::string town;
			int stage = 0;
			std::size_t item_count = 0;
			const bool parsed =
				version >= 3 ? static_cast<bool>(input >> std::quoted(town) >> stage >> item_count)
							 : static_cast<bool>(input >> std::quoted(town) >> item_count);
			if (!parsed) {
				if (error != nullptr) {
					*error = "truncated headless shop";
				}
				return false;
			}
			if (stage < 0 || stage > 2) {
				if (error != nullptr) {
					*error = "bad headless shop stage";
				}
				return false;
			}
			const auto shop = shops_.find(town);
			if (shop == shops_.end()) {
				if (error != nullptr) {
					*error = "unknown shop in headless save: " + town;
				}
				return false;
			}
			shop->second.SetCycleStage(stage);
			for (std::size_t j = 0; j < item_count; ++j) {
				std::string item;
				int stock = 0;
				if (!(input >> std::quoted(item) >> stock)) {
					if (error != nullptr) {
						*error = "truncated headless shop item";
					}
					return false;
				}
				if (!shop->second.SetStock(item, stock, error)) {
					return false;
				}
			}
		}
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

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimSell, 1);
	lua_setfield(L, -2, "sell");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimEnterTown, 1);
	lua_setfield(L, -2, "enter_town");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimSetStage, 1);
	lua_setfield(L, -2, "set_stage");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimStock, 1);
	lua_setfield(L, -2, "stock");

	lua_pushvalue(L, -1);
	lua_setfield(L, -3, "core");
	lua_setfield(L, -2, "sim");
	lua_pop(L, 1); // vangers
	return true;
}

} // namespace vangers::script
