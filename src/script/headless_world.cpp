#include "headless_world.h"

#include "core/rng.h"
#include "core/trade_rules.h"
#include "script_engine.h"
#include "world_api.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <utility>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

// Headless price words use the legacy RND algorithm from a stream named after
// the town/item pair. This keeps replays deterministic without a world RNDVAL
// while still exercising the same 3/2 draw order as the live shop.
int StableTradePriceWord(std::string_view town, std::string_view item) {
	std::string stream_name = "shop.price/";
	stream_name.append(town);
	stream_name.push_back('/');
	stream_name.append(item);
	std::uint32_t state = core::LegacySeedForName(stream_name);
	return core::RollPriceWord(state);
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

HeadlessWorld *WorldFromUpvalue(lua_State *L) {
	return static_cast<HeadlessWorld *>(lua_touserdata(L, lua_upvalueindex(1)));
}

class HeadlessWorldAdapter : public WorldReadAdapter {
  public:
	explicit HeadlessWorldAdapter(HeadlessWorld &world): world_(world) {}

	bool HasEntityHandles() const override {
		return true;
	}
	void ForEachActor(
		const std::function<void(const core::ActorState &, EntityHandle)> &visit
	) const override {
		for (EntityHandle handle : world_.Handles()) {
			const HeadlessEntity *entity = world_.Get(handle);
			if (entity != nullptr) {
				visit(*entity, handle);
			}
		}
	}
	const core::ActorState *FindActor(std::uint32_t id) const override {
		const EntityHandle handle = HandleFor(id);
		return handle.IsValid() ? world_.Get(handle) : nullptr;
	}
	const core::ActorState *
	FindActorByHandle(std::uint32_t index, std::uint32_t generation) const override {
		return world_.Get(EntityHandle{index, generation});
	}
	EntityHandle HandleFor(std::uint32_t id) const override {
		for (EntityHandle handle : world_.Handles()) {
			if (handle.index == id && world_.Get(handle) != nullptr) {
				return handle;
			}
		}
		return EntityHandle{};
	}
	std::uint64_t CurrentTick() const override {
		return world_.CurrentTick();
	}
	std::int64_t TimeMs() const override {
		return world_.NowMs();
	}
	std::uint64_t StateHash() override {
		return world_.UniverseState().StateHash();
	}
	bool RequestReload() override {
		return false;
	}

  private:
	HeadlessWorld &world_;
};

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

int LuaSimBuyMech(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::BuyMech;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.town = luaL_checkstring(L, 3);
	command.mech = luaL_checkstring(L, 4);
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

int LuaSimSellMech(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::SellMech;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.mech = luaL_checkstring(L, 3);
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

int LuaSimMechStock(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	const std::string town = luaL_checkstring(L, 1);
	const std::string mech = luaL_checkstring(L, 2);
	const core::Shop *shop = world->FindShop(town);
	const core::ShopMech *shop_mech = shop != nullptr ? shop->FindMech(mech) : nullptr;
	lua_pushinteger(L, shop_mech != nullptr ? shop_mech->stock : -1);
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

int LuaSimTravel(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::Travel;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.world = luaL_checkstring(L, 3);
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

int LuaSimOrderMove(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::OrderMove;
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

int LuaSimOrderEnterTown(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::OrderEnterTown;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.town = luaL_checkstring(L, 3);
	world->Submit(command);
	lua_pushboolean(L, 1);
	return 1;
}

int LuaSimOrderTravel(lua_State *L) {
	HeadlessWorld *world = WorldFromUpvalue(L);
	if (world == nullptr) {
		return luaL_error(L, "vangers.sim is unavailable");
	}

	HeadlessCommand command;
	command.type = HeadlessCommandType::OrderTravel;
	if (!ReadHandle(L, *world, 1, &command.entity)) {
		lua_pushboolean(L, 0);
		return 1;
	}
	command.world = luaL_checkstring(L, 3);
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
	if (!BuildUniverse(&error)) {
		// GameData has already validated the files; an invalid entry is a
		// programming/data error and leaves the universe empty.
		universe_.Clear();
	}
}

HeadlessWorld::~HeadlessWorld() = default;

bool HeadlessWorld::BuildUniverse(std::string *error) {
	universe_.Clear();

	for (const WorldDefinition &world : data_.Worlds()) {
		if (!universe_.AddWorld(
				core::UniverseWorld{world.name, world.x_power, world.y_power}, error
			)) {
			return false;
		}
	}

	for (const PassageDefinition &passage : data_.Passages()) {
		if (!universe_.AddPassage(
				core::UniversePassage{
					passage.from_world,
					passage.to_world,
					passage.x,
					passage.y,
				},
				error
			)) {
			return false;
		}
	}

	for (const TownDefinition &town : data_.Towns()) {
		if (!universe_.AddTown(
				core::UniverseTown{town.name, town.world, town.kind, town.x, town.y}, error
			)) {
			return false;
		}
	}

	// Price files may mention towns omitted from escaves/spots. Keep a shop
	// entry for them so scripts get a precise item error instead of a crash.
	if (!data_.Worlds().empty()) {
		for (const auto &town : data_.Prices()) {
			if (universe_.FindTown(town.first) != nullptr) {
				continue;
			}
			if (!universe_.AddTown(
					core::UniverseTown{
						town.first,
						data_.Worlds().front().name,
						core::TownKind::Spot,
						0,
						0,
					},
					error
				)) {
				return false;
			}
		}
	}

	for (const auto &town : data_.Prices()) {
		core::Shop *shop = universe_.FindShop(town.first);
		if (shop == nullptr) {
			continue;
		}
		for (const auto &entry : town.second) {
			int stock = 1;
			if (const ItemDefinition *item = data_.FindItem(entry.first)) {
				// item.prm count is the legacy world supply; negative values mark
				// special/unique items. The extracted shop needs an explicit,
				// finite stock, so seed it with at least one unit.
				stock = item->count > 0 ? item->count : 1;
			}

			std::string item_error;
			if (!shop->AddItem(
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

	// Headless shops have no world-generation mech pool. Seed every shop with
	// the full car.prm assortment and unlimited stock so mech trade is
	// deterministic and testable; explicit SetMechStock calls can narrow it.
	for (auto &shop_entry : universe_.Shops()) {
		for (const MechDefinition &mech : data_.Mechs()) {
			if (mech.price <= 0 && mech.sell_price <= 0) {
				continue;
			}
			std::string mech_error;
			if (!shop_entry.second.AddMech(
					mech.name, core::ShopPrice{mech.price, mech.sell_price}, -1, 0, &mech_error
				)) {
				if (error != nullptr) {
					*error = shop_entry.first + ": " + mech_error;
				}
				return false;
			}
		}
	}

	// Legacy uvsItem::GetCoef() walks escaves and then spots, returning the
	// first town that trades the item. Reproduce that order for every shop.
	for (const TownDefinition &town : data_.Towns()) {
		for (const TradeDefinition &trade : town.trades) {
			const int price_word = StableTradePriceWord(town.name, trade.item);
			for (auto &shop_entry : universe_.Shops()) {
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
		core::Shop *shop = universe_.FindShop(town.name);
		if (shop == nullptr) {
			continue;
		}
		for (const std::string &item : town.demands) {
			if (shop->FindItem(item) != nullptr && !shop->SetDemanded(item, true, error)) {
				return false;
			}
		}
	}
	return true;
}

const core::Shop *HeadlessWorld::FindShop(std::string_view town) const {
	return universe_.FindShop(town);
}

HeadlessEntity *HeadlessWorld::Mutable(EntityHandle handle) {
	if (!registry_.Alive(handle)) {
		return nullptr;
	}
	return universe_.FindActor(handle.index);
}

std::vector<HeadlessNeighbor> HeadlessWorld::Neighbors(EntityHandle source, int radius) const {
	std::vector<HeadlessNeighbor> result;
	const HeadlessEntity *origin = Get(source);
	if (origin == nullptr || radius < 0) {
		return result;
	}

	const long long radius_squared = static_cast<long long>(radius) * radius;
	for (EntityHandle handle : order_) {
		if (handle == source) {
			continue;
		}
		const HeadlessEntity *entity = Get(handle);
		if (entity == nullptr || entity->world != origin->world) {
			continue;
		}
		const long long dx = static_cast<long long>(entity->x) - origin->x;
		const long long dy = static_cast<long long>(entity->y) - origin->y;
		const long long distance_squared = dx * dx + dy * dy;
		if (distance_squared > radius_squared) {
			continue;
		}
		result.push_back(
			HeadlessNeighbor{
				handle,
				static_cast<int>(std::sqrt(static_cast<double>(distance_squared))),
			}
		);
	}

	std::sort(
		result.begin(),
		result.end(),
		[](const HeadlessNeighbor &left, const HeadlessNeighbor &right) {
			if (left.distance != right.distance) {
				return left.distance < right.distance;
			}
			if (left.handle.index != right.handle.index) {
				return left.handle.index < right.handle.index;
			}
			return left.handle.generation < right.handle.generation;
		}
	);
	return result;
}

bool HeadlessWorld::EnterTown(EntityHandle handle, const std::string &town, std::string *error) {
	if (!registry_.Alive(handle)) {
		if (error != nullptr) {
			*error = "headless command targets a stale entity";
		}
		return false;
	}
	return universe_.EnterTown(handle.index, town, error);
}

bool HeadlessWorld::Travel(EntityHandle handle, const std::string &world, std::string *error) {
	if (!registry_.Alive(handle)) {
		if (error != nullptr) {
			*error = "headless command targets a stale entity";
		}
		return false;
	}
	return universe_.Travel(handle.index, world, error);
}

EntityHandle HeadlessWorld::Spawn(
	std::string name,
	std::string kind,
	int x,
	int y,
	int armor,
	int credits,
	std::string world
) {
	const EntityHandle handle = registry_.Create();

	core::ActorState entity;
	entity.id = handle.index;
	entity.name = std::move(name);
	entity.kind = std::move(kind);
	entity.world = std::move(world);
	if (entity.world.empty() && !data_.Worlds().empty()) {
		entity.world = data_.Worlds().front().name;
	}
	entity.x = x;
	entity.y = y;
	entity.armor = armor;
	entity.credits = credits;

	std::string error;
	if (!universe_.AddActor(std::move(entity), &error)) {
		registry_.Destroy(handle);
		return EntityHandle{};
	}
	order_.push_back(handle);
	return handle;
}

bool HeadlessWorld::Alive(EntityHandle handle) const {
	return registry_.Alive(handle) && universe_.FindActor(handle.index) != nullptr;
}

const HeadlessEntity *HeadlessWorld::Get(EntityHandle handle) const {
	if (!Alive(handle)) {
		return nullptr;
	}
	return universe_.FindActor(handle.index);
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
			core::Shop *shop = universe_.FindShop(command.town);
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
		case HeadlessCommandType::OrderMove:
			if (!universe_.OrderMove(command.entity.index, command.x, command.y, error)) {
				return false;
			}
			break;
		case HeadlessCommandType::OrderEnterTown:
			if (!universe_.OrderEnterTown(command.entity.index, command.town, error)) {
				return false;
			}
			break;
		case HeadlessCommandType::OrderTravel:
			if (!universe_.OrderTravel(command.entity.index, command.world, error)) {
				return false;
			}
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
		case HeadlessCommandType::EnterTown:
			if (!universe_.EnterTown(command.entity.index, command.town, error)) {
				return false;
			}
			break;
		case HeadlessCommandType::Travel:
			if (command.world.empty()) {
				if (error != nullptr) {
					*error = "invalid travel command";
				}
				return false;
			}
			if (!universe_.Travel(command.entity.index, command.world, error)) {
				return false;
			}
			break;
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
			core::Shop *shop = universe_.FindShop(command.town);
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
			core::Shop *shop = universe_.FindShop(entity->town);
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
		case HeadlessCommandType::BuyMech: {
			if (command.mech.empty()) {
				if (error != nullptr) {
					*error = "invalid buy_mech command";
				}
				return false;
			}
			if (entity->town.empty() || entity->town != command.town) {
				if (error != nullptr) {
					*error = "entity is not in the requested town";
				}
				return false;
			}
			core::Shop *shop = universe_.FindShop(command.town);
			if (shop == nullptr) {
				if (error != nullptr) {
					*error = "unknown town: " + command.town;
				}
				return false;
			}
			if (!shop->BuyMech(command.mech, &entity->credits, &entity->mech, error)) {
				return false;
			}
			break;
		}
		case HeadlessCommandType::SellMech: {
			if (command.mech.empty()) {
				if (error != nullptr) {
					*error = "invalid sell_mech command";
				}
				return false;
			}
			if (entity->town.empty()) {
				if (error != nullptr) {
					*error = "entity is not in a town";
				}
				return false;
			}
			core::Shop *shop = universe_.FindShop(entity->town);
			if (shop == nullptr) {
				if (error != nullptr) {
					*error = "unknown town: " + entity->town;
				}
				return false;
			}
			if (!shop->SellMech(command.mech, &entity->credits, &entity->mech, error)) {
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
	tick_ = tick;
	if (!hooks.OnTickStart(tick, error) || !hooks.OnGameEvent("pre_tick", tick, error)) {
		return false;
	}
	for (EntityHandle handle : order_) {
		if (!Alive(handle)) {
			continue;
		}
		if (!hooks.OnEntityTick(handle, tick, error)) {
			return false;
		}
	}
	if (!hooks.OnGameEvent("world.tick", tick, error) ||
		!hooks.OnGameEvent("post_tick", tick, error)) {
		return false;
	}
	if (!Apply(error)) {
		return false;
	}
	return universe_.AdvanceOrders(error);
}

bool HeadlessWorld::Save(std::string *data, std::string *error) const {
	if (data == nullptr) {
		if (error != nullptr) {
			*error = "save buffer is null";
		}
		return false;
	}

	std::vector<EntityHandle> entities;
	for (EntityHandle handle : order_) {
		if (Get(handle) != nullptr) {
			entities.push_back(handle);
		}
	}

	std::ostringstream output;
	output << "VANGERS_HEADLESS 5\n";
	output << entities.size() << '\n';
	for (EntityHandle handle : entities) {
		const HeadlessEntity *entity = Get(handle);
		output << handle.index << ' ' << handle.generation << ' ' << std::quoted(entity->name)
			   << ' ' << std::quoted(entity->kind) << ' ' << std::quoted(entity->world) << ' '
			   << std::quoted(entity->town) << ' ' << entity->x << ' ' << entity->y << ' '
			   << entity->armor << ' ' << entity->credits << ' ' << std::quoted(entity->mech) << ' '
			   << entity->inventory.Items().size() << '\n';
		for (const auto &entry : entity->inventory.Items()) {
			output << std::quoted(entry.first) << ' ' << entry.second << ' ';
		}
		output << '\n';
	}

	output << universe_.Shops().size() << '\n';
	for (const auto &shop : universe_.Shops()) {
		output << std::quoted(shop.first) << ' ' << shop.second.CycleStage() << ' '
			   << shop.second.Items().size() << ' ' << shop.second.Mechs().size() << '\n';
		for (const auto &item : shop.second.Items()) {
			output << std::quoted(item.first) << ' ' << item.second.stock << ' ';
		}
		output << '\n';
		for (const auto &mech : shop.second.Mechs()) {
			output << std::quoted(mech.first) << ' ' << mech.second.stock << ' '
				   << mech.second.variant << ' ' << mech.second.price.buy << ' '
				   << mech.second.price.sell << ' ';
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
		(version != 1 && version != 2 && version != 3 && version != 4 && version != 5)) {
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
	order_.clear();
	commands_.Clear();
	tick_ = 0;
	now_ms_ = 0;
	if (!BuildUniverse(error)) {
		return false;
	}

	const std::string fallback_world =
		data_.Worlds().empty() ? std::string() : data_.Worlds().front().name;

	for (std::size_t i = 0; i < count; ++i) {
		std::uint32_t index = 0;
		std::uint32_t generation = 0;
		HeadlessEntity entity;
		std::size_t inventory_count = 0;
		bool parsed = false;
		if (version >= 5) {
			parsed = static_cast<bool>(
				input >> index >> generation >> std::quoted(entity.name) >>
				std::quoted(entity.kind) >> std::quoted(entity.world) >> std::quoted(entity.town) >>
				entity.x >> entity.y >> entity.armor >> entity.credits >>
				std::quoted(entity.mech) >> inventory_count
			);
		} else if (version >= 4) {
			parsed = static_cast<bool>(
				input >> index >> generation >> std::quoted(entity.name) >>
				std::quoted(entity.kind) >> std::quoted(entity.world) >> std::quoted(entity.town) >>
				entity.x >> entity.y >> entity.armor >> entity.credits >> inventory_count
			);
		} else if (version >= 2) {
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

		if (version < 4) {
			const core::UniverseTown *town =
				entity.town.empty() ? nullptr : universe_.FindTown(entity.town);
			entity.world = town != nullptr ? town->world : fallback_world;
		}
		entity.id = index;

		EntityHandle handle;
		handle.index = index;
		handle.generation = generation;
		if (!registry_.Restore(handle)) {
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

		if (!universe_.AddActor(std::move(entity), error)) {
			return false;
		}
		order_.push_back(handle);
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
			std::size_t mech_count = 0;
			bool parsed = false;
			if (version >= 5) {
				parsed = static_cast<bool>(
					input >> std::quoted(town) >> stage >> item_count >> mech_count
				);
			} else if (version >= 3) {
				parsed = static_cast<bool>(input >> std::quoted(town) >> stage >> item_count);
			} else {
				parsed = static_cast<bool>(input >> std::quoted(town) >> item_count);
			}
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
			core::Shop *shop = universe_.FindShop(town);
			if (shop == nullptr) {
				if (error != nullptr) {
					*error = "unknown shop in headless save: " + town;
				}
				return false;
			}
			shop->SetCycleStage(stage);
			for (std::size_t j = 0; j < item_count; ++j) {
				std::string item;
				int stock = 0;
				if (!(input >> std::quoted(item) >> stock)) {
					if (error != nullptr) {
						*error = "truncated headless shop item";
					}
					return false;
				}
				if (!shop->SetStock(item, stock, error)) {
					return false;
				}
			}
			for (std::size_t j = 0; j < mech_count; ++j) {
				std::string mech;
				int stock = 0;
				int variant = 0;
				int buy = 0;
				int sell = 0;
				if (!(input >> std::quoted(mech) >> stock >> variant >> buy >> sell)) {
					if (error != nullptr) {
						*error = "truncated headless shop mech";
					}
					return false;
				}
				const core::ShopMech *existing = shop->FindMech(mech);
				if (existing == nullptr) {
					if (!shop->AddMech(mech, core::ShopPrice{buy, sell}, stock, variant, error)) {
						return false;
					}
				} else {
					if (existing->price.buy != buy || existing->price.sell != sell ||
						existing->variant != variant) {
						if (error != nullptr) {
							*error = "headless shop mech price mismatch: " + mech;
						}
						return false;
					}
					if (!shop->SetMechStock(mech, stock, error)) {
						return false;
					}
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

	if (!world_adapter_) {
		world_adapter_ = std::make_unique<HeadlessWorldAdapter>(*this);
	}
	PushWorldApi(L, world_adapter_.get());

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
	lua_pushcclosure(L, LuaSimBuyMech, 1);
	lua_setfield(L, -2, "buy_mech");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimSellMech, 1);
	lua_setfield(L, -2, "sell_mech");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimMechStock, 1);
	lua_setfield(L, -2, "mech_stock");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimEnterTown, 1);
	lua_setfield(L, -2, "enter_town");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimTravel, 1);
	lua_setfield(L, -2, "travel");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimOrderMove, 1);
	lua_setfield(L, -2, "order_move");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimOrderEnterTown, 1);
	lua_setfield(L, -2, "order_enter_town");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimOrderTravel, 1);
	lua_setfield(L, -2, "order_travel");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimSetStage, 1);
	lua_setfield(L, -2, "set_stage");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaSimStock, 1);
	lua_setfield(L, -2, "stock");

	lua_pushvalue(L, -1);
	lua_setfield(L, -3, "core");
	lua_pushvalue(L, -1);
	lua_setfield(L, -3, "world");
	lua_pushvalue(L, -1);
	lua_setfield(L, -3, "sim");
	lua_pushvalue(L, -1);
	lua_setfield(L, -3, "game");
	lua_pop(L, 1); // vangers
	return true;
}

} // namespace vangers::script